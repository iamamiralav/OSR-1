/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Obsimo (OSR Records) */
/* OSR-1 sound engine. See engine.h. Single precision only (the FM-1's FPU), no double.
 * The render works in chunks of 32 frames: pitches, the filter coefficient and the LFOs are updated per chunk,
 * envelopes, oscillators and effects per sample. */
#include "engine.h"
#include "fastmath.h"
#include "plat.h"

#define SR ENG_SR

/* no libc on the device: small copies and clears of our own */
static void zero(void *d, uint32_t n) { uint8_t *p = (uint8_t *)d; while (n--) *p++ = 0; }
static void copy(void *d, const void *s, uint32_t n)
{
    uint8_t *p = (uint8_t *)d;
    const uint8_t *q = (const uint8_t *)s;
    while (n--) *p++ = *q++;
}
#define CHUNK 32u
#define KS_N 2048u                      /* plucked string loop: down to ~22 Hz */
#define CH_N 2048u                      /* chorus line */
#define DL_N 28672u                     /* ping-pong delay, per side: a dotted eighth at 70 BPM (0.64 s) */
#define RV_PRE 1764u                    /* reverb pre-delay: 40 ms */
static const uint32_t RV_LEN[4] = {3109u, 3797u, 4513u, 5233u};   /* the hall's lines: 70 .. 119 ms */
static const uint32_t AP_LEN[4] = {241u, 359u, 563u, 773u};       /* its diffusers: a soft, smeared onset */
#define RV_SCALE 16384.0f               /* the hall's lines are 16-bit: 2x headroom */

/* ------------------------------------------------------------------ big buffers (the pool on the device) --- */
static float ks_buf[4][KS_N] PLAT_POOL;
static float ch_buf[CH_N] PLAT_POOL;
static int16_t dl_buf[2][DL_N] PLAT_POOL;
static float rv_pre[RV_PRE] PLAT_POOL;
static int16_t rv_line0[3109] PLAT_POOL, rv_line1[3797] PLAT_POOL, rv_line2[4513] PLAT_POOL, rv_line3[5233] PLAT_POOL;
static float ap_buf0[241] PLAT_POOL, ap_buf1[359] PLAT_POOL, ap_buf2[563] PLAT_POOL, ap_buf3[773] PLAT_POOL;
static int16_t *const rv_line[4] = {rv_line0, rv_line1, rv_line2, rv_line3};
static float *const ap_buf[4] = {ap_buf0, ap_buf1, ap_buf2, ap_buf3};
/* FX page 2: two more reverbs (the same 4-line feedback network as the cloud, shorter and fixed): a PLATE (bright, 2 s)
 * and a HALL (medium, 2.8 s, with a pre-delay). Each is computed only while its knob is up (and 12 s after). */
#define PL_N0 1103u
#define PL_N1 1327u
#define PL_N2 1559u
#define PL_N3 1823u
#define HL_N0 2003u
#define HL_N1 2411u
#define HL_N2 2909u
#define HL_N3 3413u
#define HL_PRE 970u                      /* 22 ms */
static int16_t pl_l0[PL_N0] PLAT_POOL, pl_l1[PL_N1] PLAT_POOL, pl_l2[PL_N2] PLAT_POOL, pl_l3[PL_N3] PLAT_POOL;
static int16_t hl_l0[HL_N0] PLAT_POOL, hl_l1[HL_N1] PLAT_POOL, hl_l2[HL_N2] PLAT_POOL, hl_l3[HL_N3] PLAT_POOL;
static float pl_a0[89] PLAT_POOL, pl_a1[131] PLAT_POOL, pl_a2[191] PLAT_POOL, pl_a3[263] PLAT_POOL;
static float hl_a0[149] PLAT_POOL, hl_a1[233] PLAT_POOL, hl_a2[347] PLAT_POOL, hl_a3[479] PLAT_POOL;
static float hl_pre[HL_PRE] PLAT_POOL;
typedef struct {
    int16_t *line[4]; uint32_t len[4], w[4];
    float *ap[4]; uint32_t aplen[4], apw[4];
    float *pre; uint32_t prelen, prew;
    float lp[4], g[4], hpl, hpr, damp;
} rvs_t;
static rvs_t RVP = {{pl_l0, pl_l1, pl_l2, pl_l3}, {PL_N0, PL_N1, PL_N2, PL_N3}, {0, 0, 0, 0},
                    {pl_a0, pl_a1, pl_a2, pl_a3}, {89u, 131u, 191u, 263u}, {0, 0, 0, 0}, 0, 0, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0.78f};
static rvs_t RVH = {{hl_l0, hl_l1, hl_l2, hl_l3}, {HL_N0, HL_N1, HL_N2, HL_N3}, {0, 0, 0, 0},
                    {hl_a0, hl_a1, hl_a2, hl_a3}, {149u, 233u, 347u, 479u}, {0, 0, 0, 0}, hl_pre, HL_PRE, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0.55f};
static void rvs_zero(rvs_t *r)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        zero(r->line[k], r->len[k] * sizeof(int16_t)); zero(r->ap[k], r->aplen[k] * sizeof(float));
        r->w[k] = 0; r->apw[k] = 0; r->lp[k] = 0.0f;
    }
    if (r->pre) zero(r->pre, r->prelen * sizeof(float));
    r->prew = 0; r->hpl = r->hpr = 0.0f;
}
/* the lines' feedback for a decay of t60 seconds */
static void rvs_decay(rvs_t *r, float t60)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) r->g[k] = fm_exp2f(-3.0f * 3.321928f * (float)r->len[k] / (SR * t60));
}
/* one sample in, a stereo return out (the cloud's arithmetic: diffusers, 4 damped lines, a Householder mix, a ~180 Hz
 * high-pass on the return) */
static void rvs_run(rvs_t *r, float in, float *ol, float *orr)
{
    float x = in + 1e-15f, yl[4], sumy = 0.0f, a, b;
    uint32_t k;
    if (r->pre) { float p = r->pre[r->prew]; r->pre[r->prew] = x; if (++r->prew == r->prelen) r->prew = 0; x = p; }
    for (k = 0; k < 4u; k++) {
        float *ab = r->ap[k], d = ab[r->apw[k]], o = d - 0.75f * x;
        ab[r->apw[k]] = x + 0.75f * o;
        if (++r->apw[k] == r->aplen[k]) r->apw[k] = 0;
        x = o;
    }
    for (k = 0; k < 4u; k++) {
        float o = (float)r->line[k][r->w[k]] * (1.0f / 16384.0f);
        r->lp[k] += r->damp * (o - r->lp[k]);
        yl[k] = r->lp[k];
        sumy += yl[k];
    }
    sumy *= 0.5f;
    for (k = 0; k < 4u; k++) {
        r->line[k][r->w[k]] = (int16_t)(fm_clampf((yl[k] - sumy) * r->g[k] + x, -1.99f, 1.99f) * 16384.0f);
        if (++r->w[k] == r->len[k]) r->w[k] = 0;
    }
    a = (yl[0] + yl[2]) * 0.6f; b = (yl[1] + yl[3]) * 0.6f;
    r->hpl += 0.0253f * (a - r->hpl); r->hpr += 0.0253f * (b - r->hpr);
    *ol = a - r->hpl; *orr = b - r->hpr;
}
/* rotary speaker: the signal split at ~700 Hz; the horn (high band) is delayed a little and louder or softer as it turns
 * (doppler and amplitude), the drum (low band) is only amplitude; the two microphones are a quarter turn apart */
static float rot_buf[64];

/* ------------------------------------------------------------------ command queue (main loop -> render) --- */
enum { CMD_SOUND, CMD_RHYTHM, CMD_CHORD, CMD_STOP, CMD_PARAMS, CMD_FX, CMD_GROOVE, CMD_DRUMS, CMD_BASS, CMD_MUFFLE,
       CMD_BLIP, CMD_PANIC, CMD_SYNC, CMD_PROG, CMD_PROG_RUN, CMD_MIX, CMD_DRUMS2, CMD_FX2, CMD_MIDIMODE, CMD_GLIDE, CMD_ARP };
typedef struct {
    uint8_t t;
    union {
        sound_t s;
        rhythm_t r;
        struct { float notes[4], bass, glide; } c;
        struct { float bpm, cut, q, side; uint8_t drums; } p;
        struct { float rev, del, trem, chorus; } f;
        float m;
        int blip;
        struct { float swing, dens, gate, strum; } g;
        struct { drums_t d; float k, h, r; } d;
        struct { uint8_t sound, motif; float level, cut; } b;
        struct { int step; uint32_t at_ms; } y;   /* step: -1 = the clock is gone */
        struct { uint8_t n, buf; uint8_t steps, rnd; } pg;   /* a progression: its chords in pg_notes[buf] */
        struct { float syn, mst; } x;                  /* the mixer */
        struct { float s, c, t, b; } d2;               /* the second drum page's levels */
        struct { float rot, ch, pl, hl; } f2;          /* FX page 2 */
        uint8_t mm;                                    /* the MIDI out mode: 0 as played, 1 whole notes */
        uint8_t ar[8];                                 /* the arpeggiator: mode rate range gate voices swing ratchet spice */
    } u;
} cmd_t;
#define QN 16u
static cmd_t cq[QN];
static volatile uint32_t cq_head, cq_tail;

static void push(const cmd_t *c)
{
    uint32_t h = cq_head, nh = (h + 1u) % QN;
    if (nh == cq_tail)                  /* full (the render is not running): drop */
        return;
    cq[h] = *c;
    __asm__ volatile("" ::: "memory");
    cq_head = nh;
}

/* ------------------------------------------------------------------ state (render side) --- */
typedef struct {
    float m, target, inc;               /* pitch (MIDI, fractional) and glide step per chunk */
    float p1, p2, p3, pc, pm, prev, last;
    uint32_t w;                         /* pluck write position */
} voice_t;

static struct {
    sound_t p;
    rhythm_t rh;
    voice_t v[4];
    float bm, btarget, binc, bp, bs, b2;
    float cut, q, bpm, side;
    uint8_t drums_on, active, running;
    /* groove */
    float swing, dens, gatem, strum, sdel[4], sg[4];
    /* drums */
    drums_t dr;
    float dk, dh, dr_l, k_gain, h_env, h_gain, h_dec, h_lp, h_lp2, r_env, r_gain, r_ph1, r_ph2;
    /* bass */
    uint8_t bsound, bmotif, bstage, boff, bacc;    /* boff: the note's semitones above the root (0, 7, 10, 12); bacc: accent */
    float bmul, b3, b4, bprev, bic3, bic4, bw_ph;
    float blevel, bcut, be, bgate, bfenv, bic1, bic2, bg, bk;
    /* chorus, tremolo */
    float chorus, trem, tr_ph;
    /* muffle, blips */
    float muf, muf_t, ml, mr;
    float bl_env, bl_ph, bl_f, bl_df, bl_dec, bl_ph2;
    int bl_kind;
    int step;
    float step_left;
    uint8_t clocked;                    /* an outside MIDI clock leads: the steps keep counting even with nothing playing */
    /* envelope */
    float e, vel, atk_s, rel_s;
    int stage;
    float gate_left;
    float fenv, ienv;
    /* filter */
    float ic1, ic2, g, ic3, ic4;         /* the filter (ic3, ic4: the ladder's second stage) */
    float pw, pw_ph, fl_ph;              /* the pulse width and its LFO's phase; the filter LFO's phase */
    /* transition fade */
    float fade_len, fade_left;
    uint8_t pending, retrig;
    float pend_notes[4], pend_bass;
    /* lfo, noise */
    float wob_ph;
    uint32_t rng;
    /* kick + sidechain */
    float k_ph, k_amp, k_pitch, k_tail, k_last, duck;
    uint8_t duck_atk;
    /* fx */
    float rev, del, ch_ph1, ch_ph2;
    /* boutique phaser (TREMOLO's knob), Juno chorus, tape delay, cloud hall */
    float ph_z[4], ph_last, ph_ph;
    float jc_ph, jc_dl, jc_dr, jc_lpl, jc_lpr;
    float tp_wow, tp_flut, tp_flut2, dl_hp, rv_mph;
    /* the mixer (targets, and the gains gliding to them a chunk at a time), and how long the delay and the hall
     * still ring after their knob went to 0 (samples: they are not computed once it has) */
    float syn_t, mst_t, syn_g, mst_g;
    /* snare, clap, tom, cowbell: their levels and voices */
    float dsn, dcl, dtm, dbl;
    float sn_env, sn_te, sn_gain, sn_ph1, sn_ph2, sn_lp;
    uint32_t cl_age;
    float cl_gain, cl_tail, cl_lp1, cl_lp2;
    float tm_env, tm_gain, tm_ph, tm_pitch, tm_drop;
    float cb_env, cb_gain, cb_p1, cb_p2, cb_lp;
    uint32_t dl_tail, rv_tail;
    uint32_t ch_w, dl_w, rv_w[4], ap_w[4], pre_w;
    float rv_lp[4], rv_g[4], rv_hpl, rv_hpr, rv_xl, rv_xr, dl_lp;
    float dl_time;
    /* FX page 2: rotary, chorus 2, plate, hall (levels 0..1) and their state */
    float rot, ch2, plate, hall, rot_spd, rot_ph, rot_lo, rot_dh, rot_hl, rot_hr, rot_dl, rot_dr, rot_sdh, rot_shl, rot_shr, rot_sdl, rot_sdr;
    float c2_ph1, c2_ph2, c2_d1, c2_d2, c2_s1, c2_s2, fx_l, fx_r;
    uint32_t pl_tail, hl_tail, rot_w;
    /* clock for the screen */
    uint32_t samples;
    volatile int last_step;
    volatile uint32_t last_step_ms;
    volatile int last_kick;
    /* MIDI out (USB): the chord's and the bass's notes as they sound, channel 1 */
    float pg_glide;                     /* GLIDE (seconds) between the loop's chords */
    float clk_left;                     /* MIDI clock out: samples to the next pulse */
    uint8_t clk_on;                     /* the clock is running (a Start went out) */
    uint8_t msyn, mg[4];                          /* v58: the synth's groove on channel 3: each rhythm hit's notes (mg), beside the whole chord on channel 1 */
    uint8_t mbriff;                               /* v57: the bass goes out as its groove (each hit) while the chord is whole notes */
    uint8_t mone;                                 /* v56: ONE CHANNEL: the chord, the bass and the drums all on channel 1 (their pitches stay apart: bass C0, drums C1, chord C2 up) */
    int8_t moct;                                  /* v54: the MIDI out bass an octave up (12) or down (-12), the sound as it is */
    uint8_t mv[4], mb, mvel, mwhole, mnone;       /* mwhole: MIDI out sends the chord as whole notes, not each rhythm step */
    volatile int last_hit;
    volatile uint32_t last_hit_ms;
    float level;
    /* the chord progression (the app's looper): its chords change on the steps, in time with the rhythm */
    uint8_t pg_on, pg_n, pg_buf, pg_steps, pg_cnt, pg_rnd;   /* pg_rnd: the next chord a random other one */
    uint8_t pg_same;                    /* v47: the chord that just came is the one that played (F#m | D | B | F#m, the loop wraps into F#m): this step gets a hit */
    volatile int pg_i;
    /* v59: the arpeggiator. It plays the chord's notes one (mono) or a few (poly) at a time on the step grid, in place of the chord's rhythm hits */
    uint8_t arp_on, arp_mode, arp_rate, arp_range, arp_vox, arp_pat, arp_hit, arp_pi, arp_rest, aq_n, arp_n;
    float arp_gate, arp_acc, arp_spice, arp_ph, arp_rem, arp_idx;
    uint32_t arp_k;
    float dr_inc[3], dr_ph[3], dr_t, dr_g;   /* v75: the drone (a held root and fifth under the scale): phase steps, phases, target and current level */
    float an[4], ag[4], arp_grp[4];     /* the chord's notes; each voice's level (a muted voice 0); the notes just played */
    float aq_d[16];                     /* the ticks to come: samples until each; aq_r: a repeat of a ratchet */
    uint8_t aq_r[16];
} E;
/* the progression's chords, written by the main loop into the buffer the render is not reading (two of them) */
#define PG_MAX 32                         /* (16 chords played there and back: ping-pong) */
static float pg_notes[2][PG_MAX][4], pg_bass[2][PG_MAX];
static uint8_t pg_next;

