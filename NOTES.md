# Notes

Open work and finished work for the Android app (`android/`). When something is fixed, move it from Bugs or Ideas
to Done. The testing checklist is also in `android/README.md`.

## Bugs

## Ideas

- The credit on page 3 ("Tonitor engines by Nuno Zimas") is broader than the truth: ANIMA, BAYAREA (his Vascular)
  and HIVE (his DigiRust) are his; OBRADOR is his code after OberVave; DRUID is ported from Mutable Instruments Rings
  (Émilie Gillet), CALIGULA follows LIRA-8 (Miguel Moreno), RUSSOLO re-makes Noisferatu (Robert Heel), FM is msfa
  (Google, Pascal Gauthier; from Dexed, via Felucca). A truer line, when wanted: "Tonitor by Nuno Zimas
  (nunozimas.com), with engines after Mutable Instruments Rings, LIRA-8, Noisferatu and Dexed. Free software under
  the GNU GPL v3." (Full list: README.md Credits, LICENSING.md.)
- A fifth page: the manual, inside the app (not now).
- Export / import patches and setups to a folder outside the app (e.g. Downloads, through Android's file picker), so
  they survive an uninstall and can be backed up or shared. Today they live only in the app's own storage
  (`patches/strip`, `patches/setup`), which uninstalling deletes.
- Pitch bend (the firmware has none).
- Set the voice count from the tablet's measured load.
- Render at 48 kHz (the tablet's own rate) instead of converting from 44.1 kHz.
- Fader movements with modulation, as in the Mutables app: the faders on screen move with the LFOs and modulation
  routes acting on them, so the modulation can be seen.

## Testing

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
- [ ] CCs from MidiSeq move the faders on screen and the sound (see the MIDI table in `android/README.md`): level, pan, macros,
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

## Done

- Phase 1: the firmware's engines as a C library (`firmware/port`), tested on the computer.
- Phase 2: the Android Studio project: sound through Oboe, the MIDI device for MidiSeq, controllers, the state saved.
- Phase 3: the two pages (strips; MOD · FX), every fader on a CC, MIDI never waiting on a new sound.
- The path shown as OPEN / AMB / EXP so the strip header fits; PERF buttons in their own colour.
- Full screen: the status and navigation bars hidden (a swipe shows them a moment).
- Strip header: the path as a symbol (○ ≈ ✱), channel as CH n, narrower octave buttons with gaps; condensed type
  throughout so more of each name fits; every strip outlined (dim; the chosen one bright).
- Page 3, EQ · MONITOR: the load, ports and MIDI monitor moved off the top bar; an eight-band master EQ at the end
  of the chain (as in Mutables: 60 Hz .. 8 kHz, ±12 dB, Q 1.2), kept in the app's preferences.
- A launcher icon of its own: eight faders in the strips' colours, filled from the middle, in a white ring (an
  adaptive icon, with a one-colour version for themed icons).
- Strips: the "macros: CC 16–19" line taken off (the CCs are on page 3 now); the FX button at the left; NEW two rows
  tall, in the strip's colour.
- Page 3: the MIDI CC guide under the channel lights (read from the synth's own CC map).
- Strips: MUTE (the strip's level and sends to nothing, gliding over a block: no click; kept in the state). In the
  core as TN_P_MUTE, through a LAY_MUTED hook in layers.c that the FM-1 build leaves off.
- Patches (page 4): strip patches (one strip's sounds and settings, loaded onto any strip, which keeps its channel
  and mute; tn_strip_patch_save / _load in the core) and setups (the whole state and the EQ), as named files in the
  app's storage; rename, delete, asks before replacing or loading a setup.
- Strip fader labels: three letters at most (Params.short3: FLT GRN CRS DRV REV DLY LVL PAN, the macros' first three
  letters, a few fixed: RND, GRT, MOD).
- Page 1 as Clipper's: four strips at a time (STRIPS 1-4 / STRIPS 5-8 at the top, in place of the STRIPS tab) over a
  two-octave chromatic keyboard of pads (C3-B4). KEYS is a choice in each strip's channel menu (TN_KEYS, tn_keys):
  the strips on KEYS play the pads, each with its octave; KEYS VELOCITY on page 3.
- The modulation matrix: a slot for every square (70 per strip, TN_MOD_SLOTS; the FM-1 keeps its four through the
  NMSLOT hook in mod.c). States and patches are now TNS2 / TSP2; TNS1 / TSP1 ones still load (their four routes the
  first). tn_get_all reads a strip at once.
- NEW (and choosing a kind) keeps the strip's settings: macros and own envelope (the FM-1 clears them), the effects,
  sends, pan and level, and the matrix once set by hand (tn_mod_own, kept in states and patches; until then a new
  sound brings its own modulation, as the FM-1's HOME).
- RST on each strip (tn_strip_reset): everything to zero but the level (macros, pan, effects, sends, the sound's own
  envelope, the matrix cleared, the LFOs at their defaults); the sound, channel, octave, path and mute kept.
- HOLD on each strip, between RST and MUTE (TN_P_HOLD): notes let go sound on, as under a sustain pedal, until HOLD
  is off (or ALL OFF); from MIDI and the keys alike. Not kept in states or patches.
- The keyboard plays only the strip chosen (if it is on KEYS); note-offs go to every KEYS strip (none sticks when the
  choice changes mid-note), and a strip on HOLD keeps its notes. Choosing KEYS on a strip chooses it; the pads dim
  while the chosen strip is not on KEYS (tn_keys(strip, note, velocity)).
- Page 3 (EQ · MONITOR): the credit at the foot of the monitor: Tonitor engines by Nuno Zimas, GPL v3.
- Octave indicator: the value (0, +1, −2 ...) large between − and + under a small OCT, in the strip's colour away from
  0 (the old "OCT +1" wrapped in its narrow box and showed only "OCT").
