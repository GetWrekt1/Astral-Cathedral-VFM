/* Astral Cathedral: pipe engine, per-partial additive. Ported from Draculos. */
#include "ac_engine.h"
#include "ac_organ_tables.h"
#include "ac_tables.h"
#include "vibe_dsp.h"

#define AC_LN10 2.302585093f
#define AC_LOG2_10 3.321928095f

static int32_t ac_exp2_q15_neg(float x)
{
    /* exp(-x) as Q15 for x >= 0 */
    return (int32_t)(vd_exp2(-x * 1.442695041f) * 32768.0f + 0.5f);
}

#define PIPE_RMS_Q15 1400       /* target RMS of one pipe at 0 dB */
#define SEND_GREAT 18000
#define SEND_SWELL 20500
#define SEND_PEDAL 15000
#define BAND_TOP(b) (64 << (b))
#define SINT_MASK (SINT_SIZE - 1)

static int32_t hz_of_pitch(struct organ *o, int pitch)
{
    if (pitch < 0) pitch = 0;
    if (pitch > 127) pitch = 127;
    return mul_shr32_u(o->note_inc[pitch], (uint32_t)o->fs);
}

static int partials_for_footage(int footage, uint8_t profile)
{
    if (profile == P_MIXTURE) return 6;
    if (footage >= 24) return 6;
    if (footage >= 12) return 10;
    if (footage >= 0) return 14;
    return 16;
}

static int beta_for_profile(uint8_t profile)
{
    switch (profile) {
    case P_STRING: return 10;
    case P_REED: return 18;
    case P_BIGREED: return 20;
    case P_THINREED: return 16;
    case P_STOPPED: return 6;
    case P_OPENFLUTE: return 5;
    case P_HARMONIC: return 5;
    case P_MIXTURE: return 4;
    case P_WOODBASS: return 8;
    default: return 7;
    }
}

static void build_ranks(struct organ *o)
{
    o->nranks = 0;
    for (int s = 0; s < NSTOP; ++s) {
        const struct stop_def *st = &STOPS[s];
        int np = st->pipes ? st->pipes : 1;
        for (int k = 0; k < np; ++k) {
            if (o->nranks >= MAXRANK) return;
            struct rank *r = &o->rank[o->nranks++];
            dr_memset(r, 0, sizeof *r);
            r->stop = st;
            r->profile = st->profile;
            r->div = st->division;
            r->chiff = st->chiff;
            r->pan = st->pan;
            r->tune = st->tune_cents;
            r->prio = st->wind_prio;
            r->attack_ms = st->attack_ms;
            r->release_ms = st->release_ms;
            r->footage = (int8_t)(st->pipes > 1 ? st->sub[k] : st->footage);
            r->beta_ppm10 = (int8_t)beta_for_profile(st->profile);
            r->npart = (uint8_t)partials_for_footage(r->footage, st->profile);
            int lvl = st->level_db - (np > 1 ? 6 : 0);
            if (lvl < -24) lvl = -24;
            if (lvl > 16) lvl = 16;
            r->gain_q15 = o->db_q15[lvl + 24];
        }
    }
    for (int i = 1; i < o->nranks; ++i) {
        struct rank key = o->rank[i];
        int j = i - 1;
        while (j >= 0 && o->rank[j].prio < key.prio) {
            o->rank[j + 1] = o->rank[j];
            --j;
        }
        o->rank[j + 1] = key;
    }
}

