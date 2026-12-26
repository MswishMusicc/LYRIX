#include "Panels.h"

namespace lyrix
{
using namespace juce;

//============================================================================== Transport
TransportBar::TransportBar (Processor& p) : proc (p)
{
    for (auto* b : { &prev, &play, &stop, &next, &slower, &faster, &direction }) { addAndMakeVisible (b); b->setWantsKeyboardFocus (false); }
    play.primary = true;
    prev.setTitle ("Previous line"); next.setTitle ("Next line"); play.setTitle ("Play or pause"); stop.setTitle ("Back to the start");
    slower.setTitle ("Slower"); faster.setTitle ("Faster"); direction.setTitle ("Scroll direction");
    prev.onClick = [this] { proc.step (-1); };
    next.onClick = [this] { proc.step (1); };
    play.onClick = [this] { proc.togglePlay(); refresh(); };
    stop.onClick = [this] { proc.pause(); proc.rewind(); refresh(); };
    slower.onClick = [this] { nudgeSpeed (-1); };
    faster.onClick = [this] { nudgeSpeed (1); };
    slower.setRepeatSpeed (400, 90); faster.setRepeatSpeed (400, 90);
    direction.onClick = [this] { proc.setValue ("direction", proc.value ("direction") > 0.5f ? 0.0f : 1.0f); refresh(); };
    refresh();
}
void TransportBar::nudgeSpeed (int steps)
{
    if (! proc.speedApplies()) return;
    proc.setValue ("speed", jlimit (0.25f, 3.0f, (float) roundToInt (proc.value ("speed") * 20.0f + (float) steps) / 20.0f));
    refresh();
}
void TransportBar::resized()
{
    auto r = getLocalBounds().reduced (14, 6);
    const bool narrow = getWidth() < 640;
    if (narrow)
    {
        auto top = r.removeFromTop (36);
        elapsedArea = top.removeFromLeft (44); totalArea = top.removeFromRight (44); timeline = top.reduced (6, 0);
        r.removeFromTop (4);
        // Share the row so it fits any phone width
        const int unit = jmin (50, r.getWidth() * 44 / 344), h = jmin (r.getHeight(), 48);
        r = r.withSizeKeepingCentre (r.getWidth(), h);
        prev.setBounds (r.removeFromLeft (unit - 6)); play.setBounds (r.removeFromLeft (unit + 6));
        stop.setBounds (r.removeFromLeft (unit - 6)); next.setBounds (r.removeFromLeft (unit - 6));
        direction.setBounds (r.removeFromRight (unit - 4));
        r.removeFromRight (4);
        faster.setBounds (r.removeFromRight (unit - 12)); speedArea = r.removeFromRight (jmin (54, r.getWidth() - (unit - 12)));
        slower.setBounds (r.removeFromRight (unit - 12));
    }
    else
    {
        r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 46));
        prev.setBounds (r.removeFromLeft (44)); play.setBounds (r.removeFromLeft (58)); stop.setBounds (r.removeFromLeft (44)); next.setBounds (r.removeFromLeft (44));
        direction.setBounds (r.removeFromRight (getWidth() > 800 ? 116 : 46));
        r.removeFromRight (8);
        faster.setBounds (r.removeFromRight (36)); speedArea = r.removeFromRight (56); slower.setBounds (r.removeFromRight (36));
        r.removeFromRight (10); r.removeFromLeft (10);
        elapsedArea = r.removeFromLeft (46); totalArea = r.removeFromRight (46); timeline = r.reduced (6, 0);
    }
    shown.clear(); refresh();
}
void TransportBar::refresh()
{
    const auto m = proc.mode();
    const bool own = proc.canSeek(), manual = m == SyncMode::manual;
    prev.setEnabled (own); next.setEnabled (own); stop.setEnabled (own); play.setEnabled (own && ! manual);
    const bool sp = proc.speedApplies(); slower.setEnabled (sp); faster.setEnabled (sp);
    const auto icon = proc.isPlaying() ? Icon::pause : Icon::play;
    if (play.icon != icon) { play.icon = icon; play.repaint(); }
    const bool down = proc.value ("direction") > 0.5f;
    const bool words = direction.getWidth() > 90;
    if (direction.icon != (down ? Icon::down : Icon::up)) { direction.icon = down ? Icon::down : Icon::up; direction.repaint(); }
    direction.setButtonText (words ? (down ? "DESCEND" : "ASCEND") : "");

    String key; key << (int) (proc.position() * 20) << "|" << proc.length() << (int) m << (int) proc.isPlaying() << proc.value ("speed") << proc.songVersion() << proc.activeLine() << getWidth();
    if (key != shown) { shown = key; repaint(); }
}
void TransportBar::paint (Graphics& g)
{
    if (backed) drawPanel (g, getLocalBounds().toFloat().reduced (1.0f));
    const bool manual = proc.mode() == SyncMode::manual;
    const auto& ls = proc.song().lyrics.lines;
    const double len = manual ? jmax (1.0, (double) ls.size() - 1.0) : jmax (0.01, proc.length());
    const double pos = manual ? jmax (0, proc.activeLine()) : proc.position();

    g.setFont (uiFont (13.5f)); g.setColour (col::pinkHot);
    g.drawText (manual ? String (ls.empty() ? 0 : (int) pos + 1) : (pos < 0 ? "-" + Lyrics::formatTime (-pos, false) : Lyrics::formatTime (pos, false)), elapsedArea, Justification::centredRight);
    g.setColour (col::label);
    g.drawText (manual ? String ((int) ls.size()) : Lyrics::formatTime (len, false), totalArea, Justification::centredLeft);

    auto t = timeline.toFloat().reduced (6.0f, 0.0f);
    const float y = t.getCentreY(), frac = (float) jlimit (0.0, 1.0, pos / len), x = t.getX() + t.getWidth() * frac;
    g.setColour (Colour (0xff2b1523)); g.fillRoundedRectangle (t.getX(), y - 2, t.getWidth(), 4, 2);
    for (size_t i = 0; i < ls.size(); ++i)             // section markers
        if (ls[i].section.isNotEmpty())
        {
            const float sx = t.getX() + t.getWidth() * (float) jlimit (0.0, 1.0, (manual ? (double) i : ls[i].start) / len);
            g.setColour (col::pink.withAlpha (0.55f)); g.fillRoundedRectangle (sx - 1, y - 7, 2, 14, 1);
        }
    if (frac > 0) { Path p; p.startNewSubPath (t.getX(), y); p.lineTo (x, y); glowStroke (g, p, col::pinkHot, 4.0f, 0.9f); }
    auto dot = Rectangle<float> (12, 12).withCentre ({ x, y });
    g.setColour (col::pink.withAlpha (0.25f)); g.fillEllipse (dot.expanded (4)); g.setColour (Colour (0xffff7cc4)); g.fillEllipse (dot);

    const bool sp = proc.speedApplies();
    auto s = speedArea.toFloat();
    g.setColour (col::pinkHot.withMultipliedAlpha (sp ? 1.0f : 0.35f)); g.setFont (uiFont (14.5f, true));
    g.drawText (sp ? String (proc.value ("speed"), 2) + "x" : "SYNC", s.removeFromTop (s.getHeight() * 0.58f), Justification::centredBottom);
    g.setColour (col::label.withMultipliedAlpha (sp ? 1.0f : 0.5f));
    drawSpaced (g, "SPEED", s, uiFont (10.0f), 0.08f, Justification::centredTop);
}
void TransportBar::scrub (float x)
{
    auto t = timeline.toFloat().reduced (6.0f, 0.0f);
    const double f = jlimit (0.0f, 1.0f, (x - t.getX()) / jmax (1.0f, t.getWidth()));
    if (proc.mode() == SyncMode::manual) proc.goToLine (roundToInt (f * (double) (proc.song().lyrics.lines.size() - 1)));
    else proc.seek (f * proc.length());
}
void TransportBar::mouseDown (const MouseEvent& e) { if (proc.canSeek() && timeline.expanded (4, 0).contains (e.getPosition())) scrub (e.position.x); }
void TransportBar::mouseDrag (const MouseEvent& e) { if (proc.canSeek() && timeline.expanded (4, 0).contains (e.getMouseDownPosition())) scrub (e.position.x); }

