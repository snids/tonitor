/* SPDX-License-Identifier: GPL-3.0-only
 * TONITOR core: the firmware's eight engines, their effects, modulation and the master delay and reverb, as a
 * library for an app (the Android port). No FM-1 hardware, no loopers, sequencers, scales or chords: notes and
 * CCs come in as MIDI, one strip per channel.
 *
 * Threads. One audio thread calls tn_render; every other call is a control call and may come from any other
 * thread (they are serialised inside). Control calls never block the audio thread; a few (tn_new_sound,
 * tn_set_kind, tn_set_engine, tn_state_load) take tens of milliseconds to draw and measure a sound -- call them off
 * the UI thread if that matters.
 *
 * Values are integers in each parameter's own range (tn_param_info). */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TN_STRIPS 8
#define TN_ENGINES 8
#define TN_RATE 44100            /* the rate the engines render at */

/* modulation slots per strip: one for every square of the matrix, each source (LFO 1, LFO 2, VELOCITY, KEY, RANDOM)
 * to each destination (the 4 macros, FILTER, GRAINS, CRUSH, DRIVE, REVERB, DELAY, LEVEL, PAN, LFO 1 RATE, LFO 2 RATE):
 * as many routes as the matrix has squares (the FM-1 has four) */
#define TN_MOD_SLOTS 70
#define TN_KEYS 17               /* a strip's MIDI channel: the screen's keyboard (tn_keys), not MIDI */

enum { TN_ENG_FM, TN_ENG_ANIMA, TN_ENG_CALIGULA, TN_ENG_RUSSOLO, TN_ENG_DRUID, TN_ENG_BAYAREA, TN_ENG_HIVE, TN_ENG_OBRADOR };

/* a strip's parameters */
enum {
    TN_P_LEVEL,                  /* 0 off .. 23 (1.5 dB steps, 20 = 0 dB) */
    TN_P_PAN,                    /* -20 .. 20 */
    TN_P_FILTER,                 /* -64 low-pass .. 0 off .. 64 high-pass */
    TN_P_GRAIN,                  /* -64 dark .. 0 off .. 64 scattered */
    TN_P_CRUSH,                  /* -64 fewer bits .. 0 off .. 64 lower rate */
    TN_P_DRIVE,                  /* 0 off .. 100 */
    TN_P_REVERB,                 /* reverb send 0 .. 100 */
    TN_P_DELAY,                  /* delay send 0 .. 100 */
    TN_P_MACRO1, TN_P_MACRO2, TN_P_MACRO3, TN_P_MACRO4,   /* -64 .. 0 (as drawn) .. 64; names: tn_macro_name */
    TN_P_ATTACK, TN_P_DECAY, TN_P_SUSTAIN, TN_P_RELEASE, /* 0 .. 100; setting one turns the strip's own envelope on */
    TN_P_ENV_OWN,                /* 0 the sound's own envelope, 1 the strip's (ATTACK .. RELEASE) */
    TN_P_OCTAVE,                 /* -3 .. 3: MIDI notes transposed by octaves */
    TN_P_CHANNEL,                /* MIDI channel in: 0 off, 1 .. 16, TN_KEYS the screen's keyboard */
    TN_P_PATH,                   /* 0 OPEN, 1 AMBIENT, 2 EXPERIMENTAL: what new sounds lean towards */
    TN_P_LFO1_SHAPE, TN_P_LFO1_RATE, TN_P_LFO1_MODE, TN_P_LFO1_FADE,
    TN_P_LFO2_SHAPE, TN_P_LFO2_RATE, TN_P_LFO2_MODE, TN_P_LFO2_FADE,
    TN_P_MOD0,                   /* the modulation matrix: slot n (0 .. TN_MOD_SLOTS - 1) at TN_P_MOD0 + 3n: from
                                  * (a source: 0 off), to (a destination), amount (-100 .. 100). See TN_P_MOD_SRC */
    TN_P_MUTE = TN_P_MOD0 + 3 * TN_MOD_SLOTS,   /* 0 / 1: the strip silent (its level and sends to nothing; it plays) */
    TN_P_HOLD,                   /* 0 / 1: notes let go keep sounding (as a sustain pedal) until HOLD is off; not
                                  * kept in states or patches */
    TN_P_N
};
#define TN_P_MOD_SRC(n) (TN_P_MOD0 + 3 * (n))
#define TN_P_MOD_DST(n) (TN_P_MOD0 + 3 * (n) + 1)
#define TN_P_MOD_AMT(n) (TN_P_MOD0 + 3 * (n) + 2)

/* the master's */
enum {
    TN_M_REV_SIZE, TN_M_REV_DECAY, TN_M_REV_DAMP, TN_M_REV_MIX,       /* 0 .. 100 */
    TN_M_DLY_TIME, TN_M_DLY_REPEATS, TN_M_DLY_DAMP, TN_M_DLY_MIX,     /* 0 .. 100 */
    TN_M_PERF_MIX,               /* PERF FX: how far the effects move, 0 .. 100 */
    TN_M_PERF_ALL,               /* 0 the strip pressed, 1 every strip */
    TN_M_PERF_TRACK,             /* 0 / 1: the strips' effects move */
    TN_M_PERF_MASTER,            /* 0 / 1: the delay and reverb move */
    TN_M_VOLUME,                 /* 0 .. 100 */
    TN_M_N
};

