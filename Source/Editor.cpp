#include "Editor.h"

namespace lyrix
{
using namespace juce;

Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), lyrics (p), bar (p), controls (p), edit (p), tapPanel (p)
{
    setLookAndFeel (&look.get());
    setOpaque (true);
    setWantsKeyboardFocus (true);
    for (auto* c : std::initializer_list<Component*> { &lyrics, &bar, &songButton, &songPrev, &songNext, &editButton, &full }) addAndMakeVisible (c);
    addChildComponent (controlsButton); addChildComponent (settings); addChildComponent (controls); addChildComponent (edit); addChildComponent (tapPanel);

    songPrev.quiet = songNext.quiet = true;
    songPrev.setTitle ("Previous song"); songNext.setTitle ("Next song"); settings.setTitle ("Audio settings"); full.setTitle ("Full screen");
    songButton.onClick = [this] { songMenu(); };
    songPrev.onClick = [this] { proc.selectSong (proc.currentIndex() - 1); };
    songNext.onClick = [this] { proc.selectSong (proc.currentIndex() + 1); };
    editButton.onClick = [this] { showEdit (! editOpen); };
    controlsButton.onClick = [this] { showControls (! controlsOpen); };
    full.onClick = [this] { showStage (true); };
    settings.onClick = [this] { if (onAudioSettings) onAudioSettings(); };
    settings.setTooltip ("Audio and MIDI settings"); full.setTooltip ("Performance view: just the words");
    edit.onClose = [this] { showEdit (false); };
    edit.onTapSync = [this] { timeByTapping(); };

    proc.addChangeListener (this);
    setResizable (true, ! proc.standalone);
    setResizeLimits (340, 340, 4096, 2400);
    setSize (1180, 740);
    startTimerHz (30);
    refresh();
}
Editor::~Editor()
{
   #if ! JUCE_ANDROID
    if (stage != nullptr) Desktop::getInstance().setKioskModeComponent (nullptr);
   #endif
    if (stage != nullptr) { stage->setLookAndFeel (nullptr); stage.reset(); }
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void Editor::showEdit (bool on)
{
    editOpen = on; if (on) controlsOpen = false;
    if (! on) grabKeyboardFocus();
    resized(); repaint();
}
void Editor::showControls (bool on)
{
    controlsOpen = on; if (on) editOpen = false;
    resized(); repaint();
}
void Editor::timeByTapping()
{
    editOpen = controlsOpen = false;
    proc.startTapSync();
    resized(); repaint();
    grabKeyboardFocus();
}

void Editor::showStage (bool on)
{
    if (on == (stage != nullptr)) return;
    if (! on)
    {
       #if ! JUCE_ANDROID
        Desktop::getInstance().setKioskModeComponent (nullptr);
       #endif
        // Deleted later because the request usually comes from inside the stage itself.
        auto* old = stage.release();
        old->setVisible (false);
        if (old->isOnDesktop()) old->removeFromDesktop(); else removeChildComponent (old);
        old->setLookAndFeel (nullptr);
        old->retire();
        MessageManager::callAsync ([keep = std::shared_ptr<StageView> (old)] {});
        lyrics.setVisible (true);
        grabKeyboardFocus();
        return;
    }
    if (proc.isTapping()) proc.finishTapSync();
    editOpen = controlsOpen = false; resized();
    stage = std::make_unique<StageView> (proc, [safe = SafePointer<Editor> (this)] { if (safe) safe->showStage (false); });
    stage->setLookAndFeel (&look.get());
   #if JUCE_ANDROID
    addAndMakeVisible (*stage);
    stage->setBounds (getLocalBounds());
   #else
    if (isShowing())
    {
        // Its own window, so it fills the whole screen in any DAW.
        const auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
        stage->setBounds (d != nullptr ? d->totalArea : getScreenBounds());
        stage->addToDesktop (ComponentPeer::windowAppearsOnTaskbar);
        stage->setVisible (true);
        Desktop::getInstance().setKioskModeComponent (stage.get(), false);
        stage->toFront (true);
    }
    else { addAndMakeVisible (*stage); stage->setBounds (getLocalBounds()); }
   #endif
    stage->grabKeyboardFocus();
    lyrics.setVisible (false);        // one animation at a time
}

void Editor::songMenu()
{
    PopupMenu m;
    for (int i = 0; i < (int) proc.songs().size(); ++i)
    {
        auto t = proc.songs()[(size_t) i].title;
        m.addItem (100 + i, String (i + 1) + ".  " + (t.isEmpty() ? String ("Untitled") : t), true, i == proc.currentIndex());
    }
    m.addSeparator();
    m.addItem (1, "New song");
    m.addItem (2, "Remove this song");
    m.setLookAndFeel (&look.get());
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (songButton).withMinimumWidth (songButton.getWidth()).withParentComponent (this),
        [safe = SafePointer<Editor> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& p = safe->proc;
            if (r >= 100) p.selectSong (r - 100);
            else if (r == 1) { p.addSong(); safe->showEdit (true); }
            else if (r == 2)
            {
                AlertWindow::showAsync (MessageBoxOptions().withTitle ("Remove \"" + p.song().title + "\"?")
                        .withMessage ("Its lyrics and times will be deleted from this set list.")
                        .withButton ("Remove").withButton ("Keep").withAssociatedComponent (safe.getComponent()),
                    [safe] (int b) { if (safe != nullptr && b == 1) safe->proc.removeSong(); });
            }
        });
}