void organ_init(struct organ *o, int sample_rate, uint32_t seed)
{
    dr_memset(o, 0, sizeof *o);
    if (sample_rate < 8000 || sample_rate > 192000) sample_rate = 44100;
    o->fs = sample_rate;
    o->rng.s = seed ? seed : 1;
    o->split = -1;

    for (int n = 0; n < 128; ++n) {
        float inc = vd_mtof((float)n) / (float)o->fs * 4294967296.0f;
        if (inc < 1.0f) inc = 1.0f;
        if (inc > 4294967040.0f) inc = 4294967040.0f;
        o->note_inc[n] = (uint32_t)(inc + 0.5f);
    }
    for (int ms = 1; ms <= 200; ++ms) {
        float x = AC_LN10 * (float)(BLOCK * 1000) / ((float)ms * (float)o->fs);
        int32_t k = 32768 - ac_exp2_q15_neg(x);
        if (k < 1) k = 1;
        if (k > 32768) k = 32768;
        o->k_ms[ms] = k;
    }

    dr_memcpy(o->sint, dr_sint, sizeof o->sint);
    dr_memcpy(o->pan_l, dr_pan_l, sizeof o->pan_l);
    dr_memcpy(o->pan_r, dr_pan_r, sizeof o->pan_r);
    dr_memcpy(o->db_q15, dr_db_q15, sizeof o->db_q15);
    dr_memcpy(o->amp_q15, dr_amp_q15, sizeof o->amp_q15);
    o->trem_inc = (uint32_t)(((uint64_t)((5ull << 32) / (uint64_t)o->fs) * BLOCK) & 0xFFFFFFFFu);      /* 5 Hz tremulant */
    build_ranks(o);
    o->chiff_scale = 100;
    o->wind_scale = 100;
    o->attack_scale = 100;
    o->release_scale = 100;
    o->tune_cents = 0;
    o->tone_k = 15500;
    o->reg_trim_q15 = 32768;
    o->pulse_tone = 55;
    o->swell = 110;
    organ_set_swell(o, 110);
    o->swell_cur = o->swell_gain;
    o->blow_env = 0;
}

void organ_set_tone(struct organ *o, int v)
{
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    o->tone_k = 12000 + v * 190;
    if (o->tone_k > 31500) o->tone_k = 31500;
}

void organ_set_attack(struct organ *o, int pct)
{
    if (pct < 25) pct = 25;
    if (pct > 200) pct = 200;
    o->attack_scale = (int16_t)pct;
}

void organ_set_release(struct organ *o, int pct)
{
    if (pct < 25) pct = 25;
    if (pct > 200) pct = 200;
    o->release_scale = (int16_t)pct;
}

void organ_set_tune(struct organ *o, int cents)
{
    if (cents < -100) cents = -100;
    if (cents > 100) cents = 100;
    o->tune_cents = (int16_t)cents;
}

void organ_set_chiff(struct organ *o, int v)
{
    if (v < 0) v = 0;
    if (v > 127) v = 127;
    o->chiff_scale = (int16_t)v;
}

void organ_set_wind(struct organ *o, int v)
{
    if (v < 0) v = 0;
    if (v > 127) v = 127;
    o->wind_scale = (int16_t)v;
}

void organ_set_registration(struct organ *o, uint32_t stops, uint8_t couplers)
{
    o->stops = stops;
    o->couplers = couplers;
    for (int i = 0; i < o->nranks; ++i) {
        int s = (int)(o->rank[i].stop - STOPS);
        o->rank[i].active = (stops >> s) & 1u;
    }
}

void organ_set_trim(struct organ *o, int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 255) pct = 255;
    o->reg_trim_q15 = (int32_t)pct * 32768 / 100;
}

void organ_set_pulse_tone(struct organ *o, int v)
{
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    o->pulse_tone = (uint8_t)v;
}

void organ_set_swell(struct organ *o, int v)
{
    if (v < 0) v = 0;
    if (v > 127) v = 127;
    o->swell = (int16_t)v;
    int db = -26 + (v * 26) / 127;
    if (db < -24) db = -24;
    o->swell_gain = o->db_q15[db + 24];
}

void organ_set_trem(struct organ *o, int div, int v)
{
    if (div < 0 || div >= NDIV) return;
    if (v < 0) v = 0;
    if (v > 127) v = 127;
    o->trem[div] = (uint8_t)v;
}

