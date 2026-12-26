#include "Processor.h"
#include "Editor.h"

namespace lyrix
{
using juce::String;

juce::AudioProcessorValueTreeState::ParameterLayout Processor::layout (bool standalone)
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout p;
    auto f = [&] (const char* id, const char* name, float lo, float hi, float step, float def, auto toText, float mid = -1.0e9f)
    {
        NormalisableRange<float> r (lo, hi, step);
        if (mid > lo) r.setSkewForCentre (mid);
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
               AudioParameterFloatAttributes().withStringFromValueFunction ([toText] (float v, int) { return toText (v); })));
    };
    auto b = [&] (const char* id, const char* name, bool def)
    { p.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto percent = [] (float v) { return String (roundToInt (v)) + "%"; };

    p.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Sync Mode",
           StringArray { "DAW Sync", "Player", "Auto Scroll", "Manual" }, standalone ? 1 : 0));
    p.add (std::make_unique<AudioParameterChoice> (ParameterID { "direction", 1 }, "Scroll Direction",
           StringArray { "Ascend", "Descend" }, 0));
    f ("speed",   "Scroll Speed",   0.25f, 3.0f, 0.05f, 1.0f, [] (float v) { return String (v, 2) + "x"; }, 1.0f);
    f ("size",    "Text Size",      20.0f, 90.0f, 1.0f, 44.0f, [] (float v) { return String (roundToInt (v)); });
    f ("glow",    "Glow",           0.0f, 100.0f, 1.0f, 60.0f, percent);
    f ("spacing", "Line Spacing",   0.0f, 100.0f, 1.0f, 40.0f, percent);
    f ("smooth",  "Smoothness",     0.0f, 100.0f, 1.0f, 50.0f, percent);
    f ("offset",  "Lyric Offset",   -2000.0f, 2000.0f, 10.0f, 0.0f, [] (float v) { return (v > 0 ? "+" : "") + String (roundToInt (v)) + " ms"; });
    f ("bpm",     "Tempo",          40.0f, 240.0f, 0.5f, 90.0f, [] (float v) { return String (v, 1); });
    f ("beats",   "Beats Per Line", 1.0f, 32.0f, 1.0f, 8.0f, [] (float v) { return String (roundToInt (v)); }, 8.0f);
    f ("volume",  "Track Volume",   -60.0f, 6.0f, 0.5f, 0.0f, [] (float v) { return v <= -59.9f ? String ("Off") : String (v, 1) + " dB"; }, -12.0f);
    b ("karaoke", "Karaoke Words",  true);
    b ("left",    "Left Align",     false);
    b ("mirror",  "Mirror",         false);
    b ("countin", "Count-In Dots",  true);
    return p;
}

// Original demo lyrics written for LYRIX.
String Processor::demoText()
{
    return R"([Verse]
[00:04.00]Lights go down and the room gets still
[00:09.33]Every heartbeat climbs the hill
[00:14.67]I know the words, they know my name
[00:20.00]Burning pink like a neon flame

[Chorus]
[00:25.33]So sing it loud, let the whole room glow
[00:30.67]Line by line, I'm ready to go
[00:36.00]I won't look down, I won't look back
[00:41.33]The words keep rolling right on track
[00:46.00]

[Bridge]
[00:52.00]Hold that note, hold it high
[00:57.33]Write my name across the sky

[Outro]
[01:02.67]Line by line, we carry on
[01:08.00]Singing till the night is gone
)";
}

juce::AudioProcessor::BusesProperties Processor::buses (bool standalone)
{
    // The app has no input bus: nothing to feed back, and no microphone permission to ask for.
    auto b = BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    return standalone ? b : b.withInput ("Input", juce::AudioChannelSet::stereo(), true);
}

Processor::Processor (bool app)
    : AudioProcessor (buses (app)), standalone (app), params (*this, nullptr, "PARAMS", layout (app))
{
    formats.registerBasicFormats();
    readAhead.startThread (juce::Thread::Priority::normal);
    Song s; s.title = "Neon Flame (demo)"; s.setText (demoText());
    songList.push_back (std::move (s));
    lastMode = mode();
    touched();
    startTimerHz (30);
}

Processor::~Processor()
{
    stopTimer();
    transport.setSource (nullptr);
    reader.reset();
    readAhead.stopThread (2000);
}

