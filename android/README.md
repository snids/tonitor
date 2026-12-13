# Tonitor for Android

The Tonitor synth (the eight engines of the FM-1 firmware) as an Android app for a tablet in landscape, played over
MIDI: by MidiSeq or another app on the tablet, or a USB or Bluetooth controller. Eight strips, one engine each at the
start, each listening on its own MIDI channel (strip 1 on channel 1 .. strip 8 on channel 8).

## The screen

**Page 1, STRIPS 1-4 / STRIPS 5-8:** four strips at a time (the two buttons at the top choose which four), over a
keyboard of pads: two octaves, chromatic, C3-B3 below and C4-B4 above. Each strip has its channel (CH: a MIDI channel,
off, or **KEYS**: the keyboard below, which plays the strip chosen — outlined; tap its number — if it is on KEYS,
and no other; a strip on KEYS with HOLD on keeps its held notes while you play another),
octave (− / +) and path (○ OPEN, ≈ AMBIENT, ✱ EXPERIMENTAL: what new sounds lean towards); its engine and kind, and
**NEW** (another sound of the same kind; choosing a kind draws a new sound of it, as on the FM-1; NEW is in the strip's
colour). A new sound keeps the strip's settings: its macros, effects, sends, pan, level and its own envelope stay as
they are, and so does the modulation once you have set it by hand (until then each new sound brings its own, as on the
FM-1). **RST** sets everything on the strip to zero but its level: the macros (the sound as drawn), pan, effects and
sends, the sound's own envelope, the modulation cleared and the LFOs at their defaults; the sound, channel, octave,
path and mute stay. **HOLD** keeps notes sounding after you let go (as a sustain pedal; new notes add to them) until you turn it off. **MUTE** silences the strip, sends included. Then eight faders: the engine's four macros, two effects (**FX**
switches between filter / grains, crush / drive and the reverb / delay sends), level and pan. Centred faders fill
from the middle; double-tap a fader to reset it. The line above the faders names the fader under your finger and its
value. Tap a strip's number to choose it for page 2 and PERF.

