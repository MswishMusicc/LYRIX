#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "LyricModel.h"

namespace lyrix
{
enum class SyncMode { daw = 0, player, autoScroll, manual };

/** Position published by the audio thread and read by the screen without locks. */
class ClockLink
{
public:
    struct Snap { double pos = 0, wall = -1.0e9, bpm = 0; bool playing = false; };

    void publish (const Snap& s) noexcept
    {
        seq.fetch_add (1, std::memory_order_acq_rel);
        pos.store (s.pos); wall.store (s.wall); bpm.store (s.bpm); playing.store (s.playing);
        seq.fetch_add (1, std::memory_order_acq_rel);
    }
    Snap read() const noexcept
    {
        Snap s;
        for (int i = 0; i < 64; ++i)
        {
            const auto a = seq.load (std::memory_order_acquire);
            s = { pos.load(), wall.load(), bpm.load(), playing.load() };
            if ((a & 1u) == 0 && a == seq.load (std::memory_order_acquire)) break;
        }
        return s;
    }
private:
    std::atomic<juce::uint32> seq { 0 };
    std::atomic<double> pos { 0 }, wall { -1.0e9 }, bpm { 0 };
    std::atomic<bool> playing { false };
};

class Processor final : public juce::AudioProcessor,
                        public juce::ChangeBroadcaster,
                        private juce::Timer
{
public:
    explicit Processor (bool isStandaloneApp);
    ~Processor() override;

    // AudioProcessor
    void prepareToPlay (double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LYRIX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Everything below is for the message thread.
    const bool standalone;
    juce::AudioProcessorValueTreeState params;

    SyncMode mode() const;
    void     setMode (SyncMode);
    float    value (const char* id) const { return params.getRawParameterValue (id)->load(); }
    void     setValue (const char* id, float plainValue);

    const std::vector<Song>& songs() const { return songList; }
    int   currentIndex() const { return songIndex; }
    const Song& song() const { return songList[(size_t) songIndex]; }
    void  selectSong (int);
    void  addSong();
    void  removeSong();
    void  setTitle (const juce::String&);
    void  setLyricsText (const juce::String&);
    void  clearTimes();
    void  setHostStartHere();
    bool  importLyrics (const juce::String& fileName, const juce::String& contents);
    bool  loadTrack (const juce::File&);
    void  removeTrack();
    bool  hasTrack() const { return reader != nullptr; }
    bool  trackMissing() const { return song().audioPath.isNotEmpty() && reader == nullptr; }

    int   songVersion() const { return version; }        // bumps when lyrics or timing change

    bool   isPlaying() const;
    double position() const;         // seconds shown on the timeline
    double lyricTime() const { return position() + value ("offset") * 0.001; }
    double length() const;
    int    activeLine() const;
    void   play(); void pause(); void rewind(); void togglePlay();
    void   seek (double);
    void   step (int delta);         // previous / next line
    void   goToLine (int);
    bool   canSeek() const { return mode() != SyncMode::daw; }
    bool   speedApplies() const;
    double hostTempo() const { return hostLink.read().bpm; }
    double secondsPerLine() const;
    void   tapTempo();

    // Tap-to-sync
    bool isTapping() const { return tapLine >= 0; }
    int  tapIndex() const { return tapLine; }
    void startTapSync();
    void tap();
    void undoTap();
    void finishTapSync();

    static juce::String demoText();

private:
    void timerCallback() override;
    void touched();                  // re-resolve and tell the screens
    void applyState (const void*, int);
    void openTrack();
    bool usesTrack() const { return mode() == SyncMode::player && reader != nullptr; }
    static double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
    static juce::AudioProcessorValueTreeState::ParameterLayout layout (bool);
    static BusesProperties buses (bool);

    std::vector<Song> songList;
    int songIndex = 0, version = 1;
    juce::CriticalSection songLock;  // guards songList against state calls from other threads
    juce::MemoryBlock pendingState;
    std::shared_ptr<int> aliveToken = std::make_shared<int> (0);

    // Internal clock: wall time, or the backing track when there is one
    bool   playing = false;
    double anchorPos = 0, anchorWall = 0, lastRate = 1.0;
    int    manualLine = 0;
    SyncMode lastMode;
    double lastSpl = 0;
    juce::Array<double> tempoTaps;

    ClockLink hostLink, trackLink;
    std::atomic<int> midiSteps { 0 }, midiSong { -1 };
    bool pedalDown = false, softDown = false;

    juce::AudioFormatManager formats;
    juce::TimeSliceThread readAhead { "LYRIX track reader" };
    std::unique_ptr<juce::AudioFormatReaderSource> reader;
    juce::AudioTransportSource transport;
    juce::AudioBuffer<float> trackBuffer;

    int tapLine = -1, tapFirst = 0;
    juce::String tapBackup;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
}