//==============================================================================
void Processor::prepareToPlay (double sr, int block)
{
    trackBuffer.setSize (2, juce::jmax (block, 64));
    transport.prepareToPlay (block, sr);
}
void Processor::releaseResources() { transport.releaseResources(); }

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return standalone || l.getMainInputChannelSet() == out;
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (standalone) buffer.clear();

    // Host timeline
    if (auto* head = getPlayHead())
        if (auto p = head->getPosition())
        {
            ClockLink::Snap s;
            s.bpm = p->getBpm().orFallback (0.0);
            s.playing = p->getIsPlaying();
            if (auto t = p->getTimeInSeconds())       s.pos = *t;
            else if (auto t2 = p->getTimeInSamples()) s.pos = (double) *t2 / juce::jmax (1.0, getSampleRate());
            else if (auto q = p->getPpqPosition())    s.pos = s.bpm > 0 ? *q * 60.0 / s.bpm : 0.0;
            s.wall = now();
            hostLink.publish (s);
        }

    // Foot pedals and pads: any note or sustain = next, soft pedal = previous, program = song
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) midiSteps.fetch_add (1);
        else if (m.isController())
        {
            const bool down = m.getControllerValue() >= 64;
            if (m.getControllerNumber() == 64) { if (down && ! pedalDown) midiSteps.fetch_add (1); pedalDown = down; }
            if (m.getControllerNumber() == 67) { if (down && ! softDown)  midiSteps.fetch_sub (1); softDown = down; }
        }
        else if (m.isProgramChange()) midiSong.store (m.getProgramChangeNumber());
    }

    // Backing track, mixed over whatever passes through
    if (transport.isPlaying() && trackBuffer.getNumSamples() > 0)
    {
        for (int done = 0; done < n;)
        {
            const int m = juce::jmin (n - done, trackBuffer.getNumSamples());
            juce::AudioSourceChannelInfo info (&trackBuffer, 0, m);
            transport.getNextAudioBlock (info);
            const int outs = juce::jmin (2, buffer.getNumChannels());
            if (outs == 1)
                for (int c = 0; c < 2; ++c) buffer.addFrom (0, done, trackBuffer, c, 0, m, 0.5f);
            else
                for (int c = 0; c < outs; ++c) buffer.addFrom (c, done, trackBuffer, c, 0, m);
            done += m;
        }
        trackLink.publish ({ transport.getCurrentPosition(), now(), 0.0, true });
    }
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

