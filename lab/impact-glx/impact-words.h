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
 * Even after widening, a single bin cannot cover a sample. */
static inline uint32_t
impact_subpixel(float x)
{
   const float shifted = x + 32768.5f;
   uint32_t word;
   memcpy(&word, &shifted, sizeof(word));
   return word;
}

static inline bool
impact_unsampled(float x, float y, float z)
{
   const unsigned a = impact_subpixel(x);
   const unsigned b = impact_subpixel(y);
   const unsigned c = impact_subpixel(z);
   /* OR is at least the maximum, AND is at most the minimum. */
   const unsigned hi = (a + 9) | (b + 9) | (c + 9);
   const unsigned lo = (a - 9) & (b - 9) & (c - 9);
   return (hi >> 8) == (lo >> 8);
}

#endif
