/* SPDX-License-Identifier: GPL-3.0-only
 * TONITOR core (tonitor_core.h): the firmware's sources, compiled as they are for the FM-1, with the hardware
 * replaced -- one compilation unit, as on the FM-1 (firmware/src/tonitor.c) and the host tests (tests/host/host.c).
 *
 * The firmware has two sides: the main loop (the panel, new sounds, settings) and the audio ISR (mix_block), which
 * interrupts it. Here the main loop is the control calls, serialised by ctl_lock, and the ISR is the app's audio
 * thread (tn_render). The firmware hands everything from one side to the other through single words and
 * double-buffered sounds published with RING_PUBLISH; on a phone the two run on different cores at once, so
 * RING_PUBLISH is a full memory fence here. */
#define HOST 1                   /* (no RAM code sections, no watchdog: as the host tests) */
#define PORT 1
#define NLAYER 8
#define NVOICE 32
#define NMSLOT 70u                /* (mod.c's slots: TN_MOD_SLOTS, one per square of the matrix) */
#define PORT_ENG_START {0, 1, 2, 3, 4, 5, 6, 7}   /* (FM ANIMA CALIGULA RUSSOLO DRUID BAYAREA HIVE OBRADOR) */
#define AN_CACHE_N 0u             /* (ANIMA's wavetable cache: for the FM-1's slow flash; here it would be shared by the
                                   * audio thread and the sounds measured on another: none) */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>
#include "tonitor_tables.h"
#include "tonitor_core.h"

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#define RING_PUBLISH() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define RING_ACQUIRE() __atomic_thread_fence(__ATOMIC_ACQUIRE)
/* the events to the audio (layers.c ev_post) come from the control calls and from the MIDI threads: a lock of their
 * own, held a moment, so MIDI never waits on the control calls (a sound drawn holds those tens of ms) */
static pthread_mutex_t ev_lock = PTHREAD_MUTEX_INITIALIZER;
#define EV_LOCK() pthread_mutex_lock(&ev_lock)
#define EV_UNLOCK() pthread_mutex_unlock(&ev_lock)
static volatile uint32_t fm1_ms;  /* the audio's time, ms: tn_render moves it on */
static uint32_t det_ticks;        /* tn_init with a seed: a clock that only counts (the sounds drawn the same every run) */
static int det;
static uint32_t fm1_ticks(void)
{
    struct timespec t;
    if (det)
        return det_ticks += 24000u;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)t.tv_sec * 1000000u + (uint32_t)(t.tv_nsec / 1000);
}
static void host_pump(void);

static int str_eq(const char *a, const char *b) { return strcmp(a, b) == 0; }
static int str_cmp(const char *a, const char *b) { return strcmp(a, b); }
static unsigned str_len(const char *s) { return (unsigned)strlen(s); }
static void str_cpy(char *d, const char *s, unsigned max)
{
    unsigned i = 0;
    while (s[i] && i + 1 < max) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
static void fmt_fix(char *b, int32_t v, int decimals)   /* (libc.c's) */
{
    char t[12];
    int n = 0, neg = v < 0, i;
    uint32_t u = (uint32_t)(neg ? -v : v);
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
        if (n == decimals)
            t[n++] = '.';
    } while (u || n <= decimals);
    if (neg)
        t[n++] = '-';
    for (i = 0; i < n; i++)
        b[i] = t[n - 1 - i];
    b[n] = 0;
}
static void fmt_int(char *b, int32_t v) { fmt_fix(b, v, 0); }

/* the screen: never shown (the app has its own) */
static void lcd_sync(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    (void)x, (void)y, (void)w, (void)h, (void)px;
}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    (void)x, (void)y, (void)w, (void)h, (void)c;
}

#include "dsp.h"
#include "voice.c"
#include "gfx.c"
#include "logo.c"
#include "fm.c"
#include "anima.c"
#include "cal.c"
#include "russolo.c"
#include "druid.c"
#include "bayarea.c"
#include "hive.c"
#include "obrador.c"
#include "reverb.c"
/* CPU1 (the FM-1's second core): none here -- one audio thread renders every voice */
static int audio_worker_online;
static int audio_worker_submit(void (*fn)(void *), void *ctx)
{
    (void)fn, (void)ctx;
    return 0;
}
static int audio_worker_join(void) { return 1; }
static void audio_worker_check(void) {}
/* usb.c's side: nothing attached; MIDI out dropped */
static struct { uint8_t config, suspended; } usb;
static void midi_out_event(uint32_t pkt) { (void)pkt; }
#define MQ 64u
static uint32_t midi_in_q[MQ];
static volatile uint32_t mi_w, mi_r;
static volatile uint8_t tn_mute[NLAYER];   /* TN_P_MUTE: read by the audio thread (layers.c's LAY_MUTED) */
#define LAY_MUTED(l) (tn_mute[l])
#include "layers.c"

/* the panel: none */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {{-1}};
static struct { uint32_t notes, buttons; } fm1_in;
static uint8_t fm1_led_dim[FM1_NCOL];
static uint32_t fm1_input_edges(uint32_t *rel)
{
    if (rel)
        *rel = 0;
    return 0;
}
static int32_t fm1_enc_take(uint32_t e)
{
    (void)e;
    return 0;
}
static void fm1_led_key(uint32_t id, int on) { (void)id, (void)on; }
#include "ui.c"
#include "snaps.c"
#include "sessions.c"
#include "setup.c"

/* the sessions' flash: none (tn_state_save / tn_state_load instead) */
static int ses_flash_read(uint32_t off, void *p, uint32_t n)
{
    (void)off;
    memset(p, 0xFF, n);
    return 0;
}
static int ses_flash_erase(uint32_t off)
{
    (void)off;
    return -8;
}
static int ses_flash_prog(uint32_t off, const void *p, uint32_t n)
{
    (void)off, (void)p, (void)n;
    return -8;
}

/* ================================================================ the port --- */
static pthread_mutex_t ctl_lock = PTHREAD_MUTEX_INITIALIZER;
#define LOCK() pthread_mutex_lock(&ctl_lock)
#define UNLOCK() pthread_mutex_unlock(&ctl_lock)
static pthread_mutex_t audio_lock = PTHREAD_MUTEX_INITIALIZER;   /* whoever renders a block (uncontended: see host_pump) */
static volatile int audio_on;            /* the app's stream runs: tn_render is called */
static uint64_t render_at;               /* when tn_render last ran (monotonic ns; __atomic) */
static int inited;
static int32_t blk[2 * CTL];             /* the last block rendered .. */
static uint32_t blk_at = CTL;            /* .. and how much of it is given out (CTL: none left) */
static uint32_t ms_frac;
static volatile int32_t load_q8;         /* the audio's load, percent x 256, smoothed */
static volatile int32_t peak_q8;         /* .. its peaks, falling back over ~0.5 s */

