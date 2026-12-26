#pragma once
#include "Panels.h"

namespace lyrix
{
class Editor final : public juce::AudioProcessorEditor,
                     private juce::ChangeListener,
                     private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void showEdit (bool);
    void showControls (bool);
    void showStage (bool);
    bool stageShowing() const { return stage != nullptr; }
    LyricView& lyricView() { return lyrics; }
    /** Set by the app: opens the audio and MIDI settings. */
    std::function<void()> onAudioSettings;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
    void songMenu();
    void timeByTapping();
    bool compact() const { return getWidth() < 960 || getHeight() < 560; }

    juce::SharedResourcePointer<Look> look;
    Processor& proc;
    LyricView lyrics;
    TransportBar bar;
    ControlsPanel controls;
    EditPanel edit;
    TapPanel tapPanel;
    PinkButton songButton { "" }, songPrev { "", Icon::left }, songNext { "", Icon::right }, editButton { "EDIT" },
               controlsButton { "CONTROLS" }, full { "FULL SCREEN", Icon::expand }, settings { "", Icon::gear };
    std::unique_ptr<StageView> stage;
    juce::TooltipWindow tips { this, 700 };
    juce::Rectangle<int> lyricArea, logoArea;
    bool editOpen = false, controlsOpen = false;
};
}
