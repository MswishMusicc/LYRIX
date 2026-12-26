# LYRIX by Messanayah

A lyric teleprompter and karaoke scroller for singers, rappers, worship leaders and live performers.
One design in three forms: a **VST3 plugin**, a **desktop app** (Windows and Mac) and an **Android app**.

## Get it

Open the **Actions** tab, choose the newest green **Build LYRIX** run, and download from **Artifacts**.

| Download | What's inside | Where it goes |
|---|---|---|
| LYRIX-Windows | `LYRIX.vst3`, `LYRIX.exe` | Copy the whole `LYRIX.vst3` folder to `C:\Program Files\Common Files\VST3`, then rescan plugins. The app runs from anywhere. |
| LYRIX-Mac | `LYRIX.vst3`, `LYRIX.app` | `LYRIX.vst3` to `/Library/Audio/Plug-Ins/VST3`, `LYRIX.app` to Applications. |
| LYRIX-Android | `LYRIX.apk` | Open it on the phone and allow installing from that source. Android 7 or newer. |

The builds aren't signed with a paid certificate, so Windows and Mac warn the first time.
On Windows choose **More info > Run anyway**. On Mac, allow it under **System Settings > Privacy & Security**.

LYRIX is an audio effect in your DAW. Put it on any track; sound passes through unchanged.

## Following the song

| Mode | What it does |
|---|---|
| **DAW Sync** (plugin) | Follows your DAW's timeline, including loops and jumps |
| **Player** | Follows a backing track you add, or plays the timed lyrics by itself |
| **Auto Scroll** | Steady teleprompter at the tempo and speed you set |
| **Manual** | You move each line with a tap, a key, or a MIDI foot pedal |

- **Ascend / Descend**: lyrics climb up the screen, or come down from above.
- **Speed**: 0.25x to 3x, in Auto Scroll and in Player without a backing track. When a DAW or track sets the pace it reads SYNC.

## Timing your lyrics

1. Press **EDIT** and paste the words, one line per row. `[Chorus]` on its own row names a section.
2. Press **TAP SYNC**, then tap as each line begins. In a DAW, press play there first.
3. Words inside a line are timed for you. For exact words, import an LRC file with word times.

Without times, each line lasts the number of beats set by **BEATS / LINE**.
LYRIX opens `.txt`, `.lrc` and `.srt`, and saves `.lrc`.

## Keys and pedals

| | |
|---|---|
| Space | Play or pause. Next line in Manual. Tap in Tap Sync |
| Arrows, Page Up / Page Down | Previous or next line (Bluetooth page pedals work) |
| + and - | Speed |
| F11, Esc | Full screen on, off |
| MIDI note or sustain pedal | Next line in Manual |
| MIDI soft pedal | Previous line in Manual |
| MIDI program change | Pick a song from the set list |

In DAW Sync the keys are left to your DAW.

## Building it yourself

Needs CMake 3.22 and a C++17 compiler. JUCE 8.0.10 downloads by itself.

    cmake -S . -B build
    cmake --build build --config Release

The Android project is generated from `LYRIX.jucer`; `.github/workflows/build.yml` shows the steps.

## Licences

Built with [JUCE](https://juce.com), which needs its own licence for commercial release: see juce.com for the current terms.
Text is set in Poppins (SIL Open Font License, `Resources/OFL.txt`).