static struct pipe *alloc_pipe(struct voice *v)
{
    if (v->npipes >= MAXPIPE) return 0;
    struct pipe *p = &v->pipe[v->npipes];
    dr_memset(p, 0, sizeof *p);
    ++v->npipes;
    return p;
}

static void init_pipe(struct organ *o, struct voice *v, struct rank *r, int ri, int pitch, int atk_vel)
{
    if (r->stop->pipes > 1) {
        while (pitch > (int)v->note + 24 && pitch > 24) pitch -= 12;
    }
    while (pitch < 0) pitch += 12;
    while (pitch > 127) pitch -= 12;
    if (pitch < 0) pitch = 0;
    if (pitch > 127) pitch = 127;
    struct pipe *p = alloc_pipe(v);
    if (!p) return;

    int band = (pitch - 24) / 12;
    if (band < 0) band = 0;
    if (band > 7) band = 7;

    uint32_t rn = rng_next(&o->rng);
    int cents = r->tune + o->tune_cents + (int)(rn % 7) - 3;
    int32_t hz = hz_of_pitch(o, pitch);

    /* Q32 increment of the fundamental, with the rank's tuning offset */
    uint32_t inc1 = scale_ppm_u(o->note_inc[pitch], cents);

    int npart = r->npart;
    if (npart > MAXPART) npart = MAXPART;
    int32_t maxfreq = o->fs * 44 / 100;
    if (maxfreq > 18500) maxfreq = 18500;
    int cap = (int)(maxfreq / (hz > 0 ? hz : 1));
    if (cap < 1) cap = 1;
    if (npart > cap) npart = cap;
    p->npart = (uint8_t)npart;
    p->rank = (uint8_t)ri;
    p->live = 1;

    p->drift_amp = (int16_t)(250 + (int)(rng_next(&o->rng) % 600));
    int32_t rate_q16 = 2200 + (int32_t)(rng_next(&o->rng) % 22000);
    p->drift_inc = mul_div_u32((uint32_t)rate_q16, (uint32_t)BLOCK * 65536u, (uint32_t)o->fs);
    p->drift_ph = rng_next(&o->rng);
    p->roll_q8 = 500 + (int32_t)(rng_next(&o->rng) % 1800);

    static const int8_t div_pan[NDIV] = {-12, 12, 0};
    int pan = r->pan + div_pan[r->div] + ((v->note & 1) ? 14 : -14);
    if (pan < -64) pan = -64;
    if (pan > 64) pan = 64;
    p->gl = o->pan_l[pan + 64];
    p->gr = o->pan_r[pan + 64];

    int32_t level = mul_q15(r->gain_q15, o->reg_trim_q15);
    level = mul_q15(level, v->gain_q15);
    int atk0 = (int)r->attack_ms * (85 + (int)(rng_next(&o->rng) % 31)) / 100;
    atk0 = atk0 * o->attack_scale / 100;
    atk0 = atk0 * atk_vel / 100;
    if (atk0 < 2) atk0 = 2;

    for (int k = 1; k <= npart; ++k) {
        struct partial *pt = &p->pt[k - 1];
        dr_memset(pt, 0, sizeof *pt);
        uint32_t stretch = 65536u + ((uint32_t)r->beta_ppm10 * 10u * (uint32_t)k * (uint32_t)k * 65536u) / 1000000u;
        pt->inc_base = mul_q16_sat_u(inc1, (uint32_t)k * stretch);
        pt->ph = rng_next(&o->rng);
        pt->target = mul_q15(level, o->amp_q15[r->profile][band][k - 1]);
        if (pt->target < 1) { pt->live = 0; continue; }
        int atk = atk0 * (100 + k * 9) / 100;
        if (atk < 2) atk = 2;
        if (atk > 200) atk = 200;
        pt->kq = (int16_t)o->k_ms[atk];
        int32_t wr = 300 + (int32_t)(rng_next(&o->rng) % 6000);      /* 0.1 .. 2.1 Hz */
        pt->wob_inc = (uint16_t)(((uint32_t)wr * (uint32_t)BLOCK * 65536u) / (3000u * (uint32_t)o->fs));
        pt->wob_ph = (uint16_t)rng_next(&o->rng);
        pt->wob_amp = (int16_t)(650 + (int)(rng_next(&o->rng) % 1600));
        pt->live = 1;
    }
}

