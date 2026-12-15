/* A temporary, lossless depth representation for a freshly cleared Z32
 * attachment. Each scanline is partitioned into runs. Each run names the
 * triangle that won the last LEQUAL test. Index zero denotes clear depth.
 * Any generic access drains the runs into the ordinary linear Z32 map.
 */
#ifndef XIRI_NEWPORT_VISIBILITY_H
#define XIRI_NEWPORT_VISIBILITY_H
#include "row-depth.h"
#include <math.h>
#include <string.h>

enum { ROW_SCALE = (1 << 24) };

enum { ROW_WIDTH = 1280, ROW_HEIGHT = 1024, ROW_PLANES = 8192, ROW_PIECES = 65535 };

struct row_z {
   float a, dx, dy;
   int32_t origin, step, down;
   unsigned guard;
   unsigned padding;  /* Keep the MIPS plane lookup a shift by five. */
};

struct row_piece {
   uint16_t limit, plane;
   struct row_piece *next, *prev;
};

struct row_hits {
   unsigned count;
   uint16_t ends[ROW_WIDTH + 2];
};

struct row_visibility {
   unsigned width, height, used, planes;
   struct row_hits hits;
   /* Each active row has a sentinel ending at zero. A null cursor means
    * untouched clear depth. Links point into this allocation, so it must
    * remain at a fixed address until the next reset. */
   struct row_piece head[ROW_HEIGHT];
   struct row_piece *cursor[ROW_HEIGHT];
   struct row_z z[ROW_PLANES];
   struct row_paint { uint32_t color; bool flat; } paint[ROW_PLANES];
   struct row_piece pieces[ROW_PIECES];
};

static inline void
row_reset(struct row_visibility *v, unsigned width, unsigned height)
{
   v->width = width;
   v->height = height;
   v->used = 0;
   v->planes = 0;
   memset(v->cursor, 0, height * sizeof(v->cursor[0]));
}

static inline unsigned
row_add_plane(struct row_visibility *v, float a, float dx, float dy)
{
   if (v->planes == ROW_PLANES - 1)
      return 0;
   /* The absolute error of an endpoint and any odd-lane evaluation
    * relative to the real plane is bounded by the sum of absolute
    * terms times gamma(6). Leave extra room for the interval comparison
    * and a full Z32 quantization step. Nonfinite bounds force scalar Z.
    */
   float mag = fabsf(a) + fabsf(dx) * (int)v->width + fabsf(dy) * (int)v->height;
   unsigned n = ++v->planes;
   struct row_z *z = &v->z[n];
   *z = (struct row_z){.a = a, .dx = dx, .dy = dy, .guard = ROW_SCALE};
   /* Bound the two slope truncations by their actual residuals scaled
    * to the size of the drawable. The extra four units include the
    * intercept, rounding the guard itself and converting to Z32.
    * Keep all signed intermediates, including differences, in int32_t.
    * An unbounded plane keeps zero fixed-point terms and a full-scale
    * guard. It cannot pass either endpoint test in row_order(). */
   if (mag < 0x1p29f / ROW_SCALE) {
      z->origin = (int32_t)(a * ROW_SCALE);
      z->step = (int32_t)(dx * ROW_SCALE);
      z->down = (int32_t)(dy * ROW_SCALE);
      float ex = fabsf(dx * ROW_SCALE - z->step) * (int)v->width;
      float ey = fabsf(dy * ROW_SCALE - z->down) * (int)v->height;
      z->guard = (unsigned)(mag * (0x1p-20f * ROW_SCALE) + ex + ey) + 4;
   }
   return n;
}

static inline uint32_t
row_z_sample(const struct row_z *z, unsigned x, unsigned y)
{
   float value = z->a + z->dx * (float)((int)x & ~1) + z->dy * (float)((int)y & ~1);
   if (x & 1)
      value += z->dx;
   if (y & 1)
      value += z->dy;
   return z32_from_float(value);
}

static inline void
row_hit(struct row_hits *hits, unsigned x, unsigned end)
{
   unsigned n = hits->count;
   if (!n || hits->ends[n - 1] != x)
      hits->ends[n++] = x;
   else
      --n;
   hits->ends[n++] = end;
   hits->count = n;
}

