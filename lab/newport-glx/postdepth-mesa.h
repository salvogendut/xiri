/* Included by sp_quad_fs.c in the experimental sgimips build only. */
#include "sp_texture.h"
#include "postdepth.h"
#include <math.h>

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
   f->runs++;
   /* Across adjacent softpipe tiles, extend the last command on this row
    * only when REX3 would produce exactly the same fixed-point colors. */
   unsigned slot = y & 1;
   if (f->recent[slot]) {
      struct newport_span *last = &f->spans[f->recent[slot] - 1];
      bool joins = last->y == y && last->end == x;
      for (unsigned k = 0; joins && k < 3; k++)
         joins = last->dx[k] == run.dx[k] &&
                 last->rgb[k] + (int64_t)(x - last->x) * last->dx[k] == run.rgb[k];
      if (joins) {
         last->end = end;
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

static void
newport_postdepth(struct softpipe_context *sp, bool color_shader,
                  struct quad_header *quads[], unsigned nr)
{
   struct pipe_surface *surf = sp->framebuffer.cbufs[0];
   if (!nr || !surf || !sp->framebuffer.nr_cbufs)
      return;
   struct newport_frame *f = softpipe_resource(surf->texture)->newport;
   if (!f || !f->cleared || f->overflow || !sp->blend->rt[0].colormask)
      return;
   if (!color_shader || !sp->early_depth || sp->framebuffer.nr_cbufs != 1 ||
       sp->blend->logicop_enable || sp->blend->rt[0].blend_enable ||
       sp->blend->rt[0].colormask != 0xf || sp->active_statistics_queries ||
       !quads[0]->coef) {
      f->state++;
      f->skipped++;
      return;
   }
   unsigned mode = sp->fs_variant->info.input_interpolate[0];
   bool flat = sp->rasterizer->flatshade;
   bool perspective = mode == TGSI_INTERPOLATE_PERSPECTIVE ||
                      (mode == TGSI_INTERPOLATE_COLOR && !flat);
   if (perspective && (!quads[0]->posCoef || quads[0]->posCoef->dadx[3] != 0)) {
      f->nonaffine++;
      f->skipped++;
      return;
   }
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
            return;
         }
         if (first < 0 || left != end) {
            if (first >= 0 && !newport_run(f, quads[0], mode, flat, first, end, y)) {
               f->skipped++;
               return;
            }
            first = left;
         }
         end = right;
      }
      if (first >= 0 && !newport_run(f, quads[0], mode, flat, first, end, y)) {
         f->skipped++;
         return;
      }
   }
}