void Editor::refresh()
{
    const auto t = proc.song().title;
    songButton.setButtonText (t.isEmpty() ? String ("Untitled") : t);
    songPrev.setEnabled (proc.currentIndex() > 0); songNext.setEnabled (proc.currentIndex() + 1 < (int) proc.songs().size());
    controls.refresh(); edit.refresh(); bar.refresh();
}
void Editor::timerCallback()
{
    bar.refresh(); controls.refresh();
    if (editOpen) edit.refresh();
    if (tapPanel.isVisible() != proc.isTapping()) { resized(); repaint(); if (! proc.isTapping()) refresh(); }
    if (tapPanel.isVisible()) tapPanel.refresh();
    if (settings.isVisible() != (onAudioSettings != nullptr)) resized();
}

bool Editor::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::F11Key) { showStage (true); return true; }
    return handleKey (proc, bar, k);
}

void Editor::resized()
{
    if (getWidth() < 10) return;
    auto r = getLocalBounds();
    const bool small = compact(), narrow = getWidth() < 640;
    const int pad = small ? 8 : 14;
    r.reduce (pad, small ? 4 : 8);

    // Header
    auto head = r.removeFromTop (small ? 46 : 58);
    const bool gear = onAudioSettings != nullptr;
    settings.setVisible (gear); controlsButton.setVisible (small);
    logoArea = head.removeFromLeft (small ? 104 : 190).withTrimmedLeft (4);
    auto fit = [&] (Component& c, int w) { c.setBounds (head.removeFromRight (w).withSizeKeepingCentre (w, small ? 42 : 44)); };
    full.setButtonText (small ? "" : "FULL SCREEN");
    fit (full, small ? 42 : 142);
    if (gear) fit (settings, small ? 42 : 46);
    if (small) fit (controlsButton, narrow ? 92 : 104);
    fit (editButton, small ? 60 : 82);
    auto song = narrow ? r.removeFromTop (44) : head.reduced (small ? 4 : 16, 0);
    if (! narrow) song = song.withSizeKeepingCentre (jmin (song.getWidth(), 420), small ? 42 : 44);
    songPrev.setBounds (song.removeFromLeft (34)); songNext.setBounds (song.removeFromRight (34)); songButton.setBounds (song);
    r.removeFromTop (small ? 4 : 6);

    // Footer
    controls.setVisible (! small || controlsOpen);
    if (controls.isVisible())
    {
        controls.setBounds (r.removeFromBottom (jmin (controls.heightFor (r.getWidth()), r.getHeight() - 110)));
        r.removeFromBottom (small ? 4 : 8);
    }
    bar.setBounds (r.removeFromBottom (bar.heightFor (r.getWidth())));
    r.removeFromBottom (small ? 4 : 8);

    // Lyrics, with the editor beside or over them
    edit.setVisible (editOpen);
    if (editOpen)
    {
        if (small) edit.setBounds (r);
        else { edit.setBounds (r.removeFromRight (jlimit (360, 460, r.getWidth() * 2 / 5))); r.removeFromRight (10); }
    }
    lyricArea = r;
    lyrics.setVisible (stage == nullptr && ! (editOpen && small));
    tapPanel.setVisible (proc.isTapping());
    auto inner = r.reduced (2);
    if (proc.isTapping()) tapPanel.setBounds (inner.removeFromBottom (112).reduced (10, 8).withSizeKeepingCentre (jmin (inner.getWidth() - 20, 560), 96));
    lyrics.setBounds (inner);
    editButton.setToggleState (editOpen, dontSendNotification);
    controlsButton.setToggleState (controlsOpen, dontSendNotification);
    if (stage != nullptr && ! stage->isOnDesktop()) stage->setBounds (getLocalBounds());
}

void Editor::paint (Graphics& g)
{
    g.fillAll (col::bg);

    // Wordmark
    const bool small = compact();
    auto l = logoArea.toFloat();
    const float h = small ? 25.0f : 33.0f;
    auto f = uiFont (h, true).withExtraKerningFactor (0.10f);
    GlyphArrangement ga;
    const float base = small ? l.getCentreY() + h * 0.26f : l.getY() + h * 0.98f;
    ga.addLineOfText (f, "LYRIX", l.getX(), base);
    Path p; ga.createPath (p);
    for (float w : { 9.0f, 6.0f, 3.0f }) { g.setColour (col::pink.withAlpha (0.10f)); g.strokePath (p, PathStrokeType (w, PathStrokeType::curved)); }
    g.setColour (col::pinkHot); g.fillPath (p);
    if (! small) { g.setColour (col::label); drawSpaced (g, "by Messanayah", { l.getX() + 1, base + 4, l.getWidth(), 16 }, uiFont (12.5f), 0.08f, Justification::centredLeft); }

    if (lyrics.isVisible())
    {
        auto a = lyricArea.toFloat();
        g.setColour (col::edge); g.drawRoundedRectangle (a.reduced (0.5f), 14.0f, 1.0f);
    }
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new lyrix::Processor (false); }