/* In [2^-9,1] the depth conversion is injective and preserves order.
 * Positive binary32 bit patterns in this interval have the same ordering
 * as Z32. Elsewhere two distinct floats can round to the same depth. */
static inline bool
row_lequal(float a, float b)
{
   union fi x = {.f = a}, y = {.f = b};
   if (x.ui - 0x3b000000u <= 0x04800000u && y.ui - 0x3b000000u <= 0x04800000u)
      return x.ui <= y.ui;
   return z32_from_float(a) <= z32_from_float(b);
}

/* Crossing, near-coplanar and clipped intervals use the original quad
 * rounding. Evaluate both lanes from a shared even sample. */
static __attribute__((noinline)) void
row_crossing(struct row_hits *hits, const struct row_z *a, const struct row_z *b,
             unsigned x, unsigned end, unsigned y)
{
   const float ay = a->dy * (int)(y & ~1u), by = b->dy * (int)(y & ~1u);
   const float ao = y & 1 ? a->dy : 0, bo = y & 1 ? b->dy : 0;
   for (unsigned i = x & ~1u; i < end; i += 2) {
      const float va = a->a + a->dx * (int)i + ay;
      const float vb = b->a + b->dx * (int)i + by;
      if (i >= x && row_lequal(va + ao, vb + bo))
         row_hit(hits, i, i+1);
      if (i + 1 < end && row_lequal(va + a->dx + ao, vb + b->dx + bo))
         row_hit(hits, i+1, i+2);
   }
}

/* 1 if all pass, -1 if all fail, 0 to compare individual samples. */
static inline int
row_order(const struct row_z *a, const struct row_z *b,
          unsigned x, unsigned end, unsigned y)
{
   /* Each plane and the difference of the two are affine along a row.
    * Only certify strict order at both endpoints inside the unit cube.
    * Given strict separation, only the lower plane can cross the near
    * limit first and only the upper plane can cross the far limit first. */
   unsigned length = end - x - 1;
   int al = a->origin + a->step * (int)x + a->down * (int)y;
   int bl = b->origin + b->step * (int)x + b->down * (int)y;
   int ar = al + a->step * (int)length, br = bl + b->step * (int)length;

   int ga = a->guard, gb = b->guard, err = ga + gb;
   if (al - bl < -err && ar - br < -err &&
       al >= ga && ar >= ga && bl < ROW_SCALE - gb && br < ROW_SCALE - gb)
      return 1;
   if (al - bl > err && ar - br > err &&
       bl >= gb && br >= gb && al < ROW_SCALE - ga && ar < ROW_SCALE - ga)
      return -1;
   return 0;
}

static __attribute__((noinline)) void
row_split(struct row_visibility *v, unsigned plane, const struct row_hits *hits,
          struct row_piece *before)
{
   /* Split at the two boundaries of each passing run. Fully covered old
    * pieces drop out of the list and the untouched suffix is shared. */
   for (unsigned i = 0; i < hits->count; i += 2) {
      unsigned first = hits->ends[i], last = hits->ends[i+1];
      while (first >= before->next->limit)
         before = before->next;
      struct row_piece *tail = before->next;
      if (first != before->limit) {
         struct row_piece *left = &v->pieces[++v->used];
         *left = (struct row_piece){first, tail->plane, tail, before};
         before->next = left;
         before = left;
      }
      while (last > tail->limit)
         tail = tail->next;
      if (last == tail->limit)
         tail = tail->next;
      struct row_piece *current = &v->pieces[++v->used];
      *current = (struct row_piece){last, plane, tail, before};
      if (tail)
         tail->prev = current;
      before->next = current;
      before = current;
   }
}

/* Collect the exact passing runs when a span changes depth order or
 * the endpoint test cannot certify it. No links have changed yet. */