//==============================================================================
SyncMode Processor::mode() const
{
    const auto m = (SyncMode) (int) value ("mode");
    return standalone && m == SyncMode::daw ? SyncMode::player : m;
}
void Processor::setValue (const char* id, float v)
{
    if (auto* p = params.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}
void Processor::setMode (SyncMode m) { setValue ("mode", (float) (int) m); timerCallback(); }

bool Processor::speedApplies() const
{
    return mode() == SyncMode::autoScroll || (mode() == SyncMode::player && reader == nullptr);
}

double Processor::secondsPerLine() const
{
    double bpm = value ("bpm");
    if (mode() == SyncMode::daw)
        if (const auto h = hostTempo(); h > 1.0) bpm = h;
    return value ("beats") * 60.0 / juce::jmax (20.0, bpm);
}

void Processor::touched()
{
    {
        const juce::ScopedLock sl (songLock);
        lastSpl = secondsPerLine();
        songList[(size_t) songIndex].lyrics.resolve (lastSpl, mode() == SyncMode::autoScroll);
    }
    manualLine = juce::jlimit (0, juce::jmax (0, (int) song().lyrics.lines.size() - 1), manualLine);
    ++version;
    sendChangeMessage();
}

void Processor::timerCallback()
{
    if (mode() != lastMode)
    {
        if (isTapping()) finishTapSync();
        const int line = lastMode == SyncMode::manual ? manualLine : juce::jmax (0, song().lyrics.lineAt (lyricTime()));
        lastMode = mode();
        pause();
        touched();
        // Stay on the same line when the way of following it changes.
        manualLine = juce::jlimit (0, juce::jmax (0, (int) song().lyrics.lines.size() - 1), line);
        if (canSeek() && mode() != SyncMode::manual && line > 0) goToLine (line);
    }

    // Keep position continuous when the speed changes mid-song.
    const double rate = value ("speed");
    if (rate != lastRate)
    {
        const double p = anchorPos + (playing ? (now() - anchorWall) * lastRate : 0.0);
        lastRate = rate;
        if (! usesTrack()) { anchorPos = p; anchorWall = now(); }
        sendChangeMessage();
    }

    if (std::abs (secondsPerLine() - lastSpl) > 1.0e-4)
    {
        const int line = activeLine();
        const double part = song().lyrics.lineProgress (line, lyricTime());
        const bool even = mode() == SyncMode::autoScroll;
        touched();
        // A tempo change in auto scroll must not jump to another line.
        if (even && line >= 0)
            seek (song().lyrics.lines[(size_t) line].start + part * lastSpl - value ("offset") * 0.001);
    }

    transport.setGain (juce::Decibels::decibelsToGain (value ("volume"), -59.9f));

    if (const int steps = midiSteps.exchange (0); steps != 0)
    {
        if (isTapping()) { if (steps > 0) tap(); }
        else if (mode() == SyncMode::manual) step (steps);
    }
    if (const int s = midiSong.exchange (-1); juce::isPositiveAndBelow (s, (int) songList.size()) && s != songIndex)
        selectSong (s);

    if (playing && ! isTapping())
    {
        if (usesTrack() && transport.hasStreamFinished() && position() < length() - 0.05)
        {
            transport.stop();                       // lyrics outlast the track: carry on by the clock
            anchorPos = transport.getLengthInSeconds(); anchorWall = now();
        }
        else if (position() >= length() + 1.0)
        {
            pause(); seek (0.0);
        }
    }
}

//==============================================================================
bool Processor::isPlaying() const
{
    if (mode() == SyncMode::manual) return false;
    if (mode() != SyncMode::daw) return playing;
    const auto s = hostLink.read();
    return s.playing && now() - s.wall < 0.4;
}

double Processor::position() const
{
    // Audio blocks arrive in bursts, so glide between them for smooth scrolling.
    auto glide = [] (const ClockLink::Snap& s)
    {
        const double age = now() - s.wall;
        return s.pos + (s.playing && age > 0.0 && age < 0.4 ? age : 0.0);
    };
    if (mode() == SyncMode::daw) return glide (hostLink.read()) - song().hostStart;
    if (usesTrack() && playing && transport.isPlaying())
    {
        const auto s = trackLink.read();
        return s.wall > anchorWall ? glide (s) : anchorPos;
    }
    return anchorPos + (playing ? (now() - anchorWall) * (speedApplies() ? lastRate : 1.0) : 0.0);
}

double Processor::length() const
{
    const double t = usesTrack() ? transport.getLengthInSeconds() : 0.0;
    return juce::jmax (t, song().lyrics.duration());
}

int Processor::activeLine() const
{
    return mode() == SyncMode::manual ? (song().lyrics.lines.empty() ? -1 : manualLine)
                                      : song().lyrics.lineAt (lyricTime());
}

void Processor::play()
{
    if (! canSeek() || mode() == SyncMode::manual || playing) return;
    if (position() >= length() - 0.02) seek (0.0);
    anchorWall = now();
    if (usesTrack() && anchorPos < transport.getLengthInSeconds())
    {
        transport.setPosition (anchorPos);
        transport.start();
    }
    playing = true;
    sendChangeMessage();
}

void Processor::pause()
{
    if (! playing) return;
    const double p = position();
    transport.stop();
    playing = false;
    anchorPos = p;
    sendChangeMessage();
}

void Processor::togglePlay() { playing ? pause() : play(); }
void Processor::rewind()
{
    if (mode() == SyncMode::manual) { manualLine = 0; sendChangeMessage(); return; }
    if (canSeek()) seek (0.0);
}

void Processor::seek (double t)
{
    if (! canSeek()) return;
    anchorPos = juce::jlimit (0.0, juce::jmax (0.0, length()), t);
    anchorWall = now();
    if (usesTrack())
    {
        transport.setPosition (anchorPos);
        if (playing && ! transport.isPlaying() && anchorPos < transport.getLengthInSeconds()) transport.start();
    }
    sendChangeMessage();
}

void Processor::goToLine (int i)
{
    const auto& ls = song().lyrics.lines;
    if (! juce::isPositiveAndBelow (i, (int) ls.size())) return;
    if (mode() == SyncMode::manual) { manualLine = i; sendChangeMessage(); }
    else seek (ls[(size_t) i].start - value ("offset") * 0.001 + 0.001);
}

void Processor::step (int delta)
{
    const int n = (int) song().lyrics.lines.size();
    if (n > 0 && canSeek()) goToLine (juce::jlimit (0, n - 1, juce::jmax (delta > 0 ? -1 : 0, activeLine()) + delta));
}

void Processor::tapTempo()
{
    const double t = now();
    if (! tempoTaps.isEmpty() && t - tempoTaps.getLast() > 2.0) tempoTaps.clear();
    tempoTaps.add (t);
    if (tempoTaps.size() > 8) tempoTaps.remove (0);
    if (tempoTaps.size() >= 3)
        setValue ("bpm", (float) juce::jlimit (40.0, 240.0, 60.0 * (tempoTaps.size() - 1) / (tempoTaps.getLast() - tempoTaps.getFirst())));
}

//==============================================================================
void Processor::selectSong (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) songList.size())) return;
    if (isTapping()) finishTapSync();
    pause();
    songIndex = i; manualLine = 0; anchorPos = 0;
    openTrack();
    touched();
}
void Processor::addSong()
{
    if (isTapping()) finishTapSync();
    { const juce::ScopedLock sl (songLock); Song s; s.title = "New song"; songList.push_back (std::move (s)); }
    selectSong ((int) songList.size() - 1);
}
void Processor::removeSong()
{
    if (isTapping()) finishTapSync();
    pause();
    {
        const juce::ScopedLock sl (songLock);
        songList.erase (songList.begin() + songIndex);
        if (songList.empty()) { Song s; s.title = "New song"; songList.push_back (std::move (s)); }
        songIndex = juce::jmin (songIndex, (int) songList.size() - 1);
    }
    selectSong (songIndex);
}
void Processor::setTitle (const String& t)
{
    { const juce::ScopedLock sl (songLock); songList[(size_t) songIndex].title = t; }
    sendChangeMessage();
}
void Processor::setLyricsText (const String& t)
{
    if (t == song().text) return;
    { const juce::ScopedLock sl (songLock); songList[(size_t) songIndex].setText (t); }
    touched();
}
void Processor::clearTimes()
{
    if (isTapping()) finishTapSync();
    auto copy = song().lyrics;
    for (auto& l : copy.lines) { l.time = l.explicitEnd = -1.0; for (auto& w : l.words) w.stamp = -1.0; }
    setLyricsText (copy.toText());
}
void Processor::setHostStartHere()
{
    const auto s = hostLink.read();
    { const juce::ScopedLock sl (songLock); songList[(size_t) songIndex].hostStart = juce::jmax (0.0, s.pos); }
    sendChangeMessage();
}
bool Processor::importLyrics (const String& name, const String& contents)
{
    const auto text = Lyrics::looksLikeSrt (contents) ? Lyrics::srtToLrc (contents) : contents.replace ("\r\n", "\n");
    if (Lyrics::parse (text).lines.empty()) return false;
    if (isTapping()) finishTapSync();
    setLyricsText (text);
    auto title = text.fromFirstOccurrenceOf ("[ti:", false, true).upToFirstOccurrenceOf ("]", false, false).trim();
    if (title.isEmpty()) title = juce::File::createLegalFileName (name).upToLastOccurrenceOf (".", false, false);
    if (title.isNotEmpty()) setTitle (title);
    return true;
}

