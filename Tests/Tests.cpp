// Checks the engine and draws each layout to PNG:  LyrixTests [output folder]
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include "Editor.h"
using namespace juce;
using namespace lyrix;

static int failures = 0, passed = 0;
#define CHECK(x) do { if (x) ++passed; else { ++failures; std::cout << "FAILED line " << __LINE__ << ": " #x "\n"; } } while (0)
static bool near (double a, double b, double e = 0.011) { return std::abs (a - b) <= e; }

struct Head : AudioPlayHead
{
    double seconds = 0, bpm = 120; bool playing = true;
    Optional<PositionInfo> getPosition() const override
    { PositionInfo p; p.setTimeInSeconds (seconds); p.setBpm (bpm); p.setIsPlaying (playing); return p; }
};
static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static void model()
{
    auto l = Lyrics::parse ("[ti:Song]\n[Verse]\nOne two\nThree\n\n[Chorus]\n[00:10.50]Four five six\n[00:14.00]\n[00:20.00]Seven\n");
    CHECK (l.lines.size() == 4); CHECK (l.lines[0].section == "Verse"); CHECK (l.lines[2].section == "Chorus");
    CHECK (l.lines[2].gapBefore); CHECK (near (l.lines[2].time, 10.5)); CHECK (near (l.lines[2].explicitEnd, 14.0));
    l.resolve (4.0, false);
    CHECK (near (l.lines[0].start, 2.5)); CHECK (near (l.lines[1].start, 6.5));
    CHECK (l.lineAt (0.0) == -1); CHECK (l.lineAt (2.5) == 0); CHECK (l.lineAt (10.49) == 1); CHECK (l.lineAt (10.5) == 2); CHECK (l.lineAt (99) == 3);
    CHECK (l.lines[2].end <= 14.0);
    CHECK (Lyrics::parse (l.toText()).toText() == l.toText());
    l.resolve (4.0, true); CHECK (near (l.lines[3].start, 12.0));

    auto w = Lyrics::parse ("[00:01.00]<00:01.00>Hel <00:02.00>lo <00:03.00>you<00:04.00>\n[01:00.00]End");
    w.resolve (4, false);
    CHECK (w.lines[0].words.size() == 3); CHECK (near (w.lines[0].words[1].start, 2)); CHECK (near (w.lines[0].words[2].end, 4)); CHECK (w.lines[0].text == "Hel lo you");
    CHECK (Lyrics::parse (w.toText()).toText() == w.toText());

    auto rep = Lyrics::parse ("[00:05.00][00:15.00]Again\n[00:10.00]Middle"); CHECK (rep.lines.size() == 3); CHECK (rep.lines[1].text == "Middle");
    auto srt = Lyrics::parse (Lyrics::srtToLrc ("1\r\n00:00:01,500 --> 00:00:03,000\r\nHi\r\nthere\r\n\r\n2\r\n00:01:06,000 --> 00:01:08,000\r\nBye\r\n"));
    CHECK (srt.lines.size() == 2); CHECK (srt.lines[0].text == "Hi there"); CHECK (near (srt.lines[1].time, 66)); CHECK (near (srt.lines[0].explicitEnd, 3));
    CHECK (Lyrics::parse ("").lines.empty()); CHECK (Lyrics::parse ("[broken\n<3 love").lines.size() == 2);
    CHECK (Lyrics::parse (CharPointer_UTF8 ("Aleluya, Se\xc3\xb1or")).lines.size() == 1);
    CHECK (Lyrics::formatTime (59.999, true) == "01:00.00");
    // Words always run in order and inside their line
    Lyrics d = Lyrics::parse (Processor::demoText()); d.resolve (5, false);
    for (auto& line : d.lines) { double t = line.start; for (auto& x : line.words) { CHECK (x.start >= t - 1e-9 && x.end >= x.start); t = x.end; } CHECK (t <= line.end + 1e-6); }
}