typedef struct {
    int32_t min, max, def;
    const char *name;
} tn_param_info_t;

/* ---- life ---- */
int tn_init(uint32_t seed);      /* once; 0 ok. seed 0: sounds drawn from the clock, as on the FM-1; else the same
                                  * sounds every run (tests) */
void tn_audio_running(int on);   /* the app's audio stream started (1) or stopped (0). If it stops calling tn_render
                                  * without saying so, the control calls render for themselves after 100 ms */

/* ---- the audio thread ---- */
void tn_render(float *out, uint32_t frames);   /* interleaved stereo, -1 .. 1, any number of frames */

/* ---- MIDI in: one complete channel message (note on/off, CC); others ignored ---- */
void tn_midi(const uint8_t *msg, uint32_t len);
void tn_all_notes_off(void);
void tn_keys(int strip, int note, int velocity);   /* the screen's keyboard, played on strip (the one chosen) if it
                                                    * is on TN_KEYS, no other; velocity 0: let go, on every strip on
                                                    * TN_KEYS. Any thread, as tn_midi */
int tn_param_cc(int p);          /* the CC that sets parameter p on its strip's channel, -1 none (whole range: 0 .. 127,
                                  * 64 the middle of a centred one). 120 and 123: the strip's notes off */

/* ---- sounds ---- */
int tn_engine(uint32_t strip);
void tn_set_engine(uint32_t strip, int engine);   /* each strip keeps one sound per engine */
int tn_kinds(int engine);                          /* how many kinds the engine has (some hidden: tn_kind_hidden) */
const char *tn_kind_name(int engine, int kind);
int tn_kind_hidden(int engine, int kind);          /* 1: retired (FM's GLISSE, RUBBER): not to offer */
int tn_kind(uint32_t strip);                       /* the kind the strip's sound is of */
int tn_new_sound(uint32_t strip, int kind);        /* a new sound of kind (-1: any other); 1 done, 0 busy. The strip's
                                                    * settings stay as they are (macros, effects, envelope; the matrix
                                                    * once edited -- until then the new sound brings its own) */
void tn_strip_reset(uint32_t strip);               /* RST: the strip's settings to zero (macros, pan, effects, sends,
                                                    * the sound's own envelope, the matrix cleared, the LFOs at their
                                                    * defaults); its level, sound, channel, octave, path, mute kept */
const char *tn_macro_name(uint32_t strip, int j);  /* the sound's macro j (0 .. 3) */
void tn_mod_random(uint32_t strip);                /* a modulation drawn at random */

/* ---- parameters ---- */
const tn_param_info_t *tn_param_info(int p);
const tn_param_info_t *tn_master_info(int p);
const char *tn_param_value_name(int p, int32_t v); /* names of enumerated values (LFO shape and mode, mod source and
                                                    * destination); 0 if it has none */
const char *tn_mod_dst_name(uint32_t strip, int32_t v);   /* .. a destination, the macros by the sound's names */
int32_t tn_get(uint32_t strip, int p);
int tn_get_all(uint32_t strip, int32_t *out, int n);   /* parameters 0 .. n - 1 at once (one lock); how many read */
void tn_set(uint32_t strip, int p, int32_t v);
int32_t tn_master_get(int p);
void tn_master_set(int p, int32_t v);
void tn_perf(uint32_t strip, int down);            /* PERF FX: pressed on strip (1), let go (0) */
void tn_tick(void);                                /* call every ~10 ms: PERF FX's glide */

/* ---- what to show ---- */
uint32_t tn_changes(uint32_t strip);               /* counts each change to the strip's settings (the screen, MIDI CCs,
                                                    * a new sound): read again when it moves */
uint32_t tn_master_changes(void);                  /* .. the master's */
int32_t tn_meter(uint32_t strip);                  /* the strip's level now, 0 .. 32767 */
int tn_sounding(uint32_t strip);
int32_t tn_load(void);                             /* the audio thread's load, percent of real time (smoothed) */
int32_t tn_load_peak(void);                        /* .. its recent peak (one slow call), percent */
int tn_voices(void);                               /* the voice pool's size */

/* ---- state: everything above, as a blob ---- */
size_t tn_state_size(void);
size_t tn_state_save(uint8_t *buf, size_t cap);    /* bytes written, 0 if cap is too small */
int tn_state_load(const uint8_t *buf, size_t len); /* 1 ok, 0 not a state */

/* ---- one strip as a patch: its sounds (every engine's), engine, path, octave, level, pan, effects, macros,
 * envelope, LFOs and modulation. Loaded onto any strip, which keeps its own MIDI channel and mute ---- */
size_t tn_strip_patch_size(void);
size_t tn_strip_patch_save(uint32_t strip, uint8_t *buf, size_t cap);   /* bytes written, 0 if cap is too small */
int tn_strip_patch_load(uint32_t strip, const uint8_t *buf, size_t len); /* 1 ok, 0 not a patch */

#ifdef __cplusplus
}
#endif
