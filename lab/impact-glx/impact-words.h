/* The HQ4 command stream uses binary32. Absolute values have the
 * same order as unsigned words with the sign bit removed. */
#ifndef XIRI_IMPACT_WORDS_H
#define XIRI_IMPACT_WORDS_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define IMPACT_ONE 0x3f800000u

/* Preserve the fast path for already clamped RGBA. A negative value
 * (including -0) maps to +0. Reject infinities and both kinds of NaN. */
static inline bool
impact_rgba_words(uint32_t c[4])
{
   if (c[0] <= IMPACT_ONE && c[1] <= IMPACT_ONE &&
       c[2] <= IMPACT_ONE && c[3] <= IMPACT_ONE)
      return true;
   for (unsigned k = 0; k < 4; ++k) {
      if ((c[k] & 0x7fffffffu) >= 0x7f800000u)
         return false;
      if (c[k] > IMPACT_ONE)
         c[k] = (c[k] >> 31) ? 0 : IMPACT_ONE;
   }
   return true;
}

static inline bool
impact_clip_word(uint32_t *p, uint32_t limit)
{
   uint32_t mag = *p & 0x7fffffffu;
   if (mag > IMPACT_ONE) {
      if (mag > limit)
         return false;
      *p = (*p & 0x80000000u) | IMPACT_ONE;
   }
   return true;
}

/* A big-endian B4G4R4X4 texel is 0xXRGB. Repeat each four-bit
 * component and supply opaque alpha, yielding 0xRRGGBBFF. */
static inline uint32_t
impact_expand_rgb444(unsigned v)
{
   unsigned rgb = (v & 0xf00) << 16 | (v & 0xf0) << 12 | (v & 0xf) << 8;
   return rgb * 17 | 0xff;
}

/* Screen coordinates are in [0,1280]. With this bias a binary32 number
 * has steps of 1/256 pixel. Integer boundaries are at the sample centres.
 * Widen the interval at both ends by nine steps for the board snap,
 * rounding of the bias and the difference in viewport evaluation.
 * The common bias cancels in differences and is a multiple of 256. */
static inline int
impact_subpixel(float x)
{
   const float shifted = x + 32768.5f;
   uint32_t word;
   memcpy(&word, &shifted, sizeof(word));
   return (int)word;
}

struct impact_sample_point {
   int x, y;
};

/* Bound the possible sample centres after rounding any of the three
 * vertices. Expand the surviving interval by the same margin so we can
 * test it against the original edges. */
static inline bool
impact_sample_bounds(int a, int b, int c, int *lo, int *hi)
{
   const int pad = 9;
   const int min_ab = a < b ? a : b, max_ab = a > b ? a : b;
   const int min_abc = min_ab < c ? min_ab : c;
   const int max_abc = max_ab > c ? max_ab : c;
   *lo = ((min_abc - pad + 255) & ~255) - pad;
   *hi = ((max_abc + pad) & ~255) + pad;
   return *lo <= *hi;
}

static inline int
impact_side(struct impact_sample_point a, struct impact_sample_point b,
            struct impact_sample_point c)
{
   return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

/* For a counterclockwise triangle, even the corner furthest to the
 * left of this edge must be strictly outside. Keep ties. */
static inline bool
impact_separates(struct impact_sample_point a, struct impact_sample_point b,
                 struct impact_sample_point lo, struct impact_sample_point hi)
{
   const struct impact_sample_point p = {
      b.y < a.y ? hi.x : lo.x, b.x > a.x ? hi.y : lo.y
   };
   return impact_side(a, b, p) < 0;
}

static inline bool
impact_misses_samples(const float *v0, const float *v1, const float *v2)
{
   struct impact_sample_point a, b, c, lo, hi;
   a.y = impact_subpixel(v0[1]);
   b.y = impact_subpixel(v1[1]);
   c.y = impact_subpixel(v2[1]);
   if (!impact_sample_bounds(a.y, b.y, c.y, &lo.y, &hi.y))
      return true;
   a.x = impact_subpixel(v0[0]);
   b.x = impact_subpixel(v1[0]);
   c.x = impact_subpixel(v2[0]);
   if (!impact_sample_bounds(a.x, b.x, c.x, &lo.x, &hi.x))
      return true;

   /* Only test edges for small boxes. Each vertex is within one pixel
    * of or inside the box. Even 2 * (66 * 256)^2 fits a signed int. */
   if (hi.x - lo.x > 64 * 256 || hi.y - lo.y > 64 * 256)
      return false;
   if (impact_side(a, b, c) < 0) {
      struct impact_sample_point tmp = b;
      b = c;
      c = tmp;
   }
   return impact_separates(a, b, lo, hi) || impact_separates(b, c, lo, hi) ||
          impact_separates(c, a, lo, hi);
}

#endif
