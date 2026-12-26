#pragma once
#include "LyricView.h"

namespace lyrix
{
using Attach = juce::AudioProcessorValueTreeState;

/** Timeline, transport keys, speed and direction. Used in the main window and on stage. */
class TransportBar final : public juce::Component
{
public:
    explicit TransportBar (Processor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void refresh();
    int  heightFor (int width) const { return width < 640 ? 104 : 62; }
    void nudgeSpeed (int steps);
    bool backed = false;     // solid panel behind, for use on top of lyrics
private:
    void scrub (float x);
    Processor& proc;
    PinkButton prev { "", Icon::prev }, play { "", Icon::play }, stop { "", Icon::stop }, next { "", Icon::next },
               slower { "", Icon::minus }, faster { "", Icon::plus }, direction { "ASCEND", Icon::up };
    juce::Rectangle<int> timeline, speedArea, elapsedArea, totalArea;
    juce::String shown;
};

/** Sync mode, knobs and switches. */
class ControlsPanel final : public juce::Component
{
public:
    explicit ControlsPanel (Processor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
    int  heightFor (int width) const;
private:
    bool wide (int w) const { return w >= 960; }
    Processor& proc;
    juce::OwnedArray<PinkButton> modes;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Attach::SliderAttachment> knobLinks;
    PinkButton karaoke { "KARAOKE" }, left { "LEFT ALIGN" }, mirror { "MIRROR" }, countIn { "COUNT-IN" }, tapTempo { "TAP TEMPO" };
    juce::OwnedArray<Attach::ButtonAttachment> switchLinks;
    juce::Array<int> dividers;
};

/** Lyrics text, files and tap-to-sync. */
class EditPanel final : public juce::Component, private juce::Timer
{
public:
    explicit EditPanel (Processor&);
    ~EditPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
    std::function<void()> onTapSync, onClose;
private:
    void timerCallback() override;       // applies typing after a short pause
    void apply();
    void importFile(); void exportFile(); void chooseTrack();
    void say (const juce::String&, bool problem = false);
    Processor& proc;
    juce::TextEditor title, text;
    PinkButton close { "DONE" }, import { "IMPORT" }, exportLrc { "EXPORT LRC" }, track { "ADD TRACK" }, tapSync { "TAP SYNC" },
               clear { "CLEAR TIMES" }, start { "SONG STARTS HERE" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String note, lastPushed; bool noteIsProblem = false; juce::uint32 noteUntil = 0;
    juce::Rectangle<int> noteArea;
    int seenVersion = -1, seenSong = -1;
};

/** Shown over the lyrics while timing a song by tapping. */
class TapPanel final : public juce::Component
{
public:
    explicit TapPanel (Processor&);
    void resized() override; void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { proc.tap(); }
    void refresh();
private:
    Processor& proc;
    PinkButton undo { "UNDO" }, done { "FINISH" };
    juce::String shown; float flash = 0; int lastIndex = -1;
};

/** Full-screen performance view: only the words, with controls that fade away. */
class StageView final : public juce::Component, private juce::Timer
{
public:
    StageView (Processor&, std::function<void()> onExit);
    void resized() override; void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void wake();
    void retire() { stopTimer(); }
    LyricView lyrics;
private:
    void timerCallback() override;
    Processor& proc;
    TransportBar bar;
    PinkButton exit { "EXIT", Icon::shrink };
    juce::Component strip;
    std::function<void()> leave;
    juce::uint32 awakeUntil = 0; juce::Point<int> lastMouse;
};

bool handleKey (Processor&, TransportBar&, const juce::KeyPress&);
}