static __attribute__((noinline)) void
row_partition(struct row_visibility *v, unsigned plane, unsigned x,
              unsigned end, unsigned y, struct row_hits *hits,
              struct row_piece *before)
{
   hits->count = 0;
   unsigned pos = x;
   const struct row_z *a = &v->z[plane];
   struct row_piece *n = before->next;
   for (;;) {
      unsigned limit = n->limit < end ? n->limit : end;
      unsigned old = n->plane;
      int order = old && old != plane ? row_order(a, &v->z[old], pos, limit, y) : 1;
      if (order > 0) {
         row_hit(hits, pos, limit);
      } else if (!order) {
         row_crossing(hits, a, &v->z[old], pos, limit, y);
      }
      if (limit == end)
         break;
      pos = limit;
      n = n->next;
   }

   row_split(v, plane, hits, before);
}

/* Reserve space before changing the partition. At most ceil(width/2)
 * disjoint hits are possible and each splice needs at most two nodes.
 * On exhaustion the caller can resolve the buffer and resume normally.
 */
static inline __attribute__((always_inline)) bool
row_visible(struct row_visibility *v, unsigned plane, unsigned x,
            unsigned end, unsigned y, struct row_hits *hits)
{
   if (!plane || v->used + end - x + 3 >= ROW_PIECES)
      return false;
   struct row_piece *prev = v->cursor[y];
   if (!prev) {
      prev = &v->head[y];
      struct row_piece *first = &v->pieces[++v->used];
      *first = (struct row_piece){v->width, 0, NULL, prev};
      *prev = (struct row_piece){0, 0, first, NULL};
   }
   /* The last piece ending at or before x survives every splice. */
   while (x < prev->limit)
      prev = prev->prev;
   struct row_piece *n = prev->next;
   while (x >= n->limit) {
      prev = n;
      n = n->next;
   }
   v->cursor[y] = prev;
   const struct row_z *a = &v->z[plane];
   unsigned pos = x;
   /* A solid deferred face needs no hit list for a uniform pass/fail.
    * Track the order across adjacent pieces and splice just once. */
   int direction = 0;
   for (;;) {
      unsigned limit = n->limit < end ? n->limit : end;
      unsigned old = n->plane;
      int order = old && old != plane ? row_order(a, &v->z[old], pos, limit, y) : 1;
      if (!order || (direction && direction != order)) {
         row_partition(v, plane, x, end, y, hits ? hits : &v->hits, prev);
         return true;
      }
      direction = order;
      if (limit == end)
         break;
      pos = limit;
      n = n->next;
   }

   if (direction < 0) {
      if (hits)
         hits->count = 0;
      return true;
   }
   if (hits) {
      hits->count = 2;
      hits->ends[0] = x;
      hits->ends[1] = end;
   }

   /* A full pass already located both boundaries. Reuse an existing
    * node where possible. The old suffix must remain intact. */
   struct row_piece *first = prev->next, *tail = end < n->limit ? n : n->next;
   if (prev->limit != x && first == tail) {
      struct row_piece *left = &v->pieces[++v->used];
      *left = (struct row_piece){x, first->plane, first, prev};
      prev->next = left;
      prev = left;
   } else if (prev->limit != x) {
      first->limit = x;
      prev = first;
      first = first->next;
   }
   struct row_piece *current = first == tail ? &v->pieces[++v->used] : first;
   *current = (struct row_piece){end, plane, tail, prev};
   if (tail)
      tail->prev = current;
   prev->next = current;
   v->cursor[y] = current;
   return true;
}

static void
row_resolve(const struct row_visibility *v, uint32_t *dst, unsigned pitch)
{
   for (unsigned y = 0; y < v->height; ++y, dst += pitch) {
      unsigned x = 0;
      for (const struct row_piece *s = v->cursor[y] ? v->head[y].next : NULL; s; s = s->next) {
         unsigned end = s->limit;
         if (!s->plane) {
            memset(dst + x, 255, (end - x) * sizeof(*dst));
            x = end;
            continue;
         }
         const struct row_z *z = &v->z[s->plane];
         if (z->dx == 0) {
            uint32_t value = row_z_sample(z, x, y);
            for (; x < end; ++x)
               dst[x] = value;
         } else {
            for (; x < end; ++x)
               dst[x] = row_z_sample(z, x, y);
         }
      }
      if (!x)
         memset(dst, 255, v->width * sizeof(*dst));
   }
}
#endif
