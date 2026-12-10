/* SPDX-License-Identifier: GPL-3.0-only
 * TONITOR core (firmware/port), tried on the computer through its public interface only -- as the app will use it.
 *
 *   tn_cli check [DIR]           every kind of every engine drawn, played and heard; the parameters, the MIDI
 *                                routing, the octaves and the state checked; exits 1 on a failure. DIR: a WAV of
 *                                each engine's kinds in turn
 *   tn_cli midi IN.mid OUT.wav   a standard MIDI file played through the eight strips (channel n: strip n)
 *   tn_cli load                  the render's cost with every voice sounding
 *   tn_cli threads [SECS]        an audio thread in real time, the control calls from another (build it with
 *                                -fsanitize=thread too)
 *
 * Build: tests/run_tests.sh, or
 *   clang -O2 -Ifirmware/src -Ifirmware/port -Ifirmware/port/gen firmware/port/tonitor_core.c tests/port/tn_cli.c -lm -lpthread */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include "tonitor_core.h"

static const char *const ENG[TN_ENGINES] = {"FM", "ANIMA", "CALIGULA", "RUSSOLO", "DRUID", "BAYAREA", "HIVE", "OBRADOR"};
static int fails;
#define FAIL(...) do { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } while (0)

/* ------------------------------------------------------------------ WAV --- */
static float *wav;
static size_t wav_n, wav_cap;
static void wav_add(const float *x, size_t n)
{
    if (wav_n + n > wav_cap) {
        wav_cap = (wav_n + n) * 2;
        wav = realloc(wav, wav_cap * sizeof *wav);
    }
    memcpy(wav + wav_n, x, n * sizeof *x);
    wav_n += n;
}
static void wav_write(const char *path)
{
    FILE *f = fopen(path, "wb");
    uint32_t bytes = (uint32_t)wav_n * 2u, v;
    uint16_t s;
    size_t i;
    if (!f) {
        perror(path);
        exit(2);
    }
#define W32(x) (v = (x), fwrite(&v, 4, 1, f))
#define W16(x) (s = (uint16_t)(x), fwrite(&s, 2, 1, f))
    fwrite("RIFF", 1, 4, f);
    W32(36u + bytes);
    fwrite("WAVEfmt ", 1, 8, f);
    W32(16u);
    W16(1);
    W16(2);
    W32(TN_RATE);
    W32(TN_RATE * 4u);
    W16(4);
    W16(16);
    fwrite("data", 1, 4, f);
    W32(bytes);
    for (i = 0; i < wav_n; i++) {
        float x = wav[i] * 32767.0f;
        int16_t q = (int16_t)(x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : (int)lrintf(x));
        fwrite(&q, 2, 1, f);
    }
    fclose(f);
    wav_n = 0;
}

/* ---------------------------------------------------------------- audio --- */
typedef struct {
    double peak, sum2;
    size_t n, bad;
} stats_t;
static void run(double secs, stats_t *st, int keep)
{
    float buf[2 * 300];
    size_t frames = (size_t)(secs * TN_RATE);
    while (frames) {
        uint32_t n = frames > 300 ? 300u : (uint32_t)frames, i;   /* (an odd size: the block adapter tried) */
        tn_render(buf, n);
        for (i = 0; i < 2u * n && st; i++) {
            double a = fabs(buf[i]);
            if (!isfinite(buf[i]) || a > 1.0001)
                st->bad++;
            if (a > st->peak)
                st->peak = a;
            st->sum2 += (double)buf[i] * buf[i];
        }
        if (st)
            st->n += 2u * n;
        if (keep)
            wav_add(buf, 2u * n);
        frames -= n;
    }
}
static void midi3(uint8_t a, uint8_t b, uint8_t c)
{
    uint8_t m[3] = {a, b, c};
    tn_midi(m, 3);
}
static double dbfs(double x) { return x > 0 ? 20.0 * log10(x) : -999.0; }

/* ---------------------------------------------------------------- check --- */
static void check_kinds(const char *dir)
{
    int e, k, s;
    char path[512];
    for (e = 0; e < TN_ENGINES; e++) {
        int silent = 0;
        tn_set_engine((uint32_t)e, e);           /* (strip e is engine e from the start; set it anyway) */
        for (k = 0; k < tn_kinds(e); k++) {
            if (tn_kind_hidden(e, k))
                continue;
            for (s = 0; s < 2; s++) {            /* two draws of each kind */
                stats_t st = {0};
                int got;
                if (!tn_new_sound((uint32_t)e, k)) {
                    FAIL("%s %s: no new sound", ENG[e], tn_kind_name(e, k));
                    continue;
                }
                got = tn_kind((uint32_t)e);
                if (got != k)
                    FAIL("%s: asked for %s, drew %s", ENG[e], tn_kind_name(e, k), tn_kind_name(e, got));
                midi3((uint8_t)(0x90 | e), 48 + 7 * s, 100);
                run(1.5, &st, dir != 0);
                midi3((uint8_t)(0x80 | e), 48 + 7 * s, 0);
                run(1.0, &st, dir != 0);
                tn_all_notes_off();
                run(1.5, 0, 0);                  /* (its tail out of the way of the next) */
                if (st.bad)
                    FAIL("%s %s: %zu samples not finite or over full scale", ENG[e], tn_kind_name(e, k), st.bad);
                if (st.peak < 1e-3)
                    silent++, printf("  (quiet: %s %s, draw %d, peak %.1f dBFS)\n", ENG[e], tn_kind_name(e, k), s + 1,
                                     dbfs(st.peak));
            }
        }
        if (silent > 2)
            FAIL("%s: %d draws silent", ENG[e], silent);
        printf("%-9s %2d kinds ok\n", ENG[e], tn_kinds(e));
        if (dir) {
            snprintf(path, sizeof path, "%s/port-%s.wav", dir, ENG[e]);
            wav_write(path);
        }
    }
}

