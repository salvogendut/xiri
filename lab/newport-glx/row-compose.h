/* A whole-buffer clear and a one-to-one color/depth pair let us defer
 * solid color writes until the last visible fragment is known. Varying
 * colors are still shaded at draw time and stored in the linear buffer.
 * An ordinary read, tile operation or partial clear drains the pair.
 */
#ifndef XIRI_NEWPORT_ROW_COMPOSE_H
#define XIRI_NEWPORT_ROW_COMPOSE_H
#include "row-queue.h"

static inline void
row_fill(uint32_t *dst, unsigned x, unsigned end, uint32_t v)
{
   for (; x + 7 < end; x += 8) {
      dst[x] = dst[x+1] = dst[x+2] = dst[x+3] = v;
      dst[x+4] = dst[x+5] = dst[x+6] = dst[x+7] = v;
   }
   for (; x < end; ++x)
      dst[x] = v;
}

static void
row_compose(struct newport_frame *f, const struct row_visibility *v,
            uint32_t clear, uint32_t *dst, unsigned pitch, bool linear)
{
   const bool queue = f->fifo && !f->overflow && !f->skipped;
   /* Only the final, disjoint rows may omit a run matching the full
    * buffer clear. Keep alpha and depth even for these invisible runs. */
   const uint32_t background = clear & 0x00ffffffu;
   for (unsigned y = 0; y < v->height; ++y, dst += pitch) {
      unsigned x = 0;
      for (const struct row_piece *s = v->cursor[y] ? v->head[y].next : NULL; s; s = s->next) {
         unsigned end = s->limit;
         if (!s->plane) {
            if (linear)
               row_fill(dst, x, end, clear);
         } else if (v->paint[s->plane].flat) {
            uint32_t rgb = v->paint[s->plane].color;
            if (linear)
               row_fill(dst, x, end, rgb);
            if (queue && (rgb & 0x00ffffffu) != background)
               row_emit(f, x, end, y, rgb & 0x00ffffffu);
         } else if (queue) {
            /* The winning interpolated samples are already in dst. */
            while (x < end) {
               unsigned start = x;
               uint32_t rgb = dst[x++] & 0x00ffffffu;
               while (x < end && (dst[x] & 0x00ffffffu) == rgb)
                  ++x;
               if (rgb != background)
                  row_emit(f, start, x, y, rgb);
            }
         }
         x = end;
      }
      if (!x && linear)
         row_fill(dst, 0, v->width, clear);
   }
}
#endif
