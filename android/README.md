# Tonitor for Android

The Tonitor synth (the eight engines of the FM-1 firmware) as an Android app for a tablet in landscape, played over
MIDI: by MidiSeq or another app on the tablet, or a USB or Bluetooth controller. Eight strips, one engine each at the
start, each listening on its own MIDI channel (strip 1 on channel 1 .. strip 8 on channel 8).

## The screen

**Page 1, STRIPS:** the eight strips. Each has its MIDI channel, octave (− / +) and path (OPEN, AMBIENT,
EXPERIMENTAL: what new sounds lean towards); its engine and kind, and **NEW** (another sound of the same kind; choosing
a kind draws a new sound of it, as on the FM-1); then eight faders: the engine's four macros, two effects (**FX**
switches between filter / grains, crush / drive and the reverb / delay sends), level and pan. Centred faders fill
from the middle; double-tap a fader to reset it. The line above the faders names the fader under your finger and its
value. Tap a strip's number to choose it for page 2 and PERF.

**Page 2, MOD · FX:** for the chosen strip, its envelope (moving a fader switches from the sound's own envelope to
the strip's; OWN ENVELOPE switches back), its two LFOs, and its modulation matrix: tap a square to route a source to a
destination (four routes at most), set its amount below, CLEAR it; RANDOM draws a modulation. For all strips: the
master delay and reverb, and PERF FX (hold: the effects jump to random values; MIX how far; which strips and effects
move).

**Top bar:** the pages, the load and the last MIDI message, **PERF** (held), the volume, ALL OFF.

## MIDI

Each strip plays the notes on its channel (strip n on channel n at first; change it on the strip). These CCs on a
strip's channel set its faders, across their whole range (64 is the middle of a centred one), and the screen follows:

| CC | | CC | |
| --- | --- | --- | --- |
| 7 | level | 74 | filter |
| 10 | pan | 20 | grains |
| 16-19 | macros 1-4 | 21 | crush |
| 91 | reverb send | 22 | drive |
| 92 | delay send | 73, 75, 79, 72 | attack, decay, sustain, release |
| 23, 24 | LFO 1, LFO 2 rate | 25-28 | modulation A-D amount |
| 120, 123 | the strip's notes off | | |

## Open and run

1. In Android Studio: **File > Open**, choose this `android` folder (not the repository's top folder).
2. Let Gradle sync. Android Studio downloads what it is missing (the Android 37 platform, the NDK, CMake 3.22.1)
   when it asks.
3. Connect the tablet over USB with USB debugging on, choose it in the device menu, and press **Run**.

The first build takes a few minutes: it compiles the firmware's C code for the tablet.

## What is where

| | |
| --- | --- |
| `app/src/main/cpp/CMakeLists.txt` | builds `native-lib.cpp` and the firmware's core (`../firmware/port`, straight from the repository) |
| `app/src/main/cpp/native-lib.cpp` | the audio stream (Oboe) and the calls Kotlin makes into the core |
| `TonitorBridge.kt` | those calls, as Kotlin sees them |
| `Engine.kt` | starts and stops the sound, saves the state, runs the slow calls on a thread of their own |
| `MidiSynthService.kt` | the synth as a MIDI device other apps can play |
| `MidiInputManager.kt`, `MidiParser.kt` | MIDI controllers, and turning MIDI bytes into messages (after Mutables) |
| `MainActivity.kt` | the screen: the top bar, the two pages, and following the synth |
| `StripCard.kt`, `DetailPage.kt` | page 1's strips, page 2 |
| `Params.kt`, `Widgets.kt`, `Fader.kt` | the parameters' ranges and names; buttons, menus and faders |
| `MidiMonitor.kt` | the MIDI coming in, for the status line |

The engines run at 44.1 kHz, the FM-1's rate; Oboe converts that to the tablet's own rate.