static void engine()
{
    AudioBuffer<float> buf (2, 512); MidiBuffer midi;
    {   // Plugin: follows the host, passes audio through
        Processor p (false); p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
        CHECK (p.mode() == SyncMode::daw);
        Head h; p.setPlayHead (&h); h.seconds = 25.4; buf.clear(); buf.setSample (0, 3, 0.5f);
        p.processBlock (buf, midi);
        CHECK (buf.getSample (0, 3) == 0.5f); CHECK (p.isPlaying()); CHECK (near (p.position(), 25.4, 0.03)); CHECK (p.activeLine() == 4);
        h.seconds = 5; p.processBlock (buf, midi); CHECK (p.activeLine() == 0);          // host jumped back
        h.playing = false; p.processBlock (buf, midi); CHECK (! p.isPlaying()); Thread::sleep (30); CHECK (near (p.position(), 5, 1e-6));
        h.seconds = 100; p.processBlock (buf, midi); p.setHostStartHere(); h.seconds = 110; p.processBlock (buf, midi); CHECK (near (p.position(), 10, 1e-6));
        p.setLyricsText ("a\nb\nc"); CHECK (near (p.secondsPerLine(), 4.0)); h.bpm = 60; p.processBlock (buf, midi); pump (80); CHECK (near (p.song().lyrics.lines[1].start, 8));
        MemoryBlock s; p.getStateInformation (s); Processor q (false); q.setStateInformation (s.getData(), (int) s.getSize());
        CHECK (q.song().text == "a\nb\nc"); CHECK (near (q.song().hostStart, 100));
        q.setStateInformation ("junk", 4); CHECK (q.song().text == "a\nb\nc");
        // State arriving on another thread
        Processor r (false); std::thread ([&] { r.setStateInformation (s.getData(), (int) s.getSize()); MemoryBlock b; r.getStateInformation (b); CHECK (b == s); }).join();
        pump (60); CHECK (r.song().text == "a\nb\nc");
        p.setPlayHead (nullptr);
    }
    {   // App: player, speed, auto scroll, manual, set list
        Processor p (true); p.prepareToPlay (48000, 512);
        CHECK (p.mode() == SyncMode::player); CHECK (p.getTotalNumInputChannels() == 0);
        p.goToLine (2); CHECK (p.activeLine() == 2); p.step (1); CHECK (p.activeLine() == 3); p.step (-1); CHECK (p.activeLine() == 2);
        const double a = p.position(); p.setValue ("speed", 3.0f); pump (60); CHECK (near (p.position(), a, 0.02));
        p.play(); double t0 = Time::getMillisecondCounterHiRes(); const double p0 = p.position(); pump (400);
        CHECK (near (p.position() - p0, 3.0 * (Time::getMillisecondCounterHiRes() - t0) / 1000, 0.05));
        const double before = p.position(); p.setValue ("speed", 0.25f); pump (50); CHECK (p.position() - before < 0.25); p.pause();
        p.setMode (SyncMode::autoScroll); CHECK (p.speedApplies()); CHECK (near (p.song().lyrics.lines[1].start, p.secondsPerLine()));
        p.goToLine (5); p.setValue ("bpm", 180); pump (80); CHECK (p.activeLine() == 5);
        p.setMode (SyncMode::manual); CHECK (p.activeLine() == 5); p.step (1); CHECK (p.activeLine() == 6);
        MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 64, 127), 0); m.addEvent (MidiMessage::controllerEvent (1, 64, 0), 5); m.addEvent (MidiMessage::noteOn (1, 60, 1.0f), 9);
        p.processBlock (buf, m); pump (80); CHECK (p.activeLine() == 8);
        p.step (100); CHECK (p.activeLine() == (int) p.song().lyrics.lines.size() - 1);
        p.addSong(); CHECK (p.songs().size() == 2); CHECK (p.activeLine() == -1); p.step (1); p.selectSong (0); p.removeSong(); p.removeSong(); CHECK (p.songs().size() == 1);
    }
    {   // Tap sync
        Processor p (true); p.setLyricsText ("[Verse]\none\ntwo\nthree\nfour");
        p.startTapSync(); CHECK (p.isTapping() && p.isPlaying()); pump (100); p.tap(); pump (200); p.tap(); pump (100); p.tap(); p.undoTap(); CHECK (p.tapIndex() == 2);
        pump (100); p.tap(); p.tap(); CHECK (! p.isTapping());
        auto& l = p.song().lyrics.lines; CHECK (l[1].time - l[0].time > 0.15 && l[1].time - l[0].time < 0.35); CHECK (l[2].time > l[1].time); CHECK (p.song().text.contains ("[Verse]"));
        const auto keep = p.song().text; p.rewind(); p.startTapSync(); p.finishTapSync(); CHECK (p.song().text == keep);
        p.clearTimes(); CHECK (! p.song().lyrics.anyTimed());
    }
    {   // Backing track drives the lyrics and is heard
        auto f = File::createTempFile ("wav");
        { WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (f), 44100, 2, 16, {}, 0));
          AudioBuffer<float> tone (2, 44100 * 8); for (int i = 0; i < tone.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) tone.setSample (c, i, 0.4f * std::sin ((float) i * 0.05f)); wr->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples()); }
        Processor p (true); p.prepareToPlay (48000, 512); CHECK (p.loadTrack (f)); CHECK (! p.speedApplies()); p.seek (4.2); p.play();
        float peak = 0; for (int i = 0; i < 94; ++i) { p.processBlock (buf, midi); peak = jmax (peak, buf.getMagnitude (0, 512)); Thread::sleep (3); }
        CHECK (peak > 0.3f); CHECK (near (p.position(), 5.2, 0.08)); CHECK (p.activeLine() == 0); p.pause(); CHECK (! p.isPlaying());
        CHECK (! p.loadTrack (File ("/no/such.wav"))); CHECK (p.hasTrack()); p.removeTrack(); CHECK (! p.hasTrack()); f.deleteFile();
    }
}

