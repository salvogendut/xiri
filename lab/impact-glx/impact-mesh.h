/* Shared-position hints for the private IMPACT driver. Keep just the
 * connectivity of a batch. All projected coordinates belong to this draw. */
#ifndef XIRI_IMPACT_MESH_H
#define XIRI_IMPACT_MESH_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

static inline uint32_t
impact_hash3(const float *v)
{
   return (fui(v[0]) ^ (fui(v[1]) << 2) ^ (fui(v[2]) << 3)) * 0x9e3779b9u;
}

static inline bool
impact_equal3(const float *a, const float *b)
{
   return fui(a[0]) == fui(b[0]) && fui(a[1]) == fui(b[1]) &&
          fui(a[2]) == fui(b[2]);
}

/* The address only selects a prediction. A display list can be replaced
 * and dynamic buffers can change in place. Never dereference a saved
 * address or assume that a normal is shared at a position seam. */
struct impact_topology {
   uintptr_t address;
   unsigned count, offset;
};

struct impact_mesh {
   struct impact_topology table[128];
   unsigned used;
   uint16_t links[98304];
};

/* Each nonzero link points one past an EARLIER vertex in this batch.
 * The draw module limits a batch to 4096 vertices. The fixed pool bounds
 * storage across changes of model, including streaming vertex buffers. */
static inline const uint16_t *
impact_links(struct impact_mesh *mesh, const float *position, unsigned count,
             bool *reused)
{
   *reused = false;
   if (!mesh || !count || count > 4096)
      return NULL;
   uintptr_t address = (uintptr_t)position;
   unsigned slot = ((uint32_t)(address >> 2) * 0x9e3779b9u) >> 25;
   struct impact_topology *entry = mesh->table + slot;
   for (unsigned i = 0; i < 8; ++i) {
      struct impact_topology *e = mesh->table + ((slot + i) & 127);
      if (e->address == address && e->count == count) {
         *reused = true;
         return mesh->links + e->offset;
      }
      if (!e->count) {
         entry = e;
         break;
      }
   }

   if (mesh->used + count > sizeof(mesh->links) / sizeof(mesh->links[0])) {
      memset(mesh->table, 0, sizeof(mesh->table));
      mesh->used = 0;
      entry = mesh->table + slot;
   }
   entry->address = address;
   entry->count = count;
   entry->offset = mesh->used;
   uint16_t *links = mesh->links + mesh->used;
   mesh->used += count;

   uint16_t seen[1024] = {0};
   for (unsigned i = 0; i < count; ++i) {
      const float *v = position + 6 * i;
      unsigned h = impact_hash3(v) >> 22;
      unsigned j = seen[h];
      if (j && impact_equal3(v, position + 6 * (j - 1))) {
         links[i] = j;
      } else {
         seen[h] = i + 1;
         links[i] = 0;
      }
   }
   return links;
}

/* Only share a result after checking all three position words in the
 * current buffer. Normals and indices always come from the current draw. */
static inline unsigned
impact_previous(const uint16_t *links, const float *position, unsigned i)
{
   unsigned j = links ? links[i] : 0;
   return j && impact_equal3(position + i * 6, position + (j - 1) * 6) ? j : 0;
}

#endif
