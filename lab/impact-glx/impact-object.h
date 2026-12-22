/* Internal bridge for the IP30 softpipe driver. All positions, normals
 * and shader constants passed here are valid only until the call returns. */
#ifndef XIRI_IMPACT_OBJECT_H
#define XIRI_IMPACT_OBJECT_H

#include <stdbool.h>
#include <stdint.h>
#include <limits.h>
#include "util/u_atomic.h"
#include "hq4io.h"

/* Texture writes and saved vertex streams have separate sequences.
 * Never grant a recycled address its previous identity. Zero and
 * UINT_MAX are reserved for untracked and permanently disabled. */
static inline unsigned
impact_next_id(unsigned *last)
{
   unsigned old;
   do {
      old = p_atomic_read(last);
      if (old >= UINT_MAX - 1)
         return UINT_MAX;
   } while (p_atomic_cmpxchg(last, old, old + 1) != old);
   return old + 1;
}

struct pipe_context;
struct setup_context;
struct vbuf_render;

/* The positional shader uses 25 vec4 constants for a single face.
 * A two-sided shader with identical products can use that layout too. */
#define IMPACT_LIGHT_VECTORS 25

/* This span describes immutable GL vertices only. Materials, matrices,
 * samplers, lighting and all observable draw state remain dynamic. */
struct _mesa_prim;
struct draw_context;
struct gl_buffer_object;
struct gl_context;
struct pipe_resource;

struct impact_span {
   const struct _mesa_prim *prims;
   struct gl_buffer_object *bo;
   unsigned offset, stride, p, n, t;
   unsigned serial, start, count, triangles, nprims;
};

struct impact_prim {
   unsigned mode, first, triangles;
};

struct impact_saved {
   const struct point_variant *variant; /* static shader description */
   unsigned flags, image, filter;
};

struct impact_binding {
   struct impact_saved saved;
   struct pipe_resource *image;
   unsigned name, stamp;
   bool replay;
};

const struct impact_span *impact_active_span(struct gl_context *);
bool impact_next_prim(const struct impact_span *, unsigned, struct impact_prim *);
bool sp_impact_span(struct pipe_context *, const struct impact_span *,
                    struct pipe_resource *, const float (*)[4], unsigned,
                    struct impact_binding *);
bool draw_impact_span(struct draw_context *, const struct impact_span *,
                      const float *, const float (*)[4], unsigned,
                      struct impact_binding *);

struct impact_key {
   const struct impact_span *span;
   unsigned texture, params;
   struct impact_binding *bind;
};

bool impact_stq(const struct impact_key *, const float *, const float (*)[4],
                uint32_t *);
void impact_reproject(const float (*)[4], const uint32_t *,
                      const struct hq4_frame *, float *);
bool impact_pair_view(struct pipe_context *, const float (*)[4], struct hq4_lighting *);
bool sp_impact_pairs(struct setup_context *, struct hq4_lighting *, const float (*)[4],
                     const float *, unsigned, unsigned, unsigned,
                     const uint16_t *, unsigned, unsigned);
void impact_pair_color(const float (*)[4], const uint32_t *, float (*)[4]);
bool impact_projection(struct pipe_context *, const float (*)[4],
                       const float (*)[4], uint32_t *);
struct setup_context *sp_impact_setup(struct vbuf_render *);
bool sp_impact_groups(struct setup_context *, const float (*)[4],
                      const uint16_t *, unsigned, unsigned);
bool sp_impact_objects(struct setup_context *, const struct hq4_lighting *,
                       const float (*)[4], const float *, unsigned,
                       const float (*)[4], unsigned, bool, const uint16_t *,
                       const struct impact_key *);
void impact_relight(const float (*)[4], const uint32_t *, const uint32_t *,
                    float (*)[4]);

#endif