**Page 2, MOD · FX:** for the chosen strip, its envelope (moving a fader switches from the sound's own envelope to
the strip's; OWN ENVELOPE switches back), its two LFOs, and its modulation matrix: tap a square to route a source to a
destination (every square can be a route at once: up to 70 per strip), set its amount below, CLEAR it; RANDOM draws
a modulation. For all strips: the
master delay and reverb, and PERF FX (hold: the effects jump to random values; MIX how far; which strips and effects
move).

**Page 3, EQ · MONITOR:** the monitor (audio rate, load and peak, the MIDI ports, the last MIDI message, a light per
MIDI channel, the CCs a strip answers to, and how hard the keyboard under the strips plays, KEYS VELOCITY) and the master EQ: eight bands (60 Hz .. 8 kHz, ±12 dB) on everything, at the very end of the chain.
Double-tap a band or press FLAT to flatten it. The EQ is kept in the app's preferences.

**Page 4, PATCHES:** strip patches at the left: **SAVE STRIP n** saves the chosen strip's sounds and settings under a
name; tap a name to load it onto the chosen strip (choose it with the numbers at the top), which keeps its own MIDI
channel and mute. Setups at the right: **SAVE SETUP** saves everything (the eight strips, the master effects and
volume, the EQ); tap a name to load it (it asks first). Each can be renamed or deleted. They are files in the app's
own storage (`patches/strip`, `patches/setup`), so uninstalling the app removes them.

**Top bar:** the pages (STRIPS 1-4, STRIPS 5-8, MOD · FX, EQ · MONITOR, PATCHES), **PERF** (held), the volume,
ALL OFF.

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
| 23, 24 | LFO 1, LFO 2 rate | 25-28 | the first four routes' amounts |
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
| `Engine.kt` | starts and stops the sound, saves the state (and the EQ), runs the slow calls on a thread of their own |
| `MidiSynthService.kt` | the synth as a MIDI device other apps can play |
| `MidiInputManager.kt`, `MidiParser.kt` | MIDI controllers, and turning MIDI bytes into messages (after Mutables) |
| `MainActivity.kt` | the screen: the top bar, the four pages, and following the synth |
| `StripCard.kt`, `DetailPage.kt`, `OutputPage.kt`, `PatchPage.kt` | page 1's strips, page 2, page 3, page 4 |
| `Patches.kt` | the saved patches and setups, as files |
| `Params.kt`, `Widgets.kt`, `Fader.kt` | the parameters' ranges and names; buttons, menus and faders |
| `MidiMonitor.kt` | the MIDI coming in, for the monitor |

The engines run at 44.1 kHz, the FM-1's rate; Oboe converts that to the tablet's own rate.

## Testing checklist

The same list is in `NOTES.md` at the top of the repository, with the bugs found and ideas for later.

Work through these at your own pace. For anything that fails, note what you did, what you expected and what
happened (a screenshot helps), and for a crash or build error, copy the red text from Android Studio's **Logcat** or
**Build** panel.

### Sound and load
- [ ] Every engine sounds on every strip: switch a strip through all eight engines and play each.
- [ ] Several kinds per engine sound as expected (choosing a kind draws a new sound of it each time; NEW draws
      another of the same kind).
- [ ] With MidiSeq playing all eight strips: note the **load** and **peak** on page 3 (EQ · MONITOR), single notes and
      chords (write the numbers down).
- [ ] Heavy use (chords on all strips, long releases): any crackles, dropouts, or notes cut short?
- [ ] PERF held while everything plays: still clean?

### MIDI from MidiSeq
- [ ] Each strip plays only on its own channel; changing a strip's MIDI channel moves it.
- [ ] Octave − / + transposes the strip's notes (from the next note); the value between them shows where it is
      (coloured when not 0).
- [ ] Velocity: soft and hard notes differ (most clearly on BAYAREA, HIVE, OBRADOR).
- [ ] CCs from MidiSeq move the faders on screen and the sound (see the MIDI table above): level, pan, macros,
      filter, grains, crush, drive, sends, envelope, LFO rates, modulation amounts.
- [ ] No stuck notes: stop MidiSeq mid-note; switch MidiSeq tracks off and on. ALL OFF clears everything.
- [ ] Timing: while a strip's sound changes (choose a kind, NEW), the other strips' notes keep in time.
- [ ] Tonitor in the background (MidiSeq on screen): it keeps playing, and the screen is up to date on return.

### Page 1 (strips)
- [ ] STRIPS 1-4 and STRIPS 5-8 at the top each show their four strips (the one chosen lit); strips not shown keep
      playing.
- [ ] The keyboard plays only the strip chosen (outlined), if it is on KEYS; choosing KEYS in a strip's menu
      chooses that strip; with another strip chosen (not on KEYS) the pads dim and play nothing. Pads light in the
      chosen strip's colour; its OCT moves them; KEYS VELOCITY (page 3) sets how hard.
- [ ] HOLD on one KEYS strip, play a note, choose another KEYS strip and play: the first keeps its held note until
      its HOLD is off. Hold a pad, choose another strip, let go: no note sticks.
- [ ] The header fits on every strip, with a gap between its parts: number, channel (CH / KEYS), octave − / +, path.
- [ ] Each macro fader is named for the engine (they change with the engine); touching one shows its full name and
      value above the faders.
- [ ] Macros change the sound; double-tap returns a fader to its middle (the sound as drawn).
- [ ] MUTE (beside RST, under the engine and kind) silences the strip at once, its reverb and delay sends too, without a click; it lights
      white and the line under it says MUTED; unmuting brings it back; it is remembered after closing the app.
- [ ] NEW (in the strip's colour, two rows tall) draws another sound of the same kind; easy to hit. The macros,
      effects, sends, pan, level and own envelope stay where they were; a matrix you have set stays too.
- [ ] RST: every fader but the level goes to zero (macros, pan, effects, sends), the envelope to the sound's own,
      the matrix empties; the sound, channel, octave, path and mute stay; the line above the faders says RESET.
- [ ] HOLD (between RST and MUTE, lit in the strip's colour): notes let go keep sounding and new ones add to
      them, from MIDI or the keys; HOLD off lets them all go; ALL OFF too; the line under the faders says HOLD.
- [ ] FX (its own row, under RST, HOLD and MUTE) cycles filter / grains → crush / drive → reverb / delay; each fader works.
- [ ] Level (double-tap: 0 dB) and pan.
- [ ] Path (○ OPEN, ≈ AMBIENT, ✱ EXPERIMENTAL; the menu names them): new sounds lean that way.
- [ ] Faders are comfortable to hit; labels are readable.
- [ ] Tapping a strip's number outlines it and opens it on page 2.

### Page 2 (MOD · FX)
- [ ] Choosing a strip at the top shows its envelope, LFOs and modulation; colours follow the strip.
- [ ] Envelope: moving a fader turns on OWN ENVELOPE and changes the sound; OWN ENVELOPE off returns to the
      sound's own (the faders dim).
- [ ] LFO shape, mode (FREE, NOTE, ONCE), rate and fade change the modulation heard.
- [ ] Matrix: tap a square to route (e.g. LFO 1 → FILTER), set the amount, hear it; many routes at once (try a
      dozen or more); CLEAR removes one; RANDOM draws a modulation.
- [ ] Setups and strip patches saved before this version still load (their four routes come back).
- [ ] The matrix squares are wide enough to tap reliably.
- [ ] Delay and reverb faders change the master effects.
- [ ] PERF FX: HOLD (and PERF in the top bar) moves the effects; MIX, ALL STRIPS, STRIP FX, MASTER FX do what they
      say.

### Page 3 (EQ · MONITOR)
- [ ] The monitor shows the audio rate, load and peak, the MIDI ports, the last MIDI message, and each MIDI
      channel lights while notes arrive on it.
- [ ] The MIDI CC guide under the channel lights fits and matches what the CCs do.
- [ ] EQ: each band boosts / cuts around its frequency (60 Hz .. 8 kHz, ±12 dB) on everything, effects included;
      double-tap a band or FLAT returns it to flat.
- [ ] The EQ is as it was after closing and opening the app.

### Page 4 (PATCHES)
- [ ] SAVE STRIP n (in the strip's colour) offers a name (engine and kind); saved, it appears in the list with its
      engine. Saving under a name already used asks before replacing.
- [ ] Tap a strip patch: it loads onto the chosen strip (choose with the numbers at the top) — the same sound,
      macros, effects, envelope, LFOs and modulation; the strip's MIDI channel and mute stay as they were.
- [ ] A patch saved from one strip loads onto another strip and sounds the same.
- [ ] SAVE SETUP, change things, load the setup (it asks first): all eight strips, the master effects, volume and
      EQ come back.
- [ ] RENAME and DELETE (asks first) work; the lists stay in alphabetical order.
- [ ] Patches are still there after closing and reopening the app.

### Saving
- [ ] Set up sounds and settings, leave the app (home button), close it from recent apps, open it again: all as it was.

### Things to note for later
- [ ] Anything that feels missing, awkward or too small.