//============================================================================== Controls
ControlsPanel::ControlsPanel (Processor& p) : proc (p)
{
    struct M { const char* name; SyncMode mode; const char* tip; };
    for (auto m : { M { "DAW SYNC", SyncMode::daw, "Follows your DAW's timeline" }, M { "PLAYER", SyncMode::player, "Follows the backing track, or plays the timed lyrics by itself" },
                    M { "AUTO SCROLL", SyncMode::autoScroll, "Teleprompter: scrolls steadily at the tempo and speed you set" }, M { "MANUAL", SyncMode::manual, "You move line by line with a tap, key or foot pedal" } })
    {
        if (m.mode == SyncMode::daw && proc.standalone) continue;
        auto* b = modes.add (new PinkButton (m.name));
        b->led = true; b->setTooltip (m.tip); b->setComponentID (String ((int) m.mode));
        b->onClick = [this, mode = m.mode] { proc.setMode (mode); refresh(); };
        addAndMakeVisible (b);
    }
    struct K { const char* id; const char* name; const char* tip; };
    for (auto k : { K { "size", "SIZE", "Lyric text size" }, K { "glow", "GLOW", "Neon glow" }, K { "spacing", "SPACING", "Space between lines" },
                    K { "smooth", "SMOOTH", "How gently the lyrics glide to the next line" }, K { "offset", "OFFSET", "Show lyrics earlier (+) or later (-)" },
                    K { "bpm", "TEMPO", "Used when lyrics have no times, and in Auto Scroll" }, K { "beats", "BEATS / LINE", "How many beats each untimed line lasts" },
                    K { "volume", "TRACK VOL", "Backing track volume" } })
    {
        auto* s = knobs.add (new Knob (k.name));
        s->setTooltip (k.tip);
        addAndMakeVisible (s);
        knobLinks.add (new Attach::SliderAttachment (proc.params, k.id, *s));
        s->setDoubleClickReturnValue (true, proc.params.getParameter (k.id)->convertFrom0to1 (proc.params.getParameter (k.id)->getDefaultValue()));
    }
    auto sw = [this] (PinkButton& b, const char* id, const char* tip)
    {
        b.led = true; b.setClickingTogglesState (true); b.setTooltip (tip); addAndMakeVisible (b);
        switchLinks.add (new Attach::ButtonAttachment (proc.params, id, b));
    };
    sw (karaoke, "karaoke", "Light up the current line word by word");
    sw (left, "left", "Align lyrics to the left");
    sw (mirror, "mirror", "Flip the text for teleprompter glass");
    sw (countIn, "countin", "Three dots count you in after a break");
    tapTempo.setTooltip ("Tap along to set the tempo"); tapTempo.onClick = [this] { proc.tapTempo(); }; addAndMakeVisible (tapTempo);
    refresh();
}
int ControlsPanel::heightFor (int w) const
{
    if (wide (w)) return 122;
    const int perRow = w >= 620 ? 8 : 4;
    return 14 + 42 + 8 + (8 / perRow) * 88 + 6 + (w >= 620 ? 40 : 80) + 10;
}
void ControlsPanel::resized()
{
    dividers.clear();
    auto r = getLocalBounds().reduced (14, 10);
    Array<Component*> sw { &karaoke, &countIn, &left, &mirror, &tapTempo };
    if (wide (getWidth()))
    {
        const int cellW = 104, rowH = r.getHeight() / 2;
        auto a = r.removeFromLeft (modes.size() > 3 ? 236 : 236);
        for (int i = 0; i < modes.size(); ++i)
        {
            const bool last = modes.size() == 3 && i == 2;
            modes[i]->setBounds (a.getX() + (i % 2) * 118, a.getY() + (i / 2) * rowH, last ? 236 : 118, rowH);
        }
        auto b = r.removeFromRight (cellW * 2 + 24);
        dividers.add (a.getRight() + 9); dividers.add (b.getX() - 9);
        const int h3 = b.getHeight() / 3, w2 = b.getWidth() / 2;
        for (int i = 0; i < 4; ++i) sw[i]->setBounds (b.getX() + (i % 2) * w2, b.getY() + (i / 2) * h3, w2, h3);
        tapTempo.setBounds (b.getX(), b.getY() + 2 * h3, b.getWidth(), b.getHeight() - 2 * h3);
        r.reduce (18, 0);
        const int kw = r.getWidth() / knobs.size();
        for (auto* k : knobs) k->setBounds (r.removeFromLeft (kw).withSizeKeepingCentre (jmin (kw, 92), r.getHeight()));
        return;
    }
    r = getLocalBounds().reduced (10, 0).withTrimmedTop (14);
    auto m = r.removeFromTop (42);
    const int mw = m.getWidth() / modes.size();
    for (auto* b : modes) b->setBounds (m.removeFromLeft (mw));
    r.removeFromTop (8);
    const int perRow = getWidth() >= 620 ? 8 : 4;
    for (int row = 0; row < 8 / perRow; ++row)
    {
        auto line = r.removeFromTop (88); const int kw = line.getWidth() / perRow;
        for (int i = 0; i < perRow; ++i) knobs[row * perRow + i]->setBounds (line.removeFromLeft (kw).reduced (2, 3));
    }
    r.removeFromTop (6);
    if (getWidth() >= 620) { auto l = r.removeFromTop (40); const int w = l.getWidth() / 5; for (auto* c : sw) c->setBounds (l.removeFromLeft (w)); }
    else
    {
        auto l = r.removeFromTop (40); int w = l.getWidth() / 3; for (int i = 0; i < 3; ++i) sw[i]->setBounds (l.removeFromLeft (w));
        l = r.removeFromTop (40); w = l.getWidth() / 2; for (int i = 3; i < 5; ++i) sw[i]->setBounds (l.removeFromLeft (w));
    }
}
void ControlsPanel::paint (Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat().reduced (1.0f));
    g.setColour (col::edge);
    for (int x : dividers) g.fillRect (x, 18, 1, getHeight() - 36);
}
void ControlsPanel::refresh()
{
    const auto m = proc.mode();
    for (auto* b : modes) b->setToggleState (b->getComponentID().getIntValue() == (int) m, dontSendNotification);
    // Grey out what has no effect right now
    const bool pace = m == SyncMode::autoScroll || (m != SyncMode::manual && ! proc.song().lyrics.anyTimed());
    const bool host = m == SyncMode::daw && proc.hostTempo() > 1.0;
    auto en = [] (Component* c, bool on) { if (c->isEnabled() != on) { c->setEnabled (on); c->repaint(); } };
    en (knobs[4], m != SyncMode::manual); en (knobs[5], pace && ! host); en (knobs[6], pace); en (knobs[7], proc.hasTrack());
    en (&karaoke, m != SyncMode::manual); en (&countIn, m == SyncMode::daw || m == SyncMode::player); en (&tapTempo, pace && ! host);
}

