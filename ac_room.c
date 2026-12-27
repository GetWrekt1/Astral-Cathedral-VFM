/* Astral Cathedral: the room. Ported from Draculos. Integer-only in the render path;
 * rate-dependent coefficients are computed once in room_init or on control changes. */
#include "ac_room.h"
#include "ac_room_tables.h"
#include "vibe_dsp.h"

const char *const ROOM_LABELS[NROOM] = {
    "TEMPLE", "NAVE", "CHAPEL", "ROOM", "STUDIO", "ASTRAL"
};

static int32_t room_lp_coef(float fc, int fs)
{
    float x = 6.283185307f * fc / (float)fs;
    float k = 1.0f - vd_exp2(-x * 1.442695041f);
    int32_t q = (int32_t)(k * 32768.0f + 0.5f);
    if (q < 1) q = 1;
    if (q > 32768) q = 32768;
    return q;
}

static int32_t ac_pow10_q30(float x)
{
    float g = vd_exp2(x * 3.321928095f);
    if (g > 1.0f) g = 1.0f;
    if (g < 0.0f) g = 0.0f;
    return (int32_t)(g * 1073741824.0f);
}

void room_clear(struct room *r)
{
    dr_memset(r->pre, 0, sizeof r->pre);
    dr_memset(r->line, 0, sizeof r->line);
    dr_memset(r->lp, 0, sizeof r->lp);
    dr_memset(r->ap1, 0, sizeof r->ap1);
    dr_memset(r->ap2, 0, sizeof r->ap2);
    r->pre_w = 0;
    r->ap1_i = r->ap2_i = 0;
    r->prev_l = r->prev_r = 0;
    dr_memset(r->ch_l, 0, sizeof r->ch_l);
    dr_memset(r->ch_r, 0, sizeof r->ch_r);
    r->ch_w = 0;
    r->ch_ph = 0.0f;
    dr_memset(r->shim_buf, 0, sizeof r->shim_buf);
    r->shim_w = 0;
    r->shim_lp = 0;
    r->shim_env = 0;
    r->shim_fb = 0;
    r->shim_dirty = 0;
    for (int j = 0; j < ROOM_LINES; ++j) {
        r->pos[j] = 0;
        r->len[j] = LINE_LEN[j];
    }
}

static void room_build(struct room *r)
{
    if (r->preset < 0 || r->preset >= NROOM) r->preset = ROOM_TEMPLE;
    const struct room_preset *p = &ROOM_PRESETS[r->preset];
    float dscale = (float)r->decay_pct / 100.0f;
    for (int j = 0; j < ROOM_LINES; ++j) {
        int32_t L = (int32_t)(((float)LINE_LEN[j] * (float)r->half_fs) / (float)ROOM_HALF_FS + 0.5f);
        if (L < 16) L = 16;
        if (L > ROOM_MAXLINE - 1) L = ROOM_MAXLINE - 1;
        r->len[j] = (uint16_t)L;
        if (r->half_fs == ROOM_HALF_FS && r->preset < 5 && r->decay_pct == 100) {
            r->g[j] = dr_room_g[r->preset][j];
            r->damp[j] = dr_room_damp[r->preset][j];
        } else {
            float rt60 = ((float)p->rt60_ms * dscale) / 1000.0f;
            float hf = ((float)p->rt60_hf_ms * dscale) / 1000.0f;
            if (rt60 < 0.10f) rt60 = 0.10f;
            if (hf < 0.05f) hf = 0.05f;
            float g_mid = vd_exp2((-3.0f * (float)L / (rt60 * (float)r->half_fs)) * 3.321928095f);
            float g_hf = vd_exp2((-3.0f * (float)L / (hf * (float)r->half_fs)) * 3.321928095f);
            if (g_mid > 0.9995f) g_mid = 0.9995f;
            float a = g_hf / g_mid;
            if (a >= 1.0f) a = 0.999f;
            if (a < 0.02f) a = 0.02f;
            float fc = 4000.0f / vd_sqrt(1.0f / (a * a) - 1.0f);
            float fcmax = (float)r->half_fs * 0.45f;
            if (fc > fcmax) fc = fcmax;
            float k = 1.0f - vd_exp2((-6.283185307f * fc / (float)r->half_fs) * 1.442695041f);
            r->g[j] = ac_pow10_q30(-3.0f * (float)L / (rt60 * (float)r->half_fs));
            r->damp[j] = (int32_t)(k * 32768.0f + 0.5f);
            if (r->damp[j] < 1) r->damp[j] = 1;
            if (r->damp[j] > 32768) r->damp[j] = 32768;
        }
    }
}

