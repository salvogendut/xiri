/* A perspective-correct color need not have constant coefficients. Test
 * whether its rounded 8-bit result is invariant over a bounding rectangle.
 * A certificate is valid only for this one triangle and these exact planes.
 *
 * For W > 0, C/W is in (lo,hi) iff C-lo*W and hi*W-C are positive.
 * Both are affine, so their minima over the rectangle are at corners.
 * Work in double here, and move both boundaries in by 2^-20 for the float
 * division and float_to_ubyte's multiply. Bound error in the original
 * planes separately. Each uses at most two float multiplies and four adds,
 * including the extra odd-lane additions. 2^-20 exceeds the combined
 * relative error applied to the sum of absolute terms. Include a floor
 * for underflow. Reject nonfinite or ill-conditioned planes.
 */
static inline double
row_minimum(double a, double dx, double dy)
{
   return a + (dx < 0 ? dx : 0) + (dy < 0 ? dy : 0);
}

struct row_bounds {
   int x0, y0, x1, y1;
};

static bool
row_constant(const struct tgsi_interp_coef *c, const struct tgsi_interp_coef *w,
             struct row_bounds box, bool alpha, uint32_t *color)
{
   const double guard = 0x1p-20;
   unsigned width = box.x1 - box.x0, height = box.y1 - box.y0;
   double a = w->a0[3] + (double)w->dadx[3] * box.x0 + (double)w->dady[3] * box.y0;
   double dx = (double)w->dadx[3] * width, dy = (double)w->dady[3] * height;
   double size = fabs(w->a0[3]) + fabs(w->dadx[3]) * box.x1 + fabs(w->dady[3]) * box.y1;
   if (!(size < 1e30 && row_minimum(a, dx, dy) > size * guard + 1e-30))
      return false;
   uint32_t packed = 0;
   for (unsigned k = 0; k < (alpha ? 4 : 3); ++k) {
      double b = c->a0[k] + (double)c->dadx[k] * box.x0 + (double)c->dady[k] * box.y0;
      double px = (double)c->dadx[k] * width, py = (double)c->dady[k] * height;
      double scale = fabs(c->a0[k]) + fabs(c->dadx[k]) * box.x1 + fabs(c->dady[k]) * box.y1;
      if (!(scale < 1e30))
         return false;
      unsigned u = float_to_ubyte((float)(b / a));
      double error = guard * (size + scale) + 1e-30;
      double lo = (u - 0.5) / 255.0 + guard;
      double hi = (u + 0.5) / 255.0 - guard;
      if ((u && !(row_minimum(b-lo*a, px-lo*dx, py-lo*dy) > error)) ||
          (u < 255 && !(row_minimum(hi*a-b, hi*dx-px, hi*dy-py) > error)))
         return false;
      packed |= u << (k * 8);
   }
   *color = packed;
   return true;
}
