/* Draculos: the room: pre-delay, early reflections, an 8-line FDN at half rate.
 *
 * The cathedral is the instrument. Lines are 90-240 ms at 22.05 kHz (the same
 * timescales Aeolus uses at 44.1 kHz), with one-pole damping per line, a
 * Householder feedback matrix (cost: a sum and a subtract per line), and the
 * stereo image taken from different combinations of the line outputs.
 */
#ifndef DRACULOS_ROOM_H
#define DRACULOS_ROOM_H

#include <stdint.h>
#include "ac_dsp.h"
#include "ac_ranks.h"

enum { ROOM_LINES = 8, ROOM_PRE = 32768, ROOM_MAXLINE = 12000, ROOM_TAPS = 6 };
#define ROOM_HALF_FS 22050

/* Mutually prime line lengths at 22.05 kHz: 128 ms .. 237 ms. */
static const uint16_t LINE_LEN[ROOM_LINES] = {
    2837, 3169, 3461, 3803, 4127, 4513, 4871, 5231
};

/* Early reflection taps in milliseconds, gain and pan. */
static const int EARLY_MS[ROOM_TAPS] = {19, 27, 37, 47, 61, 79};
static const int EARLY_DB[ROOM_TAPS] = {-16, -18, -19, -21, -22, -24};
static const int EARLY_PAN[ROOM_TAPS] = {-40, 30, -20, 45, -55, 15};

struct room_preset {
    const char *name;
    uint16_t rt60_ms;       /* mid-band decay */
    uint16_t rt60_hf_ms;    /* at 4 kHz */
    uint16_t predelay_ms;
    uint8_t wet;            /* 0..127 */
};

static const struct room_preset ROOM_PRESETS[NROOM] = {
    {"Temple", 5000, 2400, 60, 108},
    {"Nave",   3400, 1900, 45, 100},
    {"Chapel", 1800, 1100, 25,  92},
    {"Room",    800,  500, 12,  70},
    {"Studio",  400,  300, 5,   50},
    {"Astral", 9000, 3200, 90, 92}
};

extern const char *const ROOM_LABELS[NROOM];

struct room {
    int32_t fs, half_fs;
    int32_t preset;
    int32_t decay_pct;

    /* pre-delay ring */
    int32_t pre[ROOM_PRE];
    uint16_t pre_w;

    /* late network, half rate */
    int16_t line[ROOM_LINES][ROOM_MAXLINE];
    uint16_t len[ROOM_LINES];
    uint16_t pos[ROOM_LINES];
    int32_t lp[ROOM_LINES];
    int32_t g[ROOM_LINES];        /* Q30 reflection gain */
    int32_t damp[ROOM_LINES];     /* Q15 one-pole coefficient */

    /* input diffusion */
    int32_t ap1[4096], ap2[2048];
    uint16_t ap1_i, ap2_i, ap1_len, ap2_len;

    int32_t predelay;             /* samples at 44.1 kHz */
    int32_t wet;                  /* Q15 */
    int32_t early_delay[ROOM_TAPS];
    int32_t early_gain[ROOM_TAPS];
    int32_t tap_l[ROOM_TAPS], tap_r[ROOM_TAPS];

    int32_t prev_l, prev_r;       /* for upsampling */
    int32_t hp_state, hp_k;       /* late send 160 Hz high-pass */
    int32_t aa_state, aa_k;       /* anti-alias low-pass before decimation */
    int32_t ehp_state[ROOM_TAPS], ehp_k;

    /* slow stereo chorus on the wet output */
    int32_t ch_l[2048], ch_r[2048];
    uint16_t ch_w;
    float ch_ph;

    /* ASTRAL-only octave-up shimmer */
    int32_t shim_buf[8192];
    uint16_t shim_w;
    int32_t shim_lp;
    int32_t shim_k;               /* 3.8 kHz 1-pole LPF coefficient, Q15 */
    int32_t shim_env;             /* Q15, fades with room preset */
    int32_t shim_step;            /* Q15 per half-rate sample, about 150 ms */
    int32_t shim_fb;              /* -18 dB feedback sample for the next pair */
    uint8_t shim_dirty;
};

void room_init(struct room *r, int preset, int sample_rate);
void room_set_preset(struct room *r, int preset);
void room_set_decay(struct room *r, int pct);
void room_set_predelay(struct room *r, int ms);
void room_set_wet(struct room *r, int v);
void room_render(struct room *r, const int32_t *send, int n, int32_t *wl, int32_t *wr);
void room_clear(struct room *r);

#endif