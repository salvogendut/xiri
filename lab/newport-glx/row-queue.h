/* Private command producer. Only Mesa writes this list, only the matching
 * Xorg server consumes it, and both retain a complete CPU color surface.
 */
#ifndef XIRI_NEWPORT_ROW_QUEUE_H
#define XIRI_NEWPORT_ROW_QUEUE_H
#include "postdepth.h"
#include <stdlib.h>

enum { NEWPORT_MAX_ROWS = 65536 };

static inline __attribute__((always_inline)) void
row_emit(struct newport_frame *f, unsigned x, unsigned end, unsigned y, uint32_t color)
{
   if (f->overflow || f->skipped)
      return;
   struct newport_row *last;
   unsigned slot = y & 1;
   uint32_t xy = (x << 16) | y;
   uint32_t right = ((end - 1) << 16) | y;
   if (f->recent[slot]) {
      last = &f->commands[f->recent[slot] - 1];
      unsigned previous = (last->last >> 16) + 1, start = last->xy >> 16;
      if (last->color == color && (last->xy & 65535) == y && previous <= x) {
         if (previous == x && last->pattern == UINT32_MAX) {
            last->last = right;
            return;
         }
         /* A ZPATTERN repeats after 32 pixels. Keep a longer span only
          * if all pixels pass. Clear a gap's bits MSB first. */
         if (end - start <= 32) {
            if (previous < x) {
               if (last->pattern == UINT32_MAX)
                  ++f->masked;
               last->pattern &= ~((UINT32_MAX >> (previous - start)) ^
                                  (UINT32_MAX >> (x - start)));
            }
            last->last = right;
            return;
         }
      }
   }
   if (f->queued == f->allocated) {
      unsigned n = f->allocated ? f->allocated * 2 : 256;
      void *p = n <= NEWPORT_MAX_ROWS ? realloc(f->commands, n * sizeof(*last)) : NULL;
      if (!p) {
         f->overflow = 1;
         return;
      }
      f->commands = p;
      f->allocated = n;
   }
   last = &f->commands[f->queued++];
   f->recent[slot] = f->queued;
   *last = (struct newport_row){xy, right, color, UINT32_MAX};
}
#endif