void room_init(struct room *r, int preset, int sample_rate)
{
    if (preset < 0 || preset >= NROOM) preset = ROOM_TEMPLE;
    if (sample_rate < 8000 || sample_rate > 192000) sample_rate = 44100;
    dr_memset(r, 0, sizeof *r);
    r->fs = sample_rate;
    r->half_fs = sample_rate / 2;
    if (r->half_fs < 1) r->half_fs = 1;
    r->preset = preset;
    r->decay_pct = 100;
    {
        int32_t a1 = ((int32_t)1024 * r->half_fs + ROOM_HALF_FS / 2) / ROOM_HALF_FS;
        if (a1 < 8) a1 = 8;
        if (a1 > 4096) a1 = 4096;
        r->ap1_len = (uint16_t)a1;
        int32_t a2 = ((int32_t)331 * r->half_fs + ROOM_HALF_FS / 2) / ROOM_HALF_FS;
        if (a2 < 8) a2 = 8;
        if (a2 > 2048) a2 = 2048;
        r->ap2_len = (uint16_t)a2;
    }
    r->hp_k = room_lp_coef(160.0f, r->fs);
    r->ehp_k = room_lp_coef(90.0f, r->fs);
    r->aa_k = room_lp_coef(8000.0f, r->fs);
    r->shim_k = room_lp_coef(3800.0f, r->half_fs);
    r->shim_step = 32768 / ((int)(0.150f * (float)r->half_fs) + 1);
    if (r->shim_step < 1) r->shim_step = 1;
    room_clear(r);
    room_build(r);

    const struct room_preset *p = &ROOM_PRESETS[preset];
    r->predelay = ((int32_t)p->predelay_ms * r->fs) / 1000;
    if (r->predelay > ROOM_PRE - 8) r->predelay = ROOM_PRE - 8;
    r->wet = ((int32_t)p->wet * 32768) / 127;

    for (int t = 0; t < ROOM_TAPS; ++t) {
        r->early_delay[t] = (EARLY_MS[t] * r->fs) / 1000;
        r->early_gain[t] = dr_room_early_gain[t];
        r->tap_l[t] = dr_room_tap_l[t];
        r->tap_r[t] = dr_room_tap_r[t];
    }
}

void room_set_preset(struct room *r, int preset)
{
    if (preset < 0 || preset >= NROOM) return;
    r->preset = preset;
    room_build(r);
}

void room_set_decay(struct room *r, int pct)
{
    if (pct < 40) pct = 40;
    if (pct > 160) pct = 160;
    r->decay_pct = pct;
    room_build(r);
}

void room_set_predelay(struct room *r, int ms)
{
    if (ms < 0) ms = 0;
    int32_t d = (ms * r->fs) / 1000;
    if (d > ROOM_PRE - 8) d = ROOM_PRE - 8;
    r->predelay = d;
}

void room_set_wet(struct room *r, int v)
{
    if (v < 0) v = 0;
    if (v > 127) v = 127;
    r->wet = ((int32_t)v * 32768) / 127;
}

