/* The private state tracker builds 16-bit restart and triangle lists
 * within these limits. The draw module checks them independently. */
#ifndef XIRI_IMPACT_LIMITS_H
#define XIRI_IMPACT_LIMITS_H

#include <stdint.h>

#define IMPACT_FACE_COUNT 768
#define IMPACT_STRIPS 128
#define IMPACT_STRIP_VERTICES 2048
#define IMPACT_STRIP_INDICES (IMPACT_STRIP_VERTICES + IMPACT_STRIPS - 1)

/* Only a complete, increasing run of 16-bit restart indices can use a
 * single fetch. Split it back into separate draws after transformation.
 * Clipping or a malformed range leaves the ordinary restart walker in
 * charge of the entire draw. */
static inline unsigned
impact_strip_lengths(const uint16_t *idx, unsigned count, unsigned max_index,
                     uint16_t *lengths, unsigned *runs)
{
   if (!idx || ((uintptr_t)idx & 1) || count > IMPACT_STRIP_INDICES ||
       max_index >= IMPACT_STRIP_VERTICES)
      return 0;
   unsigned n = 0;
   unsigned total = 0, first = 0;
   for (unsigned i = 0; i <= count; ++i) {
      if (i == count || idx[i] == UINT16_MAX) {
         if (total - first < 3 || n == IMPACT_STRIPS)
            return 0;
         lengths[n++] = total - first;
         first = total;
      } else if (idx[i] != total++) {
         return 0;
      }
   }
   if (total != max_index + 1)
      return 0;
   *runs = n;
   return total;
}

#endif