void Processor::openTrack()
{
    transport.stop();
    transport.setSource (nullptr);
    reader.reset();
    const auto path = song().audioPath;
    if (path.isEmpty() || ! juce::File::isAbsolutePath (path)) return;
    if (auto* r = formats.createReaderFor (juce::File (path)))
    {
        const double rate = r->sampleRate;
        reader = std::make_unique<juce::AudioFormatReaderSource> (r, true);
        transport.setSource (reader.get(), 65536, &readAhead, rate, 2);
    }
}
bool Processor::loadTrack (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> test (formats.createReaderFor (f));
    if (test == nullptr) return false;
    test.reset();
    pause();
    { const juce::ScopedLock sl (songLock); songList[(size_t) songIndex].audioPath = f.getFullPathName(); }
    openTrack();
    seek (0.0);
    touched();
    return true;
}
void Processor::removeTrack()
{
    pause();
    { const juce::ScopedLock sl (songLock); songList[(size_t) songIndex].audioPath.clear(); }
    openTrack();
    touched();
}

//==============================================================================
void Processor::startTapSync()
{
    if (song().lyrics.lines.empty() || isTapping()) return;
    if (mode() == SyncMode::autoScroll || mode() == SyncMode::manual) setMode (SyncMode::player);
    tapBackup = song().text;

    // Paused part-way through a timed song: re-tap from here. Otherwise start at the top.
    int from = 0;
    if (canSeek() && ! playing && song().lyrics.anyTimed() && position() > 0.5) from = juce::jmax (0, activeLine());
    else if (canSeek()) seek (0.0);

    {
        const juce::ScopedLock sl (songLock);
        auto& s = songList[(size_t) songIndex];
        for (size_t i = (size_t) from; i < s.lyrics.lines.size(); ++i)
        {
            auto& l = s.lyrics.lines[i];
            l.time = l.explicitEnd = -1.0;
            for (auto& w : l.words) w.stamp = -1.0;
        }
    }
    tapLine = tapFirst = from;
    touched();
    if (canSeek() && playing == false) play();
}