//============================================================================== Edit
EditPanel::EditPanel (Processor& p) : proc (p)
{
    for (auto* e : { &title, &text })
    {
        addAndMakeVisible (e);
        e->setIndents (12, 9);
        e->setColour (TextEditor::textColourId, col::pinkHot);
        e->onTextChange = [this] { startTimer (350); };
        e->onEscapeKey = [this] { if (onClose) onClose(); };
    }
    title.setFont (uiFont (17.0f, true)); title.setTextToShowWhenEmpty ("Song title", col::label.withAlpha (0.6f));
    title.setSelectAllWhenFocused (true);
    title.setTitle ("Song title"); text.setTitle ("Lyrics text");
    text.setMultiLine (true, true); text.setReturnKeyStartsNewLine (true); text.setFont (uiFont (15.5f)); text.setLineSpacing (1.25f);
    text.setTextToShowWhenEmpty ("Paste or type your lyrics, one line per row.\nUse [Chorus] for section names.", col::label.withAlpha (0.6f));
    for (auto* b : { &close, &import, &exportLrc, &track, &tapSync, &clear, &start }) addAndMakeVisible (b);
    tapSync.primary = true;
    start.setVisible (! proc.standalone);
    close.onClick = [this] { apply(); if (onClose) onClose(); };
    import.setTooltip ("Open a .txt, .lrc or .srt file"); import.onClick = [this] { importFile(); };
    exportLrc.setTooltip ("Save the timed lyrics as an .lrc file"); exportLrc.onClick = [this] { apply(); exportFile(); };
    track.setTooltip ("Play a backing track with these lyrics");
    track.onClick = [this] { if (proc.song().audioPath.isNotEmpty()) { proc.removeTrack(); refresh(); } else chooseTrack(); };
    tapSync.setTooltip ("Time the lyrics by tapping as each line begins");
    tapSync.onClick = [this] { apply(); if (proc.song().lyrics.lines.empty()) say ("Add some lyrics first.", true); else if (onTapSync) onTapSync(); };
    clear.setTooltip ("Remove all the times"); clear.onClick = [this] { apply(); proc.clearTimes(); };
    start.setTooltip ("Lyrics begin at the DAW's current playhead position");
    start.onClick = [this] { proc.setHostStartHere(); say ("Lyrics now start at " + Lyrics::formatTime (proc.song().hostStart, false) + " on the timeline."); };
    refresh();
}
EditPanel::~EditPanel() { if (isTimerRunning()) apply(); }

