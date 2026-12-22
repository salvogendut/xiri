/* Cache immutable display-list input only. Geometry, the lighting table
 * and the order in which the caller references them have separate
 * lifetimes. No storage is borrowed from the GL client after submission. */
#define IMPACT_LIST_KEYS 256
#define IMPACT_BLOCK 48

#include "impact-bounds.h"

struct impact_mesh {
   unsigned serial, texture, first, box, next;
   float params[7][4];
};

struct impact_lists {
   bool full, reused;
   unsigned previous;
   unsigned meshes, boxes, submitted, textured;
   unsigned bucket[IMPACT_LIST_KEYS];
   struct impact_mesh mesh[IMPACT_LIST_KEYS];
   struct impact_box box[HQ4_LIST_RUNS];
   struct hq4_list_run run[HQ4_LIST_RUNS];
   struct hq4_object_vertex saved[3 * HQ4_LIST_TRIANGLES];
   struct hq4_mapped_vertex mapped[3 * HQ4_LIST_TEXTRIANGLES];
};