static inline float mtof(float m) { return 440.0f * fm_exp2f((m - 69.0f) * (1.0f / 12.0f)); }
static inline float rnd(void)
{
    uint32_t x = E.rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    E.rng = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}

static inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static inline float osc(int w, float ph, float dt)
{
    switch (w) {
    case W_SAW: return 2.0f * ph - 1.0f - blep(ph, dt);
    case W_SQUARE: {
        float s = ph < 0.5f ? 1.0f : -1.0f, p2 = ph + 0.5f;
        if (p2 >= 1.0f) p2 -= 1.0f;
        return s + blep(ph, dt) - blep(p2, dt);
    }
    case W_TRI: return 1.0f - 4.0f * fm_fabsf(ph - 0.5f);
    case W_PWM: {                        /* a pulse of width E.pw (its DC taken out), band-limited like the square */
        float w = E.pw, s = ph < w ? 1.0f : -1.0f, p2 = ph - w;
        if (p2 < 0.0f) p2 += 1.0f;
        return s - (w + w - 1.0f) + blep(ph, dt) - blep(p2, dt);
    }
    default: return fm_sin_turns(ph);
    }
}

/* ------------------------------------------------------------------ main-loop API --- */
void eng_sound(const sound_t *p) { cmd_t c; c.t = CMD_SOUND; c.u.s = *p; push(&c); }
void eng_rhythm(const rhythm_t *r) { cmd_t c; c.t = CMD_RHYTHM; c.u.r = *r; push(&c); }
void eng_chord(const float notes[4], float bass, float glide_s)
{
    cmd_t c;
    c.t = CMD_CHORD;
    copy(c.u.c.notes, notes, sizeof c.u.c.notes);
    c.u.c.bass = bass;
    c.u.c.glide = glide_s;
    push(&c);
}
void eng_stop(void) { cmd_t c; c.t = CMD_STOP; push(&c); }
void eng_glide(float glide_s) { cmd_t c; c.t = CMD_GLIDE; c.u.m = glide_s; push(&c); }
void eng_prog(const float notes[][4], const float *bass, int n, int steps, int random)
{
    cmd_t c;
    int i, k, b = pg_next;
    if (n > PG_MAX) n = PG_MAX;
    for (i = 0; i < n; i++) { for (k = 0; k < 4; k++) pg_notes[b][i][k] = notes[i][k]; pg_bass[b][i] = bass[i]; }
    pg_next = (uint8_t)(b ^ 1);
    c.t = CMD_PROG; c.u.pg.n = (uint8_t)n; c.u.pg.buf = (uint8_t)b; c.u.pg.steps = (uint8_t)steps;
    c.u.pg.rnd = (uint8_t)(random != 0);
    push(&c);
}
void eng_drums2(float snare, float clap, float tom, float bell)
{
    cmd_t c;
    c.t = CMD_DRUMS2; c.u.d2.s = snare; c.u.d2.c = clap; c.u.d2.t = tom; c.u.d2.b = bell;
    push(&c);
}
void eng_mix(float synth, float master) { cmd_t c; c.t = CMD_MIX; c.u.x.syn = synth; c.u.x.mst = master; push(&c); }
void eng_prog_run(int on) { cmd_t c; c.t = CMD_PROG_RUN; c.u.pg.n = (uint8_t)(on != 0); push(&c); }
int eng_prog_pos(void) { return E.pg_on ? E.pg_i : -1; }
void eng_sync(int step, uint32_t at_ms) { cmd_t c; c.t = CMD_SYNC; c.u.y.step = step; c.u.y.at_ms = at_ms; push(&c); }
void eng_panic(void) { cmd_t c; c.t = CMD_PANIC; push(&c); }
void eng_params(float bpm, float cut_hz, float q, float side, int drums_on)
{
    cmd_t c;
    c.t = CMD_PARAMS;
    c.u.p.bpm = bpm; c.u.p.cut = cut_hz; c.u.p.q = q; c.u.p.side = side; c.u.p.drums = (uint8_t)drums_on;
    push(&c);
}
void eng_arp(int mode, int rate, int range, int gate, int voices, int pattern, int accent, int spice)
{
    cmd_t c;
    c.t = CMD_ARP;
    c.u.ar[0] = (uint8_t)mode; c.u.ar[1] = (uint8_t)rate; c.u.ar[2] = (uint8_t)range; c.u.ar[3] = (uint8_t)gate;
    c.u.ar[4] = (uint8_t)voices; c.u.ar[5] = (uint8_t)pattern; c.u.ar[6] = (uint8_t)accent; c.u.ar[7] = (uint8_t)spice;
    push(&c);
}
/* v75: the Middle Eastern scales. Written straight (no command: a table of 12 small numbers and a drone, set by the main loop; a torn read is one note out for one tick).
 * dn[pc]: the cents a note moves when the arpeggio goes DOWN (pc: its semitone above KEY), e.g. Rast's 7th: half-flat up, plain flat 7th down */
static int8_t sc_dn[12];
static int sc_key;
void eng_scale(int key, const int8_t dn[12])
{
    int i;
    sc_key = key < 0 ? 0 : key % 12;
    for (i = 0; i < 12; i++) sc_dn[i] = dn ? dn[i] : 0;
}
/* the drone: mode 0 off, 1 root, 2 root + fifth, 3 root + fourth; level 0..1; root: a MIDI note (fractional) */
void eng_drone(float root, int mode, float level)
{
    E.dr_inc[0] = mode ? mtof(root) / SR : 0.0f;
    E.dr_inc[1] = mode ? mtof(root + 12.0f) / SR : 0.0f;
    E.dr_inc[2] = mode >= 2 ? mtof(root + (mode == 3 ? 5.0f : 7.0f)) / SR : 0.0f;
    E.dr_t = mode ? 0.10f * level : 0.0f;
}
void eng_midi_mode(int mode)
{
    cmd_t c;
    c.t = CMD_MIDIMODE; c.u.mm = (uint8_t)mode;
    push(&c);
}
void eng_fx2(float rotary, float chorus2, float plate, float hall)
{
    cmd_t c;
    c.t = CMD_FX2; c.u.f2.rot = rotary; c.u.f2.ch = chorus2; c.u.f2.pl = plate; c.u.f2.hl = hall;
    push(&c);
}
void eng_fx(float reverb, float delay, float trem, float chorus)
{
    cmd_t c;
    c.t = CMD_FX; c.u.f.rev = reverb; c.u.f.del = delay; c.u.f.trem = trem; c.u.f.chorus = chorus;
    push(&c);
}
void eng_muffle(float m) { cmd_t c; c.t = CMD_MUFFLE; c.u.m = m; push(&c); }
void eng_blip(int kind) { cmd_t c; c.t = CMD_BLIP; c.u.blip = kind; push(&c); }
void eng_groove(float swing, float density, float gate, float strum)
{
    cmd_t c;
    c.t = CMD_GROOVE; c.u.g.swing = swing; c.u.g.dens = density; c.u.g.gate = gate; c.u.g.strum = strum;
    push(&c);
}
void eng_drums(const drums_t *d, float kick, float hat, float rim)
{
    cmd_t c;
    c.t = CMD_DRUMS; c.u.d.d = *d; c.u.d.k = kick; c.u.d.h = hat; c.u.d.r = rim;
    push(&c);
}
void eng_bass(int sound, int motif, float level, float cut)
{
    cmd_t c;
    c.t = CMD_BASS; c.u.b.sound = (uint8_t)sound; c.u.b.motif = (uint8_t)motif; c.u.b.level = level; c.u.b.cut = cut;
    push(&c);
}

int eng_last_step(uint32_t *at_ms, int *kick)
{
    if (at_ms) *at_ms = E.last_step_ms;
    if (kick) *kick = E.last_kick;
    return E.last_step;
}
int eng_last_hit(uint32_t *at_ms)
{
    if (at_ms) *at_ms = E.last_hit_ms;
    return E.last_hit;
}
float eng_level(void) { return E.level; }

static inline float rndu(void) { return 0.5f + 0.5f * rnd(); }
static uint32_t now_ms(void) { return (uint32_t)((float)E.samples * (1000.0f / SR)); }

/* ------------------------------------------------------------------ render side --- */
static void set_notes(const float *notes, float bass, float glide_chunks)
{
    int i;
    for (i = 0; i < 4; i++) E.an[i] = notes[i];
    for (i = 0; i < 4 && !E.arp_on; i++) {      /* (the arpeggiator sets the voices itself at each tick) */
        voice_t *v = &E.v[i];
        v->target = notes[i];
        if (glide_chunks < 1.0f) { v->m = notes[i]; v->inc = 0.0f; }
        else v->inc = (notes[i] - v->m) / glide_chunks;
    }
    E.btarget = bass;
    if (glide_chunks < 1.0f) { E.bm = bass; E.binc = 0.0f; }
    else E.binc = (bass - E.bm) / glide_chunks;
}

static void excite(voice_t *v, float bright)
{
    float L = SR / mtof(v->m), lp = 0.0f, a = 0.06f + 0.42f * bright;   /* a softer pick: less of a hard click */
    uint32_t n, j;
    float *buf = ks_buf[v - E.v];
    if (L > (float)(KS_N - 4u)) L = (float)(KS_N - 4u);
    n = (uint32_t)L + 2u;
    for (j = 0; j < n; j++) {
        uint32_t k = (v->w + KS_N - n + j) & (KS_N - 1u);
        lp += a * (rnd() - lp);
        buf[k] = buf[k] * 0.25f + lp * 1.4f;
    }
}

/* ------------------------------------------------------------------ MIDI out --- */
/* The notes go out as they sound: rhythm, strum, latch, glide (a glide = the new notes, legato). The chord's four
 * voices and the bass, all on channel 1, by USB (the FM-1 has no MIDI out jack). 0xFF: no note on. */
#define MIDI_NONE 0xFFu
/* v53: the chord's voices on channel 1, the bass on channel 2, the drums on channel 10 (General MIDI notes), so a computer can record them apart */
#define MCH_CHORD 0u
#define MCH_BASS (E.mone ? 0u : 1u)
#define MCH_DRUMS (E.mone ? 0u : 9u)
#define MCH_SYNG 2u
static void midi_on(uint8_t n, uint8_t v, uint8_t ch)
{
    if (plat_midi_out_room(TO_USB) < 8u) return;      /* keep room for the note-offs we owe */
    plat_midi_send(0x09u | (0x90u | ch) << 8 | (uint32_t)n << 16 | (uint32_t)v << 24, TO_USB);
}
static void midi_off(uint8_t n, uint8_t ch) { plat_midi_send(0x08u | (0x80u | ch) << 8 | (uint32_t)n << 16 | 64u << 24, TO_USB); }
static uint8_t md_note[8];                           /* the drums: a note per voice, its note-off a few ms later */
static uint16_t md_left[8];
static uint8_t md_any;
static void midi_drum(int slot, uint8_t note, float v)
{
    int vel = (int)(35.0f + 92.0f * (v > 1.0f ? 1.0f : v));
    if (E.mnone) return;                              /* clock only: no notes */
    if (md_left[slot]) midi_off(md_note[slot], MCH_DRUMS);
    midi_on(note, (uint8_t)vel, MCH_DRUMS);
    md_note[slot] = note; md_left[slot] = (uint16_t)(0.04f * SR); md_any = 1;
}
static void midi_drums_tick(void)                     /* each sample while a drum note is out */
{
    int k, left = 0;
    for (k = 0; k < 8; k++)
        if (md_left[k]) {
            if (--md_left[k] == 0u) midi_off(md_note[k], MCH_DRUMS);
            else left = 1;
        }
    md_any = (uint8_t)left;
}
static uint8_t midi_note(float m)
{
    int n = (int)(m + 0.5f);
    return (uint8_t)(n < 0 ? 0 : n > 127 ? 127 : n);
}
/* MIDI clock out (USB): 24 pulses per quarter note from the tempo, a Start when the rhythm / loop begins and a Stop when
 * it ends, so another FM-1 or a drum machine follows. Not sent while this one follows a clock itself (no loop). */
static void __attribute__((noinline)) midi_rt(uint8_t b)
{
    if (plat_midi_out_room(TO_USB) >= 4u) plat_midi_send(0x0Fu | (uint32_t)b << 8, TO_USB);
}
/* v79: PLAY = NOTES with MICRO on: the note's cents go out as a pitch bend on the chord channel, so a synth that bends by +-2 semitones (the FMini-1's
 * default) plays the quarter tone too. One bend for every voice: used for single notes only (the app turns it on for that) */
static uint8_t mb_en;
static int mb_last;
static void midi_bend_set(int v)
{
    uint32_t u;
    if (v == mb_last) return;
    if (plat_midi_out_room(TO_USB) < 4u) return;
    mb_last = v;
    u = (uint32_t)(v + 8192);
    plat_midi_send(0x0Eu | (0xE0u | MCH_CHORD) << 8 | (u & 127u) << 16 | ((u >> 7) & 127u) << 24, TO_USB);
}
void eng_midi_bend(int on)
{
    mb_en = on != 0;
    if (!mb_en) midi_bend_set(0);
}
static void midi_voice_on(int i)
{
    uint8_t n = midi_note(E.v[i].target);
    if (E.mnone) return;                              /* clock only: no notes */
    if (mb_en) {
        int bv = (int)((E.v[i].target - (float)n) * 4096.0f);
        midi_bend_set(bv < -8192 ? -8192 : bv > 8191 ? 8191 : bv);
    } else midi_bend_set(0);
    if (E.mwhole && E.mv[i] == n) return;             /* whole notes: it is sounding already, a rhythm step does not retrigger it */
    if (E.mv[i] != MIDI_NONE) midi_off(E.mv[i], MCH_CHORD);
    midi_on(n, E.mvel, MCH_CHORD);
    E.mv[i] = n;
}
static void midi_bass_on(void)
{
    uint8_t n;
    if (E.bsound == BASS_OFF || E.mnone) return;
    n = midi_note(E.btarget + (E.mwhole && !E.mbriff ? 0.0f : (float)E.boff) + (float)E.moct);    /* whole notes: the bass's root, held, not its riff (unless BASS GROOVE) */
    if (E.mwhole && !E.mbriff && E.mb == n) return;
    if (E.mb != MIDI_NONE) midi_off(E.mb, MCH_BASS);
    midi_on(n, E.mvel, MCH_BASS);
    E.mb = n;
}
static void midi_bass_off(void) { if (E.mb != MIDI_NONE) { midi_off(E.mb, MCH_BASS); E.mb = MIDI_NONE; } }
static void midi_gv_on(int i)                          /* v58: the synth groove: this voice's note on channel 3 at each hit */
{
    uint8_t n = midi_note(E.v[i].target);
    if (E.mnone) return;
    if (E.mg[i] != MIDI_NONE) midi_off(E.mg[i], MCH_SYNG);
    midi_on(n, E.mvel, MCH_SYNG);
    E.mg[i] = n;
}
static void midi_gv_off(void)
{
    int i;
    for (i = 0; i < 4; i++)
        if (E.mg[i] != MIDI_NONE) { midi_off(E.mg[i], MCH_SYNG); E.mg[i] = MIDI_NONE; }
}
static void midi_arp_on(int i)                         /* v59: the arpeggiator's voice i: its note on channel 3 */
{
    uint8_t n;
    if (E.mnone || E.ag[i] <= 0.0f) return;
    n = midi_note(E.v[i].target);
    if (E.mg[i] != MIDI_NONE) midi_off(E.mg[i], MCH_SYNG);
    midi_on(n, E.mvel, MCH_SYNG);
    E.mg[i] = n;
}
static void midi_arp_chord(void)                       /* whole notes: the chord stays on channel 1 under the arpeggio */
{
    int i;
    if (!E.mwhole || E.mnone || !E.active) return;
    for (i = 0; i < 4; i++) {
        uint8_t n = midi_note(E.an[i]);
        if (E.mv[i] == n) continue;
        if (E.mv[i] != MIDI_NONE) midi_off(E.mv[i], MCH_CHORD);
        midi_on(n, E.mvel ? E.mvel : 90u, MCH_CHORD);
        E.mv[i] = n;
    }
}
static void midi_chord_off(void)
{
    int i;
    for (i = 0; i < 4; i++)
        if (E.mv[i] != MIDI_NONE) { midi_off(E.mv[i], MCH_CHORD); E.mv[i] = MIDI_NONE; }
    if (E.bmotif == MOTIF_SUIT) midi_bass_off();
    midi_gv_off();
}
/* the chord changed under held notes (a glide): the new notes, legato: the new ones on before the old ones off (a
 * synthesizer's glide, set to legato, slides between them), the notes in both left alone */