/* a note on channel 2 raises strip 2's level and no other's (some kinds' tails ring on for many seconds: the levels
 * are compared, before and after) */
static void check_routing(void)
{
    int32_t m0[TN_STRIPS];
    uint32_t l;
    run(3.0, 0, 0);
    for (l = 0; l < TN_STRIPS; l++)
        m0[l] = tn_meter(l);
    midi3(0x91, 60, 100);                        /* channel 2: strip 2 only */
    run(0.4, 0, 0);
    for (l = 0; l < TN_STRIPS; l++) {
        int rose = tn_meter(l) > m0[l] + 300;
        if (rose != (l == 1))
            FAIL("channel 2: strip %u level %d, was %d", l + 1, tn_meter(l), m0[l]);
    }
    midi3(0x81, 60, 0);
    tn_set(1, TN_P_CHANNEL, 0);                  /* off: nothing */
    run(3.0, 0, 0);
    m0[1] = tn_meter(1);
    midi3(0x91, 60, 100);
    run(0.4, 0, 0);
    if (tn_meter(1) > m0[1] + 300)
        FAIL("strip 2 sounds with its channel off");
    midi3(0x81, 60, 0);
    tn_set(1, TN_P_CHANNEL, 2);
    {   /* muted: strip 2 plays but nothing of it is heard (the whole mix silent, its sends too) */
        stats_t st = {0};
        tn_set(1, TN_P_MUTE, 1);
        run(6.0, 0, 0);
        midi3(0x91, 60, 100);
        run(0.4, &st, 0);
        midi3(0x81, 60, 0);
        if (tn_meter(1) > 50 || st.peak > 1e-4)
            FAIL("muted strip 2: level %d, mix peak %.5f", tn_meter(1), st.peak);
        tn_set(1, TN_P_MUTE, 0);
        midi3(0x91, 60, 100);
        run(0.4, 0, 0);
        midi3(0x81, 60, 0);
        if (tn_meter(1) < 300)
            FAIL("strip 2 silent after unmute: level %d", tn_meter(1));
    }
    printf("routing ok (and mute)\n");
}

static void check_octave(void)
{
    /* FM's HOLLOW (odd harmonics, a steady pipe) an octave up crosses zero about twice as often */
    float buf[2 * 8820];
    int z[2], o, i, k;
    for (k = 0; k < tn_kinds(0) && strcmp(tn_kind_name(0, k), "HOLLOW"); k++)
        ;
    tn_new_sound(0, k);
    tn_set(0, TN_P_RELEASE, 0);
    for (o = 0; o < 2; o++) {
        tn_set(0, TN_P_OCTAVE, o);
        run(2.0, 0, 0);
        midi3(0x90, 45, 110);
        run(0.3, 0, 0);
        tn_render(buf, 8820);
        midi3(0x80, 45, 0);
        for (z[o] = 0, i = 2; i < 2 * 8820; i += 2)
            z[o] += (buf[i] >= 0) != (buf[i - 2] >= 0);
    }
    tn_set(0, TN_P_OCTAVE, 0);
    tn_set(0, TN_P_ENV_OWN, 0);
    if (z[1] < z[0] * 3 / 2)
        FAIL("octave: crossings %d at 0, %d at +1", z[0], z[1]);
    else
        printf("octave ok (crossings %d -> %d)\n", z[0], z[1]);
}

