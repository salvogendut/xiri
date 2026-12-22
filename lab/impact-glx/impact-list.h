/* The state tracker has verified one packed XYZ and normal buffer and
 * the complete Mesa shader. Expand the saved primitives once.
 * Retain original positions and normals for deferred CPU replay too. */
static const struct impact_mesh *
impact_compile(struct impact_batch *b, const struct impact_key *key,
               const float *base, unsigned triangles, const float (*c)[4])
{
   struct impact_lists *cache = b->lists;
   struct hq4_list_scene *rec = &b->record;
   const bool tex = key->texture != 0;
   unsigned *count = tex ? &rec->textured : &rec->triangles;
   unsigned limit = tex ? HQ4_LIST_TEXTRIANGLES : HQ4_LIST_TRIANGLES;
   const struct impact_span *span = key->span;
   const unsigned slot = span->serial % IMPACT_LIST_KEYS;
   if (key->params > ARRAY_SIZE(cache->mesh[0].params))
      return NULL;
   const unsigned bytes = key->params * sizeof(*c);
   const unsigned boxes = (triangles + IMPACT_BLOCK - 1) / IMPACT_BLOCK;
   /* The serial identifies immutable attributes, primitives and layout.
    * Only texture generation/matrix constants can alter saved STQ. */
   for (unsigned i = cache->bucket[slot]; i; ) {
      const struct impact_mesh *entry = cache->mesh + i - 1;
      if (entry->serial == span->serial && entry->texture == key->texture &&
          (!bytes || !memcmp(entry->params, c + IMPACT_LIGHT_VECTORS, bytes))) {
         if (i <= cache->previous)
            cache->reused = true;
         return entry;
      }
      i = entry->next;
   }

   if (triangles > limit || boxes > HQ4_LIST_RUNS)
      return NULL;
   if (cache->meshes == IMPACT_LIST_KEYS || boxes > HQ4_LIST_RUNS - cache->boxes ||
       triangles > limit - *count) {
      cache->full = true;
      return NULL;
   }
   struct impact_mesh *m = cache->mesh + cache->meshes;
   m->serial = span->serial;
   m->texture = key->texture;
   m->first = *count;
   if (bytes)
      memcpy(m->params, c + IMPACT_LIGHT_VECTORS, bytes);
   m->box = cache->boxes;
   unsigned vertex = 3 * m->first;
   struct impact_prim prim = {0};
   unsigned next = 0, local = 0;
   for (unsigned t = 0; t < triangles; ++t) {
      struct impact_box *box = cache->box + m->box + t / IMPACT_BLOCK;
      if (local == prim.triangles) {
         if (!impact_next_prim(key->span, next++, &prim))
            return NULL;
         local = 0;
      }
      const bool quad = prim.mode == PIPE_PRIM_QUADS;
      const unsigned j = prim.first + (quad ? (local / 2) * 4 + (local & 1) : 3 * local);
      for (unsigned k = 0; k < 3; ++k, ++vertex) {
         struct hq4_object_vertex *out = tex ? &cache->mapped[vertex].v :
                                                cache->saved + vertex;
         unsigned v = prim.mode == PIPE_PRIM_POLYGON ?
                      prim.first + (k == 2 ? 0 : local + k + 1) :
                      j + k + (quad && !(local & 1) && k == 2);
         const float *record = base + v * span->stride;
         const float *p = record + span->p, *n = record + span->n;
         if (tex && !impact_stq(key, record, c, cache->mapped[vertex].stq))
            return NULL;
         for (unsigned a = 0; a < 3; ++a) {
            if (!(fabsf(p[a]) <= 65536 && fabsf(n[a]) <= 65536))
               return NULL;
            out->xyz[a] = fui(p[a]);
            out->normal[a] = fui(n[a]);
            if (t % IMPACT_BLOCK == 0 && !k)
               box->low[a] = box->high[a] = p[a];
            else {
               box->low[a] = MIN2(box->low[a], p[a]);
               box->high[a] = MAX2(box->high[a], p[a]);
            }
         }
      }
      local++;
   }
   rec->compiled = 0;
   *count += triangles;
   cache->boxes += boxes;
   m->next = cache->bucket[slot];
   cache->bucket[slot] = ++cache->meshes;
   return m;
}

