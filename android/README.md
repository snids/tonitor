# Tonitor for Android

The Tonitor synth (the eight engines of the FM-1 firmware) as an Android app for a tablet in landscape, played over
MIDI: by MidiSeq or another app on the tablet, or a USB or Bluetooth controller. Eight strips, one engine each at the
start, each listening on its own MIDI channel (strip 1 on channel 1 .. strip 8 on channel 8).

This is phase 2: the sound, the MIDI and a plain test screen. The real two-page interface is phase 3.

## Open and run

1. In Android Studio: **File > Open**, choose this `android` folder (not the repository's top folder).
2. Let Gradle sync. Android Studio downloads what it is missing (the Android 37 platform, the NDK, CMake 3.22.1)
   when it asks.
3. Connect the tablet over USB with USB debugging on, choose it in the device menu, and press **Run**.

The first build takes a few minutes: it compiles the firmware's C code for the tablet.

## What to try

- **On the screen:** hold **PLAY** on a strip for a test note. Pick another kind, or press **NEW** for another sound
  of the same kind. The level fader sets the strip's level (double-tap: back to 0 dB); the thin bar under it is
  its meter.
- **From MidiSeq:** choose **Tonitor Synth** as the output, and send on channels 1 to 8 to play strips 1 to 8. The
  sound goes on while MidiSeq is on screen.
- **CCs on a strip's channel:** 7 level, 10 pan, 16-19 the four macros, 74 filter, 91 reverb send, 92 delay send,
  123 all notes off.
- The status line shows the tablet's audio rate, the load (percent of the time the tablet has for audio), the
  voices and the MIDI controllers connected.

The state (sounds and settings) is saved when the app goes to the background, and comes back next time.

## What is where

| | |
| --- | --- |
| `app/src/main/cpp/CMakeLists.txt` | builds `native-lib.cpp` and the firmware's core (`../firmware/port`, straight from the repository) |
| `app/src/main/cpp/native-lib.cpp` | the audio stream (Oboe) and the calls Kotlin makes into the core |
| `TonitorBridge.kt` | those calls, as Kotlin sees them |
| `Engine.kt` | starts and stops the sound, saves the state, runs the slow calls on a thread of their own |
| `MidiSynthService.kt` | the synth as a MIDI device other apps can play |
| `MidiInputManager.kt`, `MidiParser.kt` | MIDI controllers, and turning MIDI bytes into messages (after Mutables) |
| `MainActivity.kt`, `Fader.kt` | the test screen and its faders |

The engines run at 44.1 kHz, the FM-1's rate; Oboe converts that to the tablet's own rate.