/* one block of the ISR's */
static void render_block(void)
{
    mix_block(blk);
    blk_at = 0;
    ms_frac += CTL * 1000u;
    fm1_ms += ms_frac / FS;
    ms_frac %= FS;
}

static uint64_t mono_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

/* the main loop waits for the ISR to take something (a sound published, the events). With the audio running, it
 * does so on its own thread: wait a moment. Stopped -- or stalled 100 ms, the stream lost without word (a device
 * gone) -- render a block here, or the wait would never end */
static void host_pump(void)
{
    if (audio_on && mono_ns() - __atomic_load_n(&render_at, __ATOMIC_RELAXED) < 100000000u) {
        struct timespec d = {0, 200000};
        nanosleep(&d, 0);
        return;
    }
    pthread_mutex_lock(&audio_lock);
    render_block();
    pthread_mutex_unlock(&audio_lock);
}

static uint64_t cpu_ns(void)
{
    struct timespec t;
#ifdef CLOCK_THREAD_CPUTIME_ID
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
#else
    clock_gettime(CLOCK_MONOTONIC, &t);
#endif
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

void tn_render(float *out, uint32_t frames)
{
    uint64_t t0 = cpu_ns();
    uint32_t n = frames, i;
    pthread_mutex_lock(&audio_lock);
    while (n) {
        uint32_t take;
        if (blk_at >= CTL)
            render_block();
        take = CTL - blk_at;
        if (take > n)
            take = n;
        for (i = 0; i < 2u * take; i++)
            out[i] = (float)blk[2u * blk_at + i] * (1.0f / 32768.0f);
        out += 2u * take;
        blk_at += take;
        n -= take;
    }
    pthread_mutex_unlock(&audio_lock);
    __atomic_store_n(&render_at, mono_ns(), __ATOMIC_RELAXED);
    if (frames) {
        /* the load: this call's time against the time its frames last. A phone runs a short burst slowly now and then
         * (a small core, a low clock: its power saving), so voices are shed only when the load holds high -- averaged
         * over ~32 calls (0.1 s or so), not on one slow call as the FM-1's ISR does: over 90 % a tail goes, over 100 %
         * a held note if it must (layers.c) */
        uint64_t ns = cpu_ns() - t0, real = (uint64_t)frames * 1000000000u / FS;
        uint32_t pc = (uint32_t)(ns * 100u / (real ? real : 1u));
        int32_t q = (int32_t)(pc > 400u ? 400u : pc) * 256;
        load_q8 = (load_q8 * 31 + q) / 32;
        peak_q8 = q > peak_q8 ? q : peak_q8 - peak_q8 / 128;
        if (load_q8 >= 100 * 256)
            shed_req = 2;
        else if (load_q8 > 90 * 256 && !shed_req)
            shed_req = 1;
    }
}

/* ------------------------------------------------------------------ life --- */
static uint8_t tn_ch[NLAYER];            /* each strip's MIDI channel in, 0 off */
static uint8_t tn_held[NLAYER][128];     /* each note in: what it plays on the strip (+ 1), 0 none */
static uint8_t tn_hold[NLAYER];          /* TN_P_HOLD */
static uint8_t tn_sus[NLAYER][128];      /* 1: the note was let go while HOLD was on, and still sounds */
static uint8_t tn_vol = 70;
static uint8_t tn_mod_own[NLAYER];       /* 1: the strip's matrix (and LFOs) set by hand -- a new sound keeps it;
                                          * 0: as drawn with the sound -- a new sound brings its own */

static void pinfo_ready(void);
static void vol_apply(void)
{
    uint32_t k10 = (uint32_t)tn_vol * 1023u / 100u;
    master_q12 = (int32_t)((k10 * k10) >> 8);
}

int tn_init(uint32_t seed)
{
    uint32_t l;
    LOCK();
    if (inited) {
        UNLOCK();
        return 0;
    }
    det = seed != 0;
    pinfo_ready();
    vo_init();
    layers_init();
    ui_init();
    if (seed)
        ui.seed = seed;
    sounds_init();
    for (l = 0; l < NLAYER; l++) {
        tn_ch[l] = (uint8_t)(l + 1u);
        ui.pan[l] = 0;
        level_pan_apply(l);
    }
    vol_apply();
    inited = 1;
    UNLOCK();
    return 0;
}

void tn_audio_running(int on)
{
    LOCK();
    __atomic_store_n(&render_at, mono_ns(), __ATOMIC_RELAXED);   /* (the stream's first callback a moment away) */
    RING_PUBLISH();
    audio_on = on;
    RING_PUBLISH();
    UNLOCK();
}

/* ------------------------------------------------------------------ MIDI --- */
/* the notes in, by strip: their own lock (the MIDI threads'), never the control lock. Order: control lock, then this,
 * then the events' */
static pthread_mutex_t midi_lock = PTHREAD_MUTEX_INITIALIZER;
static tn_param_info_t P_INFO[TN_P_N];
static volatile uint32_t chg[NLAYER], mchg;   /* changes to each strip's settings, and the master's (the screen) */
static void set_locked(uint32_t l, int p, int32_t v);

static void strip_notes_off_held(uint32_t l)     /* (midi_lock held) */
{
    uint32_t n;
    for (n = 0; n < 128u; n++)
        if (tn_held[l][n]) {
            note_release(l, tn_held[l][n] - 1u);
            tn_held[l][n] = 0;
        }
    memset(tn_sus[l], 0, sizeof tn_sus[l]);
}
static void strip_notes_off(uint32_t l)
{
    pthread_mutex_lock(&midi_lock);
    strip_notes_off_held(l);
    pthread_mutex_unlock(&midi_lock);
}

/* the CCs on a strip's channel: each a parameter, its whole range across 0 .. 127 (a centred one: 64 the middle) */
static const struct { uint8_t cc, p; } CC_MAP[] = {
    {7, TN_P_LEVEL}, {10, TN_P_PAN}, {16, TN_P_MACRO1}, {17, TN_P_MACRO2}, {18, TN_P_MACRO3}, {19, TN_P_MACRO4},
    {74, TN_P_FILTER}, {20, TN_P_GRAIN}, {21, TN_P_CRUSH}, {22, TN_P_DRIVE}, {91, TN_P_REVERB}, {92, TN_P_DELAY},
    {73, TN_P_ATTACK}, {75, TN_P_DECAY}, {79, TN_P_SUSTAIN}, {72, TN_P_RELEASE},
    {23, TN_P_LFO1_RATE}, {24, TN_P_LFO2_RATE},
    {25, TN_P_MOD_AMT(0)}, {26, TN_P_MOD_AMT(1)}, {27, TN_P_MOD_AMT(2)}, {28, TN_P_MOD_AMT(3)},
};
int tn_param_cc(int p)
{
    uint32_t i;
    for (i = 0; i < NELEM(CC_MAP); i++)
        if (CC_MAP[i].p == p)
            return CC_MAP[i].cc;
    return -1;
}

/* a note to every strip listening on ch (a MIDI channel 1 .. 16, or TN_KEYS) -- or to strip only alone, if it is
 * one of them (only < 0: all): on (velocity d2, 0 an off) or off (midi_lock held) */
static void notes_to(uint32_t ch, int32_t only, int on, uint32_t d1, uint32_t d2)
{
    uint32_t l;
    for (l = 0; l < NLAYER; l++) {
        int32_t nt;
        if (tn_ch[l] != ch || (only >= 0 && (int32_t)l != only))
            continue;
        if ((!on || !d2) && tn_hold[l] && tn_held[l][d1]) {   /* HOLD: a note let go sounds on */
            tn_sus[l][d1] = 1;
            continue;
        }
        if (tn_held[l][d1]) {                    /* a note off; or the same note again, unreleased: let go first */
            note_release(l, tn_held[l][d1] - 1u);
            tn_held[l][d1] = 0;
        }
        tn_sus[l][d1] = 0;
        if (!on || !d2)
            continue;
        nt = (int32_t)d1 + 12 * ui.oct[l];
        if (nt < 0 || nt > 127)
            continue;
        press_vel = (uint8_t)(d2 < 127u ? d2 : 0u);
        note_press(l, (uint32_t)nt);
        press_vel = 0;
        tn_held[l][d1] = (uint8_t)(nt + 1);
    }
}

/* the keys: a note on to the strip chosen alone (if it is on KEYS); a note off to every strip on KEYS, so a key let go
 * after another strip was chosen still lets go of its note (and a strip on HOLD keeps what it holds) */
void tn_keys(int strip, int note, int velocity)
{
    if (!inited || note < 0 || note > 127)
        return;
    pthread_mutex_lock(&midi_lock);
    if (velocity > 0)
        notes_to(TN_KEYS, strip >= 0 && strip < NLAYER ? strip : NLAYER, 1, (uint32_t)note,
                 (uint32_t)clampi(velocity, 1, 127));
    else
        notes_to(TN_KEYS, -1, 0, (uint32_t)note, 0);
    pthread_mutex_unlock(&midi_lock);
}

void tn_midi(const uint8_t *msg, uint32_t len)
{
    uint32_t st, ch, d1, d2, l, i;
    if (!msg || len < 2u || !inited)
        return;
    st = msg[0] & 0xF0u;
    ch = (msg[0] & 0x0Fu) + 1u;
    d1 = msg[1] & 0x7Fu;
    d2 = len > 2u ? msg[2] & 0x7Fu : 0u;
    if (st == 0x80u || st == 0x90u) {
        pthread_mutex_lock(&midi_lock);
        notes_to(ch, -1, st == 0x90u, d1, d2);
        pthread_mutex_unlock(&midi_lock);
    } else if (st == 0xB0u) {
        if (d1 == 120u || d1 == 123u) {          /* all sound off, all notes off */
            pthread_mutex_lock(&midi_lock);
            for (l = 0; l < NLAYER; l++)
                if (tn_ch[l] == ch)
                    strip_notes_off_held(l);
            pthread_mutex_unlock(&midi_lock);
            return;
        }
        for (i = 0; i < NELEM(CC_MAP) && CC_MAP[i].cc != d1; i++)
            ;
        if (i == NELEM(CC_MAP))
            return;
        LOCK();
        for (l = 0; l < NLAYER; l++)
            if (tn_ch[l] == ch) {
                const tn_param_info_t *in = &P_INFO[CC_MAP[i].p];
                int32_t v = in->min == -in->max ? ((int32_t)d2 - 64) * in->max / 63
                                                : in->min + ((int32_t)d2 * (in->max - in->min) + 63) / 127;
                set_locked(l, CC_MAP[i].p, v);
            }
        UNLOCK();
    }
}

void tn_all_notes_off(void)
{
    uint32_t l;
    pthread_mutex_lock(&midi_lock);
    for (l = 0; l < NLAYER; l++)
        strip_notes_off_held(l);
    pthread_mutex_unlock(&midi_lock);
}

uint32_t tn_changes(uint32_t l) { return l < NLAYER ? chg[l] : 0; }
uint32_t tn_master_changes(void) { return mchg; }

/* ---------------------------------------------------------------- sounds --- */
static int strip_ok(uint32_t l) { return inited && l < NLAYER; }
static int kinds_of(uint32_t e)
{
    return e == ENG_FM ? FF_N : e == ENG_ANIMA ? AK_N : e == ENG_CAL ? CS_N : e == ENG_RUS ? RK_N : e == ENG_DRUID ? DK_N
           : e == ENG_BAY ? BK_N : e == ENG_OB ? OBK_N : HK_N;
}

int tn_engine(uint32_t l) { return strip_ok(l) ? ui.engine[l] : 0; }

void tn_set_engine(uint32_t l, int e)
{
    if (!strip_ok(l) || e < 0 || e >= NENG)
        return;
    LOCK();
    if (ui.engine[l] != (uint8_t)e) {
        ui.engine[l] = (uint8_t)e;
        snd_ready(l, (uint32_t)e);               /* (its sound measured, the first time) */
        ev_post(EV_ENGINE, l, 0, (uint32_t)e);
        mac_apply(l);
        chg[l]++;
    }
    UNLOCK();
}

int tn_kinds(int e) { return e >= 0 && e < NENG ? kinds_of((uint32_t)e) : 0; }
const char *tn_kind_name(int e, int k) { return e >= 0 && e < NENG && k >= 0 && k < kinds_of((uint32_t)e) ? kind_name((uint32_t)e, k) : ""; }
int tn_kind_hidden(int e, int k) { return e == ENG_FM && k >= 0 && k < FF_N && fm_retired(k); }
int tn_kind(uint32_t l)
{
    int k;
    if (!strip_ok(l))
        return -1;
    LOCK();
    k = (int)cur_kind(l);
    UNLOCK();
    return k;
}

/* ui.c's new_sound_of, for strip l, without the screen */
int tn_new_sound(uint32_t l, int kind)
{
    int ok;
    uint32_t e;
    if (!strip_ok(l))
        return 0;
    LOCK();
    e = ui.engine[l];
    if (kind >= kinds_of(e) || (kind >= 0 && tn_kind_hidden((int)e, kind)))
        kind = -1;
    new_kind = kind;
    ok = e == ENG_FM      ? new_fm(l, next_seed(), ui.path[l])
         : e == ENG_ANIMA ? new_anima(l, next_seed(), ui.path[l])
         : e == ENG_CAL   ? new_cal(l, next_seed(), ui.path[l])
         : e == ENG_RUS   ? new_rus(l, next_seed(), ui.path[l])
         : e == ENG_DRUID ? new_druid(l, next_seed(), ui.path[l])
         : e == ENG_BAY   ? new_bay(l, next_seed(), ui.path[l])
         : e == ENG_OB    ? new_ob(l, next_seed(), ui.path[l])
                          : new_hive(l, next_seed(), ui.path[l]);
    new_kind = -1;
    if (ok) {                                    /* a new sound under the strip's settings: its macros and own
                                                  * envelope as they were (the FM-1 clears them); the matrix too,
                                                  * once set by hand -- else the sound's own, or none, as HOME's */
        mac_apply(l);
        if (!tn_mod_own[l])
            mod_draw(l, e, (uint32_t)cur_kind(l), cur_seed(l), ui.path[l]);
        chg[l]++;
    }
    UNLOCK();
    return ok;
}

const char *tn_macro_name(uint32_t l, int j)
{
    const char *s;
    if (!strip_ok(l) || j < 0 || j >= (int)NMAC)
        return "";
    LOCK();
    s = mac_name(l, (uint32_t)j);
    UNLOCK();
    return s;
}

void tn_mod_random(uint32_t l)
{
    if (!strip_ok(l))
        return;
    LOCK();
    mod_random(l, next_seed());
    tn_mod_own[l] = 1;
    chg[l]++;
    UNLOCK();
}

/* RST: every setting of the strip's to zero but its level: the macros (the sound as drawn), pan, filter, grains,
 * crush, drive and the sends; the sound's own envelope; the matrix cleared and the LFOs at their defaults (kept clear
 * by new sounds). The sound, level, channel, octave, path and mute as they are */
void tn_strip_reset(uint32_t l)
{
    uint32_t e, k;
    if (!strip_ok(l))
        return;
    LOCK();
    e = ui.engine[l];
    memset(ui.mac[l][e], 0, NMAC);
    ui.env_on[l][e] = 0;
    ui.pan[l] = 0;
    ui.flt[l] = ui.gr[l] = ui.cr[l] = 0;
    ui.dist[l] = 0;
    ui.send[l] = ui.dsend[l] = 0;
    memset(&lay_mod[l], 0, sizeof lay_mod[l]);
    for (k = 0; k < 2u; k++)
        lay_mod[l].lfo[k].rate = 50;             /* (P_INFO's defaults: SINE, FREE, no fade) */
    tn_mod_own[l] = 1;
    mac_apply(l);
    level_pan_apply(l);
    chg[l]++;
    UNLOCK();
}

/* ------------------------------------------------------------ parameters --- */
static tn_param_info_t P_INFO[TN_P_N] = {   /* (declared above, for the CCs) */
    [TN_P_LEVEL] = {0, LEVEL_MAX, LEVEL_UNITY, "LEVEL"},
    [TN_P_PAN] = {-PAN_MAX, PAN_MAX, 0, "PAN"},
    [TN_P_FILTER] = {-FLT_MAX, FLT_MAX, 0, "FILTER"},
    [TN_P_GRAIN] = {-FLT_MAX, FLT_MAX, 0, "GRAINS"},
    [TN_P_CRUSH] = {-FLT_MAX, FLT_MAX, 0, "CRUSH"},
    [TN_P_DRIVE] = {0, 100, 0, "DRIVE"},
    [TN_P_REVERB] = {0, 100, SEND_DEF, "REVERB"},
    [TN_P_DELAY] = {0, 100, 0, "DELAY"},
    [TN_P_MACRO1] = {-MAC_MAX, MAC_MAX, 0, "MACRO 1"},
    [TN_P_MACRO2] = {-MAC_MAX, MAC_MAX, 0, "MACRO 2"},
    [TN_P_MACRO3] = {-MAC_MAX, MAC_MAX, 0, "MACRO 3"},
    [TN_P_MACRO4] = {-MAC_MAX, MAC_MAX, 0, "MACRO 4"},
    [TN_P_ATTACK] = {0, 100, 0, "ATTACK"},
    [TN_P_DECAY] = {0, 100, 0, "DECAY"},
    [TN_P_SUSTAIN] = {0, 100, 100, "SUSTAIN"},
    [TN_P_RELEASE] = {0, 100, 0, "RELEASE"},
    [TN_P_ENV_OWN] = {0, 1, 0, "OWN ENVELOPE"},
    [TN_P_OCTAVE] = {-3, 3, 0, "OCTAVE"},
    [TN_P_CHANNEL] = {0, TN_KEYS, 1, "MIDI CHANNEL"},
    [TN_P_PATH] = {0, PATH_N - 1, PATH_OPEN, "PATH"},
    [TN_P_LFO1_SHAPE] = {0, MS_N - 1, 0, "LFO 1 SHAPE"},
    [TN_P_LFO1_RATE] = {0, 100, 50, "LFO 1 RATE"},
    [TN_P_LFO1_MODE] = {0, MM_N - 1, 0, "LFO 1 MODE"},
    [TN_P_LFO1_FADE] = {0, 100, 0, "LFO 1 FADE"},
    [TN_P_LFO2_SHAPE] = {0, MS_N - 1, 0, "LFO 2 SHAPE"},
    [TN_P_LFO2_RATE] = {0, 100, 50, "LFO 2 RATE"},
    [TN_P_LFO2_MODE] = {0, MM_N - 1, 0, "LFO 2 MODE"},
    [TN_P_LFO2_FADE] = {0, 100, 0, "LFO 2 FADE"},
    /* (the matrix's slots: pinfo_fill) */
    [TN_P_MUTE] = {0, 1, 0, "MUTE"},
    [TN_P_HOLD] = {0, 1, 0, "HOLD"},
};
static tn_param_info_t M_INFO[TN_M_N] = {
    [TN_M_REV_SIZE] = {0, 100, 0, "SIZE"},
    [TN_M_REV_DECAY] = {0, 100, 0, "DECAY"},
    [TN_M_REV_DAMP] = {0, 100, 0, "DAMP"},
    [TN_M_REV_MIX] = {0, 100, 0, "MIX"},
    [TN_M_DLY_TIME] = {0, 100, 0, "TIME"},
    [TN_M_DLY_REPEATS] = {0, 100, 0, "REPEATS"},
    [TN_M_DLY_DAMP] = {0, 100, 0, "DAMP"},
    [TN_M_DLY_MIX] = {0, 100, 0, "MIX"},
    [TN_M_PERF_MIX] = {0, 100, 50, "PERF MIX"},
    [TN_M_PERF_ALL] = {0, 1, 0, "PERF ALL"},
    [TN_M_PERF_TRACK] = {0, 1, 1, "PERF TRACK"},
    [TN_M_PERF_MASTER] = {0, 1, 1, "PERF MASTER"},
    [TN_M_VOLUME] = {0, 100, 70, "VOLUME"},
};

/* the matrix's slots, named by number: MOD 1 FROM, MOD 1 TO, MOD 1 AMOUNT .. */
static char mod_pname[TN_MOD_SLOTS][3][16];
static pthread_once_t pinfo_once = PTHREAD_ONCE_INIT;
static void pinfo_fill(void)
{
    static const char *const W[3] = {" FROM", " TO", " AMOUNT"};
    uint32_t n, j;
    for (n = 0; n < TN_MOD_SLOTS; n++)
        for (j = 0; j < 3u; j++) {
            tn_param_info_t *in = &P_INFO[TN_P_MOD0 + 3u * n + j];
            char *b = mod_pname[n][j];
            str_cpy(b, "MOD ", 16);
            fmt_int(b + 4, (int32_t)n + 1);
            str_cpy(b + str_len(b), W[j], 16 - str_len(b));
            in->min = j == 2u ? -100 : 0;
            in->max = j == 0u ? MSRC_N - 1 : j == 1u ? MD_N - 1 : 100;
            in->def = 0;
            in->name = b;
        }
}
static void pinfo_ready(void) { pthread_once(&pinfo_once, pinfo_fill); }
_Static_assert(TN_MOD_SLOTS == NMSLOT && TN_MOD_SLOTS == (MSRC_N - 1) * MD_N, "a slot for each square of the matrix");

const tn_param_info_t *tn_param_info(int p)
{
    pinfo_ready();
    return p >= 0 && p < TN_P_N ? &P_INFO[p] : 0;
}
const tn_param_info_t *tn_master_info(int p)
{
    if (p < 0 || p >= TN_M_N)
        return 0;
    if (p < 4)
        M_INFO[p].def = RV_DEF[p];
    else if (p < 8)
        M_INFO[p].def = DL_DEF[p - 4];
    return &M_INFO[p];
}

static const char *const PATH_NAME[PATH_N] = {"OPEN", "AMBIENT", "EXPERIMENTAL"};
const char *tn_param_value_name(int p, int32_t v)
{
    if (p == TN_P_PATH)
        return v >= 0 && v < PATH_N ? PATH_NAME[v] : 0;
    if (p == TN_P_LFO1_SHAPE || p == TN_P_LFO2_SHAPE)
        return v >= 0 && v < MS_N ? MS_NAME[v] : 0;
    if (p == TN_P_LFO1_MODE || p == TN_P_LFO2_MODE)
        return v >= 0 && v < MM_N ? MM_NAME[v] : 0;
    if (p >= TN_P_MOD0 && p < TN_P_MUTE && (p - TN_P_MOD0) % 3 == 0)
        return v >= 0 && v < MSRC_N ? MSRC_NAME[v] : 0;
    if (p >= TN_P_MOD0 && p < TN_P_MUTE && (p - TN_P_MOD0) % 3 == 1)
        return v >= MD_MAC1 + 4 && v < MD_N ? MD_NAME[v] : 0;   /* (the macros: tn_mod_dst_name) */
    return 0;
}
const char *tn_mod_dst_name(uint32_t l, int32_t v)
{
    if (v < 0 || v >= MD_N)
        return "";
    if (v <= MD_MAC4)
        return tn_macro_name(l, v - MD_MAC1);
    return MD_NAME[v];
}

static int32_t env_get(uint32_t l, uint32_t j)     /* the envelope as the page shows it: the strip's, or the sound's */
{
    uint32_t e = ui.engine[l];
    int8_t v[4];
    if (ui.env_on[l][e])
        return ui.env[l][e][j];
    env_native(l, v);
    return v[j];
}

static int32_t get_locked(uint32_t l, int p)   /* (the control lock held) */
{
    int32_t v = 0;
    uint32_t e = ui.engine[l];
    switch (p) {
    case TN_P_LEVEL: v = ui.level[l]; break;
    case TN_P_PAN: v = ui.pan[l]; break;
    case TN_P_FILTER: v = ui.flt[l]; break;
    case TN_P_GRAIN: v = ui.gr[l]; break;
    case TN_P_CRUSH: v = ui.cr[l]; break;
    case TN_P_DRIVE: v = ui.dist[l]; break;
    case TN_P_REVERB: v = ui.send[l]; break;
    case TN_P_DELAY: v = ui.dsend[l]; break;
    case TN_P_MACRO1: case TN_P_MACRO2: case TN_P_MACRO3: case TN_P_MACRO4:
        v = ui.mac[l][e][p - TN_P_MACRO1];
        break;
    case TN_P_ATTACK: case TN_P_DECAY: case TN_P_SUSTAIN: case TN_P_RELEASE:
        v = env_get(l, (uint32_t)(p - TN_P_ATTACK));
        break;
    case TN_P_ENV_OWN: v = ui.env_on[l][e]; break;
    case TN_P_OCTAVE: v = ui.oct[l]; break;
    case TN_P_CHANNEL: v = tn_ch[l]; break;
    case TN_P_PATH: v = ui.path[l]; break;
    case TN_P_MUTE: v = tn_mute[l]; break;
    case TN_P_HOLD: v = tn_hold[l]; break;
    default:
        if (p <= TN_P_LFO2_FADE) {
            const mlfo_t *f = &lay_mod[l].lfo[(p - TN_P_LFO1_SHAPE) / 4];
            int j = (p - TN_P_LFO1_SHAPE) % 4;
            v = j == 0 ? f->shape : j == 1 ? f->rate : j == 2 ? f->mode : f->fade;
        } else {
            const mslot_t *q = &lay_mod[l].s[(p - TN_P_MOD0) / 3];
            int j = (p - TN_P_MOD0) % 3;
            v = j == 0 ? q->src : j == 1 ? q->dst : q->amt;
        }
    }
    return v;
}

int32_t tn_get(uint32_t l, int p)
{
    int32_t v;
    if (!strip_ok(l) || p < 0 || p >= TN_P_N)
        return 0;
    LOCK();
    v = get_locked(l, p);
    UNLOCK();
    return v;
}

int tn_get_all(uint32_t l, int32_t *out, int n)
{
    int p;
    if (!strip_ok(l) || !out || n <= 0)
        return 0;
    if (n > TN_P_N)
        n = TN_P_N;
    LOCK();
    for (p = 0; p < n; p++)
        out[p] = get_locked(l, p);
    UNLOCK();
    return n;
}

void tn_set(uint32_t l, int p, int32_t v)
{
    if (!strip_ok(l) || p < 0 || p >= TN_P_N)
        return;
    LOCK();
    set_locked(l, p, v);
    UNLOCK();
}

static void set_locked(uint32_t l, int p, int32_t v)   /* (the control lock held) */
{
    uint32_t e;
    v = clampi(v, P_INFO[p].min, P_INFO[p].max);
    e = ui.engine[l];
    switch (p) {
    case TN_P_LEVEL: ui.level[l] = (int8_t)v; break;
    case TN_P_PAN: ui.pan[l] = (int8_t)v; break;
    case TN_P_FILTER: ui.flt[l] = (int8_t)v; break;
    case TN_P_GRAIN: ui.gr[l] = (int8_t)v; break;
    case TN_P_CRUSH: ui.cr[l] = (int8_t)v; break;
    case TN_P_DRIVE: ui.dist[l] = (int8_t)v; break;
    case TN_P_REVERB: ui.send[l] = (int8_t)v; break;
    case TN_P_DELAY: ui.dsend[l] = (int8_t)v; break;
    case TN_P_MACRO1: case TN_P_MACRO2: case TN_P_MACRO3: case TN_P_MACRO4:
        ui.mac[l][e][p - TN_P_MACRO1] = (int8_t)v;
        mac_apply(l);
        break;
    case TN_P_ATTACK: case TN_P_DECAY: case TN_P_SUSTAIN: case TN_P_RELEASE:
        if (!ui.env_on[l][e]) {                  /* (the first change takes it from the sound's own: as the page) */
            int8_t nat[4];
            env_native(l, nat);
            memcpy(ui.env[l][e], nat, 4);
            ui.env_on[l][e] = 1;
        }
        ui.env[l][e][p - TN_P_ATTACK] = (int8_t)v;
        mac_apply(l);
        break;
    case TN_P_ENV_OWN:
        if (v && !ui.env_on[l][e]) {
            int8_t nat[4];
            env_native(l, nat);
            memcpy(ui.env[l][e], nat, 4);
        }
        ui.env_on[l][e] = (uint8_t)v;
        mac_apply(l);
        break;
    case TN_P_OCTAVE: ui.oct[l] = (int8_t)v; break;   /* (from the next note) */
    case TN_P_CHANNEL:
        pthread_mutex_lock(&midi_lock);
        strip_notes_off_held(l);
        tn_ch[l] = (uint8_t)v;
        pthread_mutex_unlock(&midi_lock);
        break;
    case TN_P_PATH: ui.path[l] = (uint8_t)v; break;
    case TN_P_MUTE: tn_mute[l] = (uint8_t)v; break;
    case TN_P_HOLD:
        pthread_mutex_lock(&midi_lock);
        tn_hold[l] = (uint8_t)v;
        if (!v) {                                /* (off: the notes it kept go) */
            uint32_t n;
            for (n = 0; n < 128u; n++)
                if (tn_sus[l][n]) {
                    tn_sus[l][n] = 0;
                    if (tn_held[l][n]) {
                        note_release(l, tn_held[l][n] - 1u);
                        tn_held[l][n] = 0;
                    }
                }
        }
        pthread_mutex_unlock(&midi_lock);
        break;
    default:                                     /* (the LFOs and the matrix: set by hand from now on) */
        tn_mod_own[l] = 1;
        if (p <= TN_P_LFO2_FADE) {
            mlfo_t *f = &lay_mod[l].lfo[(p - TN_P_LFO1_SHAPE) / 4];
            int j = (p - TN_P_LFO1_SHAPE) % 4;
            if (j == 0) f->shape = (uint8_t)v;
            else if (j == 1) f->rate = (uint8_t)v;
            else if (j == 2) f->mode = (uint8_t)v;
            else f->fade = (uint8_t)v;
        } else {
            mslot_t *q = &lay_mod[l].s[(p - TN_P_MOD0) / 3];
            int j = (p - TN_P_MOD0) % 3;
            if (j == 0) q->src = (uint8_t)v;
            else if (j == 1) q->dst = (uint8_t)v;
            else q->amt = (int8_t)v;
        }
    }
    if (p <= TN_P_DELAY)
        level_pan_apply(l);
    chg[l]++;
}

int32_t tn_master_get(int p)
{
    int32_t v;
    if (p < 0 || p >= TN_M_N)
        return 0;
    LOCK();
    v = p < 4 ? ui.rvp[p] : p < 8 ? ui.dlp[p - 4] : p < TN_M_VOLUME ? pf.set[p - TN_M_PERF_MIX] : tn_vol;
    UNLOCK();
    return v;
}

void tn_master_set(int p, int32_t v)
{
    if (p < 0 || p >= TN_M_N)
        return;
    v = clampi(v, M_INFO[p].min, M_INFO[p].max);
    LOCK();
    if (p < 4) {
        ui.rvp[p] = (int8_t)v;
        rv_apply();
    } else if (p < 8) {
        ui.dlp[p - 4] = (int8_t)v;
        dl_apply();
    } else if (p < TN_M_VOLUME)
        pf.set[p - TN_M_PERF_MIX] = (int8_t)v;
    else {
        tn_vol = (uint8_t)v;
        vol_apply();
    }
    mchg++;
    UNLOCK();
}

void tn_perf(uint32_t l, int down)
{
    if (!strip_ok(l))
        return;
    LOCK();
    if (down)
        pf_on(l, next_seed());
    else if (pf.held) {
        pf.held = 0;
        pf.at = fm1_ms;
    }
    pf_tick();
    UNLOCK();
}

void tn_tick(void)
{
    if (!inited)
        return;
    LOCK();
    pf_tick();
    UNLOCK();
}

/* ----------------------------------------------------------------- shown --- */
int32_t tn_meter(uint32_t l) { return strip_ok(l) ? lay[l].meter : 0; }
int tn_sounding(uint32_t l)
{
    int s;
    if (!strip_ok(l))
        return 0;
    LOCK();
    s = layer_sounding(l);
    UNLOCK();
    return s;
}
int32_t tn_load(void) { return load_q8 / 256; }
int32_t tn_load_peak(void) { return peak_q8 / 256; }
int tn_voices(void) { return NVOICE; }

/* ----------------------------------------------------------------- state --- */
#define TN_MAGIC 0x32534E54u     /* "TNS2": the matrix with a slot for every square */
#define TN_MAGIC_V1 0x31534E54u  /* "TNS1": four slots (loaded, the rest of the slots empty) */
typedef struct {
    uint32_t seed, word;
    uint8_t kind, pad[3];
} tn_snd_t;
#define TN_STRIP_FIELDS(MOD)                                                                                           \
    uint8_t engine, path, chan, mute;   /* (mute: was padding, 0 in older states) */                                  \
    int8_t oct, level, pan, flt, gr, cr, dist, send, dsend;                                                            \
    uint8_t mod_own, pad2[2];           /* (mod_own: was padding, 0 in older states: the matrix as drawn) */          \
    int8_t mac[NENG][NMAC];                                                                                            \
    int8_t env[NENG][4];                                                                                               \
    uint8_t env_on[NENG];                                                                                              \
    MOD mod;                                                                                                           \
    tn_snd_t snd[NENG];
typedef struct {
    mlfo_t lfo[2];
    mslot_t s[4];
} mod_v1_t;                              /* (the matrix as TNS1 / TSP1 kept it) */
typedef struct { TN_STRIP_FIELDS(mod_t) } tn_strip_t;
typedef struct { TN_STRIP_FIELDS(mod_v1_t) } tn_strip_v1_t;
#define TN_STATE_FIELDS(STRIP)                                                                                         \
    uint32_t magic, size;                                                                                              \
    uint8_t strips, engines, vol, pad;                                                                                 \
    int8_t rvp[4], dlp[4], pf[4];                                                                                      \
    STRIP s[NLAYER];
typedef struct { TN_STATE_FIELDS(tn_strip_t) } tn_state_t;
typedef struct { TN_STATE_FIELDS(tn_strip_v1_t) } tn_state_v1_t;

/* a TNS1 / TSP1 strip as a TNS2 / TSP2 one: the same, its four slots the first of the matrix */
static void strip_from_v1(const tn_strip_v1_t *o, tn_strip_t *s)
{
    memset(s, 0, sizeof *s);
    memcpy(s, o, offsetof(tn_strip_v1_t, mod));
    memcpy(s->mod.lfo, o->mod.lfo, sizeof s->mod.lfo);
    memcpy(s->mod.s, o->mod.s, sizeof o->mod.s);
    memcpy(s->snd, o->snd, sizeof s->snd);
}
_Static_assert(offsetof(tn_strip_v1_t, mod) == offsetof(tn_strip_t, mod), "the strip's record as before up to the matrix");

/* a strip into its record (the control lock held) */
static void strip_rec(uint32_t l, tn_strip_t *s)
{
    uint32_t e;
    s->engine = ui.engine[l];
    s->path = ui.path[l];
    s->chan = tn_ch[l];
    s->mute = tn_mute[l];
    s->oct = ui.oct[l];
    s->level = ui.level[l];
    s->pan = ui.pan[l];
    s->flt = ui.flt[l];
    s->gr = ui.gr[l];
    s->cr = ui.cr[l];
    s->dist = ui.dist[l];
    s->send = ui.send[l];
    s->dsend = ui.dsend[l];
    s->mod_own = tn_mod_own[l];
    memcpy(s->mac, ui.mac[l], sizeof s->mac);
    memcpy(s->env, ui.env[l], sizeof s->env);
    memcpy(s->env_on, ui.env_on[l], sizeof s->env_on);
    s->mod = lay_mod[l];
    for (e = 0; e < NENG; e++)
        sound_rec(l, e, &s->snd[e].seed, &s->snd[e].word, &s->snd[e].kind);
}

/* a record onto strip l (the control lock held; its notes already off). routing: its MIDI channel and mute too (a
 * whole state); else the strip keeps its own (a patch of one strip) */
static void strip_put(uint32_t l, const tn_strip_t *s, const ses_head_t *h, int routing)
{
    uint32_t e;
    for (e = 0; e < NENG; e++)
        sound_from_seed(l, e, s->snd[e].seed, ses_c2_path(h, s->snd[e].word), ses_c2_gen(h, s->snd[e].word),
                        ses_c2_level(h, s->snd[e].word), (int32_t)s->snd[e].kind);
    ui.engine[l] = s->engine < NENG ? s->engine : 0;
    ui.path[l] = s->path < PATH_N ? s->path : PATH_OPEN;
    if (routing) {
        tn_ch[l] = s->chan <= TN_KEYS ? s->chan : 0;
        tn_mute[l] = s->mute ? 1u : 0u;
    }
    ui.oct[l] = (int8_t)clampi(s->oct, -3, 3);
    ui.level[l] = (int8_t)clampi(s->level, 0, LEVEL_MAX);
    ui.pan[l] = (int8_t)clampi(s->pan, -PAN_MAX, PAN_MAX);
    ui.flt[l] = (int8_t)clampi(s->flt, -FLT_MAX, FLT_MAX);
    ui.gr[l] = (int8_t)clampi(s->gr, -FLT_MAX, FLT_MAX);
    ui.cr[l] = (int8_t)clampi(s->cr, -FLT_MAX, FLT_MAX);
    ui.dist[l] = (int8_t)clampi(s->dist, 0, 100);
    ui.send[l] = (int8_t)clampi(s->send, 0, 100);
    ui.dsend[l] = (int8_t)clampi(s->dsend, 0, 100);
    memcpy(ui.mac[l], s->mac, sizeof s->mac);
    memcpy(ui.env[l], s->env, sizeof s->env);
    memcpy(ui.env_on[l], s->env_on, sizeof s->env_on);
    lay_mod[l] = s->mod;
    tn_mod_own[l] = s->mod_own ? 1u : 0u;
    snd_ready(l, ui.engine[l]);
    ev_post(EV_ENGINE, l, 0, ui.engine[l]);
    mac_apply(l);
    level_pan_apply(l);
}

size_t tn_state_size(void) { return sizeof(tn_state_t); }

size_t tn_state_save(uint8_t *buf, size_t cap)
{
    tn_state_t *st;
    uint32_t l;
    if (!inited || !buf || cap < sizeof *st)
        return 0;
    st = calloc(1, sizeof *st);
    if (!st)
        return 0;
    LOCK();
    st->magic = TN_MAGIC;
    st->size = sizeof *st;
    st->strips = NLAYER;
    st->engines = NENG;
    st->vol = tn_vol;
    memcpy(st->rvp, ui.rvp, 4);
    memcpy(st->dlp, ui.dlp, 4);
    memcpy(st->pf, pf.set, 4);
    for (l = 0; l < NLAYER; l++)
        strip_rec(l, &st->s[l]);
    UNLOCK();
    memcpy(buf, st, sizeof *st);
    free(st);
    return sizeof(tn_state_t);
}

int tn_state_load(const uint8_t *buf, size_t len)
{
    tn_state_t *st;
    ses_head_t h;
    uint32_t l, magic = 0;
    if (!inited || !buf || len < 8u)
        return 0;
    memcpy(&magic, buf, 4);
    st = malloc(sizeof *st);
    if (!st)
        return 0;
    if (magic == TN_MAGIC_V1) {                  /* (an older state: its four slots the matrix's first) */
        tn_state_v1_t *o = malloc(sizeof *o);
        if (!o || len < sizeof *o) {
            free(o);
            free(st);
            return 0;
        }
        memcpy(o, buf, sizeof *o);
        memcpy(st, o, offsetof(tn_state_v1_t, s));
        st->size = sizeof *st;
        if (o->size == sizeof *o && o->strips == NLAYER)
            for (l = 0; l < NLAYER; l++)
                strip_from_v1(&o->s[l], &st->s[l]);
        else
            st->size = 0;                        /* (refused below) */
        st->magic = TN_MAGIC;
        free(o);
    } else if (len >= sizeof *st)
        memcpy(st, buf, sizeof *st);
    else
        st->magic = 0;
    if (st->magic != TN_MAGIC || st->size != sizeof *st || st->strips != NLAYER || st->engines != NENG) {
        free(st);
        return 0;
    }
    memset(&h, 0, sizeof h);
    h.format = SES_FORMAT;
    LOCK();
    for (l = 0; l < NLAYER; l++)
        strip_notes_off(l);
    for (l = 0; l < NLAYER; l++)
        strip_put(l, &st->s[l], &h, 1);
    mod_check();
    memcpy(ui.rvp, st->rvp, 4);
    memcpy(ui.dlp, st->dlp, 4);
    memcpy(pf.set, st->pf, 4);
    pf_check();
    rv_apply();
    dl_apply();
    tn_vol = (uint8_t)clampi(st->vol, 0, 100);
    vol_apply();
    for (l = 0; l < NLAYER; l++)
        chg[l]++;
    mchg++;
    UNLOCK();
    free(st);
    return 1;
}

/* ---- one strip as a patch ---- */
#define TN_PATCH_MAGIC 0x32505354u   /* "TSP2" */
#define TN_PATCH_MAGIC_V1 0x31505354u   /* "TSP1": four slots */
typedef struct {
    uint32_t magic, size;
    uint8_t engines, pad[3];
    tn_strip_t s;
} tn_patch_t;
typedef struct {
    uint32_t magic, size;
    uint8_t engines, pad[3];
    tn_strip_v1_t s;
} tn_patch_v1_t;

size_t tn_strip_patch_size(void) { return sizeof(tn_patch_t); }

size_t tn_strip_patch_save(uint32_t l, uint8_t *buf, size_t cap)
{
    tn_patch_t pt;
    if (!strip_ok(l) || !buf || cap < sizeof pt)
        return 0;
    memset(&pt, 0, sizeof pt);
    pt.magic = TN_PATCH_MAGIC;
    pt.size = sizeof pt;
    pt.engines = NENG;
    LOCK();
    strip_rec(l, &pt.s);
    UNLOCK();
    memcpy(buf, &pt, sizeof pt);
    return sizeof pt;
}

int tn_strip_patch_load(uint32_t l, const uint8_t *buf, size_t len)
{
    tn_patch_t pt;
    ses_head_t h;
    uint32_t magic = 0;
    if (!strip_ok(l) || !buf || len < 8u)
        return 0;
    memcpy(&magic, buf, 4);
    if (magic == TN_PATCH_MAGIC_V1) {           /* (an older patch: its four slots the matrix's first) */
        tn_patch_v1_t o;
        if (len < sizeof o)
            return 0;
        memcpy(&o, buf, sizeof o);
        if (o.size != sizeof o || o.engines != NENG)
            return 0;
        memset(&pt, 0, sizeof pt);
        pt.magic = TN_PATCH_MAGIC;
        pt.size = sizeof pt;
        pt.engines = o.engines;
        strip_from_v1(&o.s, &pt.s);
    } else if (len >= sizeof pt)
        memcpy(&pt, buf, sizeof pt);
    else
        return 0;
    if (pt.magic != TN_PATCH_MAGIC || pt.size != sizeof pt || pt.engines != NENG)
        return 0;
    memset(&h, 0, sizeof h);
    h.format = SES_FORMAT;
    LOCK();
    strip_notes_off(l);
    strip_put(l, &pt.s, &h, 0);
    mod_check();
    chg[l]++;
    UNLOCK();
    return 1;
}
