/* Internal bridge for the IP30 softpipe driver. All positions, normals
 * and shader constants passed here are valid only until the call returns. */
#ifndef XIRI_IMPACT_OBJECT_H
#define XIRI_IMPACT_OBJECT_H

#include <stdbool.h>
#include <stdint.h>
#include "hq4io.h"

struct draw_stage;
struct pipe_context;
struct setup_context;
struct vbuf_render;

/* The positional shader uses 25 vec4 constants for a single face.
 * A two-sided shader with identical products can use that layout too. */
#define IMPACT_LIGHT_VECTORS 25

bool impact_vbuf_idle(struct draw_stage *);
bool impact_projection(struct pipe_context *, const float (*)[4],
                       const float (*)[4], uint32_t *);
struct setup_context *sp_impact_setup(struct vbuf_render *);
bool sp_impact_groups(struct setup_context *, const float (*)[4],
                      const uint16_t *, unsigned, unsigned);
bool sp_impact_objects(struct setup_context *, const struct hq4_lighting *,
                       const float (*)[4], const float *, unsigned,
                       const float (*)[4], unsigned, bool, const uint16_t *);
void impact_relight(const float (*)[4], const uint32_t *, const uint32_t *,
                    float (*)[4]);

#endif