static int midi_in_set(const uint8_t *s, int n, uint8_t x)
{
    int i;
    for (i = 0; i < n; i++) if (s[i] == x) return 1;
    return 0;
}
static void midi_retarget(void)
{
    uint8_t old[5], neu[5];
    int i, n = 0;
    if (E.arp_on) { midi_arp_chord(); return; }
    for (i = 0; i < 4; i++) {
        old[i] = E.mv[i];
        neu[i] = E.mv[i] == MIDI_NONE ? MIDI_NONE : midi_note(E.v[i].target);
    }
    old[4] = E.mb;
    neu[4] = E.mb == MIDI_NONE || E.bsound == BASS_OFF ? MIDI_NONE : midi_note(E.btarget + (E.mwhole && !E.mbriff ? 0.0f : (float)E.boff) + (float)E.moct);
    for (i = 0; i < 5; i++)
        if (neu[i] != MIDI_NONE && !midi_in_set(old, 5, neu[i]) && !midi_in_set(neu, i, neu[i])) { midi_on(neu[i], E.mvel, i == 4 ? MCH_BASS : MCH_CHORD); n++; }
    for (i = 0; i < 5; i++)
        if (old[i] != MIDI_NONE && !midi_in_set(neu, 5, old[i]) && !midi_in_set(old, i, old[i])) midi_off(old[i], i == 4 ? MCH_BASS : MCH_CHORD);
    for (i = 0; i < 4; i++) E.mv[i] = neu[i];
    E.mb = neu[4];
    (void)n;
}

static void hit(float vel, float gate_s, float atk)
{
    const sound_t *p = &E.p;
    int i;
    if (E.fade_left > 0.0f && E.pending) {
        set_notes(E.pend_notes, E.pend_bass, 0.0f);
        E.pending = 0;
        E.fade_left = 0.0f;
    }
    E.vel = vel;
    E.stage = 1;
    E.gate_left = gate_s;
    if (atk <= 0.0f)
        atk = E.rh.hold ? p->atk : fm_minf(p->atk, 0.012f);   /* in a rhythm, attacks stay short */
    E.atk_s = fm_maxf(1.0f, atk * SR);
    E.rel_s = (E.rh.hold ? p->rel : fm_minf(p->rel, 0.3f)) * SR;
    E.fenv = 1.0f;
    E.ienv = 1.0f;
    if ((E.bmotif == MOTIF_SUIT || E.bmotif == MOTIF_TENUE) && !E.arp_hit) E.bfenv = 1.0f;
    E.mvel = (uint8_t)(30.0f + 97.0f * fm_minf(1.0f, vel));
    for (i = 0; i < 4; i++) {           /* strum: the voices start one after the other, low to high */
        E.sdel[i] = E.strum * 0.032f * SR * (float)i;
        if (E.sdel[i] > 0.0f) {
            E.sg[i] = 0.0f;
            if (E.mwhole && !E.arp_hit) midi_voice_on(i);      /* whole notes: the strum stays inside, MIDI gets the chord together */
        } else {
            if (p->engine == ENGINE_PLUCK) excite(&E.v[i], p->bright);
            if (!E.arp_hit) midi_voice_on(i);
        }
        if (E.arp_hit) midi_arp_on(i);
        else if (E.msyn) midi_gv_on(i);       /* v58: the groove channel gets every hit, the strum or not */
    }
    if (E.bmotif == MOTIF_SUIT && !E.arp_hit) midi_bass_on();
    E.last_hit = vel > 0.8f ? 1 : 2;
    E.last_hit_ms = now_ms();
}

static float step_len(int i)
{
    float sw = fm_minf(0.42f, E.rh.swing + E.swing), d = 60.0f / E.bpm / 4.0f * SR;
    return (i & 1) ? d * (1.0f - sw) : d * (1.0f + sw);
}

static void start_transport(void)
{
    E.running = 1;
    E.arp_ph = 0.0f;
    if (!E.clocked) { E.step = 0; E.step_left = 0.0f; return; }
    {   /* in time with the clock: the step under way, now, if it began less than 30 ms ago; else the next one */
        int prev = (E.step + 15) & 15;
        float in = step_len(prev) - E.step_left;
        if (in < 0.03f * SR) { E.step = prev; E.step_left = -in; }
    }
}

/* the transport runs while chords play a rhythm (with the drums), or the bass a motif */
static int need_run(void) { return E.active && (!E.rh.hold || E.bmotif >= MOTIF_CONTRE || E.pg_on || E.arp_on); }   /* rhythm OFF: no drums */
static void check_run(void)
{
    if (need_run()) { if (!E.running) start_transport(); }
    else E.running = 0;
}

/* bass motifs: x a note, o an octave up, - it lasts one more step */
/* the synth basses (BASS_MOOG ...): up to three oscillators (A at the note, B and C at a ratio of it), a sub sine an
 * octave down, or an FM pair; a low-pass filter (12 dB, or the 24 dB ladder) whose envelope falls over tau s, with an
 * LFO that wobbles it in eighth notes; the amplitude sustains (adec 1) or decays (adec < 1 per sample).
 * The recipes follow what synth-bass guides describe (see versions/SOUNDS-AND-DRUMS.md). */
typedef struct {
    uint8_t wa, wb, wc;                 /* waves of A, B, C */
    float rb, rc;                       /* B's and C's pitch ratios to the note (1 = unison, 0.5 an octave down) */
    float la, lb, lc, ls;               /* levels of A, B, C, and the sub sine */
    float fm_idx, fm_ratio, fm_fb;      /* > 0 fm_idx: A is an FM carrier, its modulator at fm_ratio, feedback fm_fb */
    float famt, tau, k;                 /* filter: envelope octaves, its decay (s), damping (1 / Q) */
    float drive, adec, wob, gain;       /* soft saturation before the filter (0 off), amplitude decay, wobble octaves, level */
    uint8_t ladder;                     /* 1: two filters in a row (24 dB) */
} bass_def_t;
#define BN0 BASS_MOOG
static const bass_def_t BASS_DEF[NBASS_SOUND - BASS_MOOG] = {
    /* MOOG: three saws an octave apart (the outer two slightly detuned), the ladder, a moderate resonance */
    {W_SAW, W_SAW, W_SAW, 0.5018f, 1.9982f, 0.6f, 0.7f, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.35f, 0.75f, 1.2f, 1.0f, 0.0f, 1.27f, 1},
    /* FUNK: a square and a saw, a sub, a snappy filter and a short body */
    {W_SQUARE, W_SAW, W_SAW, 1.003f, 1.0f, 0.55f, 0.5f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f, 3.0f, 0.09f, 0.5f, 0.0f, 0.99985f, 0.0f, 1.16f, 0},
    /* JUNO: a pulse, a saw and a sub, a soft filter */
    {W_SQUARE, W_SAW, W_SAW, 1.0f, 1.0f, 0.6f, 0.3f, 0.0f, 0.6f, 0.0f, 0.0f, 0.0f, 1.0f, 0.22f, 1.0f, 0.0f, 1.0f, 0.0f, 0.89f, 0},
    /* 808: a sine, saturated, a long decay */
    {W_SINE, W_SINE, W_SINE, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 1.3f, 1.8f, 0.99998f, 0.0f, 1.43f, 0},
    /* HOUSE: a saw and a square, a resonant pluck */
    {W_SAW, W_SQUARE, W_SAW, 1.004f, 1.0f, 0.7f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.2f, 0.07f, 0.35f, 1.3f, 0.99978f, 0.0f, 1.74f, 0},
    /* ACID SQUARE: a single square, a high resonance, a short decay (a 303's other wave) */
    {W_SQUARE, W_SAW, W_SAW, 1.0f, 1.0f, 0.9f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.8f, 0.15f, 0.16f, 1.0f, 0.99987f, 0.0f, 0.86f, 0},
    /* ACID 24: a saw into two filters in a row, resonant and driven */
    {W_SAW, W_SAW, W_SAW, 1.0f, 1.0f, 0.9f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.4f, 0.17f, 0.2f, 1.4f, 0.99987f, 0.0f, 1.50f, 1},
    /* DX: FM, the modulator at the note's pitch with a little feedback, its depth falling fast (a filter sweep) */
    {W_SINE, W_SINE, W_SINE, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f, 1.0f, 0.12f, 0.0f, 0.09f, 1.3f, 0.0f, 0.9998f, 0.0f, 0.86f, 0},
    /* FM TECHNO: the modulator an octave up (ratio 2) */
    {W_SINE, W_SINE, W_SINE, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.6f, 2.0f, 0.1f, 0.0f, 0.12f, 1.3f, 0.0f, 0.99985f, 0.0f, 1.06f, 0},
    /* REESE DEEP: three saws detuned by +-0.3 semitone, a steep filter, drive */
    {W_SAW, W_SAW, W_SAW, 1.0175f, 0.9828f, 0.45f, 0.45f, 0.45f, 0.25f, 0.0f, 0.0f, 0.0f, 0.5f, 0.4f, 0.8f, 1.6f, 1.0f, 0.0f, 1.35f, 1},
    /* WOBBLE: saws and a sub, the filter swung in eighth notes */
    {W_SAW, W_SAW, W_SAW, 1.006f, 1.0f, 0.6f, 0.5f, 0.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 0.45f, 1.5f, 1.0f, 2.2f, 1.13f, 1},
    /* HOOK BASS (post-punk): bright, two saws a few cents apart (the beating of a heavy chorus) and a square an octave up,
     * made to be played high: a melodic lead bass */
    {W_SAW, W_SAW, W_SQUARE, 1.0105f, 2.0f, 0.6f, 0.5f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 1.4f, 0.15f, 0.7f, 0.0f, 0.9999f, 0.0f, 1.43f, 0},
    /* PICKED: a square and a saw, a snappy filter, a short body (a picked bass guitar's attack) */
    {W_SQUARE, W_SAW, W_SAW, 1.002f, 1.0f, 0.55f, 0.4f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 2.6f, 0.06f, 0.55f, 1.1f, 0.99975f, 0.0f, 1.78f, 0},
    /* DARK PULSE: two squares and a sub into the ladder, closed and resonant (a cold synth bass) */
    {W_SQUARE, W_SQUARE, W_SAW, 1.006f, 1.0f, 0.6f, 0.4f, 0.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.8f, 0.3f, 0.9f, 1.3f, 1.0f, 0.0f, 1.05f, 1},
    /* ORGAN BASS: drawbars, sines at the note, an octave up and an octave down (a pedal organ), no filter movement */
    {W_SINE, W_SINE, W_SINE, 2.0f, 0.5f, 0.7f, 0.35f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 1.0f, 0.0f, 1.0f, 0.0f, 0.80f, 0},
    /* UPRIGHT: a triangle, a saw and a sub sine, a soft pluck that dies away (a double bass's attack and decay) */
    {W_TRI, W_SAW, W_SINE, 1.002f, 0.5f, 0.7f, 0.25f, 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 1.8f, 0.07f, 0.8f, 0.4f, 0.99965f, 0.0f, 1.68f, 0},
    /* SUPER SAW BASS: three saws spread wide, a sub, a slow ladder */
    {W_SAW, W_SAW, W_SAW, 1.012f, 0.988f, 0.5f, 0.5f, 0.5f, 0.3f, 0.0f, 0.0f, 0.0f, 1.0f, 0.3f, 0.7f, 0.0f, 1.0f, 0.0f, 0.96f, 1},
    /* CLAV BASS: a square and its octave, a very short bright filter pop (a clavinet-style funk bass) */
    {W_SQUARE, W_SAW, W_SAW, 2.0f, 1.0f, 0.7f, 0.2f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 3.5f, 0.05f, 0.6f, 0.3f, 0.9996f, 0.0f, 1.51f, 0},
    /* ELECTRO BASS: a saw and a square, a medium pluck (an early drum-machine era bass) */
    {W_SAW, W_SQUARE, W_SAW, 1.004f, 1.0f, 0.6f, 0.5f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 2.2f, 0.12f, 0.6f, 0.5f, 0.9997f, 0.0f, 1.50f, 0},
    /* GROWL: saws, a square an octave down and a sub, the filter swung hard (a dubstep-style growl) */
    {W_SAW, W_SAW, W_SQUARE, 1.008f, 0.5f, 0.6f, 0.5f, 0.35f, 0.3f, 0.0f, 0.0f, 0.0f, 2.5f, 0.35f, 0.35f, 1.2f, 1.0f, 3.0f, 1.07f, 1},
    /* DEEP SUB: a sine and a sub sine, saturated a little: sub-bass for a big system */
    {W_SINE, W_SINE, W_SINE, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 1.0f, 1.0f, 1.0f, 0.0f, 0.91f, 0},
    /* ARP BASS: a square and a saw, a short pluck (a sequenced synth bass) */
    {W_SQUARE, W_SAW, W_SAW, 1.005f, 1.0f, 0.6f, 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.05f, 0.7f, 0.0f, 0.9995f, 0.0f, 1.53f, 0},
    /* FM SLAP: FM, the modulator three times the note, a bright pop that falls fast */
    {W_SINE, W_SINE, W_SINE, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.9f, 3.0f, 0.15f, 0.0f, 0.06f, 1.3f, 0.0f, 0.99965f, 0.0f, 1.48f, 0},
};

/* one sample of a table bass (before its filter): oscillators, or an FM pair, and the sub */
static inline float bass_new(const bass_def_t *d, float bi)
{
    float o;
    if (d->fm_idx > 0.0f) {
        float m = fm_sin_turns(E.b3 + d->fm_fb * E.bprev);
        E.bprev = m;
        o = fm_sin_turns(E.bp + d->fm_idx * (0.2f + 0.8f * E.bfenv) * m) * d->la;   /* the depth falls with the envelope */
        E.b3 += bi * d->fm_ratio; if (E.b3 >= 1.0f) E.b3 -= 1.0f;
    } else {
        o = osc(d->wa, E.bp, bi) * d->la;
        if (d->lb > 0.0f) { o += osc(d->wb, E.b3, bi * d->rb) * d->lb; E.b3 += bi * d->rb; if (E.b3 >= 1.0f) E.b3 -= 1.0f; }
        if (d->lc > 0.0f) { o += osc(d->wc, E.b4, bi * d->rc) * d->lc; E.b4 += bi * d->rc; if (E.b4 >= 1.0f) E.b4 -= 1.0f; }
    }
    if (d->ls > 0.0f) o += fm_sin_turns(E.bs) * d->ls;
    return o;
}