static void check_params(void)
{
    int p;
    for (p = 0; p < TN_P_N; p++) {
        const tn_param_info_t *in = tn_param_info(p);
        int32_t was = tn_get(2, p), want = in->max, got;
        if (p == TN_P_CHANNEL)
            continue;
        tn_set(2, p, want);
        got = tn_get(2, p);
        if (got != want)
            FAIL("param %s: set %d, read %d", in->name, want, got);
        tn_set(2, p, in->min - 50);              /* (clamped) */
        if (tn_get(2, p) != in->min)
            FAIL("param %s: not clamped to %d", in->name, in->min);
        tn_set(2, p, was);
    }
    for (p = 0; p < TN_M_N; p++) {
        const tn_param_info_t *in = tn_master_info(p);
        int32_t was = tn_master_get(p);
        tn_master_set(p, in->max);
        if (tn_master_get(p) != in->max)
            FAIL("master %s", in->name);
        tn_master_set(p, was);
    }
    {   /* the CCs: on strip 3's channel, its filter fully down, its level fully up, macro 2 centred */
        uint32_t c0 = tn_changes(2);
        int32_t was[3] = {tn_get(2, TN_P_FILTER), tn_get(2, TN_P_LEVEL), tn_get(2, TN_P_MACRO2)};
        midi3(0xB2, (uint8_t)tn_param_cc(TN_P_FILTER), 0);
        midi3(0xB2, (uint8_t)tn_param_cc(TN_P_LEVEL), 127);
        midi3(0xB2, (uint8_t)tn_param_cc(TN_P_MACRO2), 64);
        if (tn_get(2, TN_P_FILTER) != -64 || tn_get(2, TN_P_LEVEL) != 23 || tn_get(2, TN_P_MACRO2) != 0)
            FAIL("CCs: filter %d level %d macro 2 %d", tn_get(2, TN_P_FILTER), tn_get(2, TN_P_LEVEL), tn_get(2, TN_P_MACRO2));
        if (tn_get(3, TN_P_FILTER) == -64 && was[0] != -64)
            FAIL("CCs: strip 4 moved by channel 3");
        if (tn_changes(2) - c0 != 3u)
            FAIL("CCs: %u changes counted, not 3", tn_changes(2) - c0);
        tn_set(2, TN_P_FILTER, was[0]);
        tn_set(2, TN_P_LEVEL, was[1]);
        tn_set(2, TN_P_MACRO2, was[2]);
    }
    printf("params ok (%d strip, %d master, CCs)\n", TN_P_N, TN_M_N);
}

static void check_state(void)
{
    size_t n = tn_state_size(), m;
    uint8_t *a = malloc(n), *b = malloc(n);
    int32_t v[TN_STRIPS][TN_P_N];
    int kind[TN_STRIPS], eng[TN_STRIPS], p;
    uint32_t l;
    tn_set(0, TN_P_FILTER, -30);
    tn_set(3, TN_P_MACRO2, 40);
    tn_set(5, TN_P_ATTACK, 70);
    tn_set(6, TN_P_MOD_SRC(1), 1);
    tn_set(6, TN_P_MOD_AMT(1), -55);
    tn_set(6, TN_P_MOD_SRC(69), 3);
    tn_set(6, TN_P_MOD_DST(69), 13);
    tn_set(6, TN_P_MOD_AMT(69), 77);
    tn_set_engine(7, 1);
    tn_master_set(TN_M_DLY_TIME, 33);
    for (l = 0; l < TN_STRIPS; l++) {
        eng[l] = tn_engine(l);
        kind[l] = tn_kind(l);
        for (p = 0; p < TN_P_N; p++)
            v[l][p] = tn_get(l, p);
    }
    m = tn_state_save(a, n);
    if (m != n)
        FAIL("state: saved %zu of %zu", m, n);
    for (l = 0; l < TN_STRIPS; l++) {            /* everything elsewhere */
        tn_new_sound(l, -1);
        tn_set(l, TN_P_FILTER, 10);
        tn_set(l, TN_P_LFO1_RATE, 5);
    }
    tn_set_engine(7, 7);
    tn_master_set(TN_M_DLY_TIME, 90);
    if (!tn_state_load(a, n))
        FAIL("state: not loaded");
    for (l = 0; l < TN_STRIPS; l++) {
        if (tn_engine(l) != eng[l] || tn_kind(l) != kind[l])
            FAIL("state: strip %u engine %d kind %d, was %d %d", l + 1, tn_engine(l), tn_kind(l), eng[l], kind[l]);
        for (p = 0; p < TN_P_N; p++)
            if (tn_get(l, p) != v[l][p])
                FAIL("state: strip %u %s %d, was %d", l + 1, tn_param_info(p)->name, tn_get(l, p), v[l][p]);
    }
    if (tn_master_get(TN_M_DLY_TIME) != 33)
        FAIL("state: delay time");
    tn_state_save(b, n);                         /* the same sounds, bit for bit */
    if (memcmp(a, b, n))
        FAIL("state: saved again, not the same");
    if (tn_state_load(a, n - 1) || (a[0] ^= 1, tn_state_load(a, n)))
        FAIL("state: a broken state loaded");
    tn_set_engine(7, 7);
    free(a);
    free(b);
    printf("state ok (%zu bytes)\n", n);
}

