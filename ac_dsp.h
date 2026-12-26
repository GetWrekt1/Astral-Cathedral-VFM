/* Draculos: fixed-point helpers.
 *
 * Everything here is integer; the audio path never uses float. On the device the
 * 32x32->64 multiply must live in a noinline function (pi32v2 erratum), which is
 * why every wide multiply goes through a DSP_NOINLINE helper rather than a macro.
 */
#ifndef DRACULOS_DSP_H
#define DRACULOS_DSP_H

#include <stdint.h>

#ifndef FS
#define FS 44100
#endif
#ifndef BLOCK
#define BLOCK 256
#endif

#if defined(_MSC_VER)
#define DSP_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define DSP_NOINLINE __attribute__((noinline))
#else
#define DSP_NOINLINE
#endif

/* Freestanding memory fills/copies: the device build has no <string.h>. */
static inline void dr_memset(void *d, int c, unsigned n)
{
    unsigned char *p = (unsigned char *)d;
    while (n--) *p++ = (unsigned char)c;
}

static inline void dr_memcpy(void *d, const void *s, unsigned n)
{
    unsigned char *p = (unsigned char *)d;
    const unsigned char *q = (const unsigned char *)s;
    while (n--) *p++ = *q++;
}

static inline int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static inline int32_t sat16(int32_t v)
{
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}

/* Q15 multiply on bounded operands; 32-bit product. */
static inline int32_t mul_q15(int32_t a, int32_t b)
{
    return (a * b) >> 15;
}

/* Q15 multiply with 64-bit intermediate, no rounding (noinline: CPU erratum). */
DSP_NOINLINE static int32_t mul_q15_wide(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 15);
}

/* Q15 multiply with 64-bit intermediate and rounding (noinline: CPU erratum). */
DSP_NOINLINE static int32_t mul_q15_r(int32_t a, int32_t b)
{
    return (int32_t)((((int64_t)a * b) + 16384) >> 15);
}

/* Q16 multiply, 64-bit intermediate (noinline on the device). */
DSP_NOINLINE static int32_t mul_q16(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 16);
}

/* Unsigned Q16 multiply of two 32-bit values (phase increment). */
DSP_NOINLINE static uint32_t mul_q16_u(uint32_t a, uint32_t b)
{
    return (uint32_t)(((uint64_t)a * b) >> 16);
}

/* Unsigned Q16 multiply with saturation to 32 bits. */
DSP_NOINLINE static uint32_t mul_q16_sat_u(uint32_t a, uint32_t b)
{
    uint64_t v = ((uint64_t)a * b) >> 16;
    return v > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)v;
}

/* (a * b) >> 32 for unsigned 32-bit inputs (note frequency in Hz). */
DSP_NOINLINE static int32_t mul_shr32_u(uint32_t a, uint32_t b)
{
    return (int32_t)(((uint64_t)a * b) >> 32);
}

/* a * b / d for unsigned 32-bit values, 64-bit intermediate. */
DSP_NOINLINE static uint32_t mul_div_u32(uint32_t a, uint32_t b, uint32_t d)
{
    return d ? (uint32_t)(((uint64_t)a * b) / d) : 0u;
}

/* Scale a Q32 phase increment by (1 + ppm/1e6), saturating to 32 bits. */
DSP_NOINLINE static uint32_t scale_ppm_u(uint32_t a, int32_t ppm)
{
    uint64_t v = (uint64_t)a * (uint64_t)(1000000 + ppm * 578);
    v /= 1000000u;
    return v > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)v;
}

/* Q30 multiply, for room feedback coefficients (noinline: CPU erratum). */
DSP_NOINLINE static int32_t mul_q30(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 30);
}

/* One-pole low-pass in place; k is Q15 (0 = frozen, 32768 = through). */
static inline int32_t onepole(int32_t x, int32_t *state, int32_t k)
{
    *state += mul_q15_r(x - *state, k);
    return *state;
}

/* One-pole high-pass (x minus its low-pass). */
static inline int32_t onepole_hp(int32_t x, int32_t *state, int32_t k)
{
    *state += mul_q15_r(x - *state, k);
    return x - *state;
}

/* 2^x for x in Q16, result Q16, for |x| < 0.5 octave (our uses are cents, i.e.
 * |x| < 0.05). Taylor around 0: 2^o = 1 + u + u^2/2 + u^3/6 + u^4/24 + u^5/120,
 * u = o * ln2. Exact to <1e-6 relative over that range. All intermediates fit
 * in 32 bits for |x| <= 32768 (0.5 octave), so no wide multiply is emitted. */
static inline uint32_t exp2_q16(int32_t x)
{
    int32_t u = (x * 45426) >> 16;       /* ln 2 in Q16 */
    int32_t u2 = (u * u) >> 16;
    int32_t u3 = (u2 * u) >> 16;
    int32_t u4 = (u2 * u2) >> 16;
    int32_t u5 = (u4 * u) >> 16;
    int32_t r = 65536 + u + u2 / 2 + u3 / 6 + u4 / 24 + u5 / 120;
    if (r < 1) r = 1;
    if (r > 0x7FFFFFFF) r = 0x7FFFFFFF;
    return (uint32_t)r;
}

/* A cheap xorshift noise source, one per engine. */
typedef struct {
    uint32_t s;
} rng_t;

static inline uint32_t rng_next(rng_t *r)
{
    uint32_t x = r->s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->s = x;
    return x;
}

/* Signed white noise, roughly +-32768. */
static inline int32_t rng_noise(rng_t *r)
{
    return (int32_t)(rng_next(r) >> 16) - 32768;
}

#endif