void room_render(struct room *r, const int32_t *send, int n, int32_t *wl, int32_t *wr)
{
    int32_t din[BLOCK];
    int32_t d = r->predelay;
    if (d < 0) d = 0;
    if (d > ROOM_PRE - 8) d = ROOM_PRE - 8;

    /* 1. write into the pre-delay ring, then read delayed signal and early reflections */
    for (int i = 0; i < n; ++i) {
        r->pre[r->pre_w] = send[i];
        int32_t idx_d = (int32_t)r->pre_w - d;
        if (idx_d < 0) idx_d += ROOM_PRE;
        int32_t sd = r->pre[idx_d];
        int32_t late = onepole(sd, &r->aa_state, r->aa_k);
        din[i] = onepole_hp(late, &r->hp_state, r->hp_k);
        int32_t e_l = 0, e_r = 0;
        for (int t = 0; t < ROOM_TAPS; ++t) {
            int32_t idx = idx_d - r->early_delay[t];
            idx &= (ROOM_PRE - 1);
            int32_t v = r->pre[idx];
            v = onepole_hp(v, &r->ehp_state[t], r->ehp_k);
            e_l += mul_q15(v, mul_q15(r->early_gain[t], r->tap_l[t]));
            e_r += mul_q15(v, mul_q15(r->early_gain[t], r->tap_r[t]));
        }
        r->pre_w = (uint16_t)((r->pre_w + 1) & (ROOM_PRE - 1));
        wl[i] = e_l;
        wr[i] = e_r;
    }

    /* 2. late network: decimate by two, run the FDN, interpolate back up */
    for (int i = 0; i < n; i += 2) {
        int32_t x = (din[i] + (i + 1 < n ? din[i + 1] : din[i])) >> 1;
        if (r->shim_fb) {
            x += r->shim_fb;
            if (x > 32767) x = 32767;
            if (x < -32768) x = -32768;
        }

        /* two diffusers */
        int32_t d1 = r->ap1[r->ap1_i];
        int32_t y1 = mul_q15_wide(-19661, x) + d1;
        r->ap1[r->ap1_i] = x + mul_q15_wide(19661, y1);
        r->ap1_i = (uint16_t)(r->ap1_i + 1);
        if (r->ap1_i >= r->ap1_len) r->ap1_i = 0;
        int32_t d2 = r->ap2[r->ap2_i];
        int32_t y2 = mul_q15_wide(-13107, y1) + d2;
        r->ap2[r->ap2_i] = y1 + mul_q15_wide(13107, y2);
        r->ap2_i = (uint16_t)(r->ap2_i + 1);
        if (r->ap2_i >= r->ap2_len) r->ap2_i = 0;
        x = y2 >> 1;

        /* read the eight lines, damp them */
        int32_t out[ROOM_LINES];
        int32_t sum = 0;
        for (int j = 0; j < ROOM_LINES; ++j) {
            int32_t v = r->line[j][r->pos[j]];
            r->lp[j] += mul_q15(v - r->lp[j], r->damp[j]);
            out[j] = r->lp[j];
            sum += out[j];
        }
        /* Householder: fb = out - sum/4, scaled by the line gain */
        int32_t q = sum >> 2;
        for (int j = 0; j < ROOM_LINES; ++j) {
            int32_t fb = out[j] - q;
            int32_t v = x + mul_q30(fb, r->g[j]);
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            r->line[j][r->pos[j]] = (int16_t)v;
            r->pos[j] = (uint16_t)((r->pos[j] + 1) % r->len[j]);
        }
        /* stereo image from opposite ends of the line set */
        int32_t l = (out[0] - out[3] + out[4] - out[7]) >> 1;
        int32_t rr = (out[1] - out[2] + out[5] - out[6]) >> 1;

        /* ASTRAL-only octave-up shimmer: dual 2x read heads, triangle windows */
        int want_shim = r->preset == ROOM_ASTRAL;
        int32_t halo = 0;
        if (want_shim || r->shim_env > 0) {
            int32_t mono = (l + rr) >> 1;
            r->shim_buf[r->shim_w] = mono;
            r->shim_dirty = 1;
            r->shim_w = (uint16_t)((r->shim_w + 1) & 8191u);
            if (want_shim) {
                r->shim_env += r->shim_step;
                if (r->shim_env > 32768) r->shim_env = 32768;
            } else {
                r->shim_env -= r->shim_step;
                if (r->shim_env < 0) r->shim_env = 0;
            }
            if (r->shim_env > 0) {
                uint32_t ph = r->shim_w;
                uint32_t idx_a = (ph * 2u) & 8191u;
                uint32_t idx_b = (idx_a + 4096u) & 8191u;
                int32_t tri_a = ph < 4096u ? (int32_t)(ph * 8u) : (int32_t)((8192u - ph) * 8u);
                int32_t tri_b = 32768 - tri_a;
                int64_t mixv = (int64_t)r->shim_buf[idx_a] * tri_a + (int64_t)r->shim_buf[idx_b] * tri_b;
                int32_t raw = (int32_t)(mixv >> 15);
                r->shim_lp += mul_q15(raw - r->shim_lp, r->shim_k);
                int32_t shim_out = mul_q15(r->shim_lp, r->shim_env);
                int32_t fb = shim_out >> 3;
                if (fb > 12000) fb = 12000 + ((fb - 12000) >> 2);
                if (fb < -12000) fb = -12000 + ((fb + 12000) >> 2);
                r->shim_fb = fb;
                halo = mul_q15(shim_out, 5193);
                wl[i] += halo;
                wr[i] += halo;
                if (i + 1 < n) {
                    wl[i + 1] += halo;
                    wr[i + 1] += halo;
                }
            } else {
                r->shim_fb = 0;
                r->shim_lp = 0;
            }
        } else if (r->shim_dirty) {
            dr_memset(r->shim_buf, 0, sizeof r->shim_buf);
            r->shim_w = 0;
            r->shim_lp = 0;
            r->shim_fb = 0;
            r->shim_dirty = 0;
        } else {
            r->shim_fb = 0;
        }

        /* upsample: interpolate from the previous half-rate sample */
        wl[i] += r->prev_l + ((l - r->prev_l) >> 1);
        wr[i] += r->prev_r + ((rr - r->prev_r) >> 1);
        if (i + 1 < n) {
            wl[i + 1] += l;
            wr[i + 1] += rr;
        }
        r->prev_l = l;
        r->prev_r = rr;
    }

    /* 3. wet gain and slow stereo chorus on the wet output */
    int32_t w = r->wet;
    float ch_rate = 0.29f / (float)r->fs;
    float ms_s = (float)r->fs * 0.001f;
    uint16_t chw = r->ch_w;
    float chph = r->ch_ph;
    for (int i = 0; i < n; ++i) {
        int32_t wwi = mul_q15(wl[i], w);
        int32_t wri = mul_q15(wr[i], w);
        r->ch_l[chw] = wwi;
        r->ch_r[chw] = wri;
        float s_l = vd_sin(chph);
        float s_r = vd_sin(chph + 0.25f);
        float d_l = (10.0f + 2.5f * s_l) * ms_s;
        float d_r = (10.0f + 2.5f * s_r) * ms_s;
        if (d_l > 2040.0f) d_l = 2040.0f;
        if (d_r > 2040.0f) d_r = 2040.0f;
        if (d_l < 1.0f) d_l = 1.0f;
        if (d_r < 1.0f) d_r = 1.0f;
        float pos_l = (float)chw - d_l;
        if (pos_l < 0.0f) pos_l += 2048.0f;
        float pos_r = (float)chw - d_r;
        if (pos_r < 0.0f) pos_r += 2048.0f;
        int il = (int)pos_l;
        float fl = pos_l - (float)il;
        int il0 = il & 2047, il1 = (il0 + 1) & 2047;
        int ir = (int)pos_r;
        float fr = pos_r - (float)ir;
        int ir0 = ir & 2047, ir1 = (ir0 + 1) & 2047;
        int32_t a_l = r->ch_l[il0], b_l = r->ch_l[il1];
        int32_t a_r = r->ch_r[ir0], b_r = r->ch_r[ir1];
        int32_t ch_out_l = (int32_t)((float)a_l + (float)(b_l - a_l) * fl);
        int32_t ch_out_r = (int32_t)((float)a_r + (float)(b_r - a_r) * fr);
        chw = (uint16_t)((chw + 1u) & 2047u);
        chph += ch_rate;
        if (chph >= 1.0f) chph -= 1.0f;
        wl[i] = (wwi * 3 + ch_out_l) >> 2;
        wr[i] = (wri * 3 + ch_out_r) >> 2;
    }
    r->ch_w = chw;
    r->ch_ph = chph;
}