static void check_patch(void)
{   /* strip 3's patch onto strip 6: everything strip 3 has, but strip 6 keeps its channel and mute */
    size_t n = tn_strip_patch_size();
    uint8_t *a = malloc(n);
    int p;
    int32_t ch6;
    tn_set_engine(2, 4);
    tn_new_sound(2, -1);
    tn_set(2, TN_P_MACRO3, -22);
    tn_set(2, TN_P_GRAIN, 31);
    tn_set(2, TN_P_LFO2_RATE, 9);
    tn_set(2, TN_P_MOD_SRC(0), 2);
    tn_set(2, TN_P_MOD_SRC(40), 4);
    tn_set(2, TN_P_MOD_AMT(40), -12);
    tn_set(5, TN_P_MUTE, 1);
    ch6 = tn_get(5, TN_P_CHANNEL);
    if (tn_strip_patch_save(2, a, n) != n)
        FAIL("patch: not saved");
    if (tn_strip_patch_save(2, a, n - 1))
        FAIL("patch: saved into too little room");
    if (!tn_strip_patch_load(5, a, n))
        FAIL("patch: not loaded");
    if (tn_engine(5) != tn_engine(2) || tn_kind(5) != tn_kind(2))
        FAIL("patch: strip 6 engine %d kind %d, strip 3 %d %d", tn_engine(5), tn_kind(5), tn_engine(2), tn_kind(2));
    for (p = 0; p < TN_P_N; p++) {
        if (p == TN_P_CHANNEL || p == TN_P_MUTE)
            continue;
        if (tn_get(5, p) != tn_get(2, p))
            FAIL("patch: %s %d on strip 6, %d on strip 3", tn_param_info(p)->name, tn_get(5, p), tn_get(2, p));
    }
    if (tn_get(5, TN_P_CHANNEL) != ch6 || tn_get(5, TN_P_MUTE) != 1)
        FAIL("patch: strip 6's channel or mute changed");
    if (strcmp(tn_macro_name(5, 0), tn_macro_name(2, 0)))
        FAIL("patch: macro names differ");
    a[0] ^= 1;
    if (tn_strip_patch_load(5, a, n))
        FAIL("patch: a broken patch loaded");
    tn_set(5, TN_P_MUTE, 0);
    free(a);
    printf("patch ok (%zu bytes)\n", n);
}


/* the screen's keyboard: the strip chosen plays it if it is on KEYS, no other; a key let go after another strip is
 * chosen still lets go; a strip on HOLD keeps its note while another plays; MIDI does not reach a strip on KEYS */
static void check_keys(void)
{
    int32_t m0[TN_STRIPS];
    uint32_t l;
    int32_t ch1 = tn_get(0, TN_P_CHANNEL), ch4 = tn_get(3, TN_P_CHANNEL), e4 = tn_engine(3);
    tn_set(0, TN_P_CHANNEL, TN_KEYS);
    tn_set(3, TN_P_CHANNEL, TN_KEYS);
    if (tn_get(0, TN_P_CHANNEL) != TN_KEYS)
        FAIL("keys: channel %d, not KEYS", tn_get(0, TN_P_CHANNEL));
    tn_set(0, TN_P_SUSTAIN, 100);                /* (both hold a note while it is down, and let go quickly) */
    tn_set(0, TN_P_RELEASE, 5);
    tn_set_engine(3, TN_ENG_OBRADOR);
    tn_set(3, TN_P_SUSTAIN, 100);
    tn_set(3, TN_P_RELEASE, 5);
    run(6.0, 0, 0);
    for (l = 0; l < TN_STRIPS; l++)
        m0[l] = tn_meter(l);
    tn_keys(0, 60, 100);                         /* strip 1 chosen: it alone */
    run(0.4, 0, 0);
    for (l = 0; l < TN_STRIPS; l++) {
        int rose = tn_meter(l) > m0[l] + 300;
        if (rose != (l == 0))
            FAIL("keys, strip 1 chosen: strip %u level %d, was %d", l + 1, tn_meter(l), m0[l]);
    }
    tn_keys(0, 60, 0);
    run(4.0, 0, 0);
    tn_keys(1, 60, 100);                         /* strip 2 chosen, not on KEYS: nothing */
    run(0.4, 0, 0);
    for (l = 0; l < TN_STRIPS; l++)
        if (tn_meter(l) > m0[l] + 300)
            FAIL("keys, strip 2 chosen: strip %u sounds", l + 1);
    tn_keys(1, 60, 0);
    tn_set(3, TN_P_HOLD, 1);                     /* strip 4 on HOLD: its note sounds on .. */
    tn_keys(3, 62, 100);
    tn_keys(3, 62, 0);
    tn_keys(0, 64, 100);                         /* .. while strip 1 is chosen and played; its key let go with strip 4
                                                  * chosen again still lets go */
    run(0.4, 0, 0);
    if (tn_meter(0) < m0[0] + 300)
        FAIL("keys: strip 1 silent");
    tn_keys(3, 64, 0);
    run(4.0, 0, 0);
    if (tn_meter(0) > m0[0] + 300)
        FAIL("keys: strip 1's note stuck (let go with strip 4 chosen): level %d", tn_meter(0));
    if (tn_meter(3) < m0[3] + 300)
        FAIL("keys: strip 4's held note gone (level %d)", tn_meter(3));
    tn_set(3, TN_P_HOLD, 0);
    run(4.0, 0, 0);
    if (tn_meter(3) > m0[3] + 300)
        FAIL("keys: strip 4 sounds after HOLD off (level %d)", tn_meter(3));
    m0[0] = tn_meter(0);
    midi3(0x90, 60, 100);                        /* channel 1: strip 1 is on KEYS now */
    run(0.4, 0, 0);
    midi3(0x80, 60, 0);
    if (tn_meter(0) > m0[0] + 300)
        FAIL("keys: strip 1 plays MIDI channel 1 while on KEYS");
    tn_set(0, TN_P_ENV_OWN, 0);
    tn_set(3, TN_P_ENV_OWN, 0);
    tn_set_engine(3, e4);
    tn_set(0, TN_P_CHANNEL, ch1);
    tn_set(3, TN_P_CHANNEL, ch4);
    printf("keys ok (the strip chosen alone; HOLD on another)\n");
}

