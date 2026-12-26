// Desktop and Android app. The same Processor and Editor as the plugin, in their own window.
#include <juce_audio_utils/juce_audio_utils.h>
#include "Editor.h"

namespace lyrix
{
using namespace juce;

class Root final : public Component, private Timer
{
public:
    Root()
    {
        PropertiesFile::Options o;
        o.applicationName = "LYRIX"; o.filenameSuffix = "settings"; o.folderName = "LYRIX"; o.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<PropertiesFile> (o);

        proc = std::make_unique<Processor> (true);
        MemoryBlock state;
        if (state.fromBase64Encoding (props->getValue ("state"))) proc->setStateInformation (state.getData(), (int) state.getSize());
        proc->getStateInformation (saved);

        const auto xml = props->getXmlValue ("audio");
        devices.initialise (0, 2, xml.get(), true);
        for (auto& m : MidiInput::getAvailableDevices()) devices.setMidiInputDeviceEnabled (m.identifier, true);   // foot pedals just work
        devices.addMidiInputDeviceCallback ({}, &player);
        player.setProcessor (proc.get());
        devices.addAudioCallback (&player);

        editor.reset (static_cast<Editor*> (proc->createEditor()));
        editor->onAudioSettings = [this] { audioSettings(); };
        addAndMakeVisible (*editor);
        setSize (1180, 740);
        Desktop::getInstance().setScreenSaverEnabled (false);    // the screen must not sleep mid-song
        startTimer (10000);
    }
    ~Root() override
    {
        save();
        devices.removeAudioCallback (&player);
        devices.removeMidiInputDeviceCallback ({}, &player);
        player.setProcessor (nullptr);
        editor.reset();
    }
    void paint (Graphics& g) override { g.fillAll (col::bg); }
    void resized() override
    {
        auto r = getLocalBounds();
       #if JUCE_ANDROID
        if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            r = d->safeAreaInsets.subtractedFrom (r);
            r = r.withTrimmedBottom (jmax (0, d->keyboardInsets.getBottom() - d->safeAreaInsets.getBottom()));
        }
       #endif
        editor->setBounds (r);
    }
    void save()
    {
        MemoryBlock now;
        proc->getStateInformation (now);
        if (now != saved) { saved = now; props->setValue ("state", now.toBase64Encoding()); }
        if (auto xml = devices.createStateXml()) props->setValue ("audio", xml.get());
        props->saveIfNeeded();
    }
    void pauseForBackground() { save(); }
    bool back()          // Android back button: step out of whatever is open
    {
        if (editor->stageShowing()) { editor->showStage (false); return true; }
        return false;
    }
private:
    void timerCallback() override { save(); }
    void audioSettings()
    {
        auto sel = std::make_unique<AudioDeviceSelectorComponent> (devices, 0, 0, 1, 2, true, false, true, false);
        sel->setSize (jmin (520, getWidth() - 40), jmin (440, getHeight() - 80));
        sel->setLookAndFeel (&look.get());
        DialogWindow::LaunchOptions o;
        o.content.setOwned (sel.release());
        o.dialogTitle = "Audio and MIDI"; o.dialogBackgroundColour = col::panel; o.componentToCentreAround = this;
        o.useNativeTitleBar = ! onAndroid; o.resizable = false;
        if (auto* w = o.launchAsync()) w->setLookAndFeel (&look.get());
    }
    SharedResourcePointer<Look> look;
    std::unique_ptr<PropertiesFile> props;
    std::unique_ptr<Processor> proc;
    AudioDeviceManager devices;
    AudioProcessorPlayer player;
    std::unique_ptr<Editor> editor;
    MemoryBlock saved;
};

class Window final : public DocumentWindow
{
public:
    Window() : DocumentWindow ("LYRIX by Messanayah", col::bg, allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new Root(), true);
       #if JUCE_ANDROID
        setFullScreen (true);
       #else
        setResizable (true, false);
        setResizeLimits (480, 420, 8192, 8192);
        const auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                            ? Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea : Rectangle<int> (1280, 800);
        centreWithSize (jmin (1180, area.getWidth() - 40), jmin (740, area.getHeight() - 60));
       #endif
        setVisible (true);
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    Root& root() { return *static_cast<Root*> (getContentComponent()); }
};

class App final : public JUCEApplication
{
public:
    const String getApplicationName() override { return "LYRIX"; }
    const String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override { return false; }
    void initialise (const String&) override { window = std::make_unique<Window>(); }
    void shutdown() override { window.reset(); }
    void suspended() override { if (window) window->root().pauseForBackground(); }
    bool backButtonPressed() override { return window != nullptr && window->root().back(); }
    void systemRequestedQuit() override { quit(); }
private:
    std::unique_ptr<Window> window;
};
}
START_JUCE_APPLICATION (lyrix::App)