static const char *const MOTIF_STR[NMOTIF] = {
    "", "", "..x-..x-..x-..x-", "x.o.x.o.x.o.x.o.", "x-------x-------", "x.xxx.xxx.xxx.xx", "x-.x-.x-..x-.x-.",
    "xxxxxxxxxxxxxxxx",
    "xoxoxoxoxoxoxoxo",     /* disco: alternating octaves */
    "x.x.x.x.x.x.x.x.",     /* pulsing eighths */
    "..x...x...x...x.",     /* house: the offbeats between the kicks */
    ".xxx.xxx.xxx.xxx",     /* techno: rolling sixteenths that leave the kick's beat */
    "x-----5---x-5---",     /* reggae: root and fifth, long notes */
    "x-----..x-----5-",     /* dub: sparse */
    "x..x..x...x.7x.x",     /* funk: syncopated, with a flat seventh */
    "X..x.xo.x..xX.o.",     /* slap-like: accents and octaves */
    "x---5---o---5---",     /* walking-ish: root, fifth, octave, fifth */
    "X.xox.xX.o.x.xo.",     /* acid A: accents and octave jumps */
    "x.xxox.xX.x.o.xX",     /* acid B */
    "xxoxxxoxxxoxxxox",     /* trance: sixteenths with octaves */
    "X-----x---x-----",     /* 808 trap: long sub hits */
    "XxxxXxxxXxxxXxxx",     /* synthwave: accented sixteenths */
    "x--.5--.x--.5-..",     /* bossa: root and fifth */
    "x-----.x..x-----",     /* drum and bass: two-step */
    "x.x.x.x.x.x.5.o.",     /* post-punk: steady eighths, a lift at the end */
    "o.o.5.o.o.5.o.x.",     /* hook A: a melody up high (root, fifth, octave) */
    "x.o.x.5.o.x.o.5.",     /* hook B */
    "x-x-x-x-x-x-x-5-",     /* legato eighths, a fifth at the end */
    "x.xx.xx.x.xx.xo.",     /* goth run: restless */
    "x..xx.o.x..xx.5.",     /* motown: a bouncing root with octave and fifth */
    "x---5---o---7---",     /* blues walk: root, fifth, octave, flat seventh */
    "x.5.x.5.x.5.x.o.",     /* ska walk: root and fifth on every beat */
    "X..x..X.X..x..X.",     /* dembow: the reggaeton pulse */
    "X-------.x.o.x..",     /* half-step: a long note, a small answer */
    "X.....x...x.x...",     /* garage: skipping two-step */
    "x..x.x..x.x..x.o",     /* afrobeat: syncopated, a lift at the end */
    "x.5.o.5.x.5.o.5.",     /* arp up: root, fifth, octave, fifth */
    "x.x.xxx.x.x.xxx.",     /* pedal: the root, restless */
    "X.....x.....X...",     /* boom bap: heavy and slow */
    "x--.x-.x--.5-.o.",     /* roots: reggae-like, spaced */
    "x..x..x-.x..x-o.",     /* tumbao: anticipated beats */
    "x--x5--xo--x5-..",     /* bossa 2 */
    "x...x...x.o.x...",     /* electro: steady, one lift */
    "X-------X-------",     /* stadium: two long accents */
    "x.xx..x.x.xx..x.",     /* syncopated sixteenths */
    /* v69: triplet riffs, 12 ticks a bar (three to the beat): the string is 12 long */
    "X.xX.xX.xX.o",         /* shuffle */
    "X..x..5..x.7",         /* 12/8 walk */
    "X..x..X..x..",         /* 6/8 pulse: the dotted quarters */
    "X.x.xoX.x.xo",         /* 6/8 roll */
    "XxoxXx5xXxox",         /* triplet acid */
    "X..x.xX..x.x",         /* afro 6/8 */
    "XoxXoxXoxXox",         /* triplet octaves */
    "X--xX-X--xX-",         /* doo-wop */
};

static void bass_hit(float gate_s, int off, int acc)
{
    static const float MUL[13] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.4983071f, 1.0f, 1.0f, 1.7817974f, 1.0f, 2.0f};
    E.bstage = 1;
    E.bgate = gate_s;
    E.boff = (uint8_t)off;
    E.bmul = MUL[off];
    E.bacc = (uint8_t)acc;
    E.bfenv = acc ? 1.6f : 1.0f;      /* an accent: a deeper filter sweep, and louder (as a 303's) */
    if (!E.mvel) E.mvel = 100;
    midi_bass_on();
}

static void chord_cmd(const float *notes, float bass, float glide);
/* ---- v59 arpeggiator. The ticks are laid on the step grid (so an outside MIDI clock leads them, as it leads the drums): on_step
 * puts each tick of its step on a short queue (samples to wait), and the render fires them at the start of a 32-sample chunk,
 * where the pitches are set (under 0.7 ms of jitter). A tick picks its notes by the mode from the chord's notes over RANGE octaves. */
/* the rhythm over the ticks (16 of them, then again): . rest, x a note, X an accent, r a note and a quick repeat */
#define NARPPAT 10
static const char *const ARP_PAT[NARPPAT] = {
    "XxxxXxxxXxxxXxxx", "X.x.X.x.X.x.X.x.", ".x.x.x.x.x.x.x.x", "X..x..x.X..x..x.", "Xx.xXx.xXx.xXx.x",
    "X.xxx.xxX.xxx.xx", "Xx.x.xx.X.xx.x.x", "X.xrX.xrX.xrX.xr", "X..xx..xX..xx..x", "X...x...X..x.x.."};
static void arp_fire(int code)
{
    int rep = code & 1, accent = code & 2, half = code & 4;
    int j, V = E.arp_vox, L, b = 0, down = 0;
    float s[4], t, d = 60.0f / E.bpm / 4.0f * SR, per, comp;
    static const float PER[6] = {4.0f, 2.0f, 2.6666667f, 1.0f, 1.3333334f, 0.5f};
    uint32_t k;
    if (!rep) {
        for (j = 0; j < 4; j++) s[j] = E.an[j];
        for (j = 1; j < 4; j++) { int q = j; while (q > 0 && s[q - 1] > s[q]) { t = s[q]; s[q] = s[q - 1]; s[q - 1] = t; q--; } }
        L = 4 * (int)E.arp_range;
        k = E.arp_k++;
        E.arp_rest = (uint8_t)(E.arp_spice > 0.0f && rndu() < E.arp_spice * 0.3f);
        if (E.arp_rest) return;
        switch (E.arp_mode) {
        case 1: b = (int)(k % (uint32_t)L); break;                                    /* UP */
        case 2: b = L - 1 - (int)(k % (uint32_t)L); down = 1; break;                  /* DOWN */
        case 3: case 4: {                                                             /* UP-DOWN, DOWN-UP (the ends once) */
            int p = L > 1 ? 2 * L - 2 : 1, q = (int)(k % (uint32_t)p);
            b = q < L ? q : p - q;
            down = E.arp_mode == 3 ? q >= L : q < L;                                  /* (v75: going down: the scale's descending notes) */
            if (E.arp_mode == 4) b = L - 1 - b;
            break;
        }
        case 5: b = (int)(rndu() * (float)L); if (b >= L) b = L - 1; break;           /* RANDOM */
        case 6: {                                                                     /* WALK: a step up or down, or stay */
            float r = rndu();
            E.arp_idx += r < 0.4f ? -1.0f : r < 0.8f ? 1.0f : 0.0f;
            if (E.arp_idx < 0.0f) E.arp_idx = 1.0f;
            if (E.arp_idx > (float)(L - 1)) E.arp_idx = (float)(L - 2 < 0 ? 0 : L - 2);
            b = (int)E.arp_idx;
            break;
        }
        case 7: { int q = (int)(k % (uint32_t)L); b = (q & 1) ? L - 1 - (q >> 1) : q >> 1; break; }   /* JUMP: low, high, 2nd, 2nd highest ... */
        case 8: b = (k & 1u) ? L - 1 : (L > 1 ? (int)((k >> 1) % (uint32_t)(L - 1)) : 0); break;       /* PINKY: the top note between each */
        default: break;
        }
        if (E.arp_mode == 9) {                                                        /* CHORD: the whole chord, each tick an octave higher in RANGE */
            for (j = 0; j < 4; j++) E.arp_grp[j] = s[j] + 12.0f * (float)(k % (uint32_t)E.arp_range);
            V = 4;
        } else {
            float oct = E.arp_spice > 0.0f && rndu() < E.arp_spice * 0.25f ? 12.0f : 0.0f;
            for (j = 0; j < V; j++) { int ix = b + j; E.arp_grp[j] = s[ix & 3] + 12.0f * (float)(ix >> 2) + oct; }
        }
        if (down)                                                                     /* v75: the scale's descending notes (Rast's 7th, Ussak's 6th ...) */
            for (j = 0; j < V; j++) {
                int r = (int)(E.arp_grp[j] + 0.5f), pc = ((r - sc_key) % 12 + 12) % 12;
                E.arp_grp[j] += (float)sc_dn[pc] * 0.01f;
            }
        E.arp_n = (uint8_t)V;
    } else if (E.arp_rest) return;
    V = E.arp_n;
    comp = (V == 1 ? 2.0f : V == 2 ? 1.4f : V == 3 ? 1.15f : 1.0f) * 0.7f;   /* v76: 30 % quieter (the arpeggio was louder than the chords, the bass and the drums) */
    for (j = 0; j < 4; j++) {
        voice_t *v = &E.v[j];
        if (j < V) { v->m = v->target = E.arp_grp[j]; v->inc = 0.0f; E.ag[j] = comp; }
        else E.ag[j] = 0.0f;
    }
    per = PER[E.arp_rate] / (half ? 2.0f : 1.0f);
    {
        float strum = E.strum, g = per * d * (0.08f + 0.94f * E.arp_gate);
        E.strum = 0.0f; E.arp_hit = 1;
        hit(accent ? 1.0f : 0.85f - 0.35f * E.arp_acc, g, fm_minf(E.p.atk, 0.006f));
        E.arp_hit = 0; E.strum = strum;
    }
    midi_arp_chord();
}
static void arp_sched(float sl)
{
    static const float PER[6] = {4.0f, 2.0f, 2.6666667f, 1.0f, 1.3333334f, 0.5f};
    float per = PER[E.arp_rate];
    if (E.step == 0 && E.arp_rate != 3u && 0) E.arp_ph = 0.0f;
    if (E.step == 0) E.arp_ph = 0.0f;           /* each bar from its first step: triplets come out even */
    while (E.arp_ph < 1.0f && E.aq_n + 2 <= 16) {
        char c = ARP_PAT[E.arp_pat][E.arp_pi & 15u];
        float at = (E.arp_ph) * sl - E.arp_rem;
        E.arp_pi = (uint8_t)((E.arp_pi + 1u) & 15u);
        if (c != '.') {
            E.aq_d[E.aq_n] = at; E.aq_r[E.aq_n] = (uint8_t)((c == 'X' ? 2 : 0) | (c == 'r' ? 4 : 0)); E.aq_n++;
            if (c == 'r') { E.aq_d[E.aq_n] = at + 0.5f * per * sl; E.aq_r[E.aq_n] = 5; E.aq_n++; }
        }
        E.arp_ph += per;
    }
    E.arp_ph -= 1.0f;
    if (E.arp_ph < 0.0f) E.arp_ph = 0.0f;
}
static int drum_fire(int i);
static void hat_hit(int i, int closed_only);
static void bass_tick(int j);
static void arp_service(uint32_t cn)
{
    uint32_t k, w = 0, n = E.aq_n;
    E.arp_rem = (float)cn;                  /* (a tick fired from here schedules its followers from the start of this chunk) */
    for (k = 0; k < n; k++) {
        float d = E.aq_d[k];
        uint8_t r = E.aq_r[k];
        if (d < 0.5f * (float)CHUNK) {
            if (r & 0x40u) { if (E.active && E.bmotif >= MOTIF_T_SHUFFLE) bass_tick(r & 15); }   /* (a triplet tick of the bass) */
            else if (r & 0x20u) { if (E.drums_on && E.active && !E.rh.hold && E.dr.h[r & 15] > 0.0f) hat_hit(r & 15, 1); }   /* (the second hit of a double hi-hat) */
            else if (r & 0x80u) { if (E.drums_on && E.active && !E.rh.hold && E.dr.trip && drum_fire(r & 15) && !E.last_kick) E.last_kick = 1; }   /* (a triplet tick of the drums) */
            else if (E.active && E.arp_on) arp_fire(r);
        }
        else { E.aq_d[w] = d - (float)cn; E.aq_r[w] = r; w++; }
    }
    E.aq_n = (uint8_t)w;
}
static uint8_t chord_by_step;           /* the loop's chord change on a rhythm step: the step's own hit follows */
/* one tick of a triplet bass riff (index J, 0..11): a note, its ties as long as it lasts */
static void bass_tick(int j)
{
    const char *m = MOTIF_STR[E.bmotif];
    char c = m[j];
    float tick = 60.0f / E.bpm / 3.0f * SR;
    if (c == 'x' || c == 'X' || c == 'o' || c == '5' || c == '7') {
        int k = 1;
        while (j + k < 12 && m[j + k] == '-') k++;
        bass_hit(tick * (float)k * 0.8f, c == 'o' ? 12 : c == '5' ? 7 : c == '7' ? 10 : 0, c == 'X');
    }
}

/* the hi-hat of tick I (closed_only: the second hit of a double hat is always a closed one) */
static void hat_hit(int i, int closed_only)
{
    int open = !closed_only && E.dr.open[i];
    E.h_env = 1.0f;
    E.h_gain = E.dr.h[i] * E.dh * (0.85f + 0.15f * rndu());
    E.h_dec = fm_expf(-1.0f / (fm_maxf(0.003f, open ? E.dr.kit.h_open : E.dr.kit.h_closed) * SR));
    midi_drum(1, open ? 46 : 42, E.dr.h[i]);
}

/* one tick of the drum pattern (index I: a 16th step, or a triplet tick when the pattern is a triplet one); returns 1 when the kick played */
static int drum_fire(int i)
{
    int k1 = 0;
        if (E.dr.k[i] > 0.0f) {
            E.k_tail = E.k_last; E.k_ph = 0.0f; E.k_amp = 1.0f; E.k_pitch = 1.0f;
            E.k_gain = E.dr.k[i] * E.dk;
            E.duck_atk = 1;
            k1 = 1;
            midi_drum(0, 36, E.dr.k[i]);
        }
        if (E.dr.h[i] > 0.0f) {
            hat_hit(i, 0);
            if (E.dr.hh2[i] && E.aq_n < 16) {       /* v69: a double hi-hat: the second hit half a tick (a triplet pattern) or half a step later */
                E.aq_d[E.aq_n] = 0.5f * 60.0f / E.bpm / (E.dr.trip ? 3.0f : 4.0f) * SR - E.arp_rem;
                E.aq_r[E.aq_n] = (uint8_t)(0x20 | i); E.aq_n++;
            }
        }
        if (E.dr.r[i] > 0.0f) { E.r_env = 1.0f; E.r_gain = E.dr.r[i] * E.dr_l; E.r_ph1 = E.r_ph2 = 0.0f; midi_drum(2, 37, E.dr.r[i]); }
        if (E.dr.s[i] > 0.0f) { E.sn_env = E.sn_te = 1.0f; E.sn_gain = E.dr.s[i] * E.dsn; E.sn_ph1 = E.sn_ph2 = 0.0f; midi_drum(3, 38, E.dr.s[i]); }
        if (E.dr.c[i] > 0.0f) { E.cl_age = 0u; E.cl_tail = 1.0f; E.cl_gain = E.dr.c[i] * E.dcl; midi_drum(4, 39, E.dr.c[i]); }
        if (E.dr.t[i] > 0.0f) {          /* an accent a fourth higher than a soft hit */
            E.tm_env = E.tm_drop = 1.0f; E.tm_gain = E.dr.t[i] * E.dtm; E.tm_ph = 0.0f;
            E.tm_pitch = E.dr.t[i] > 0.8f ? 1.335f : 1.0f;
            midi_drum(5, E.dr.t[i] > 0.8f ? 48 : 45, E.dr.t[i]);
        }
        if (E.dr.b[i] > 0.0f) { E.cb_env = 1.0f; E.cb_gain = E.dr.b[i] * E.dbl; E.cb_p1 = E.cb_p2 = 0.0f; midi_drum(6, 56, E.dr.b[i]); }
    return k1;
}