/* NEW keeps the strip's settings (the matrix once set by hand); RST zeroes all but the level */
static void check_new_reset(void)
{
    static const int KEEP[] = {TN_P_LEVEL, TN_P_PAN, TN_P_FILTER, TN_P_GRAIN, TN_P_CRUSH, TN_P_DRIVE, TN_P_REVERB,
                               TN_P_DELAY, TN_P_MACRO1, TN_P_MACRO2, TN_P_MACRO3, TN_P_MACRO4, TN_P_ATTACK, TN_P_DECAY,
                               TN_P_SUSTAIN, TN_P_RELEASE, TN_P_ENV_OWN, TN_P_LFO1_RATE};
    int32_t v[TN_P_N];
    int i, p, n;
    tn_set_engine(4, TN_ENG_HIVE);
    tn_set(4, TN_P_LEVEL, 15);
    tn_set(4, TN_P_PAN, -7);
    tn_set(4, TN_P_FILTER, 20);
    tn_set(4, TN_P_GRAIN, -9);
    tn_set(4, TN_P_CRUSH, 5);
    tn_set(4, TN_P_DRIVE, 30);
    tn_set(4, TN_P_REVERB, 44);
    tn_set(4, TN_P_DELAY, 12);
    for (i = 0; i < 4; i++)
        tn_set(4, TN_P_MACRO1 + i, 10 * i - 15);
    tn_set(4, TN_P_ATTACK, 61);
    tn_set(4, TN_P_LFO1_RATE, 17);
    for (n = 0; n < TN_MOD_SLOTS; n++) {         /* every square of the matrix a route */
        tn_set(4, TN_P_MOD_SRC(n), 1 + n / 14);
        tn_set(4, TN_P_MOD_DST(n), n % 14);
        tn_set(4, TN_P_MOD_AMT(n), n - 35);
    }
    tn_get_all(4, v, TN_P_N);
    for (p = 0; p < TN_P_N; p++)
        if (v[p] != tn_get(4, p))
            FAIL("get_all: %s %d, get %d", tn_param_info(p)->name, v[p], tn_get(4, p));
    for (i = 0; i < 3; i++)
        if (!tn_new_sound(4, i ? -1 : 0))
            FAIL("new sound: none");
    for (i = 0; i < (int)(sizeof KEEP / sizeof KEEP[0]); i++)
        if (tn_get(4, KEEP[i]) != v[KEEP[i]])
            FAIL("new sound: %s %d, was %d", tn_param_info(KEEP[i])->name, tn_get(4, KEEP[i]), v[KEEP[i]]);
    for (p = TN_P_MOD0; p < TN_P_MUTE; p++)
        if (tn_get(4, p) != v[p])
            FAIL("new sound: %s %d, was %d", tn_param_info(p)->name, tn_get(4, p), v[p]);
    tn_strip_reset(4);
    for (p = 0; p < TN_P_N; p++) {
        int32_t want = p == TN_P_LEVEL ? 15 : p == TN_P_LFO1_RATE || p == TN_P_LFO2_RATE ? 50 : 0;
        if (p == TN_P_ATTACK || p == TN_P_DECAY || p == TN_P_SUSTAIN || p == TN_P_RELEASE || p == TN_P_CHANNEL ||
            p == TN_P_PATH || p == TN_P_OCTAVE)
            continue;                            /* (the envelope: the sound's own; routing as it was) */
        if (tn_get(4, p) != want)
            FAIL("reset: %s %d, not %d", tn_param_info(p)->name, tn_get(4, p), want);
    }
    for (i = 0; i < 4; i++) {                    /* .. and new sounds keep the matrix clear */
        tn_new_sound(4, -1);
        for (n = 0; n < TN_MOD_SLOTS; n++)
            if (tn_get(4, TN_P_MOD_SRC(n)))
                FAIL("reset, then a new sound: a route %d", n);
    }
    tn_set(4, TN_P_LEVEL, 20);
    tn_set_engine(4, TN_ENG_DRUID);
    printf("new sound and reset ok (%d routes)\n", TN_MOD_SLOTS);
}

