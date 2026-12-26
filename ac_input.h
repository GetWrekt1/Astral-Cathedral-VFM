/* Astral Cathedral: synthesized wind layer (no input required). */
#ifndef AC_INPUT_H
#define AC_INPUT_H

#include <stdint.h>

struct wind_state {
    int fs;
    uint32_t rng_l, rng_r;
    float lp_l, lp_r, lp2_l, lp2_r;
    float ph1, ph2;
    float k;
};

void wind_init(struct wind_state *w, int sample_rate);
void wind_render(struct wind_state *w, float *l, float *r, int n, float level);

#endif