static struct chiff *alloc_chiff(struct organ *o)
{
    for (int i = 0; i < MAXCHIFF; ++i)
        if (!o->chiff[i].active) return &o->chiff[i];
    return 0;
}

static void init_chiff(struct organ *o, struct rank *r, int ri, int pitch, int level, int chiff_vel, uint8_t src)
{
    if (!r->chiff) return;
    struct chiff *c = alloc_chiff(o);
    if (!c) return;
    dr_memset(c, 0, sizeof *c);
    int32_t f0 = hz_of_pitch(o, pitch);
    int32_t fc = f0 * 3;
    if (fc < 200) fc = 200;
    if (fc > 3400) fc = 3400;
    int32_t ang = (fc * 65536) / o->fs;
    int idx = (int)((ang * 128) >> 16) & 255;
    int32_t s = o->sint[idx * (SINT_SIZE / 256)];
    c->f_q15 = s * 2;
    if (c->f_q15 > 16000) c->f_q15 = 16000;
    c->damp_q15 = 19000;
    c->active = 1;
    c->rank = (uint8_t)ri;
    c->src = src;
    c->dur = (uint16_t)(o->fs / 14);        /* ~70 ms: a spit, not a hiss */
    c->stage = 0;
    c->env = 0;
    c->env_inc = 32768 / (o->fs / 200);     /* 5 ms rise */
    c->env_dec = ac_exp2_q15_neg(5.0f / (float)c->dur);
    int32_t g = (level * r->chiff * 40 * o->chiff_scale) / 1000000;
    g = g * chiff_vel / 100;
    if (g > 32767) g = 32767;
    c->gain = g;
}

void organ_note_on(struct organ *o, int note, int pedal)
{
    organ_note_on_src(o, note, pedal, 0, 32768, 100);
}

void organ_note_on_vel(struct organ *o, int note, int pedal, uint8_t vel)
{
    organ_note_on_src(o, note, pedal, 0, 32768, vel);
}

static int pulse_rank_allowed(int mode, int profile)
{
    if (mode == 1) {
        return profile == P_STOPPED || profile == P_OPENFLUTE || profile == P_HARMONIC ||
               profile == P_WOODBASS || profile == P_DIAPASON;
    }
    if (mode == 2) {
        return !(profile == P_MIXTURE || profile == P_REED || profile == P_BIGREED || profile == P_THINREED);
    }
    return 1;
}