static void on_step(void)
{
    int i = E.step, kick = 0;
    float sl = step_len(i);
    if (E.pg_on && E.pg_n) {             /* the progression: the next chord when this one's steps are done */
        if (E.pg_cnt >= E.pg_steps) {
            E.pg_cnt = 0;
            if (E.pg_rnd && E.pg_n > 1) {   /* random: any other chord */
                int j = (int)(rndu() * (float)(E.pg_n - 1));
                if (j >= E.pg_n - 1) j = E.pg_n - 2;
                E.pg_i = j >= E.pg_i ? j + 1 : j;
            } else E.pg_i = (E.pg_i + 1) % E.pg_n;
            {   /* the same chord again (a loop that ends on its first chord, or one chord alone): a new bar must be heard, so the step hits */
                int pv = (int)((E.pg_i + E.pg_n - 1u) % E.pg_n), same = 1, q;
                for (q = 0; q < 4; q++) if (pg_notes[E.pg_buf][pv][q] != pg_notes[E.pg_buf][E.pg_i][q]) same = 0;
                if (pg_bass[E.pg_buf][pv] != pg_bass[E.pg_buf][E.pg_i]) same = 0;
                E.pg_same = (uint8_t)(same && !E.pg_rnd);
            }
            chord_by_step = !E.rh.hold;
            chord_cmd(pg_notes[E.pg_buf][E.pg_i], pg_bass[E.pg_buf][E.pg_i], E.pg_glide);   /* the GLIDE knob slides the loop's chords too */
            chord_by_step = 0;
        }
        E.pg_cnt++;
    }
    if (E.rh.hold) E.pg_same = 0;        /* (a pad hits again at every chord change anyway) */
    if (E.drums_on && E.active && !E.rh.hold) {      /* the drums play with a rhythm only */
        if (E.dr.trip) {                    /* v68: a triplet pattern: 12 ticks a bar, three to the beat, laid across the 16th steps */
            int jj;
            for (jj = 0; jj < 12; jj++)
                if ((jj * 4) / 3 == i && E.aq_n < 16) {
                    float frac = (float)(jj * 4 - 3 * i) / 3.0f;
                    if (frac <= 0.0f) kick |= drum_fire(jj);
                    else { E.aq_d[E.aq_n] = frac * sl - E.arp_rem; E.aq_r[E.aq_n] = (uint8_t)(0x80 | jj); E.aq_n++; }
                }
        } else kick = drum_fire(i);
    }
    if (E.active && E.arp_on) arp_sched(sl);
    if (E.active && !E.rh.hold && !E.arp_on) {
        float v = E.rh.v[i];
        int nlen = E.rh.len[i];
        if (E.pg_same) { if (v < 0.9f) v = 0.9f; if (nlen < 2) nlen = 2; E.pg_same = 0; }   /* (v47: the bar of a repeated chord starts with a hit) */
        if (v > 0.0f && E.dens < 0.0f && i != 0 && rndu() < -E.dens * 0.75f) v = 0.0f;      /* fewer hits */
        else if (v <= 0.0f && E.dens > 0.0f && (i & 1) && !(E.stage >= 1 && E.stage <= 3)
                 && rndu() < E.dens * 0.5f) { v = 0.45f; nlen = 1; }                        /* ghost hits */
        if (v > 0.0f) {
            float len = 0.0f, g;
            int k;
            for (k = 0; k < nlen; k++)
                len += step_len((i + k) & 15);
            g = fm_minf(len * 1.02f, len * E.rh.gate * E.gatem);
            hit(v * (1.0f - 0.12f * E.swing * 2.0f * rndu()), g, E.rh.atk);
        }
    }
    if (E.active && E.bmotif >= MOTIF_CONTRE) {
        const char *m = MOTIF_STR[E.bmotif];
        if (E.bmotif >= MOTIF_T_SHUFFLE) {              /* v69: a triplet riff: its 12 ticks laid across the 16th steps */
            int jj;
            for (jj = 0; jj < 12; jj++)
                if ((jj * 4) / 3 == i) {
                    float frac = (float)(jj * 4 - 3 * i) / 3.0f;
                    if (frac <= 0.0f) bass_tick(jj);
                    else if (E.aq_n < 16) { E.aq_d[E.aq_n] = frac * sl - E.arp_rem; E.aq_r[E.aq_n] = (uint8_t)(0x40 | jj); E.aq_n++; }
                }
        } else {
            char c = m[i];
            if (c == 'x' || c == 'X' || c == 'o' || c == '5' || c == '7') {
                int k = 1;
                while (i + k < 16 && m[i + k] == '-') k++;
                bass_hit(sl * (float)k * 0.8f, c == 'o' ? 12 : c == '5' ? 7 : c == '7' ? 10 : 0, c == 'X');
            }
        }
    }
    E.last_step = i;
    E.last_step_ms = now_ms();
    E.last_kick = kick;
    if (!need_run())
        E.running = 0;
}

static void chord_cmd(const float *notes, float bass, float glide)
{
    float gc = glide * SR / (float)CHUNK;
    if (!E.active) {
        E.active = 1;
        set_notes(notes, bass, 0.0f);
        E.fade_left = 0.0f;
        E.pending = 0;
        if (E.rh.hold && !E.arp_on) hit(1.0f, 1e9f, 0.0f);
        if (E.bmotif == MOTIF_TENUE) bass_hit(1e9f, 0, 0);
        if (E.arp_on) { E.arp_k = 0; E.arp_pi = 0; E.arp_ph = 0.0f; E.aq_n = 0; midi_arp_chord(); }
        check_run();
        return;
    }
    if (gc >= 1.0f) { set_notes(notes, bass, gc); midi_retarget(); return; }
    if (E.e > 0.002f && E.stage >= 1 && E.stage <= 3) {
        /* a note sounds (a rhythm's hit, a held pad), and the chord changes: the new notes at once, the level kept, a
         * fresh hit riding on it (its attack starts from where the level is, not from silence: no dip, where a fade
         * to zero and a new attack used to leave a gap of about 10 ms with the glide off). The oscillators' phases
         * carry on, so the switch does not click; a plucked string is plucked again on top of what still rings. */
        E.pending = 0;
        E.fade_left = 0.0f;
        set_notes(notes, bass, 0.0f);
        if (!chord_by_step && !E.arp_on) hit(E.vel, fm_maxf(E.gate_left, SR * 0.04f), 0.0f);
        return;
    }
    if (E.e > 0.002f) {                 /* a quick fade, then the new chord as a fresh hit */
        copy(E.pend_notes, notes, sizeof E.pend_notes);
        E.pend_bass = bass;
        E.pending = 1;
        E.retrig = E.stage >= 1 && E.stage <= 3 && !E.arp_on;
        if (E.fade_left <= 0.0f) E.fade_left = E.fade_len;
    } else {
        set_notes(notes, bass, 0.0f);
    }
}

static void rv_decay(float amt);
static void run_commands(void)
{
    while (cq_tail != cq_head) {
        const cmd_t *c = &cq[cq_tail];
        switch (c->t) {
        case CMD_SOUND: E.p = c->u.s; break;
        case CMD_RHYTHM:
            E.rh = c->u.r;
            if (E.active) {
                if (E.rh.hold && !E.arp_on) hit(1.0f, 1e9f, 0.0f);
                else E.gate_left = 0.0f;
            }
            check_run();
            break;
        case CMD_CHORD: chord_cmd(c->u.c.notes, c->u.c.bass, c->u.c.glide); break;
        case CMD_STOP:
            E.pg_on = 0;
            E.active = 0;
            if (E.stage >= 1 && E.stage <= 3) E.gate_left = 0.0f;
            if (E.bstage >= 1 && E.bstage <= 2) E.bgate = 0.0f;
            if (E.mwhole) { midi_chord_off(); midi_bass_off(); }   /* whole notes: the stop is what ends them */
            check_run();
            break;
        case CMD_PARAMS:
            E.bpm = c->u.p.bpm; E.cut = c->u.p.cut; E.q = c->u.p.q;
            E.side = c->u.p.side; E.drums_on = c->u.p.drums;
            check_run();
            E.dl_time = fm_minf(0.75f * 60.0f / E.bpm * SR, (float)(DL_N - 2u));
            break;
        case CMD_GLIDE: E.pg_glide = c->u.m; break;
        case CMD_MIDIMODE:
            {   static const uint8_t MM_SYN[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 1};      /* v58: state 9: whole chords, the bass groove and the synth groove */
                static const uint8_t MM_BRIFF[10] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1};     /* v57: state 8: whole chords, the bass as its groove */
                static const uint8_t MM_MODE[10] = {0, 1, 2, 0, 0, 1, 1, 0, 0, 0};         /* v54: the state: 0 whole, 1 as played, 2 clock only, 3 whole + bass up, 4 whole + down, 5 as played + up, 6 down, 7 (v56) one channel: whole, bass down */
                static const int8_t MM_OCT[10] = {0, 0, 0, 12, -12, 12, -12, -12, 0, 0};
                uint8_t s7 = c->u.mm > 9u ? 0u : c->u.mm, one = s7 == 7u;
                if (E.msyn != MM_SYN[s7]) { midi_gv_off(); E.msyn = MM_SYN[s7]; }
                if (E.mbriff != MM_BRIFF[s7]) { midi_bass_off(); E.mbriff = MM_BRIFF[s7]; }
                if (E.mone != one) {                                                  /* (the channel changes: what sounds is ended on the old one) */
                    int dk;
                    midi_chord_off(); midi_bass_off();
                    for (dk = 0; dk < 8; dk++) if (md_left[dk]) { midi_off(md_note[dk], MCH_DRUMS); md_left[dk] = 0; }
                    md_any = 0;
                    E.mone = one;
                }
                if (E.moct != MM_OCT[s7]) midi_bass_off();                           /* (the bass note out was the other octave's) */
                E.moct = MM_OCT[s7];
                E.mwhole = MM_MODE[s7] == 0u; E.mnone = MM_MODE[s7] == 2u;
            }
            if (E.mnone) { midi_chord_off(); midi_bass_off(); }   /* clock only: whatever still sounds is ended */
            break;
        case CMD_FX2: E.rot = c->u.f2.rot; E.ch2 = c->u.f2.ch; E.plate = c->u.f2.pl; E.hall = c->u.f2.hl; break;
        case CMD_FX: E.rev = c->u.f.rev; E.del = c->u.f.del; E.trem = c->u.f.trem; E.chorus = c->u.f.chorus; rv_decay(E.rev); break;
        case CMD_ARP: {
            uint8_t was = E.arp_on, m = c->u.ar[0] > 9u ? 9u : c->u.ar[0];
            E.arp_mode = m;
            E.arp_rate = c->u.ar[1] > 5u ? 3u : c->u.ar[1];
            E.arp_range = c->u.ar[2] < 1u ? 1u : c->u.ar[2] > 4u ? 4u : c->u.ar[2];
            E.arp_gate = (float)(c->u.ar[3] > 100u ? 100u : c->u.ar[3]) * 0.01f;
            E.arp_vox = c->u.ar[4] < 1u ? 1u : c->u.ar[4] > 4u ? 4u : c->u.ar[4];
            E.arp_pat = c->u.ar[5] >= NARPPAT ? 0u : c->u.ar[5];
            E.arp_acc = (float)(c->u.ar[6] > 100u ? 100u : c->u.ar[6]) * 0.01f;
            E.arp_spice = (float)(c->u.ar[7] > 100u ? 100u : c->u.ar[7]) * 0.01f;
            E.arp_on = m != 0u;
            if (E.arp_on && !was) { E.arp_k = 0; E.arp_pi = 0; E.arp_ph = 0.0f; E.aq_n = 0; E.arp_idx = 0.0f; }
            if (!E.arp_on && was) {                       /* back to the chord's own rhythm */
                int q;
                E.aq_n = 0;
                for (q = 0; q < 4; q++) { E.ag[q] = 1.0f; E.v[q].target = E.v[q].m = E.an[q]; E.v[q].inc = 0.0f; }
                midi_gv_off();
                if (E.active) { if (E.rh.hold) hit(1.0f, 1e9f, 0.0f); else E.gate_left = 0.0f; }
            }
            if (E.arp_on && E.active) midi_arp_chord();
            check_run();
            break;
        }
        case CMD_MUFFLE: E.muf_t = c->u.m; break;
        case CMD_BLIP:
            E.bl_kind = c->u.blip; E.bl_env = 1.0f; E.bl_ph = E.bl_ph2 = 0.0f;
            if (E.bl_kind == BLIP_PLOP) { E.bl_f = 320.0f; E.bl_df = 1.0006f; E.bl_dec = 0.99972f; }
            else { E.bl_f = 880.0f; E.bl_df = 1.0f; E.bl_dec = 0.99905f; }
            break;
        case CMD_GROOVE:
            E.swing = c->u.g.swing * 0.3f; E.dens = c->u.g.dens;
            E.gatem = 0.2f + 1.6f * c->u.g.gate; E.strum = c->u.g.strum;
            break;
        case CMD_DRUMS: E.dr = c->u.d.d; E.dk = c->u.d.k; E.dh = c->u.d.h; E.dr_l = c->u.d.r; break;
        case CMD_BASS: {
            uint8_t was = E.bmotif;
            if (c->u.b.sound != E.bsound || c->u.b.motif != E.bmotif) midi_bass_off();
            E.bsound = c->u.b.sound; E.bmotif = c->u.b.motif; E.blevel = c->u.b.level;
            E.bcut = 55.0f * fm_exp2f(c->u.b.cut * 6.6f);        /* 55 Hz .. 5.4 kHz */
            if (E.active && E.bmotif == MOTIF_TENUE && was != MOTIF_TENUE) bass_hit(1e9f, 0, 0);
            check_run();
            break;
        }
        case CMD_DRUMS2: E.dsn = c->u.d2.s; E.dcl = c->u.d2.c; E.dtm = c->u.d2.t; E.dbl = c->u.d2.b; break;
        case CMD_MIX: E.syn_t = c->u.x.syn; E.mst_t = c->u.x.mst; break;
        case CMD_PROG:
            E.pg_buf = c->u.pg.buf; E.pg_n = c->u.pg.n; E.pg_steps = c->u.pg.steps ? c->u.pg.steps : 16u;
            E.pg_rnd = c->u.pg.rnd;
            if (E.pg_on && E.pg_n) {         /* playing: the chord under way at once in its new voicing */
                if (E.pg_i >= E.pg_n) E.pg_i = 0;
                chord_cmd(pg_notes[E.pg_buf][E.pg_i], pg_bass[E.pg_buf][E.pg_i], 0.0f);
            }
            break;
        case CMD_PROG_RUN:
            if (c->u.pg.n && E.pg_n) {
                E.pg_i = 0;
                /* already running: the first change on the next bar line (or half / quarter, with shorter chords) */
                E.pg_cnt = E.running ? (uint8_t)(E.step % (E.pg_steps < 16u ? E.pg_steps : 16u)) : 0u;
                E.pg_on = 1;
                chord_cmd(pg_notes[E.pg_buf][0], pg_bass[E.pg_buf][0], 0.0f);
                check_run();
            } else E.pg_on = 0;
            break;
        case CMD_PANIC: E.pg_on = 0; E.active = 0; E.running = 0; E.e = 0.0f; E.stage = 0; midi_chord_off(); midi_bass_off(); break;
        case CMD_SYNC: {    /* a beat of the outside clock: step (even) began at_ms (plat_ms) */
            int st = c->u.y.step;
            float a, len;
            if (st < 0) { E.clocked = 0; break; }
            a = (float)(plat_ms() - c->u.y.at_ms) * (SR / 1000.0f);
            len = step_len(st);
            if (a < 0.0f || a >= len) break;            /* (too late to place) */
            if (E.clocked && E.running && E.step == st) E.step_left = -a;   /* not played yet: now */
            else { E.step = (st + 1) & 15; E.step_left = len - a; }
            E.clocked = 1;
            break;
        }
        }
        __asm__ volatile("" ::: "memory");
        cq_tail = (cq_tail + 1u) % QN;
    }
}

/* the hall's decay (RT60) from the reverb knob: 3 s .. 10 s. Per line: 10^(-3 len / (SR T60)) */
static void rv_decay(float amt)
{
    int i;
    float t60 = 3.0f + 7.0f * amt;
    for (i = 0; i < 4; i++) E.rv_g[i] = fm_exp2f(-3.0f * 3.321928f * (float)RV_LEN[i] / (SR * t60));
}