void EditPanel::say (const String& s, bool problem) { note = s; noteIsProblem = problem; noteUntil = Time::getMillisecondCounter() + 6000; repaint(); }
void EditPanel::timerCallback() { apply(); }
void EditPanel::apply()
{
    stopTimer();
    if (seenSong != proc.currentIndex()) return;
    if (title.getText() != proc.song().title) proc.setTitle (title.getText());
    if (text.getText() != lastPushed) { lastPushed = text.getText(); proc.setLyricsText (lastPushed); seenVersion = proc.songVersion(); }
}
void EditPanel::refresh()
{
    if (seenSong != proc.currentIndex()) { stopTimer(); title.setText (proc.song().title, false); }
    else if (! title.hasKeyboardFocus (true) && title.getText() != proc.song().title && ! isTimerRunning()) title.setText (proc.song().title, false);
    if ((seenVersion != proc.songVersion() || seenSong != proc.currentIndex()) && ! isTimerRunning())
    {
        const bool other = seenSong != proc.currentIndex();
        seenVersion = proc.songVersion(); seenSong = proc.currentIndex();
        if (proc.song().text != text.getText())
        {
            const int caret = text.getCaretPosition();
            text.setText (proc.song().text, false);
            text.setCaretPosition (other ? 0 : caret);
        }
        lastPushed = text.getText();
    }
    track.setButtonText (proc.song().audioPath.isEmpty() ? "ADD TRACK" : "REMOVE TRACK");
    clear.setEnabled (proc.song().lyrics.anyTimed());
    if (note.isNotEmpty() && Time::getMillisecondCounter() > noteUntil) { note.clear(); repaint(); }
}
void EditPanel::resized()
{
    auto r = getLocalBounds().reduced (14);
    auto top = r.removeFromTop (42);
    close.setBounds (top.removeFromRight (78)); top.removeFromRight (6); title.setBounds (top.reduced (0, 2));
    r.removeFromTop (8);
    const bool wide = getWidth() > 620;
    const int bh = 42;
    const int rows = (wide ? 1 : 3) + (start.isVisible() && wide ? 1 : 0) - (wide ? 0 : 0);
    auto grid = r.removeFromBottom (rows * bh);
    noteArea = r.removeFromBottom (26);
    text.setBounds (r);
    Array<Component*> all { &tapSync, &track, &import, &exportLrc, &clear };
    if (wide)
    {
        auto l = grid.removeFromTop (bh); const int w = l.getWidth() / 5;
        for (auto* c : all) c->setBounds (l.removeFromLeft (w));
        if (start.isVisible()) start.setBounds (grid.withWidth (w * 2));
        return;
    }
    const int w = grid.getWidth() / 2;
    for (int i = 0; i < 4; ++i) all[i]->setBounds (grid.getX() + (i % 2) * w, grid.getY() + (i / 2) * bh, w, bh);
    clear.setBounds (grid.getX(), grid.getY() + 2 * bh, start.isVisible() ? w : w * 2, bh);
    if (start.isVisible()) start.setBounds (grid.getX() + w, grid.getY() + 2 * bh, w, bh);
}
void EditPanel::paint (Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat().reduced (1.0f));
    String s = note; bool problem = noteIsProblem;
    if (s.isEmpty())
    {
        const auto& so = proc.song();
        const int n = (int) so.lyrics.lines.size();
        problem = proc.trackMissing();
        if (problem) s = "Track not found: " + File::createFileWithoutCheckingPath (so.audioPath).getFileName();
        else
        {
            s = String (n) + (n == 1 ? " line" : " lines") + (so.lyrics.anyTimed() ? ", timed" : ", not timed yet");
            if (proc.hasTrack()) s << "  /  " << File::createFileWithoutCheckingPath (so.audioPath).getFileName();
        }
    }
    g.setColour (problem ? Colour (0xffffb35c) : col::label); g.setFont (uiFont (13.0f));
    g.drawText (s, noteArea.reduced (4, 0), Justification::centredLeft, true);
}
void EditPanel::importFile()
{
    chooser = std::make_unique<FileChooser> ("Import lyrics", File::getSpecialLocation (File::userDocumentsDirectory),
                                             onAndroid ? "*" : "*.txt;*.lrc;*.srt");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
        [safe = SafePointer<EditPanel> (this)] (const FileChooser& fc)
        {
            const auto url = fc.getURLResult();
            if (safe == nullptr || url.isEmpty()) return;
            auto in = url.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inAddress));
            MemoryBlock data;
            if (in != nullptr) in->readIntoMemoryBlock (data, 2 * 1024 * 1024);
            const auto name = url.isLocalFile() ? url.getLocalFile().getFileName() : URL::removeEscapeChars (url.getFileName());
            const auto contents = data.toString();
            if (contents.isEmpty() || contents.containsChar (0xfffd) || ! safe->proc.importLyrics (name.fromLastOccurrenceOf ("/", false, false), contents))
                safe->say ("Couldn't read lyrics from that file.", true);
            else safe->say ("Imported " + String ((int) safe->proc.song().lyrics.lines.size()) + " lines.");
        });
}
void EditPanel::exportFile()
{
    const auto name = File::createLegalFileName (proc.song().title.isEmpty() ? String ("lyrics") : proc.song().title) + ".lrc";
    const auto contents = "[ti:" + proc.song().title + "]\n" + proc.song().lyrics.toText();
    chooser = std::make_unique<FileChooser> ("Export lyrics", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (name), "*.lrc");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [safe = SafePointer<EditPanel> (this), contents] (const FileChooser& fc)
        {
            const auto url = fc.getURLResult();
            if (safe == nullptr || url.isEmpty()) return;
            bool ok = false;
            if (url.isLocalFile()) ok = url.getLocalFile().replaceWithText (contents, false, false, "\n");
            else if (auto out = url.createOutputStream()) ok = out->writeText (contents, false, false, "\n");
            safe->say (ok ? "Lyrics exported." : "Couldn't save there.", ! ok);
        });
}
void EditPanel::chooseTrack()
{
    chooser = std::make_unique<FileChooser> ("Choose a backing track", File::getSpecialLocation (File::userMusicDirectory),
                                             onAndroid ? "audio/*" : "*.wav;*.mp3;*.aif;*.aiff;*.flac;*.ogg;*.m4a");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
        [safe = SafePointer<EditPanel> (this)] (const FileChooser& fc)
        {
            const auto url = fc.getURLResult();
            if (safe == nullptr || url.isEmpty()) return;
            File f;
            if (url.isLocalFile()) f = url.getLocalFile();
            else if (auto in = url.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inAddress)))
            {
                // Android hands over a one-time link, so keep a copy the app can reopen later.
                auto dir = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("LYRIX Tracks");
                dir.createDirectory();
                auto name = File::createLegalFileName (URL::removeEscapeChars (url.getFileName()).fromLastOccurrenceOf ("/", false, false));
                f = dir.getNonexistentChildFile (name.isEmpty() ? String ("track") : name, "", false);
                FileOutputStream out (f);
                if (out.openedOk()) out.writeFromInputStream (*in, -1);
            }
            if (f.existsAsFile() && safe->proc.loadTrack (f)) safe->say ("Track added. Use PLAYER to follow it.");
            else safe->say ("That audio file can't be played here. Try WAV or MP3.", true);
            safe->refresh();
        });
}