void organ_note_on_src(struct organ *o, int note, int pedal, uint8_t src, int32_t gain_q15, uint8_t vel)
{
    if (note < 0 || note > 127) return;
    if (vel < 1) vel = 100;
    if (vel > 127) vel = 127;
    int atk_vel = 118 - ((int)vel * 36) / 127;
    int chiff_vel = 70 + ((int)vel * 60) / 127;
    if (src == 1) {
        atk_vel = 55;
        chiff_vel = 125;
    }
    int pulse_start = MAXVOICE - 4;
    int vstart = src == 0 ? 0 : pulse_start;
    int vend = src == 0 ? pulse_start : MAXVOICE;

    int use_pedal = pedal ? 1 : 0;
    if (use_pedal && src == 1) {
        int has_pedal = (o->couplers & (CP_GR_PED | CP_SW_PED)) ? 1 : 0;
        if (!has_pedal) {
            for (int i = 0; i < o->nranks; ++i)
                if (o->rank[i].active && o->rank[i].div == DIV_PEDAL) { has_pedal = 1; break; }
        }
        if (!has_pedal) use_pedal = 0;
    }

    for (int i = vstart; i < vend; ++i) {
        struct voice *v = &o->voice[i];
        if (v->active && v->held && v->note == note && v->src == src && v->pedal == (uint8_t)use_pedal) return;
    }
    int vi = -1;
    uint32_t best = 0xFFFFFFFFu;
    for (int i = vstart; i < vend; ++i) {
        struct voice *v = &o->voice[i];
        if (!v->active) { vi = i; break; }
        uint32_t score = v->held ? (0x80000000u | v->age) : v->age;
        if (score < best) { best = score; vi = i; }
    }
    if (vi < 0) return;

    struct voice *v = &o->voice[vi];
    dr_memset(v, 0, sizeof *v);
    v->active = 1;
    v->held = 1;
    v->note = (uint8_t)note;
    v->pedal = (uint8_t)use_pedal;
    v->src = src;
    v->gain_q15 = gain_q15;
    v->age = ++o->age;

    uint8_t dm;
    if (use_pedal) {
        dm = 1u << DIV_PEDAL;
        if (o->couplers & CP_GR_PED) dm |= 1u << DIV_GREAT;
        if (o->couplers & CP_SW_PED) dm |= 1u << DIV_SWELL;
    } else {
        dm = 1u << DIV_GREAT;
        if (o->couplers & CP_SW_GR) dm |= 1u << DIV_SWELL;
    }
    int man16 = (!use_pedal && (o->couplers & CP_MAN_16)) ? -12 : 0;
    int man4 = (!use_pedal && (o->couplers & CP_MAN_4)) ? 12 : 0;

    int filter_mode = 0;
    if (src == 1) {
        if (o->pulse_tone <= 33) filter_mode = 1;
        else if (o->pulse_tone <= 66) filter_mode = 2;
    }
    int allow_all = 0;
    if (filter_mode) {
        int any = 0;
        for (int ri = 0; ri < o->nranks; ++ri) {
            struct rank *r = &o->rank[ri];
            if (!r->active) continue;
            if (!(dm & (1u << r->div))) continue;
            if (note < r->stop->key_lo || note > r->stop->key_hi) continue;
            if (pulse_rank_allowed(filter_mode, r->profile)) { any = 1; break; }
        }
        if (!any) allow_all = 1;
    }

    uint32_t shed = 0;
    int chiff_left = 2;
    for (int ri = 0; ri < o->nranks; ++ri) {
        struct rank *r = &o->rank[ri];
        if (!r->active) continue;
        if (!(dm & (1u << r->div))) continue;
        if (note < r->stop->key_lo || note > r->stop->key_hi) continue;
        if (src == 1 && filter_mode && !allow_all && !pulse_rank_allowed(filter_mode, r->profile)) continue;
        if (v->npipes >= MAXPIPE) { ++shed; continue; }
        int base = note + r->footage;
        init_pipe(o, v, r, ri, base, atk_vel);
        if (man16) init_pipe(o, v, r, ri, base - 12, atk_vel);
        if (man4) init_pipe(o, v, r, ri, base + 12, atk_vel);
        if (chiff_left > 0 && r->chiff) {
            int32_t cl = mul_q15(mul_q15(r->gain_q15, o->reg_trim_q15), v->gain_q15);
            init_chiff(o, r, ri, base, mul_q15(cl, PIPE_RMS_Q15), chiff_vel, src);
            --chiff_left;
        }
    }
    o->pipes_shed = shed;
    if (v->npipes == 0) {
        v->active = 0;
        v->held = 0;
    }
}

static void release_voice(struct organ *o, struct voice *v)
{
    for (int i = 0; i < v->npipes; ++i) {
        struct pipe *p = &v->pipe[i];
        if (!p->live) continue;
        int rel = (int)o->rank[p->rank].release_ms;
        rel = rel * o->release_scale / 100;
        if (v->src == 1) rel = rel * 65 / 100;
        if (rel < 5) rel = 5;
        if (rel > 200) rel = 200;
        for (int k = 0; k < p->npart; ++k) {
            p->pt[k].target = 0;
            p->pt[k].kq = (int16_t)o->k_ms[rel];
        }
    }
}