/* a state and a patch saved before the matrix grew (four slots): they load, the slots the matrix's first */
static void check_old_formats(void)
{
    static const int32_t S7[] = {20, 0, 0, 0, 0, 0, 40, 0, 0, 0, 0, 0, 93, 74, 96, 90, 0, 0, 7, 0, 0, 33, 0, 0, 0, 0,
                                 0, 0, 0, 0, 0, 1, 4, -55};   /* (strip 7's parameters as tn_cli made it, MOD 2 last) */
    static const int ENG[TN_STRIPS][2] = {{0, 8}, {1, 3}, {2, 3}, {3, 15}, {4, 7}, {5, 1}, {6, 8}, {7, 7}};
    uint8_t buf[4096];
    size_t n;
    int p;
    uint32_t l;
    FILE *f = fopen("tests/port/state_v1.bin", "rb");
    if (!f) {
        FAIL("old formats: tests/port/state_v1.bin missing");
        return;
    }
    n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    if (!tn_state_load(buf, n))
        FAIL("old formats: a TNS1 state not loaded");
    for (l = 0; l < TN_STRIPS; l++)
        if (tn_engine(l) != ENG[l][0] || tn_kind(l) != ENG[l][1])
            FAIL("old formats: strip %u engine %d kind %d", l + 1, tn_engine(l), tn_kind(l));
    for (p = 0; p < (int)(sizeof S7 / sizeof S7[0]); p++)
        if (tn_get(6, p) != S7[p])
            FAIL("old formats: strip 7 %s %d, was %d", tn_param_info(p)->name, tn_get(6, p), S7[p]);
    for (p = TN_P_MOD_SRC(4); p < TN_P_MUTE; p++)
        if (tn_get(6, p))
            FAIL("old formats: %s %d", tn_param_info(p)->name, tn_get(6, p));
    if (tn_get(2, TN_P_CHANNEL) != 9 || tn_get(1, TN_P_MUTE) != 1 || tn_get(3, TN_P_MACRO2) != 40)
        FAIL("old formats: channel %d mute %d macro %d", tn_get(2, TN_P_CHANNEL), tn_get(1, TN_P_MUTE),
             tn_get(3, TN_P_MACRO2));
    f = fopen("tests/port/patch_v1.bin", "rb");
    if (!f) {
        FAIL("old formats: tests/port/patch_v1.bin missing");
        return;
    }
    n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    tn_new_sound(0, -1);
    tn_set(0, TN_P_MOD_SRC(50), 2);
    if (!tn_strip_patch_load(0, buf, n))
        FAIL("old formats: a TSP1 patch not loaded");
    if (tn_engine(0) != 6 || tn_kind(0) != 8 || tn_get(0, TN_P_MOD_AMT(1)) != -55 || tn_get(0, TN_P_MOD_SRC(50)))
        FAIL("old formats: patch: engine %d kind %d amount %d", tn_engine(0), tn_kind(0), tn_get(0, TN_P_MOD_AMT(1)));
    tn_set(1, TN_P_MUTE, 0);
    for (l = 0; l < TN_STRIPS; l++) {
        tn_set(l, TN_P_CHANNEL, (int32_t)l + 1);
        tn_set_engine(l, (int)l);
    }
    printf("old formats ok (TNS1, TSP1)\n");
}

/* HOLD: a note let go sounds on while HOLD is on; HOLD off lets it go */
static void check_hold(void)
{
    int32_t quiet;
    tn_set_engine(5, TN_ENG_OBRADOR);
    tn_set(5, TN_P_SUSTAIN, 100);
    tn_set(5, TN_P_RELEASE, 5);
    run(6.0, 0, 0);
    quiet = tn_meter(5);
    tn_set(5, TN_P_HOLD, 1);
    midi3(0x95, 57, 100);
    midi3(0x95, 64, 100);
    run(0.3, 0, 0);
    midi3(0x85, 57, 0);
    midi3(0x95, 64, 0);                          /* (a note-on at velocity 0: an off too) */
    run(3.0, 0, 0);
    if (tn_meter(5) < quiet + 300)
        FAIL("hold: strip 6 silent 3 s after its notes were let go (level %d)", tn_meter(5));
    tn_set(5, TN_P_HOLD, 0);
    run(3.0, 0, 0);
    if (tn_meter(5) > quiet + 300)
        FAIL("hold off: strip 6 still sounds (level %d)", tn_meter(5));
    tn_set(5, TN_P_HOLD, 1);                     /* ALL OFF lets held notes go too */
    midi3(0x95, 60, 100);
    midi3(0x85, 60, 0);
    tn_all_notes_off();
    run(3.0, 0, 0);
    if (tn_meter(5) > quiet + 300)
        FAIL("hold: strip 6 sounds after all notes off (level %d)", tn_meter(5));
    tn_set(5, TN_P_HOLD, 0);
    tn_set(5, TN_P_ENV_OWN, 0);
    tn_set_engine(5, TN_ENG_BAYAREA);
    printf("hold ok\n");
}

static void check_perf(void)
{
    stats_t st = {0};
    midi3(0x90, 50, 100);
    tn_perf(0, 1);
    for (int i = 0; i < 20; i++) {
        tn_tick();
        run(0.01, &st, 0);
    }
    tn_perf(0, 0);
    for (int i = 0; i < 20; i++) {
        tn_tick();
        run(0.01, &st, 0);
    }
    midi3(0x80, 50, 0);
    if (st.bad)
        FAIL("perf fx: bad samples");
    printf("perf fx ok\n");
}