void Processor::tap()
{
    if (! isTapping()) return;
    {
        const juce::ScopedLock sl (songLock);
        auto& ls = songList[(size_t) songIndex].lyrics.lines;
        double t = juce::jmax (0.0, position());
        if (tapLine > 0 && ls[(size_t) tapLine - 1].isTimed()) t = juce::jmax (t, ls[(size_t) tapLine - 1].time);
        ls[(size_t) tapLine].time = t;
        ++tapLine;
    }
    if (tapLine >= (int) song().lyrics.lines.size()) finishTapSync();
    else touched();
}

void Processor::undoTap()
{
    if (! isTapping() || tapLine <= tapFirst) return;
    {
        const juce::ScopedLock sl (songLock);
        songList[(size_t) songIndex].lyrics.lines[(size_t) --tapLine].time = -1.0;
    }
    touched();
}

void Processor::finishTapSync()
{
    if (! isTapping()) return;
    const bool nothingTapped = tapLine == tapFirst;
    tapLine = -1;
    {
        const juce::ScopedLock sl (songLock);
        auto& s = songList[(size_t) songIndex];
        s.setText (nothingTapped ? tapBackup : s.lyrics.toText());
    }
    touched();
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& out)
{
    const juce::ScopedLock sl (songLock);
    if (pendingState.getSize() > 0) { out = pendingState; return; }

    juce::ValueTree root ("LYRIX"), list ("SONGS");
    root.setProperty ("version", 1, nullptr);
    root.appendChild (params.copyState(), nullptr);
    list.setProperty ("index", songIndex, nullptr);
    for (auto& s : songList)
    {
        juce::ValueTree t ("SONG");
        t.setProperty ("title", s.title, nullptr);
        t.setProperty ("text", s.text, nullptr);
        t.setProperty ("audio", s.audioPath, nullptr);
        t.setProperty ("start", s.hostStart, nullptr);
        list.appendChild (t, nullptr);
    }
    root.appendChild (list, nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, out);
}

void Processor::setStateInformation (const void* data, int size)
{
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating(); mm != nullptr && mm->isThisTheMessageThread())
    {
        applyState (data, size);
        return;
    }
    if (getXmlFromBinary (data, size) == nullptr) return;
    { const juce::ScopedLock sl (songLock); pendingState.replaceAll (data, (size_t) size); }
    juce::MessageManager::callAsync ([this, alive = std::weak_ptr<int> (aliveToken)]
    {
        if (alive.expired()) return;
        juce::MemoryBlock b;
        { const juce::ScopedLock sl (songLock); b = pendingState; pendingState.reset(); }
        if (b.getSize() > 0) applyState (b.getData(), (int) b.getSize());
    });
}

void Processor::applyState (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("LYRIX")) return;
    const auto root = juce::ValueTree::fromXml (*xml);
    if (auto p = root.getChildWithName (params.state.getType()); p.isValid()) params.replaceState (p.createCopy());

    std::vector<Song> loaded;
    const auto list = root.getChildWithName ("SONGS");
    for (auto t : list)
    {
        Song s;
        s.title = t["title"].toString(); s.audioPath = t["audio"].toString();
        s.hostStart = (double) t["start"]; s.setText (t["text"].toString());
        loaded.push_back (std::move (s));
    }
    pause();
    tapLine = -1;
    if (! loaded.empty())
    {
        const juce::ScopedLock sl (songLock);
        songList = std::move (loaded);
        songIndex = juce::jlimit (0, (int) songList.size() - 1, (int) list["index"]);
    }
    lastMode = mode();
    selectSong (songIndex);
}
}