void organ_note_off(struct organ *o, int note)
{
    organ_note_off_src(o, note, 0);
}

void organ_note_off_src(struct organ *o, int note, uint8_t src)
{
    for (int i = 0; i < MAXVOICE; ++i) {
        struct voice *v = &o->voice[i];
        if (v->active && v->held && v->note == note && v->src == src) {
            v->held = 0;
            release_voice(o, v);
        }
    }
}

void organ_all_off_src(struct organ *o, uint8_t src)
{
    for (int i = 0; i < MAXVOICE; ++i)
        if (o->voice[i].active && o->voice[i].src == src) {
            o->voice[i].held = 0;
            release_voice(o, &o->voice[i]);
        }
}

void organ_all_off(struct organ *o)
{
    for (int i = 0; i < MAXVOICE; ++i)
        if (o->voice[i].active) {
            o->voice[i].held = 0;
            release_voice(o, &o->voice[i]);
        }
}

static void render_pipe(struct organ *o, struct pipe *p, int32_t *mono, int n)
{
    uint32_t dp = p->drift_ph + p->drift_inc;
    int32_t sv = o->sint[dp >> SINT_SHIFT];
    int32_t cents = o->wind_cents_q8 + o->wind_wander_q8 + ((sv * p->drift_amp) >> 15) + p->roll_q8;
    uint32_t pm = exp2_q16(cents * 256 / 1200);
    p->drift_ph = dp;
    p->roll_q8 -= p->roll_q8 >> 4;

    dr_memset(mono, 0, sizeof(int32_t) * (unsigned)n);

    for (int k = 0; k < p->npart; ++k) {
        struct partial *pt = &p->pt[k];
        if (!pt->live) continue;

        int32_t want = pt->target - pt->g;
        int32_t ng = pt->g;
        if (want) {
            ng = pt->g + mul_q15(want, pt->kq);
            if ((want > 0 && ng > pt->target) || (want < 0 && ng < pt->target)) ng = pt->target;
        }
        pt->wob_ph = (uint16_t)(pt->wob_ph + pt->wob_inc);
        int32_t w = o->sint[(uint32_t)pt->wob_ph >> 4];
        int32_t wob = 32768 + mul_q15(w, pt->wob_amp);
        int32_t base = pt->g;
        int32_t diff = ng - base;
        int32_t step = diff / n;
        int32_t rem = diff - step * n;
        int32_t rem_abs = rem < 0 ? -rem : rem;
        int32_t rem_dir = rem < 0 ? -1 : 1;

        uint32_t inc = mul_q16_u(pt->inc_base, pm);
        uint32_t ph = pt->ph;
        for (int i = 0; i < n; ++i) {
            if (i < rem_abs) base += step + rem_dir;
            else if (i < n) base += step;
            int32_t g = mul_q15(base, wob);
            ph += inc;
            uint32_t idx = ph >> SINT_SHIFT;
            int32_t frac = (int32_t)((ph >> (SINT_SHIFT - 15)) & 0x7FFF);
            int32_t s0 = o->sint[idx];
            int32_t s1 = o->sint[(idx + 1) & SINT_MASK];
            mono[i] += ((s0 + (((s1 - s0) * frac) >> 15)) * g) >> 15;
        }
        pt->ph = ph;
        pt->g = ng;
        if (ng <= 0 && pt->target == 0) pt->live = 0;
    }
}