/* every strip holding chords: the cost of a second of sound */
static double load_test(int quiet)
{
    uint32_t l, n;
    clock_t t0;
    double secs;
    for (l = 0; l < TN_STRIPS; l++) {
        tn_set_engine(l, (int)l);
        for (n = 0; n < 5u; n++)
            midi3((uint8_t)(0x90 | l), (uint8_t)(48 + 5 * n), 100);
    }
    run(0.5, 0, 0);
    t0 = clock();
    run(5.0, 0, 0);
    secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
    tn_all_notes_off();
    if (!quiet)
        printf("load: 8 strips x 5 notes (%d voices): %.1f %% of real time on this computer\n", tn_voices(),
               secs / 5.0 * 100.0);
    return secs / 5.0;
}

static int cmd_check(const char *dir)
{
    int p;
    tn_init(12345);
    for (p = 0; p < TN_ENGINES; p++)
        if (tn_engine((uint32_t)p) != p)
            FAIL("strip %d starts on engine %d", p + 1, tn_engine((uint32_t)p));
    check_kinds(dir);
    check_routing();
    check_octave();
    check_params();
    check_state();
    check_patch();
    check_keys();
    check_hold();
    check_new_reset();
    check_old_formats();
    check_perf();
    load_test(0);
    printf(fails ? "port: %d FAILURES\n" : "port: ok\n", fails);
    return fails ? 1 : 0;
}

/* ----------------------------------------------------------------- MIDI --- */
typedef struct {
    uint64_t tick;
    uint32_t ord;
    uint8_t m[3], len, meta;
    uint32_t tempo;
} mev_t;
static uint32_t vlq(const uint8_t **p, const uint8_t *end)
{
    uint32_t v = 0;
    while (*p < end) {
        uint8_t c = *(*p)++;
        v = v << 7 | (c & 0x7Fu);
        if (!(c & 0x80u))
            break;
    }
    return v;
}
static int mev_cmp(const void *a, const void *b)
{
    const mev_t *x = a, *y = b;
    return x->tick != y->tick ? (x->tick < y->tick ? -1 : 1) : (x->ord < y->ord ? -1 : 1);
}
static int cmd_midi(const char *in, const char *out)
{
    FILE *f = fopen(in, "rb");
    uint8_t *d;
    long sz;
    const uint8_t *p, *end;
    uint32_t ntrk, div, t, ord = 0, tempo = 500000, i;
    mev_t *ev = 0;
    size_t nev = 0, cap = 0;
    double now = 0, last_tick = 0;
    if (!f) {
        perror(in);
        return 2;
    }
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    rewind(f);
    d = malloc((size_t)sz);
    if (fread(d, 1, (size_t)sz, f) != (size_t)sz || sz < 14 || memcmp(d, "MThd", 4)) {
        fprintf(stderr, "%s: not a MIDI file\n", in);
        return 2;
    }
    fclose(f);
    ntrk = (uint32_t)(d[10] << 8 | d[11]);
    div = (uint32_t)(d[12] << 8 | d[13]);
    if (div & 0x8000u) {
        fprintf(stderr, "%s: SMPTE time not supported\n", in);
        return 2;
    }
    p = d + 8 + (d[4] << 24 | d[5] << 16 | d[6] << 8 | d[7]);
    end = d + sz;
    for (t = 0; t < ntrk && p + 8 <= end; t++) {
        uint32_t len = (uint32_t)(p[4] << 24 | p[5] << 16 | p[6] << 8 | p[7]);
        const uint8_t *q = p + 8, *qe = q + len > end ? end : q + len;
        uint64_t tick = 0;
        uint8_t run = 0;
        if (memcmp(p, "MTrk", 4)) {
            p = qe;
            continue;
        }
        while (q < qe) {
            mev_t e = {0};
            uint8_t st;
            tick += vlq(&q, qe);
            st = q < qe && (*q & 0x80u) ? *q++ : run;
            e.tick = tick;
            e.ord = ord++;
            if (st == 0xFFu) {
                uint8_t ty = q < qe ? *q++ : 0;
                uint32_t l = vlq(&q, qe);
                if (ty == 0x51 && l == 3 && q + 3 <= qe) {
                    e.meta = 1;
                    e.tempo = (uint32_t)(q[0] << 16 | q[1] << 8 | q[2]);
                } else {
                    q += l;
                    continue;
                }
                q += l;
            } else if (st == 0xF0u || st == 0xF7u) {
                q += vlq(&q, qe);
                continue;
            } else if (st >= 0x80u) {
                uint32_t n = (st & 0xF0u) == 0xC0u || (st & 0xF0u) == 0xD0u ? 1u : 2u;
                run = st;
                e.m[0] = st;
                for (i = 0; i < n && q < qe; i++)
                    e.m[1 + i] = *q++;
                e.len = (uint8_t)(1 + n);
            } else
                break;
            if (nev == cap)
                ev = realloc(ev, (cap = cap ? cap * 2 : 1024) * sizeof *ev);
            ev[nev++] = e;
        }
        p = qe;
    }
    qsort(ev, nev, sizeof *ev, mev_cmp);
    tn_init(777);
    for (i = 0; i < nev; i++) {
        double at = now + ((double)ev[i].tick - last_tick) * tempo / 1e6 / div;
        if (at > now)
            run(at - now, 0, 1);
        now = at;
        last_tick = (double)ev[i].tick;
        if (ev[i].meta)
            tempo = ev[i].tempo;
        else
            tn_midi(ev[i].m, ev[i].len);
    }
    tn_all_notes_off();
    run(4.0, 0, 1);
    wav_write(out);
    printf("midi: %zu events, %.1f s -> %s\n", nev, now + 4.0, out);
    free(ev);
    free(d);
    return 0;
}

