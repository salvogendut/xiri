/* Private v2 loader contract shared by the X server and Mesa. */
#ifndef XIRI_IMPACT_LOADER_H
#define XIRI_IMPACT_LOADER_H
#include "hq4io.h"
#include <GL/internal/dri_interface.h>

#define XIRI_IMPACT_LOADER "XiriImpactLoader"

struct impact_loader {
   __DRIextension base;
   /* A version 2 frame heads a struct hq4_material_frame, version 3 a
    * struct hq4_scene. Both start with the version 1 frame layout.
    * All arrays belong to the drawable for the duration of this call.
    * A declined frame must go through the normal, clipped swrast swap. */
   int (*present)(void *, const struct hq4_frame *);
};

/* Native GLX Render triples, validated by the X server. Each input points
 * to its own payload in a run of (texcoord, normal, position) vertices.
 * The order of the first two commands can vary between runs. Return the
 * number of whole vertices consumed, or zero to use ordinary dispatch. */
#define XIRI_IMPACT_STREAM "XiriImpactStream"
#define IMPACT_VERTEX_WORDS 11  /* three headers and eight floats */

struct impact_stream {
    __DRIextension base;
    unsigned (*submit)(void *dispatch, const uint32_t *texcoord,
                       const uint32_t *normal, const uint32_t *position,
                       unsigned count);
};
#endif