static void render_chiff(struct organ *o, int ri, int div, int32_t gl, int32_t gr, int n)
{
    for (int ci = 0; ci < MAXCHIFF; ++ci) {
        struct chiff *c = &o->chiff[ci];
        if (!c->active || c->rank != ri) continue;
        int32_t *dl = c->src == 1 ? o->p_l[div] : o->div_l[div];
        int32_t *dr = c->src == 1 ? o->p_r[div] : o->div_r[div];
        int32_t low = c->low, band = c->band, env = c->env;
        for (int i = 0; i < n; ++i) {
            int32_t x = rng_noise(&o->rng);
            low += mul_q15(c->f_q15, band);
            int32_t high = x - low - mul_q15(c->damp_q15, band);
            band += mul_q15(c->f_q15, high);
            if (c->stage == 0) {
                env += c->env_inc;
                if (env >= 32768) { env = 32768; c->stage = 1; }
            } else {
                env = mul_q15(env, c->env_dec);
            }
            int32_t sm = mul_q15_wide(band, mul_q15(env, c->gain));
            dl[i] += (sm * gl) >> 15;
            dr[i] += (sm * gr) >> 15;
            if (++c->t >= c->dur && env < 64) { c->active = 0; break; }
        }
        c->low = low;
        c->band = band;
        c->env = env;
    }
}