/* as on the tablet: an audio thread rendering in real time, the control calls from another */
static volatile int th_stop, th_stall;
static volatile size_t th_bad, th_blocks;
static void *th_audio(void *arg)
{
    float buf[2 * 192];
    struct timespec next;
    (void)arg;
    clock_gettime(CLOCK_MONOTONIC, &next);
    while (!th_stop) {
        uint32_t i;
        if (th_stall) {                          /* (the stream lost without word: nothing rendered) */
            struct timespec d = {0, 1000000L};
            nanosleep(&d, 0);
            clock_gettime(CLOCK_MONOTONIC, &next);
            continue;
        }
        tn_render(buf, 192);                     /* (Android's usual burst: 192 frames, ~4.4 ms) */
        for (i = 0; i < 2u * 192u; i++)
            if (!isfinite(buf[i]) || fabsf(buf[i]) > 1.0001f)
                th_bad++;
        th_blocks++;
        next.tv_nsec += 192L * 1000000000L / TN_RATE;
        if (next.tv_nsec >= 1000000000L) {
            next.tv_nsec -= 1000000000L;
            next.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, 0);
    }
    return 0;
}
static int cmd_threads(double secs)
{
    pthread_t th;
    struct timespec t0, t;
    uint32_t n = 0, sounds = 0, busy = 0;
    tn_init(0);
    tn_audio_running(1);
    pthread_create(&th, 0, th_audio, 0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    do {
        uint32_t l = n % TN_STRIPS;
        midi3((uint8_t)(0x90 | l), (uint8_t)(40 + n % 40u), 90);
        if (n % 7u == 0) {
            if (tn_new_sound(l, -1))
                sounds++;
            else
                busy++;
        }
        tn_set(l, TN_P_FILTER, (int32_t)(n % 129u) - 64);
        tn_set(l, TN_P_MACRO1 + (int)(n % 4u), (int32_t)(n % 129u) - 64);
        if (n % 11u == 0)
            tn_set_engine(l, (int)((n / 11u) % TN_ENGINES));
        if (n % 13u == 0) {
            tn_perf(l, 1);
            tn_tick();
            tn_perf(l, 0);
        }
        tn_tick();
        midi3((uint8_t)(0x80 | ((n + 4u) % TN_STRIPS)), (uint8_t)(40 + (n + 4u) % 40u), 0);
        n++;
        struct timespec d = {0, 10000000L};
        nanosleep(&d, 0);
        clock_gettime(CLOCK_MONOTONIC, &t);
    } while ((double)(t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9 < secs);
    th_stall = 1;                                /* the audio stops without word: the control calls still return */
    for (int i = 0; i < 4; i++)
        if (!tn_new_sound(0, -1)) {              /* (the same strip: each waits for the last to be taken) */
            printf("FAIL: threads: no new sound with the audio stalled\n");
            th_bad++;
        }
    th_stall = 0;
    tn_all_notes_off();
    th_stop = 1;
    pthread_join(th, 0);
    tn_audio_running(0);
    printf("threads: %u control rounds, %u new sounds (%u busy), %zu audio bursts, load %d %%\n", n, sounds, busy,
           (size_t)th_blocks, tn_load());
    if (th_bad) {
        printf("FAIL: threads: %zu bad samples\n", (size_t)th_bad);
        return 1;
    }
    if (!sounds) {
        printf("FAIL: threads: no new sound while the audio ran\n");
        return 1;
    }
    printf("threads: ok\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "threads"))
        return cmd_threads(argc > 2 ? atof(argv[2]) : 5.0);
    if (argc >= 2 && !strcmp(argv[1], "check"))
        return cmd_check(argc > 2 ? argv[2] : 0);
    if (argc >= 4 && !strcmp(argv[1], "midi"))
        return cmd_midi(argv[2], argv[3]);
    if (argc >= 2 && !strcmp(argv[1], "load")) {
        tn_init(1);
        load_test(0);
        return 0;
    }
    fprintf(stderr, "usage: tn_cli check [DIR] | midi IN.mid OUT.wav | load | threads [SECS]\n");
    return 2;
}
