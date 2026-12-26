/* Astral Cathedral: synthesized wind layer. Slow filtered noise, stereo decorrelated. */
#include "ac_input.h"
#include "vibe_dsp.h"

static inline uint32_t wnext(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x1234567u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline float wnoise(uint32_t *s)
{
    return (float)(int32_t)wnext(s) * (1.0f / 2147483648.0f);
}

void wind_init(struct wind_state *w, int sample_rate)
{
    w->fs = sample_rate > 0 ? sample_rate : 48000;
    w->rng_l = 0x7A11CE01u;
    w->rng_r = 0x51A7E2C3u;
    w->lp_l = w->lp_r = 0.0f;
    w->lp2_l = w->lp2_r = 0.0f;
    w->ph1 = 0.0f;
    w->ph2 = 0.37f;
    w->k = (float)(1.0 - vd_exp2(-6.2831853f * 520.0f / (float)w->fs * 1.44269504f));
}

void wind_render(struct wind_state *w, float *l, float *r, int n, float level)
{
    if (level < 0.0f) level = 0.0f;
    if (level > 1.0f) level = 1.0f;
    float amp = 0.22f * level;
    float ph1 = w->ph1, ph2 = w->ph2;
    float lpl = w->lp_l, lpr = w->lp_r, lp2l = w->lp2_l, lp2r = w->lp2_r;
    float k = w->k;
    float d1 = 1.0f / (float)w->fs;
    for (int i = 0; i < n; ++i) {
        ph1 += 0.061f * d1; if (ph1 >= 1.0f) ph1 -= 1.0f;
        ph2 += 0.093f * d1; if (ph2 >= 1.0f) ph2 -= 1.0f;
        float mod = 0.55f + 0.25f * vd_sin(ph1) + 0.20f * vd_sin(ph2);
        float nl = wnoise(&w->rng_l), nr = wnoise(&w->rng_r);
        lpl += (nl - lpl) * k;
        lpr += (nr - lpr) * k;
        lp2l += (lpl - lp2l) * k;
        lp2r += (lpr - lp2r) * k;
        l[i] = (lpl - lp2l * 0.6f) * amp * mod;
        r[i] = (lpr - lp2r * 0.6f) * amp * mod;
    }
    w->ph1 = ph1; w->ph2 = ph2;
    w->lp_l = lpl; w->lp_r = lpr;
    w->lp2_l = lp2l; w->lp2_r = lp2r;
}