void organ_render(struct organ *o, int32_t *dry_l, int32_t *dry_r, int32_t *send, int n)
{
    dr_memset(dry_l, 0, sizeof(int32_t) * (unsigned)n);
    dr_memset(dry_r, 0, sizeof(int32_t) * (unsigned)n);
    dr_memset(send, 0, sizeof(int32_t) * (unsigned)n);
    for (int d = 0; d < NDIV; ++d) {
        dr_memset(o->div_l[d], 0, sizeof(int32_t) * (unsigned)n);
        dr_memset(o->div_r[d], 0, sizeof(int32_t) * (unsigned)n);
        dr_memset(o->p_l[d], 0, sizeof(int32_t) * (unsigned)n);
        dr_memset(o->p_r[d], 0, sizeof(int32_t) * (unsigned)n);
    }

    uint32_t np = 0, npt = 0;
    for (int vi = 0; vi < MAXVOICE; ++vi) {
        struct voice *v = &o->voice[vi];
        if (!v->active) continue;
        for (int pi = 0; pi < v->npipes; ++pi) {
            if (!v->pipe[pi].live) continue;
            ++np;
            for (int k = 0; k < v->pipe[pi].npart; ++k)
                if (v->pipe[pi].pt[k].live) ++npt;
        }
    }
    o->active_pipes = np;
    o->active_partials = npt;

    int32_t sag = -(int32_t)(np * 10 * o->wind_scale / 100);
    o->wind_cents_q8 += (sag - o->wind_cents_q8) >> 3;
    if ((rng_next(&o->rng) & 63) == 0) {
        o->wind_wander_q8 += (int32_t)(rng_next(&o->rng) % 65) - 32;
        if (o->wind_wander_q8 > 200) o->wind_wander_q8 = 200;
        if (o->wind_wander_q8 < -200) o->wind_wander_q8 = -200;
    }

    for (int ri = 0; ri < o->nranks; ++ri) {
        struct rank *r = &o->rank[ri];
        if (!r->active) continue;
        for (int vi = 0; vi < MAXVOICE; ++vi) {
            struct voice *v = &o->voice[vi];
            if (!v->active) continue;
            int32_t *dl = v->src == 1 ? o->p_l[r->div] : o->div_l[r->div];
            int32_t *dr = v->src == 1 ? o->p_r[r->div] : o->div_r[r->div];
            for (int pi = 0; pi < v->npipes; ++pi) {
                struct pipe *p = &v->pipe[pi];
                if (p->rank != ri || !p->live) continue;
                int live = 0;
                for (int k = 0; k < p->npart; ++k)
                    if (p->pt[k].live) live = 1;
                if (!live) { p->live = 0; continue; }
                render_pipe(o, p, o->scratch, n);
                int32_t gl = p->gl, gr = p->gr;
                for (int i = 0; i < n; ++i) {
                    int32_t s = o->scratch[i];
                    dl[i] += (s * gl) >> 15;
                    dr[i] += (s * gr) >> 15;
                }
            }
        }
        int32_t gl = o->pan_l[r->pan + 64], gr = o->pan_r[r->pan + 64];
        render_chiff(o, ri, r->div, gl, gr, n);
    }

    for (int d = 0; d < NDIV; ++d) {
        int32_t tg = 32768;
        if (o->trem[d]) {
            int32_t s = o->sint[(o->trem_ph[d] >> SINT_SHIFT) & SINT_MASK];
            tg += mul_q15(s, o->trem[d] * 39);
        }
        int32_t lp = 32768;
        if (d == DIV_SWELL) {
            lp = 1100 + o->swell * 250;
            if (lp > 32768) lp = 32768;
        }
        int32_t snd = d == DIV_GREAT ? SEND_GREAT : d == DIV_SWELL ? SEND_SWELL : SEND_PEDAL;
        int32_t psnd = (snd * 45) / 100;
        int32_t yl = o->swell_y[d][0], yr = o->swell_y[d][1];
        int32_t pyl = o->pswell_y[d][0], pyr = o->pswell_y[d][1];
        int32_t sc = o->swell_cur;
        const int32_t *bl = o->div_l[d], *br = o->div_r[d];
        const int32_t *pbl = o->p_l[d], *pbr = o->p_r[d];
        for (int i = 0; i < n; ++i) {
            int32_t x = mul_q15(bl[i], tg);
            int32_t y = mul_q15(br[i], tg);
            int32_t px = mul_q15(pbl[i], tg);
            int32_t py = mul_q15(pbr[i], tg);
            if (d == DIV_SWELL) {
                yl += mul_q15(x - yl, lp);
                x = mul_q15(yl, sc);
                yr += mul_q15(y - yr, lp);
                y = mul_q15(yr, sc);
                pyl += mul_q15(px - pyl, lp);
                px = mul_q15(pyl, sc);
                pyr += mul_q15(py - pyr, lp);
                py = mul_q15(pyr, sc);
                sc += (o->swell_gain - sc) >> 5;
            }
            dry_l[i] += x + px;
            dry_r[i] += y + py;
            send[i] += mul_q15((x + y) >> 1, snd);
            send[i] += mul_q15((px + py) >> 1, psnd);
        }
        o->swell_y[d][0] = yl;
        o->swell_y[d][1] = yr;
        o->pswell_y[d][0] = pyl;
        o->pswell_y[d][1] = pyr;
        if (d == DIV_SWELL) o->swell_cur = sc;
        o->trem_ph[d] += o->trem_inc;
    }

    {
        int32_t k = o->tone_k;
        int32_t *t = o->tone;
        for (int i = 0; i < n; ++i) {
            dry_l[i] = onepole(onepole(dry_l[i], &t[0], k), &t[1], k);
            dry_r[i] = onepole(onepole(dry_r[i], &t[2], k), &t[3], k);
            send[i] = onepole(onepole(send[i], &t[4], k), &t[5], k);
        }
    }

    int32_t btarget = np ? o->wind_scale : 0;
    o->blow_env += (btarget - o->blow_env) >> 4;
    int32_t bg = o->blow_env * 258;
    if (bg > 32767) bg = 32767;
    if (bg < 0) bg = 0;
    int32_t blw = o->blow_l, brw = o->blow_r;
    for (int i = 0; i < n; ++i) {
        blw += mul_q15(rng_noise(&o->rng) - blw, 900);
        brw += mul_q15(rng_noise(&o->rng) - brw, 900);
        dry_l[i] += mul_q15(blw >> 9, bg);
        dry_r[i] += mul_q15(brw >> 9, bg);
        send[i] += mul_q15((blw + brw) >> 12, bg);
    }
    o->blow_l = blw;
    o->blow_r = brw;

    for (int vi = 0; vi < MAXVOICE; ++vi) {
        struct voice *v = &o->voice[vi];
        if (!v->active || v->held) continue;
        int live = 0;
        for (int pi = 0; pi < v->npipes; ++pi)
            if (v->pipe[pi].live) live = 1;
        if (!live) v->active = 0;
    }
}
