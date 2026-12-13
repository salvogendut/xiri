#ifndef XIRI_NEWPORT_POSTDEPTH_DRI_H
#define XIRI_NEWPORT_POSTDEPTH_DRI_H
#include <GL/internal/dri_interface.h>
#include "postdepth.h"

#define XIRI_NEWPORT_SPANS "XiriNewportPostDepth"
struct newport_span_extension {
    __DRIextension base;
    /* The view belongs to this back attachment and is consumed during swap. */
    const struct newport_frame *(*frame)(__DRIdrawable *);
};
#endif