void eng_init(void)
{
    int i;
    zero(&E, sizeof E);
    zero(ks_buf, sizeof ks_buf);
    zero(ch_buf, sizeof ch_buf);
    zero(dl_buf, sizeof dl_buf);
    zero(rv_pre, sizeof rv_pre);
    rvs_zero(&RVP); rvs_zero(&RVH); zero(rot_buf, sizeof rot_buf);
    rvs_decay(&RVP, 2.0f); rvs_decay(&RVH, 2.8f);
    for (i = 0; i < 4; i++) {
        zero(rv_line[i], RV_LEN[i] * sizeof(int16_t));
        zero(ap_buf[i], AP_LEN[i] * sizeof(float));
        E.v[i].m = E.v[i].target = 60.0f;
        E.v[i].p1 = 0.13f * (float)i;
        E.v[i].p2 = 0.37f * (float)i;
        E.v[i].p3 = 0.61f * (float)i;
    }
    E.bm = E.btarget = 36.0f;
    E.bmul = 1.0f;
    E.rng = 0x1234567u;
    E.cut = 3800.0f; E.q = 1.0f; E.bpm = 118.0f;
    E.rh.hold = 1;
    E.fade_len = 0.012f * SR;                /* v45: 12 ms (was 4): a low chord faded in 4 ms ended with a thump */
    E.last_step = -1;
    E.gatem = 1.0f;
    for (i = 0; i < 4; i++) { E.mv[i] = MIDI_NONE; E.mg[i] = MIDI_NONE; }
    E.mb = MIDI_NONE;
    E.dr.kit.k_base = 62.0f; E.dr.kit.k_sweep = 95.0f; E.dr.kit.k_pdec = 0.018f; E.dr.kit.k_dec = 0.052f;
    E.dr.kit.k_drive = 1.6f; E.dr.kit.h_tone = 0.5f; E.dr.kit.h_closed = 0.016f; E.dr.kit.h_open = 0.09f;
    E.dr.kit.r_f1 = 1720.0f; E.dr.kit.r_f2 = 480.0f; E.dr.kit.r_dec = 0.008f; E.dr.kit.r_noise = 0.25f;
    E.dr.kit.sn_f = 190.0f; E.dr.kit.sn_noise = 0.7f; E.dr.kit.sn_dec = 0.16f; E.dr.kit.cl_dec = 0.15f;
    E.dr.kit.tm_f = 110.0f; E.dr.kit.tm_dec = 0.28f; E.dr.kit.cb_dec = 0.22f;
    E.dsn = E.dcl = E.dtm = E.dbl = 0.7f;
    E.bsound = BASS_ROND; E.blevel = 0.6f; E.bcut = 600.0f;
    for (i = 0; i < 4; i++) { E.sg[i] = 1.0f; E.ag[i] = 1.0f; }
    E.arp_rate = 3u; E.arp_range = 2u; E.arp_vox = 1u; E.arp_acc = 0.4f; E.arp_gate = 0.55f;
    E.dl_time = 0.75f * 60.0f / 118.0f * SR;
    E.jc_dl = E.jc_dr = 0.0035f * SR;
    E.syn_t = E.syn_g = E.mst_t = E.mst_g = 1.0f;
    rv_decay(0.0f);
    E.p.engine = ENGINE_SUB; E.p.sus = 1.0f; E.p.atk = 0.01f; E.p.rel = 0.5f; E.p.dec = 0.3f; E.p.level = 1.0f;
    E.p.bass = 0.45f; E.p.mix2 = 0.5f; E.p.ratio = 1.0f; E.p.idx = 1.0f; E.p.idec = 0.4f; E.p.bright = 0.6f;
    E.p.damp = 0.996f; E.p.fdec = 0.3f; E.p.wob_rate = 0.3f;
}

/* a 16-bit line read d (fractional) behind w, back to floats by 1 / scale */
static inline float rd16(const int16_t *b, uint32_t n, uint32_t w, float d, float inv)
{
    float rp = (float)w - d, fr, a, c;
    uint32_t i0;
    uint32_t i1;
    while (rp < 0.0f) rp += (float)n;
    i0 = (uint32_t)rp;
    fr = rp - (float)i0;
    if (i0 >= n) i0 -= n;               /* (no divisions: this runs several times a sample) */
    i1 = i0 + 1u == n ? 0u : i0 + 1u;
    a = (float)b[i0];
    c = (float)b[i1];
    return (a + (c - a) * fr) * inv;
}

static inline float rd_line(const float *b, uint32_t n, uint32_t w, float d)   /* fractional read d behind w */
{
    float rp = (float)w - d;
    int32_t i0;
    float fr, a, c;
    while (rp < 0.0f) rp += (float)n;
    uint32_t u0, u1;
    i0 = (int32_t)rp;
    fr = rp - (float)i0;
    u0 = (uint32_t)i0; if (u0 >= n) u0 -= n;
    u1 = u0 + 1u == n ? 0u : u0 + 1u;
    a = b[u0];
    c = b[u1];
    return a + (c - a) * fr;
}

/* FX page 2, kept out of the render loop (not inlined: the loop stays small and fast) */
static void __attribute__((noinline)) fx2_stereo(float l, float r)
{
    if (E.ch2 > 0.0005f) {  /* chorus 2: two slow, long delays, one to each side (an ensemble-style chorus) */
        float w = E.ch2 * 0.9f;
        E.c2_d1 += E.c2_s1; E.c2_d2 += E.c2_s2;
        l += w * rd_line(ch_buf, CH_N, E.ch_w, E.c2_d1);
        r += w * rd_line(ch_buf, CH_N, E.ch_w, E.c2_d2);
    }
    if (E.rot > 0.0005f) {   /* rotary speaker */
        float m = (l + r) * 0.5f, lo, hi, hd;
        E.rot_lo += 0.0985f * (m - E.rot_lo);
        lo = E.rot_lo; hi = m - lo;
        rot_buf[E.rot_w] = hi;
        E.rot_dh += E.rot_sdh; E.rot_hl += E.rot_shl; E.rot_hr += E.rot_shr; E.rot_dl += E.rot_sdl; E.rot_dr += E.rot_sdr;
        hd = rd_line(rot_buf, 64u, E.rot_w, E.rot_dh);
        E.rot_w = (E.rot_w + 1u) & 63u;
        l = hd * E.rot_hl + lo * E.rot_dl;
        r = hd * E.rot_hr + lo * E.rot_dr;
    }
    E.fx_l = l; E.fx_r = r;
}
static void __attribute__((noinline)) fx2_verbs(float l, float r)
{
    float pl = 0.0f, pr = 0.0f, hl = 0.0f, hr = 0.0f;
    if (E.pl_tail) rvs_run(&RVP, (l + r) * 0.5f * (E.plate * 0.8f), &pl, &pr);
    if (E.hl_tail) rvs_run(&RVH, (l + r) * 0.5f * (E.hall * 0.8f), &hl, &hr);
    E.fx_l = pl + hl; E.fx_r = pr + hr;
}

