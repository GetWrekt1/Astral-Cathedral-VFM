/* Draculos: the pipe engine, per-partial additive.
 *
 * A voice is one key press; it owns one pipe per active rank. A pipe is a stack of
 * partials, each with its own frequency (stretched, so the series is slightly
 * inharmonic), its own amplitude, its own slow wobble and its own attack. Nothing
 * is shared between pipes of the same rank, because on a real rank nothing is.
 *
 * Integer only, block based (256 frames).
 */
#ifndef DRACULOS_ORGAN_H
#define DRACULOS_ORGAN_H

#include <stdint.h>
#include "ac_dsp.h"
#include "ac_ranks.h"
#include "ac_tables.h"

enum { MAXVOICE = 16, MAXPIPE = 24, MAXPART = 16, MAXRANK = 40, MAXCHIFF = 24 };

/* sine table: one cycle, 4096 entries, linearly interpolated */
#define SINT_BITS 12
#define SINT_SIZE 4096
#define SINT_SHIFT (32 - SINT_BITS)

struct partial {
    uint32_t ph;
    uint32_t inc_base;      /* Q32 for this partial at nominal pitch */
    int32_t g;              /* envelope, Q15 */
    int32_t target;
    int16_t kq;             /* envelope coefficient per block */
    uint16_t wob_inc;       /* wobble rate, cycle fraction per block, Q16 */
    uint16_t wob_ph;        /* wobble phase, top 4 bits used */
    int16_t wob_amp;        /* depth, Q15 of the amplitude */
    uint8_t live;
};

struct pipe {
    uint8_t npart;
    uint8_t rank;
    uint8_t live;
    int32_t roll_q8;        /* pitch roll, Q8 cents, decaying */
    uint32_t drift_ph, drift_inc;
    int16_t drift_amp;      /* Q8 cents */
    int16_t gl, gr;         /* pan gains, Q15 */
    struct partial pt[MAXPART];
};

struct voice {
    uint8_t active, held, note, pedal;
    uint8_t src;            /* 0 = player, 1 = pulse */
    uint32_t age;
    int32_t gain_q15;       /* voice source gain, 32768 = full */
    uint8_t npipes;
    struct pipe pipe[MAXPIPE];
};

struct chiff {
    uint8_t active, rank, stage, src;
    uint16_t t, dur;
    int32_t f_q15, damp_q15;
    int32_t low, band;
    int32_t env, env_inc, env_dec;
    int32_t gain;
};

struct rank {
    const struct stop_def *stop;
    uint8_t profile, div, chiff, prio, active;
    int8_t footage, pan, tune;
    int8_t beta_ppm10;      /* inharmonicity: 10 ppm units, applied as beta*n*n */
    int32_t gain_q15;
    uint8_t attack_ms, release_ms;
    uint8_t npart;          /* partials this rank asks for */
};

struct organ {
    int32_t fs;
    uint32_t note_inc[128];

    struct rank rank[MAXRANK];
    uint8_t nranks;
    uint8_t couplers;
    uint32_t stops;
    int16_t swell;
    int16_t chiff_scale, wind_scale;
    int16_t attack_scale, release_scale, tune_cents;
    int32_t tone_k;
    int32_t reg_trim_q15;
    uint8_t pulse_tone;
    uint8_t trem[NDIV];
    int split;

    struct voice voice[MAXVOICE];
    struct chiff chiff[MAXCHIFF];
    uint32_t age;

    int32_t scratch[BLOCK];
    int32_t div_l[NDIV][BLOCK], div_r[NDIV][BLOCK];
    int32_t p_l[NDIV][BLOCK], p_r[NDIV][BLOCK];
    int32_t dry_l[BLOCK], dry_r[BLOCK], send[BLOCK];

    int32_t wind_cents_q8;
    int32_t wind_wander_q8;
    uint32_t trem_ph[NDIV];
    uint32_t trem_inc;

    int32_t swell_gain;
    int32_t swell_cur;
    int32_t swell_y[NDIV][2];
    int32_t pswell_y[NDIV][2];
    int32_t tone[6];
    int32_t blow_l, blow_r, blow_env;

    rng_t rng;

    int16_t sint[SINT_SIZE];
    int16_t pan_l[129], pan_r[129];
    int32_t db_q15[41];
    int32_t k_ms[201];
    int16_t amp_q15[NPROFILE][NBAND][MAXPART];

    uint32_t active_pipes;
    uint32_t active_partials;
    uint32_t pipes_shed;
};

void organ_init(struct organ *o, int sample_rate, uint32_t seed);
void organ_set_registration(struct organ *o, uint32_t stops, uint8_t couplers);
void organ_set_trim(struct organ *o, int pct);
void organ_set_pulse_tone(struct organ *o, int v);
void organ_set_swell(struct organ *o, int v);
void organ_set_trem(struct organ *o, int div, int v);
void organ_set_chiff(struct organ *o, int v);
void organ_set_wind(struct organ *o, int v);
void organ_set_tone(struct organ *o, int v);
void organ_set_attack(struct organ *o, int pct);
void organ_set_release(struct organ *o, int pct);
void organ_set_tune(struct organ *o, int cents);
void organ_note_on(struct organ *o, int note, int pedal);
void organ_note_on_vel(struct organ *o, int note, int pedal, uint8_t vel);
void organ_note_off(struct organ *o, int note);
void organ_note_on_src(struct organ *o, int note, int pedal, uint8_t src, int32_t gain_q15, uint8_t vel);
void organ_note_off_src(struct organ *o, int note, uint8_t src);
void organ_all_off_src(struct organ *o, uint8_t src);
void organ_all_off(struct organ *o);
void organ_render(struct organ *o, int32_t *dry_l, int32_t *dry_r, int32_t *send, int n);

#endif