static void shots (const File& dir)
{
    dir.createDirectory();
    auto save = [&] (Component& c, const String& name, float scale = 1.0f)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
        auto f = dir.getChildFile (name + ".png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (img, o);
        int pink = 0; for (int y = 0; y < img.getHeight(); y += 5) for (int x = 0; x < img.getWidth(); x += 5) { auto px = img.getPixelAt (x, y); if (px.getRed() > 200 && px.getGreen() < 120) ++pink; }
        CHECK (pink > 20);
    };
    for (const bool app : { false, true })
    {
        Processor p (app); p.setValue ("mode", 1); pump (50); p.seek (27.6);
        std::unique_ptr<Editor> e (static_cast<Editor*> (p.createEditor()));
        if (app) e->onAudioSettings = [] {};
        auto shot = [&] (int w, int h, const String& n, float sc = 1.0f) { e->setSize (w, h); e->resized(); pump (60); e->lyricView().settle(); save (*e, n, sc); };
        if (! app)
        {
            shot (1180, 740, "plugin");
            p.setValue ("direction", 1); shot (1180, 740, "plugin-descend"); p.setValue ("direction", 0);
            e->showEdit (true); shot (1180, 740, "plugin-edit"); e->showEdit (false);
            p.setValue ("left", 1); shot (980, 600, "plugin-left"); p.setValue ("left", 0);
            shot (1920, 1080, "plugin-large");
        }
        else
        {
            shot (390, 800, "phone-portrait", 2.0f); shot (840, 390, "phone-landscape", 1.5f);
            e->showControls (true); shot (390, 800, "phone-controls", 2.0f); shot (840, 390, "phone-landscape-controls", 1.5f);
            e->showEdit (true); shot (390, 800, "phone-edit", 2.0f); e->showEdit (false);
            p.startTapSync(); p.tap(); shot (390, 800, "phone-tap", 2.0f); p.finishTapSync(); p.pause();
            p.setLyricsText (Processor::demoText()); pump (50); p.seek (50.2); p.play(); shot (840, 390, "phone-countin", 1.5f); p.pause(); p.seek (27.6);
            shot (1180, 740, "app");
            e->showStage (true); e->setSize (1280, 720); pump (60); StageView* s = nullptr; for (auto* c : e->getChildren()) if (auto* v = dynamic_cast<StageView*> (c)) s = v; if (s != nullptr) { s->lyrics.settle(); save (*s, "stage"); } else CHECK (false);
            e->showStage (false); pump (50);
        }
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    model(); engine();
    if (argc > 1) shots (File::getCurrentWorkingDirectory().getChildFile (String (argv[1])));
    std::cout << passed << " checks passed, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