void eng_render(int32_t *lr, uint32_t n, float gain)
{
    const sound_t *p = &E.p;
    uint32_t c0, s, i;
    float lvl_acc = 0.0f;
    run_commands();
    {
        float dC = fm_expf(-1.0f / (fm_maxf(0.005f, p->dec) * SR * 0.3f));
        float rC = fm_expf(-1.0f / (fm_maxf(0.004f, E.rel_s / SR) * SR * 0.25f));
        float fC = fm_expf(-1.0f / (fm_maxf(0.01f, p->fdec) * SR * 0.33f));
        float iC = fm_expf(-1.0f / (fm_maxf(0.01f, p->idec) * SR * 0.33f));
        const float duckC = 0.99974808f;          /* exp(-1 / (0.09 s)) */
        const float duckA = 0.00565385f;          /* 1 - exp(-1 / (4 ms)) */
        const float tailC = 0.99247253f;          /* exp(-1 / (3 ms)) */
        const kit_t *kt = &E.dr.kit;
        const float kDecay = fm_expf(-1.0f / (fm_maxf(0.01f, kt->k_dec) * SR));    /* the kick's body */
        const float kPdecay = fm_expf(-1.0f / (fm_maxf(0.002f, kt->k_pdec) * SR)); /* its pitch drop */
        const float hpC = 0.25f + 0.55f * kt->h_tone;
        const float rDec = fm_expf(-1.0f / (fm_maxf(0.002f, kt->r_dec) * SR));
        const float snD = fm_expf(-1.0f / (fm_maxf(0.01f, kt->sn_dec) * SR));            /* the snare's noise */
        const float snT = fm_expf(-1.0f / (fm_maxf(0.01f, kt->sn_dec * 0.45f) * SR));    /* and its tone, quicker */
        const float clD = fm_expf(-1.0f / (fm_maxf(0.02f, kt->cl_dec) * SR));            /* the clap's tail */
        const float tmD = fm_expf(-1.0f / (fm_maxf(0.02f, kt->tm_dec) * SR));
        const float tmP = fm_expf(-1.0f / (0.03f * SR));                                 /* the tom's pitch drop */
        const float cbD = fm_expf(-1.0f / (fm_maxf(0.02f, kt->cb_dec) * SR));
        const uint32_t cl_b = (uint32_t)(0.009f * SR), cl_end = 3u * cl_b;               /* three bursts, 9 ms apart */
        const int eng = p->engine;
        const float lvl = p->level * (eng == ENGINE_FM ? 0.16f : eng == ENGINE_PLUCK ? 0.30f : 0.11f);
        const float kdamp = 1.0f / fm_maxf(0.3f, E.q * (p->reso > 0.0f ? p->reso : 1.0f));
        const float ang = E.rev * 1.5707963f;
        const float dry = fm_maxf(0.18f, fm_cosf(ang)), rsend = fm_sinf(ang) * 1.1f;
        const float dsend = E.del * 0.7f, cw = fm_minf(1.3f, p->chorus * 0.8f + E.chorus * 1.1f);
        const float rv_damp = 0.47f;              /* ~4.5 kHz in the hall's loop: a soft, dark cloud */
        const float tp_fb = 0.3f + 0.62f * E.del;  /* tape: more knob, more repeats (saturation keeps them tame) */
        const float ph_fb = 0.2f + 0.5f * E.trem, ph_mix = fm_minf(0.5f, E.trem);   /* phaser */
        const float jw = cw * 0.85f;               /* Juno chorus: the wet's level */
        /* Juno chorus modes from the CHORUS knob: I (0.51 Hz), II (0.86 Hz), I + II (9.75 Hz, shallow) */
        const float jrate = E.chorus > 0.8f ? 9.75f : E.chorus > 0.4f ? 0.863f : 0.513f;
        const float jdep = E.chorus > 0.8f ? 0.00045f : 0.00185f;

        for (c0 = 0; c0 < n; c0 += CHUNK) {
            uint32_t cn = n - c0 < CHUNK ? n - c0 : CHUNK;
            float inc1[4], inc2[4], inc3[4], incc[4], incm[4], ksL[4], binc;
            float wob = p->wob * 0.01f * fm_sin_turns(E.wob_ph), fc, ch1, ch2, phc, tp_t, rv_m1, rv_m3;
            E.wob_ph += p->wob_rate * (float)cn / SR;
            if (E.aq_n) arp_service(cn);
            if (E.wob_ph >= 1.0f) E.wob_ph -= 1.0f;
            for (i = 0; i < 4; i++) {           /* pitches for this chunk */
                voice_t *v = &E.v[i];
                float m;
                if (v->inc != 0.0f) {
                    v->m += v->inc;
                    if ((v->inc > 0.0f && v->m >= v->target) || (v->inc < 0.0f && v->m <= v->target)) {
                        v->m = v->target; v->inc = 0.0f;
                    }
                }
                m = v->m + wob;
                if (eng == ENGINE_SUB) {
                    inc1[i] = mtof(m - p->det * 0.005f) / SR;
                    inc2[i] = mtof(m + p->oct2 + p->det * 0.005f) / SR;
                    if (p->mix3 > 0.0f) inc3[i] = mtof(m + p->oct3 + p->det3 * 0.01f) / SR;
                } else if (eng == ENGINE_FM) {
                    incc[i] = mtof(m) / SR;
                    incm[i] = incc[i] * p->ratio;
                } else {
                    ksL[i] = fm_minf(SR / mtof(m), (float)(KS_N - 4u));
                }
            }
            if (E.binc != 0.0f) {
                E.bm += E.binc;
                if ((E.binc > 0.0f && E.bm >= E.btarget) || (E.binc < 0.0f && E.bm <= E.btarget)) {
                    E.bm = E.btarget; E.binc = 0.0f;
                }
            }
            binc = mtof(E.bm) / SR;
            {   /* the bass's filter, its envelope and the tremolo phase for this chunk */
                int bs = E.bsound;
                const bass_def_t *bd = bs >= BN0 ? &BASS_DEF[bs - BN0] : 0;
                float famt = bd ? bd->famt : bs == BASS_ACID ? 3.6f : bs == BASS_PLUCK ? 2.6f : bs == BASS_FM ? 0.0f : 0.6f;
                float tau = bd ? bd->tau : bs == BASS_ACID ? 0.16f : bs == BASS_PLUCK ? 0.09f : 0.25f;
                float bfc = E.bcut * fm_exp2f(famt * E.bfenv);
                if (bd) {
                    if (bd->wob > 0.0f) {               /* the wobble: the cutoff swung in eighth notes */
                        E.bw_ph += E.bpm * (2.0f / 60.0f) * (float)cn / SR; if (E.bw_ph >= 1.0f) E.bw_ph -= 1.0f;
                        bfc *= fm_exp2f(bd->wob * fm_sin_turns(E.bw_ph));
                    }
                    if (bd->ladder) bfc *= 1.4f;        /* two stages: each a little higher for the same -3 dB point */
                }
                bfc = fm_minf(SR * 0.45f, bfc);
                E.bg = fm_tanf(3.14159265f * bfc / SR);
                E.bk = bd ? bd->k : bs == BASS_ACID ? 0.18f : bs == BASS_REESE ? 0.9f : 1.3f;
                E.bfenv *= fm_expf(-(float)cn / (tau * SR));
                if (E.bfenv < 1e-5f) E.bfenv = 0.0f;
                E.bic1 = fm_flush(E.bic1); E.bic2 = fm_flush(E.bic2); E.bic3 = fm_flush(E.bic3); E.bic4 = fm_flush(E.bic4);
                E.bprev = fm_flush(E.bprev);
                E.ml = fm_flush(E.ml); E.mr = fm_flush(E.mr);
                E.muf += (E.muf_t - E.muf) * 0.03f;
                E.h_lp = fm_flush(E.h_lp); E.h_lp2 = fm_flush(E.h_lp2);
                E.tr_ph += E.bpm * (2.0f / 60.0f) * (float)cn / SR; if (E.tr_ph >= 1.0f) E.tr_ph -= 1.0f;
            }
            E.ic1 = fm_flush(E.ic1); E.ic2 = fm_flush(E.ic2); E.dl_lp = fm_flush(E.dl_lp);
            E.rv_hpl = fm_flush(E.rv_hpl); E.rv_hpr = fm_flush(E.rv_hpr); E.k_tail = fm_flush(E.k_tail);
            E.duck = fm_flush(E.duck);
            for (i = 0; i < 4; i++) { E.rv_lp[i] = fm_flush(E.rv_lp[i]); E.v[i].prev = fm_flush(E.v[i].prev); E.v[i].last = fm_flush(E.v[i].last); }
            fc = E.cut * fm_exp2f(p->fenv * E.fenv * E.vel);
            if (p->flfo > 0.0f) {                 /* a slow sweep of the cutoff, so a pad is never static */
                E.fl_ph += p->flfo_rate * (float)cn / SR; if (E.fl_ph >= 1.0f) E.fl_ph -= 1.0f;
                fc *= fm_exp2f(p->flfo * fm_sin_turns(E.fl_ph));
            }
            if (p->ladder) fc *= 1.4f;            /* two stages: each one a little higher for the same -3 dB point */
            fc = fm_minf(SR * 0.45f, fc);
            if (eng == ENGINE_PLUCK) fc = fm_minf(fc, 2400.0f);   /* plucked strings: their own ceiling, never harsh */
            E.g = fm_tanf(3.14159265f * fc / SR);
            if (p->pwm > 0.0f) {                  /* the pulse width swings around 0.5 */
                E.pw_ph += p->pwm_rate * (float)cn / SR; if (E.pw_ph >= 1.0f) E.pw_ph -= 1.0f;
                E.pw = 0.5f + p->pwm * fm_sin_turns(E.pw_ph);
            } else E.pw = 0.5f;
            E.ic3 = fm_flush(E.ic3); E.ic4 = fm_flush(E.ic4);
            E.sn_lp = fm_flush(E.sn_lp); E.cl_lp1 = fm_flush(E.cl_lp1); E.cl_lp2 = fm_flush(E.cl_lp2);
            E.cb_lp = fm_flush(E.cb_lp);
            /* Juno chorus: a triangle moves the delay (3.5 ms +- 1.85, I + II +- 0.45), left and right opposite; the
             * delays glide sample by sample to this chunk's end */
            E.jc_ph += jrate * (float)cn / SR; if (E.jc_ph >= 1.0f) E.jc_ph -= 1.0f;
            {
                float tri = 1.0f - 4.0f * fm_fabsf(E.jc_ph - 0.5f);
                ch1 = ((0.0035f + jdep * tri) * SR - E.jc_dl) / (float)cn;
                ch2 = ((0.0035f - jdep * tri) * SR - E.jc_dr) / (float)cn;
            }
            /* phaser: one sweep every two bars, 180 Hz .. 1.65 kHz, four first-order allpasses */
            E.ph_ph += E.bpm * (1.0f / 480.0f) * (float)cn / SR; if (E.ph_ph >= 1.0f) E.ph_ph -= 1.0f;
            {
                float pf = 180.0f * fm_exp2f(3.2f * (0.5f + 0.5f * fm_sin_turns(E.ph_ph))), pt = fm_tanf(3.14159265f * pf / SR);
                phc = (pt - 1.0f) / (pt + 1.0f);
            }
            /* tape: wow (0.6 Hz, 0.35 %) and two flutters (6.5 Hz, 0.2 ms and 9.7 Hz, 0.08 ms: v69, a little more, and not a pure sine) on the delay time */
            E.tp_wow += 0.6f * (float)cn / SR; if (E.tp_wow >= 1.0f) E.tp_wow -= 1.0f;
            E.tp_flut += 6.5f * (float)cn / SR; if (E.tp_flut >= 1.0f) E.tp_flut -= 1.0f;
            E.tp_flut2 += 9.7f * (float)cn / SR; if (E.tp_flut2 >= 1.0f) E.tp_flut2 -= 1.0f;
            tp_t = fm_minf(E.dl_time * (1.0f + 0.0035f * fm_sin_turns(E.tp_wow)) + 0.0002f * SR * fm_sin_turns(E.tp_flut) + 0.00008f * SR * fm_sin_turns(E.tp_flut2),
                           (float)(DL_N - 4u));
            /* the hall's slow movement: two lines read +-7 samples around 16 behind their end */
            E.rv_mph += 0.43f * (float)cn / SR; if (E.rv_mph >= 1.0f) E.rv_mph -= 1.0f;
            rv_m1 = 16.0f + 7.0f * fm_sin_turns(E.rv_mph);
            rv_m3 = 16.0f + 7.0f * fm_sin_turns(E.rv_mph + 0.37f);
            /* the delay and the hall: computed while their knob is up, and 12 s more for their tails */
            if (dsend > 0.0f) E.dl_tail = (uint32_t)(12.0f * SR); else E.dl_tail = E.dl_tail > cn ? E.dl_tail - cn : 0u;
            if (rsend > 0.0f) E.rv_tail = (uint32_t)(12.0f * SR); else E.rv_tail = E.rv_tail > cn ? E.rv_tail - cn : 0u;
            /* FX page 2: the plate's and the hall's tails; chorus 2's two delays (16 and 22 ms, each moved by a slow sine,
             * gliding to this chunk's end); the rotary's speed (a slow ramp, like the rotors') and its gains and delay */
            if (E.plate > 0.0f) E.pl_tail = (uint32_t)(12.0f * SR); else E.pl_tail = E.pl_tail > cn ? E.pl_tail - cn : 0u;
            if (E.hall > 0.0f) E.hl_tail = (uint32_t)(12.0f * SR); else E.hl_tail = E.hl_tail > cn ? E.hl_tail - cn : 0u;
            if (E.ch2 > 0.0005f) {
                float t1, t2;
                E.c2_ph1 += 0.37f * (float)cn / SR; if (E.c2_ph1 >= 1.0f) E.c2_ph1 -= 1.0f;
                E.c2_ph2 += 0.53f * (float)cn / SR; if (E.c2_ph2 >= 1.0f) E.c2_ph2 -= 1.0f;
                t1 = (0.016f + 0.0035f * fm_sin_turns(E.c2_ph1)) * SR;
                t2 = (0.022f + 0.0035f * fm_sin_turns(E.c2_ph2)) * SR;
                if (E.c2_d1 < 1.0f) { E.c2_d1 = t1; E.c2_d2 = t2; }
                E.c2_s1 = (t1 - E.c2_d1) / (float)cn;
                E.c2_s2 = (t2 - E.c2_d2) / (float)cn;
            } else E.c2_d1 = 0.0f;
            if (E.rot > 0.0005f) {
                float tgt = 0.8f + 5.9f * E.rot, sn, cs, dh, gl, gr, dl, dr;
                E.rot_spd += (tgt - E.rot_spd) * (E.rot_spd < 0.1f ? 1.0f : 0.0008f);
                E.rot_ph += E.rot_spd * (float)cn / SR; if (E.rot_ph >= 1.0f) E.rot_ph -= 1.0f;
                sn = fm_sin_turns(E.rot_ph); cs = fm_sin_turns(E.rot_ph + 0.25f);
                dh = (0.0004f + 0.0004f * sn) * SR;             /* the horn's distance (doppler), up to 0.8 ms */
                gl = 0.70f + 0.30f * sn; gr = 0.70f + 0.30f * cs;                   /* the horn's two microphones */
                dl = 0.85f + 0.15f * fm_sin_turns(E.rot_ph * 0.85f);                /* the drum, slower and shallower */
                dr = 0.85f + 0.15f * fm_sin_turns(E.rot_ph * 0.85f + 0.25f);
                if (E.rot_dh < 0.0001f) { E.rot_dh = dh; E.rot_hl = gl; E.rot_hr = gr; E.rot_dl = dl; E.rot_dr = dr; }
                E.rot_sdh = (dh - E.rot_dh) / (float)cn; E.rot_shl = (gl - E.rot_hl) / (float)cn; E.rot_shr = (gr - E.rot_hr) / (float)cn;
                E.rot_sdl = (dl - E.rot_dl) / (float)cn; E.rot_sdr = (dr - E.rot_dr) / (float)cn;
            } else { E.rot_dh = 0.0f; E.rot_spd = 0.0f; }
            { uint32_t k; for (k = 0; k < 4u; k++) { RVP.lp[k] = fm_flush(RVP.lp[k]); RVH.lp[k] = fm_flush(RVH.lp[k]); }
              RVP.hpl = fm_flush(RVP.hpl); RVP.hpr = fm_flush(RVP.hpr); RVH.hpl = fm_flush(RVH.hpl); RVH.hpr = fm_flush(RVH.hpr);
              E.rot_lo = fm_flush(E.rot_lo); }
            E.syn_g += 0.2f * (E.syn_t - E.syn_g);
            E.mst_g += 0.2f * (E.mst_t - E.mst_g);
            for (i = 0; i < 4; i++) E.ph_z[i] = fm_flush(E.ph_z[i]);
            E.ph_last = fm_flush(E.ph_last); E.jc_lpl = fm_flush(E.jc_lpl); E.jc_lpr = fm_flush(E.jc_lpr);
            E.dl_hp = fm_flush(E.dl_hp);

            for (s = c0; s < c0 + cn; s++) {
                float sum = 0.0f, y, bass, kv = 0.0f, fade = 1.0f, l, r, dh_l, dh_r;
                float susL = p->sus * E.vel;
                /* transport */
                if (E.running || E.clocked) {
                    if (E.step_left <= 0.0f) {
                        E.arp_rem = (float)(c0 + cn - s);
                        if (E.running) on_step();
                        E.step_left += step_len(E.step);
                        E.step = (E.step + 1) & 15;
                    }
                    E.step_left -= 1.0f;
                }
                if (md_any) midi_drums_tick();
                if (E.running && !E.clocked) {     /* MIDI clock out */
                    if (!E.clk_on) { E.clk_on = 1; E.clk_left = 0.0f; midi_rt(0xFAu); }
                    if (E.clk_left <= 0.0f) { midi_rt(0xF8u); E.clk_left += SR * 2.5f / E.bpm; }
                    E.clk_left -= 1.0f;
                } else if (E.clk_on) { E.clk_on = 0; midi_rt(0xFCu); }
                /* amp envelope */
                switch (E.stage) {
                case 1: E.e += E.vel / E.atk_s; if (E.e >= E.vel) { E.e = E.vel; E.stage = 2; } break;
                case 2: E.e = susL + (E.e - susL) * dC; if (fm_fabsf(E.e - susL) < 1e-4f) E.stage = 3; break;
                case 3: E.e = susL; break;
                case 4: E.e *= rC; if (E.e < 1e-5f) { E.e = 0.0f; E.stage = 0; } break;
                default: break;
                }
                if (E.stage >= 1 && E.stage <= 3) {
                    E.gate_left -= 1.0f;
                    if (E.gate_left <= 0.0f) {
                        E.stage = 4;
                        if (E.msyn || E.arp_on) midi_gv_off();          /* (the groove's notes end with each hit) */
                        if (!E.mwhole || !E.active) midi_chord_off();   /* whole notes: only when the chord stops, not at each step */
                        rC = fm_expf(-1.0f / (fm_maxf(0.004f, E.rel_s / SR) * SR * 0.25f));
                    }
                }
                E.fenv *= fC;
                E.ienv *= iC;
                if (E.fenv < 1e-6f) E.fenv = 0.0f;   /* no denormals: they cost a lot */
                if (E.ienv < 1e-6f) E.ienv = 0.0f;
                /* transition fade */
                if (E.fade_left > 0.0f) {
                    fade = E.fade_left / E.fade_len;
                    fade = fade * fade * (3.0f - 2.0f * fade);   /* v45: smoothstep, no corner at either end of the fade */
                    E.fade_left -= 1.0f;
                    if (E.fade_left <= 0.0f && E.pending) {
                        E.pending = 0;
                        set_notes(E.pend_notes, E.pend_bass, 0.0f);
                        E.e = 0.0f;
                        if (E.retrig) hit(E.vel, fm_maxf(E.gate_left, SR * 0.04f), 0.0f);
                        else { E.stage = 0; midi_chord_off(); }
                        fade = 0.0f;
                        for (i = 0; i < 4; i++) {   /* the new notes' increments right away */
                            float m = E.v[i].m + wob;
                            if (eng == ENGINE_SUB) {
                                inc1[i] = mtof(m - p->det * 0.005f) / SR;
                                inc2[i] = mtof(m + p->oct2 + p->det * 0.005f) / SR;
                                if (p->mix3 > 0.0f) inc3[i] = mtof(m + p->oct3 + p->det3 * 0.01f) / SR;
                            } else if (eng == ENGINE_FM) {
                                incc[i] = mtof(m) / SR; incm[i] = incc[i] * p->ratio;
                            } else {
                                ksL[i] = fm_minf(SR / mtof(m), (float)(KS_N - 4u));
                            }
                        }
                        binc = mtof(E.bm) / SR;
                    }
                }
                /* voices */
                for (i = 0; i < 4; i++) {
                    voice_t *v = &E.v[i];
                    float vo;
                    if (E.sdel[i] > 0.0f) {         /* strum: this voice waits its turn */
                        E.sdel[i] -= 1.0f;
                        if (E.sdel[i] <= 0.0f) {
                            if (eng == ENGINE_PLUCK) excite(v, p->bright);
                            if (!E.mwhole) midi_voice_on((int)i);   /* (whole notes: sent with the hit, together) */
                        }
                    }
                    if (eng == ENGINE_SUB) {
                        vo = osc(p->w1, v->p1, inc1[i]) + p->mix2 * osc(p->w2, v->p2, inc2[i]);
                        v->p1 += inc1[i]; if (v->p1 >= 1.0f) v->p1 -= 1.0f;
                        v->p2 += inc2[i]; if (v->p2 >= 1.0f) v->p2 -= 1.0f;
                        if (p->mix3 > 0.0f) {         /* the third oscillator (a Moog's three, a sub) */
                            vo += p->mix3 * osc(p->w1, v->p3, inc3[i]);
                            v->p3 += inc3[i]; if (v->p3 >= 1.0f) v->p3 -= 1.0f;
                        }
                    } else if (eng == ENGINE_FM) {
                        float idx = p->idx * (p->isus + (1.0f - p->isus) * E.ienv);
                        float mod = fm_sin_turns(v->pm + p->fb * v->prev * 0.15915494f) * idx;
                        v->prev = mod;
                        vo = fm_sin_turns(v->pc + mod * 0.15915494f);
                        v->pc += incc[i]; if (v->pc >= 1.0f) v->pc -= 1.0f;
                        v->pm += incm[i]; if (v->pm >= 1.0f) v->pm -= 1.0f;
                    } else {
                        float *b = ks_buf[i];
                        float x = rd_line(b, KS_N, v->w, ksL[i]);
                        b[v->w] = p->damp * 0.5f * (x + v->last) + 1e-15f;
                        v->last = x;
                        v->w = (v->w + 1u) & (KS_N - 1u);
                        vo = x;
                    }
                    if (E.sg[i] < 1.0f) {
                        if (E.sdel[i] <= 0.0f) E.sg[i] = fm_minf(1.0f, E.sg[i] + 0.004f);
                        vo *= E.sg[i];
                    }
                    vo *= E.ag[i];
                    sum += vo;
                }
                sum += p->noise * rnd() * 4.0f;
                /* filter: TPT state-variable lowpass (12 dB); a ladder sound: two of them in a row (24 dB, the
                 * resonance on the second) behind a soft saturation, like a Moog's */
                {
                    float g = E.g, kd = p->ladder ? 1.35f : kdamp;
                    float a1 = 1.0f / (1.0f + g * (g + kd)), a2 = g * a1, a3 = g * a2, v3, v1, v2;
                    if (p->ladder) sum = fm_tanhf(sum * 0.2f) * 5.0f;
                    v3 = sum - E.ic2; v1 = a1 * E.ic1 + a2 * v3; v2 = E.ic2 + a2 * E.ic1 + a3 * v3;
                    E.ic1 = 2.0f * v1 - E.ic1;
                    E.ic2 = 2.0f * v2 - E.ic2;
                    sum = v2;
                    if (p->ladder) {
                        float b1 = 1.0f / (1.0f + g * (g + kdamp)), b2 = g * b1, b3 = g * b2;
                        v3 = sum - E.ic4; v1 = b1 * E.ic3 + b2 * v3; v2 = E.ic4 + b2 * E.ic3 + b3 * v3;
                        E.ic3 = 2.0f * v1 - E.ic3;
                        E.ic4 = 2.0f * v2 - E.ic4;
                        sum = v2;
                    }
                }
                /* bass: its own sound and filter; on SUIT it follows the chords' envelope, otherwise its own */
                bass = 0.0f;
                if (E.bsound != BASS_OFF) {
                    float bi = binc * E.bmul, o, amp;
                    const bass_def_t *bd = E.bsound >= BN0 ? &BASS_DEF[E.bsound - BN0] : 0;
                    if (bd) o = bass_new(bd, bi);
                    else switch (E.bsound) {
                    case BASS_SUB: o = fm_sin_turns(E.bp) * 0.85f + fm_sin_turns(E.bs) * 0.55f; break;
                    case BASS_ROND: o = (1.0f - 4.0f * fm_fabsf(E.bp - 0.5f)) * 0.55f + fm_sin_turns(E.bs) * 0.8f; break;
                    case BASS_ACID: o = osc(W_SAW, E.bp, bi) * 0.9f; break;
                    case BASS_REESE: o = (osc(W_SAW, E.bp, bi) + osc(W_SAW, E.b2, bi * 1.007f)) * 0.5f; break;
                    case BASS_PLUCK: o = osc(W_SQUARE, E.bp, bi) * 0.45f + fm_sin_turns(E.bs) * 0.6f; break;
                    default: o = fm_sin_turns(E.bp + (0.1f + 0.35f * E.bfenv) * fm_sin_turns(E.bp)) * 1.1f; break;
                    }
                    E.bp += bi; if (E.bp >= 1.0f) E.bp -= 1.0f;
                    E.bs += bi * 0.5f; if (E.bs >= 1.0f) E.bs -= 1.0f;
                    E.b2 += bi * 1.007f; if (E.b2 >= 1.0f) E.b2 -= 1.0f;
                    if (bd && bd->drive > 0.0f) o = fm_tanhf(o * bd->drive) / bd->drive;     /* a soft saturation */
                    if (bd && bd->ladder) {             /* two filters in a row (24 dB), the resonance on the second */
                        float g = E.bg, a1 = 1.0f / (1.0f + g * (g + 1.35f)), a2 = g * a1, a3 = g * a2;
                        float v3 = o - E.bic2, v1 = a1 * E.bic1 + a2 * v3, v2 = E.bic2 + a2 * E.bic1 + a3 * v3;
                        float c1 = 1.0f / (1.0f + g * (g + E.bk)), c2 = g * c1, c3 = g * c2;
                        E.bic1 = 2.0f * v1 - E.bic1;
                        E.bic2 = 2.0f * v2 - E.bic2;
                        v3 = v2 - E.bic4; v1 = c1 * E.bic3 + c2 * v3; v2 = E.bic4 + c2 * E.bic3 + c3 * v3;
                        E.bic3 = 2.0f * v1 - E.bic3;
                        E.bic4 = 2.0f * v2 - E.bic4;
                        o = v2;
                    } else {
                        float g = E.bg, a1 = 1.0f / (1.0f + g * (g + E.bk)), a2 = g * a1, a3 = g * a2;
                        float v3 = o - E.bic2, v1 = a1 * E.bic1 + a2 * v3, v2 = E.bic2 + a2 * E.bic1 + a3 * v3;
                        E.bic1 = 2.0f * v1 - E.bic1;
                        E.bic2 = 2.0f * v2 - E.bic2;
                        o = v2;
                    }
                    if (bd) o *= bd->gain;
                    if (E.bmotif == MOTIF_SUIT) amp = E.e * fade;
                    else {
                        int perc = E.bsound == BASS_ACID || E.bsound == BASS_PLUCK || E.bsound == BASS_FM;
                        float adec = 0.99987f;
                        if (bd) { adec = bd->adec; perc = adec < 1.0f; }
                        switch (E.bstage) {
                        case 1: E.be += 1.0f / (0.003f * SR); if (E.be >= 1.0f) { E.be = 1.0f; E.bstage = 2; } break;
                        case 2: if (perc) E.be *= adec; break;               /* ~0.18 s */
                        case 3: E.be *= 0.99943f; if (E.be < 1e-5f) { E.be = 0.0f; E.bstage = 0; } break;   /* ~40 ms */
                        default: break;
                        }
                        if (E.bstage == 1 || E.bstage == 2) {
                            E.bgate -= 1.0f;
                            if (E.bgate <= 0.0f) { E.bstage = 3; if (!E.mwhole || E.mbriff || !E.active) midi_bass_off(); }
                        }
                        amp = E.be * (1.0f + 0.3f * (float)E.bacc);       /* an accent is louder */
                    }
                    bass = o * amp * E.blevel * 0.75f;
                }
                y = (sum * lvl * E.e * fade) * E.syn_g;      /* the synth only: the bass and the drums skip the effects */
                if (E.dr_t > 0.0f || E.dr_g > 1e-5f) {       /* v75: the drone: a root, its octave and a fifth, each a sine with two soft harmonics */
                    float dv = 0.0f;
                    int dk;
                    E.dr_g += (E.dr_t - E.dr_g) * 0.0003f;
                    for (dk = 0; dk < 3; dk++) {
                        float ph, p2, p3;
                        if (E.dr_inc[dk] <= 0.0f) continue;
                        ph = E.dr_ph[dk] + E.dr_inc[dk]; if (ph >= 1.0f) ph -= 1.0f; E.dr_ph[dk] = ph;
                        p2 = ph + ph; if (p2 >= 1.0f) p2 -= 1.0f;
                        p3 = ph * 3.0f; p3 -= (float)(int)p3;
                        dv += (fm_sin_turns(ph) + 0.45f * fm_sin_turns(p2) + 0.2f * fm_sin_turns(p3)) * (dk == 1 ? 0.5f : 1.0f);
                    }
                    y += dv * E.dr_g;
                }
                if (E.trem > 0.001f) {          /* phaser (the TREMOLO knob): depth and resonance */
                    float x = y + ph_fb * E.ph_last, a;
                    int k;
                    for (k = 0; k < 4; k++) { a = phc * x + E.ph_z[k]; E.ph_z[k] = x - phc * a; x = a; }
                    E.ph_last = x;
                    y += ph_mix * (x - y);
                }
                /* kick: short, dry, no click */
                if (E.k_amp > 1e-4f) {
                    float f = kt->k_base + kt->k_sweep * E.k_pitch;
                    float ramp = E.k_ph < 0.05f ? 1.0f : 1.0f;
                    E.k_ph += f / SR;
                    if (E.k_ph >= 1.0f) E.k_ph -= 1.0f;
                    kv = fm_tanhf(fm_sin_turns(E.k_ph) * E.k_amp * kt->k_drive) / fm_tanhf(kt->k_drive) * ramp;
                    E.k_amp *= kDecay;
                    E.k_pitch *= kPdecay;
                }
                E.k_tail *= tailC;
                E.k_last = kv;
                kv = (kv + E.k_tail) * 0.5f * E.k_gain;
                /* hi-hat: high-passed noise; rim: two short tones and a click */
                {
                    float hv = 0.0f, rv = 0.0f;
                    if (E.h_env > 1e-4f) {
                        float nz = rnd(), hp;
                        E.h_lp += hpC * (nz - E.h_lp);
                        hp = nz - E.h_lp;
                        E.h_lp2 += 0.5f * (hp - E.h_lp2);
                        hv = (hp - 0.3f * E.h_lp2) * E.h_env * E.h_gain * 0.3f;
                        E.h_env *= E.h_dec;
                    }
                    if (E.r_env > 1e-4f) {
                        E.r_ph1 += kt->r_f1 / SR; if (E.r_ph1 >= 1.0f) E.r_ph1 -= 1.0f;
                        E.r_ph2 += kt->r_f2 / SR; if (E.r_ph2 >= 1.0f) E.r_ph2 -= 1.0f;
                        rv = (fm_sin_turns(E.r_ph1) * 0.55f + fm_sin_turns(E.r_ph2) * 0.45f + rnd() * kt->r_noise * E.r_env)
                             * E.r_env * E.r_gain * 0.35f;
                        E.r_env *= rDec;
                    }
                    dh_l = hv * 0.85f + rv; dh_r = hv + rv * 0.85f;
                    if (E.sn_env > 1e-4f) {      /* snare: a tone (two sines, dropping) and high-passed noise (909-like) */
                        float nz = rnd(), hp, f = kt->sn_f * (1.0f + 0.35f * E.sn_te), sv;
                        E.sn_lp += 0.14f * (nz - E.sn_lp); hp = nz - E.sn_lp;
                        E.sn_ph1 += f / SR; if (E.sn_ph1 >= 1.0f) E.sn_ph1 -= 1.0f;
                        E.sn_ph2 += f * 1.62f / SR; if (E.sn_ph2 >= 1.0f) E.sn_ph2 -= 1.0f;
                        sv = (hp * kt->sn_noise * 0.75f * E.sn_env
                              + (fm_sin_turns(E.sn_ph1) * 0.6f + fm_sin_turns(E.sn_ph2) * 0.4f) * (1.0f - 0.5f * kt->sn_noise) * E.sn_te)
                             * E.sn_gain * 0.42f;
                        E.sn_env *= snD; E.sn_te *= snT;
                        dh_l += sv; dh_r += sv;
                    }
                    if (E.cl_gain > 0.0f && (E.cl_age < cl_end || E.cl_tail > 1e-4f)) {   /* clap: bursts, then a tail */
                        float nz = rnd(), bp, env, cv;
                        E.cl_lp1 += 0.33f * (nz - E.cl_lp1);
                        E.cl_lp2 += 0.07f * (E.cl_lp1 - E.cl_lp2);
                        bp = E.cl_lp1 - E.cl_lp2;
                        if (E.cl_age < cl_end) {
                            float ph = (float)(E.cl_age % cl_b) / (float)cl_b;
                            env = (1.0f - ph) * (1.0f - ph) * 0.9f;
                        } else { env = E.cl_tail; E.cl_tail *= clD; }
                        if (E.cl_age < 0x00FFFFFFu) E.cl_age++;
                        cv = bp * env * E.cl_gain * 1.1f;
                        dh_l += cv; dh_r += cv * 0.92f;
                    }
                    if (E.tm_env > 1e-4f) {      /* tom: a sine dropping in pitch */
                        float f = kt->tm_f * E.tm_pitch * (1.0f + 0.9f * E.tm_drop), tv;
                        E.tm_ph += f / SR; if (E.tm_ph >= 1.0f) E.tm_ph -= 1.0f;
                        tv = (fm_sin_turns(E.tm_ph) * 0.9f + rnd() * 0.06f * E.tm_drop) * E.tm_env * E.tm_gain * 0.40f;
                        E.tm_env *= tmD; E.tm_drop *= tmP;
                        dh_l += tv * 1.05f; dh_r += tv * 0.95f;
                    }
                    if (E.cb_env > 1e-4f) {      /* cowbell: two squares (540 and 800 Hz), softened */
                        float s1 = osc(W_SQUARE, E.cb_p1, 540.0f / SR), s2 = osc(W_SQUARE, E.cb_p2, 800.0f / SR), bv;
                        E.cb_p1 += 540.0f / SR; if (E.cb_p1 >= 1.0f) E.cb_p1 -= 1.0f;
                        E.cb_p2 += 800.0f / SR; if (E.cb_p2 >= 1.0f) E.cb_p2 -= 1.0f;
                        E.cb_lp += 0.38f * ((s1 + s2) * 0.5f - E.cb_lp);
                        bv = E.cb_lp * E.cb_env * E.cb_gain * 0.62f;
                        E.cb_env *= cbD;
                        dh_l += bv * 0.9f; dh_r += bv * 1.1f;
                    }
                }
                /* sidechain */
                if (E.duck_atk) { E.duck += (1.0f - E.duck) * duckA; if (E.duck > 0.985f) E.duck_atk = 0; }
                else E.duck *= duckC;
                /* chorus */
                ch_buf[E.ch_w] = y;
                E.jc_dl += ch1; E.jc_dr += ch2;
                if (jw > 0.0005f) {   /* Juno chorus: the wet a little dark, like its bucket-brigade line */
                    float t1 = rd_line(ch_buf, CH_N, E.ch_w, E.jc_dl), t2 = rd_line(ch_buf, CH_N, E.ch_w, E.jc_dr);
                    E.jc_lpl += 0.6f * (t1 - E.jc_lpl);
                    E.jc_lpr += 0.6f * (t2 - E.jc_lpr);
                    l = y + jw * E.jc_lpl;
                    r = y + jw * E.jc_lpr;
                } else l = r = y;     /* (off: not computed) */
                if (E.ch2 > 0.0005f || E.rot > 0.0005f) { fx2_stereo(l, r); l = E.fx_l; r = E.fx_r; }   /* chorus 2, rotary (not inlined, no pointers: the loop stays small) */
                E.ch_w = (E.ch_w + 1u) & (CH_N - 1u);
                /* ping-pong delay (16-bit lines) */
                {
                    /* tape echo, ping-pong: wow and flutter on the time, each repeat darker (~2.5 kHz), thinner
                     * (~120 Hz) and a little saturated */
                    float dlo = 0.0f, dro = 0.0f;
                    if (E.dl_tail) {
                        float in = (l + r) * 0.5f * dsend, fbk;
                        dlo = rd16(dl_buf[0], DL_N, E.dl_w, tp_t, 1.0f / 32767.0f);
                        dro = rd16(dl_buf[1], DL_N, E.dl_w, tp_t, 1.0f / 32767.0f);
                        E.dl_lp += 0.3f * (dro - E.dl_lp);
                        E.dl_hp += 0.017f * (E.dl_lp - E.dl_hp);
                        fbk = fm_tanhf((E.dl_lp - E.dl_hp) * tp_fb * 1.4f) * (1.0f / 1.4f);
                        dl_buf[0][E.dl_w] = (int16_t)(fm_clampf(in + fbk, -1.0f, 1.0f) * 32767.0f);
                        dl_buf[1][E.dl_w] = (int16_t)(fm_clampf(dlo, -1.0f, 1.0f) * 32767.0f);
                        if (++E.dl_w == DL_N) E.dl_w = 0u;
                        dlo *= 0.8f; dro *= 0.8f;
                    }
                    /* reverb: pre-delay, 4 allpass diffusers, 4-line feedback network (Householder) */
                    {
                        float x = ((l + r) * 0.5f + (dlo + dro) * 0.5f) * rsend + 1e-15f, yl[4], sumy = 0.0f, ol = 0.0f, orr = 0.0f;
                        float pre = rv_pre[E.pre_w];
                        uint32_t k;
                        if (E.rv_tail) {      /* (the hall: not computed once its knob is at 0 and its tail is gone) */
                        rv_pre[E.pre_w] = x;
                        E.pre_w = (E.pre_w + 1u) % RV_PRE;
                        x = pre;
                        for (k = 0; k < 4u; k++) {
                            float *ab = ap_buf[k], d = ab[E.ap_w[k]], o = d - 0.75f * x;
                            ab[E.ap_w[k]] = x + 0.75f * o;
                            E.ap_w[k] = (E.ap_w[k] + 1u) % AP_LEN[k];
                            x = o;
                        }
                        for (k = 0; k < 4u; k++) {
                            float o = k == 1u ? rd16(rv_line[1], RV_LEN[1], E.rv_w[1], (float)RV_LEN[1] - rv_m1, 1.0f / RV_SCALE)
                                    : k == 3u ? rd16(rv_line[3], RV_LEN[3], E.rv_w[3], (float)RV_LEN[3] - rv_m3, 1.0f / RV_SCALE)
                                    : (float)rv_line[k][E.rv_w[k]] * (1.0f / RV_SCALE);
                            E.rv_lp[k] += rv_damp * (o - E.rv_lp[k]);
                            yl[k] = E.rv_lp[k];
                            sumy += yl[k];
                        }
                        sumy *= 0.5f;
                        for (k = 0; k < 4u; k++) {
                            rv_line[k][E.rv_w[k]] = (int16_t)(fm_clampf((yl[k] - sumy) * E.rv_g[k] + x, -1.99f, 1.99f) * RV_SCALE);
                            E.rv_w[k] = (E.rv_w[k] + 1u) % RV_LEN[k];
                        }
                        ol = (yl[0] + yl[2]) * 0.6f;
                        orr = (yl[1] + yl[3]) * 0.6f;
                        /* ~180 Hz high-pass on the return */
                        E.rv_hpl += 0.0253f * (ol - E.rv_hpl);
                        E.rv_hpr += 0.0253f * (orr - E.rv_hpr);
                        ol -= E.rv_hpl;
                        orr -= E.rv_hpr;
                        }
                        {
                            float dk = fm_minf(1.0f, E.duck * 1.1f), sh = dk * dk * (3.0f - 2.0f * dk);
                            float dg = 1.0f - 0.85f * E.side * sh;
                            float pl = 0.0f, pr = 0.0f;       /* FX page 2: the plate's and the hall's returns */
                            if (E.pl_tail || E.hl_tail) { fx2_verbs(l, r); pl = E.fx_l; pr = E.fx_r; }
                            l = (l * dry + dlo + ol + pl + bass * 0.2f) * dg + kv + dh_l;
                            r = (r * dry + dro + orr + pr + bass * 0.2f) * dg + kv + dh_r;
                        }
                    }
                }
                if (E.bl_env > 1e-4f) {           /* plop (a rising bubble) / toc (a knock on the glass) */
                    float bv;
                    E.bl_ph += E.bl_f / SR; if (E.bl_ph >= 1.0f) E.bl_ph -= 1.0f;
                    E.bl_ph2 += E.bl_f * 1.73f / SR; if (E.bl_ph2 >= 1.0f) E.bl_ph2 -= 1.0f;
                    if (E.bl_kind == BLIP_PLOP) bv = fm_sin_turns(E.bl_ph);
                    else bv = fm_sin_turns(E.bl_ph) * 0.6f + fm_sin_turns(E.bl_ph2) * 0.3f + rnd() * 0.3f * E.bl_env;
                    bv *= E.bl_env * 0.22f;
                    E.bl_f *= E.bl_df;
                    E.bl_env *= E.bl_dec;
                    l += bv; r += bv;
                }
                l *= E.mst_g; r *= E.mst_g;       /* MASTER */
                if (E.muf > 0.002f) {            /* heard from outside the room */
                    float a = 1.0f - 0.9f * E.muf, g = 1.0f - 0.45f * E.muf;
                    E.ml += a * (l - E.ml); E.mr += a * (r - E.mr);
                    l = E.ml * g; r = E.mr * g;
                }
                lvl_acc += fm_fabsf(l) + fm_fabsf(r);
                l = fm_tanhf(l * 1.1f) * 0.9f;
                r = fm_tanhf(r * 1.1f) * 0.9f;
                lr[2 * s] = (int32_t)(l * gain);
                lr[2 * s + 1] = (int32_t)(r * gain);
                E.samples++;
            }
        }
    }
    E.level += (fm_minf(1.0f, lvl_acc / (float)n * 2.5f) - E.level) * 0.3f;
}
