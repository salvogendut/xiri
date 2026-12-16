/* Included by sp_quad_fs.c in the experimental sgimips build only. */
#include "sp_texture.h"
#include "postdepth.h"
#include <math.h>

static bool
newport_append(struct newport_frame *f, struct newport_span run)
{
   f->runs++;
   /* Across adjacent softpipe tiles, extend the last command on this row
    * only when REX3 would produce exactly the same fixed-point colors. */
   unsigned slot = run.y & 1;
   if (f->recent[slot]) {
      struct newport_span *last = &f->spans[f->recent[slot] - 1];
      bool joins = last->y == run.y && last->end == run.x;
      for (unsigned k = 0; joins && k < 3; k++)
         joins = last->dx[k] == run.dx[k] &&
                 last->rgb[k] + (int64_t)(run.x - last->x) * last->dx[k] == run.rgb[k];
      if (joins) {
         last->end = run.end;
         return true;
      }
   }
   if (f->count == f->capacity) {
      unsigned capacity = f->capacity ? f->capacity * 2 : 256;
      if (capacity > 65536) {
         f->overflow = 1;
         return false;
      }
      void *storage = realloc(f->spans, capacity * sizeof(run));
      if (!storage) {
         f->overflow = 1;
         return false;
      }
      f->spans = storage;
      f->capacity = capacity;
   }
   f->spans[f->count++] = run;
   f->recent[slot] = f->count;
   return true;
}

/* Match TGSI's four-lane plane evaluation, including the additions used
 * for odd columns and rows. Rounding can matter at an RGB444 boundary. */
static float
newport_plane(const struct tgsi_interp_coef *c, unsigned k, int x, int y)
{
   float values[4];
   tgsi_eval_quad_plane(c, k, x & ~1, y & ~1, values);
   return values[(y & 1) * 2 + (x & 1)];
}

/* With positive reciprocal W, the ratio of two linear functions is
 * monotone along a row for each channel. Matching endpoint bins let REX3
 * fill that interval with one color. Xorg checks the result against Mesa
 * before presentation, including any floating-point boundary differences. */
static int
newport_rgb444(const struct quad_header *q, int x, int y)
{
   float w = newport_plane(q->posCoef, 3, x, y);
   if (!(w > 0) || !isfinite(w))
      return -1;
   int rgb = 0;
   for (unsigned k = 0; k < 3; k++) {
      float c = newport_plane(q->coef, k, x, y) / w;
      if (!isfinite(c))
         return -1;
      rgb = (rgb << 4) | (float_to_ubyte(c) >> 4);
   }
   return rgb;
}

static bool
newport_solid(struct newport_frame *f, int x, int end, int y, int rgb)
{
   struct newport_span run = {.x = x, .end = end, .y = y};
   for (unsigned k = 0; k < 3; k++)
      run.rgb[k] = ((rgb >> (8 - 4 * k)) & 15) << 15;
   return newport_append(f, run);
}

static bool
newport_projective(struct newport_frame *f, const struct quad_header *q,
                   int x, int end, int y, int first, int last)
{
   if (first < 0 || last < 0)
      return false;
   if (first == last) {
      return newport_solid(f, x, end, y, first);
   }
   int mid = x + (end - x) / 2;
   int left = mid - x == 1 ? first : newport_rgb444(q, mid - 1, y);
   int right = end - mid == 1 ? last : newport_rgb444(q, mid, y);
   return newport_projective(f, q, x, mid, y, first, left) &&
          newport_projective(f, q, mid, end, y, right, last);
}

/* A span is affine when reciprocal W is constant along its scanline.
 * A constant or linearly interpolated input has no perspective division. */
