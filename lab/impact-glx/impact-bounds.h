/* Conservative clip test for an immutable block of object coordinates. */
#ifndef XIRI_IMPACT_BOUNDS_H
#define XIRI_IMPACT_BOUNDS_H

#include <math.h>
#include <stdbool.h>

struct impact_box {
   float low[3], high[3];
};

/* Test all six homogeneous clip planes. A separate bound on W alone
 * often fails near the far plane, even though no vertex needs clipping.
 * In that case bound the distance to the plane directly and allow for
 * rounding in both dot products. Fall back to the vertices on doubt. */
static inline bool
impact_clip_box(const struct impact_box *box, const float (*c)[4],
                float *ymin, float *ymax)
{
   float low[4], high[4], mag[4];
   for (unsigned j = 0; j < 4; ++j) {
      float a = 0, b = 0, m = 0;
      for (unsigned k = 0; k < 3; ++k) {
         float w = c[k][j];
         float x = w * (w < 0 ? box->high[k] : box->low[k]);
         float y = w * (w < 0 ? box->low[k] : box->high[k]);
         a += x;
         b += y;
         m += fabsf(x) > fabsf(y) ? fabsf(x) : fabsf(y);
      }
      low[j] = a + c[3][j];
      high[j] = b + c[3][j];
      mag[j] = m + fabsf(c[3][j]);
   }
   if (!(low[3] > 0x1p-120f && high[3] < 0x1p120f))
      return false;
   for (unsigned j = 0; j < 3; ++j) {
      if (low[j] >= -low[3] && high[j] <= low[3])
         continue;
      for (int s = -1; s <= 1; s += 2) {
         float d = s * c[3][j] - c[3][3];
         for (unsigned k = 0; k < 3; ++k) {
            float t = s * c[k][j] - c[k][3];
            d += t * (t < 0 ? box->low[k] : box->high[k]);
         }
         if (!(d < -(mag[j] + mag[3]) * 0x1p-18f - 0x1p-120f))
            return false;
      }
   }
   /* W is positive. For a negative numerator the smaller denominator
    * gives the lower bound. The driver also pads each strip by a pixel. */
   const float a = low[1] / (low[1] < 0 ? low[3] : high[3]);
   const float b = high[1] / (high[1] > 0 ? low[3] : high[3]);
   *ymin = a < -1 ? -1 : a;
   *ymax = b > 1 ? 1 : b;
   return true;
}

#endif