//============================================================================== Tap sync
TapPanel::TapPanel (Processor& p) : proc (p)
{
    addAndMakeVisible (undo); addAndMakeVisible (done);
    undo.onClick = [this] { proc.undoTap(); }; done.onClick = [this] { proc.finishTapSync(); };
}
void TapPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    auto side = r.removeFromRight (104);
    side = side.withSizeKeepingCentre (side.getWidth(), 88);
    undo.setBounds (side.removeFromTop (44)); done.setBounds (side);
}
void TapPanel::refresh()
{
    if (proc.tapIndex() != lastIndex) { if (lastIndex >= 0 && proc.tapIndex() > lastIndex) flash = 1; lastIndex = proc.tapIndex(); }
    flash = flash > 0.02f ? flash * 0.86f : 0;
    String k; k << proc.tapIndex() << (int) (flash * 100) << (int) proc.isPlaying();
    if (k != shown) { shown = k; repaint(); }
}
void TapPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    drawPanel (g, r);
    Path box; box.addRoundedRectangle (r, 14.0f);
    glowStroke (g, box, col::pinkHot, 1.4f, 1.0f + flash);
    auto t = r.withTrimmedRight (124.0f).reduced (12.0f);
    auto pad = t; Path tap; tap.addRoundedRectangle (pad, 11.0f);
    g.setColour (col::pink.withAlpha (0.14f + 0.45f * flash)); g.fillPath (tap);
    const auto& ls = proc.song().lyrics.lines; const int i = proc.tapIndex();
    if (! isPositiveAndBelow (i, (int) ls.size())) return;
    g.setColour (Colours::white); g.setFont (uiFont (22.0f, true).withExtraKerningFactor (0.08f));
    g.drawText ("TAP", t.removeFromTop (t.getHeight() * 0.52f), Justification::centredBottom);
    g.setColour (Colour (0xffd9cdd6)); g.setFont (uiFont (12.5f));
    const String waiting = proc.mode() == SyncMode::daw && ! proc.isPlaying() ? "Press play in your DAW, then tap here or press Space"
                                                                              : "when line " + String (i + 1) + " of " + String ((int) ls.size()) + " begins";
    g.drawFittedText (waiting, t.toNearestInt().reduced (6, 0), Justification::centredTop, 2);
}