static bool
newport_run(struct newport_frame *f, const struct quad_header *q,
            unsigned mode, bool flat, int x, int end, int y)
{
   const struct tgsi_interp_coef *c = q->coef;
   const struct tgsi_interp_coef *p = q->posCoef;
   bool perspective = mode == TGSI_INTERPOLATE_PERSPECTIVE ||
                      (mode == TGSI_INTERPOLATE_COLOR && !flat);
   if (perspective && p->dadx[3] != 0) {
      int first = newport_rgb444(q, x, y);
      int last = end == x + 1 ? first : newport_rgb444(q, end - 1, y);
      return newport_projective(f, q, x, end, y, first, last);
   }
   float w = perspective ? p->a0[3] + p->dady[3] * y : 1.0f;
   if (!(w > 0) || !isfinite(w))
      return false;
   struct newport_span run = {.x = x, .end = end, .y = y};
   for (unsigned k = 0; k < 3; k++) {
      float start = c->a0[k] + c->dadx[k] * x + c->dady[k] * y;
      /* Mesa rounds to a byte at store time. Include that half unit when
       * truncating the upper four bits on Newport. Restrict the DDA to
       * its representable range; Xorg verifies final quantization. */
      double value = ((double)start / w * 255.0 + 0.5) * 2048.0;
      double delta = (double)c->dadx[k] / w * 255.0 * 2048.0;
      if (!(value >= 0 && value <= 256 * 2048 &&
            delta >= -255 * 2048 && delta <= 255 * 2048))
         return false;
      run.rgb[k] = (int32_t)floor(value);
      run.dx[k] = (int32_t)lround(delta);
   }
   return newport_append(f, run);
}

static struct newport_frame *
newport_postdepth(struct softpipe_context *sp, bool color_shader, bool enabled,
                  struct quad_header *quads[], unsigned nr)
{
   struct pipe_surface *surf = sp->framebuffer.cbufs[0];
   if (!nr || !surf || !sp->framebuffer.nr_cbufs)
      return NULL;
   struct newport_frame *f = softpipe_resource(surf->texture)->newport;
   if (!f || !f->cleared || f->overflow || !sp->blend->rt[0].colormask)
      return NULL;
   if (!enabled || !sp->early_depth || sp->framebuffer.nr_cbufs != 1 ||
       sp->blend->logicop_enable || sp->blend->rt[0].blend_enable ||
       sp->blend->rt[0].colormask != 0xf || sp->active_statistics_queries ||
       (color_shader && !quads[0]->coef)) {
      f->state++;
      if (!sp->early_depth)
         f->late_depth++;
      f->skipped++;
      return NULL;
   }
   /* Complex shaders still run in Mesa. Collect their surviving output
    * immediately before the ordinary copy-to-color-buffer stage. */
   if (!color_shader) {
      f->other_shader++;
      return f;
   }
   unsigned mode = sp->fs_variant->info.input_interpolate[0];
   bool flat = sp->rasterizer->flatshade;
   bool perspective = mode == TGSI_INTERPOLATE_PERSPECTIVE ||
                      (mode == TGSI_INTERPOLATE_COLOR && !flat);
   if (perspective && !quads[0]->posCoef) {
      f->skipped++;
      return NULL;
   }
   if (perspective && quads[0]->posCoef->dadx[3] != 0)
      f->projective++;
   /* A setup batch covers two rows of one tile. Quads removed by early Z
    * leave coordinate gaps even when the remaining quad masks are full. */
   for (unsigned row = 0; row < 2; row++) {
      int first = -1, end = -1, y = quads[0]->input.y0 + row;
      for (unsigned i = 0; i < nr; i++) {
         const struct quad_header *q = quads[i];
         unsigned mask = (q->inout.mask >> (2 * row)) & 3;
         if (!mask)
            continue;
         int left = q->input.x0 + (mask == 2);
         int right = q->input.x0 + ((mask & 2) ? 2 : 1);
         if (q->input.y0 + (int)row != y || q->coef != quads[0]->coef ||
             left < 0 || right > (int)surf->width || y < 0 || y >= (int)surf->height) {
            f->skipped++;
            return NULL;
         }
         if (first < 0 || left != end) {
            if (first >= 0 && !newport_run(f, quads[0], mode, flat, first, end, y)) {
               f->skipped++;
               return NULL;
            }
            first = left;
         }
         end = right;
      }
      if (first >= 0 && !newport_run(f, quads[0], mode, flat, first, end, y)) {
         f->skipped++;
         return NULL;
      }
   }
   return NULL;
}

static void
newport_shaded(struct newport_frame *f, struct quad_header *quads[], unsigned nr)
{
   for (unsigned i = 0; i < nr; i++) {
      const struct quad_header *q = quads[i];
      for (unsigned lane = 0; lane < 4; lane++) {
         if (!(q->inout.mask & (1u << lane)))
            continue;
         int rgb = 0;
         for (unsigned k = 0; k < 3; k++)
            rgb = (rgb << 4) | (float_to_ubyte(q->output.color[0][k][lane]) >> 4);
         int x = q->input.x0 + (lane & 1);
         int y = q->input.y0 + (lane >> 1);
         if (!newport_solid(f, x, x + 1, y, rgb)) {
            f->skipped++;
            return;
         }
      }
   }
}
