/* Private v1 loader contract shared by the X server and Mesa. */
#ifndef XIRI_IMPACT_LOADER_H
#define XIRI_IMPACT_LOADER_H
#include "hq4io.h"
#include <GL/internal/dri_interface.h>

#define XIRI_IMPACT_LOADER "XiriImpactLoader"

struct impact_loader {
   __DRIextension base;
   /* The vertex data belongs to the drawable for the duration of this call.
    * A declined frame must go through the normal, clipped swrast swap. */
   int (*present)(void *, const struct hq4_frame *);
};
#endif