static bool
impact_bounds(const struct impact_box *box, const float (*c)[4],
              struct hq4_list_run *r, const struct impact_lists *cache,
              unsigned first, unsigned n)
{
   float ymin, ymax;
   if (impact_clip_box(box, c, &ymin, &ymax)) {
      r->low = fui(ymin);
      r->high = fui(ymax);
      return true;
   }
   /* A conservative box may overlap a clip plane without any of its
    * vertices crossing. Recheck the vertices and keep all strips. */
   for (unsigned i = 0; i < n; ++i) {
      float p[3], h[4];
      const struct hq4_object_vertex *v = r->texture ?
         &cache->mapped[first + i].v : cache->saved + first + i;
      memcpy(p, v->xyz, sizeof(p));
      for (unsigned j = 0; j < 4; ++j)
         h[j] = ((p[0] * c[0][j] + p[1] * c[1][j]) +
                 p[2] * c[2][j]) + c[3][j];
      if (!(h[3] > 0x1p-120f && h[3] < 0x1p120f &&
            fabsf(h[0]) <= h[3] && fabsf(h[1]) <= h[3] && fabsf(h[2]) <= h[3]))
         return false;
   }
   r->low = fui(-1.0f);
   r->high = fui(1.0f);
   return true;
}

static bool
impact_queue(struct impact_batch *b, const struct impact_key *key,
             const float *base, unsigned triangles, const float (*c)[4],
             unsigned light, unsigned flags, const struct softpipe_context *sp)
{
   struct hq4_list_scene *rec = &b->record;
   /* Older kernels and small DMA pools can still draw the v4 path. */
   if (b->strips || rec->compiled == UINT64_MAX)
      return false;
   if (!impact_have_lists(b))
      return false;
   struct impact_lists *cache = b->lists;
   if (triangles > HQ4_LIST_REPLAY - cache->submitted ||
       (key->texture && triangles > HQ4_LIST_TEXTRIANGLES - cache->textured))
      return false;
   const struct impact_mesh *m = impact_compile(b, key, base, triangles, c);
   if (!m)
      return false;
   unsigned next = rec->nruns;
   for (unsigned t = 0; t < triangles; t += IMPACT_BLOCK) {
      if (next >= HQ4_LIST_RUNS)
         return false;
      struct hq4_list_run *r = cache->run + next++;
      r->texture = key->texture;
      if (!impact_bounds(cache->box + m->box + t / IMPACT_BLOCK, c, r,
                         cache, 3 * (m->first + t),
                         3 * MIN2(triangles - t, IMPACT_BLOCK)))
         return false;
      r->before = b->draw.scene.frame.triangles;
      r->first = m->first + t;
      r->count = MIN2(triangles - t, IMPACT_BLOCK);
      r->light = light;
      r->flags = flags;
   }
   if (key->texture) {
      struct impact_binding *bind = key->bind;
      unsigned image;
      if (bind->replay) {
         assert(bind->image && bind->saved.image);
         image = impact_pixels(b, bind->image, bind->saved.filter);
      } else {
         image = impact_snapshot(b, sp);
         struct pipe_resource *used =
            sp->sampler_views[PIPE_SHADER_FRAGMENT][0]->texture;
         unsigned id = softpipe_resource(used)->impact_image;
         if (id && id != UINT_MAX && used == bind->image) {
            bind->saved.image = id;
            bind->saved.filter = impact_filter(sp);
         } else
            bind->saved.variant = NULL;
      }
      if (!image)
         return false;
      for (unsigned j = rec->nruns; j < next; ++j)
         cache->run[j].texture = image;
   }
   rec->nruns = next;
   cache->submitted += triangles;
   if (key->texture)
      cache->textured += triangles;
   return true;
}