//============================================================================== Stage
bool handleKey (Processor& p, TransportBar& bar, const KeyPress& k)
{
    const auto c = k.getKeyCode();
    if (p.isTapping())
    {
        if (c == KeyPress::spaceKey || c == KeyPress::returnKey) { p.tap(); return true; }
        if (c == KeyPress::backspaceKey) { p.undoTap(); return true; }
        if (c == KeyPress::escapeKey) { p.finishTapSync(); return true; }
        return false;
    }
    if (! p.canSeek()) return false;         // in DAW Sync, leave the keys to the DAW
    if (c == KeyPress::spaceKey) { p.mode() == SyncMode::manual ? p.step (1) : p.togglePlay(); return true; }
    if (c == KeyPress::rightKey || c == KeyPress::pageDownKey || c == KeyPress::downKey) { p.step (1); return true; }   // page keys: Bluetooth pedals
    if (c == KeyPress::leftKey || c == KeyPress::pageUpKey || c == KeyPress::upKey) { p.step (-1); return true; }
    if (c == KeyPress::homeKey) { p.rewind(); return true; }
    if (k.getTextCharacter() == '+' || k.getTextCharacter() == '=') { bar.nudgeSpeed (1); return true; }
    if (k.getTextCharacter() == '-') { bar.nudgeSpeed (-1); return true; }
    return false;
}

StageView::StageView (Processor& p, std::function<void()> onExit) : lyrics (p), proc (p), bar (p), leave (std::move (onExit))
{
    setOpaque (true); setWantsKeyboardFocus (true);
    setTitle ("LYRIX stage view");
    bar.backed = true; lyrics.onTouch = [this] { wake(); };
    addAndMakeVisible (lyrics); addAndMakeVisible (bar); addAndMakeVisible (exit);
    exit.onClick = [this] { auto f = leave; if (f) f(); };
    for (auto* c : std::initializer_list<Component*> { &lyrics, &bar }) c->addMouseListener (this, true);
    wake(); startTimerHz (30);
}
void StageView::wake() { awakeUntil = Time::getMillisecondCounter() + 2800; }
void StageView::mouseMove (const MouseEvent& e)
{
    const auto m = e.getEventRelativeTo (this).getPosition();
    if (m.getDistanceFrom (lastMouse) > 3) { lastMouse = m; wake(); }
}
void StageView::resized()
{
    auto r = getLocalBounds();
    const int h = bar.heightFor (getWidth());
    lyrics.setBounds (r);
    bar.setBounds (r.removeFromBottom (h + 12).reduced (10, 0).withTrimmedBottom (12));
    exit.setBounds (getWidth() - 112, 12, 100, 44);
}
void StageView::paint (Graphics& g) { g.fillAll (col::bg); }
void StageView::timerCallback()
{
    const bool on = Time::getMillisecondCounter() < awakeUntil || bar.isMouseOverOrDragging (true) || exit.isMouseOver();
    const float want = on ? 1.0f : 0.0f, a = bar.getAlpha();
    if (std::abs (a - want) > 0.01f) { const float n = a + jlimit (-0.08f, 0.2f, want - a); bar.setAlpha (n); exit.setAlpha (n); }
    bar.setVisible (bar.getAlpha() > 0.02f); exit.setVisible (bar.isVisible());
    setMouseCursor (on ? MouseCursor::NormalCursor : MouseCursor::NoCursor);
    lyrics.setMouseCursor (getMouseCursor());
    bar.refresh();
}
bool StageView::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { auto f = leave; if (f) f(); return true; }
    return handleKey (proc, bar, k);
}
}
