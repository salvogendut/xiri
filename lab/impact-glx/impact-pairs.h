/* The draw module has verified the TGSI program, vertex layout,
 * strip indexing and shader constants. Keep live object coordinates
 * for the GE and a snapshot for a subsequent software resolution. */
bool
sp_impact_pairs(struct setup_context *s, struct hq4_lighting *l,
                const float (*c)[4], const float *base, unsigned p, unsigned n,
                unsigned t, const uint16_t *lengths, unsigned runs, unsigned total)
{
   struct softpipe_context *sp = s->softpipe;
   const struct pipe_framebuffer_state *fb = &sp->framebuffer;
   const struct pipe_viewport_state *vp = sp->viewports;
   const struct pipe_rasterizer_state *rs = sp->rasterizer;
   if (!fb->nr_cbufs || !fb->cbufs[0] || !fb->cbufs[0]->texture ||
       !(softpipe_resource(fb->cbufs[0]->texture)->impact_lists & HQ4_CAP_STRIPS) ||
       sp->no_rast || !rs || !sp->depth_stencil || !sp->blend ||
       !impact_same_product(c, l) ||
       rs->rasterizer_discard || rs->flatshade || rs->flatshade_first ||
       rs->fill_front != PIPE_POLYGON_MODE_FILL ||
       rs->fill_back != PIPE_POLYGON_MODE_FILL ||
       rs->poly_stipple_enable || rs->offset_tri ||
       rs->cull_face == PIPE_FACE_FRONT_AND_BACK || rs->light_twoside ||
       !rs->clamp_vertex_color || sp->vertex_info.size != 12 ||
       sp->setup_info.attrib[0].interp != SP_INTERP_PERSPECTIVE ||
       sp->setup_info.attrib[0].src_index != 1 ||
       vp->scale[0] != fb->width * 0.5f || vp->scale[1] != fb->height * -0.5f ||
       vp->translate[0] != fb->width * 0.5f || vp->translate[1] != fb->height * 0.5f ||
       vp->scale[2] != 0.5f || vp->translate[2] != 0.5f)
      return false;
   const float *uniform = NULL;
   int coord = -1;
   struct impact_batch *b = impact_begin(s, &uniform, &coord, 0);
   if (!b || uniform || coord < 0 || sp->setup_info.attrib[coord].src_index != 2 ||
       !impact_reserve(b, 1) || b->record.compiled == UINT64_MAX ||
       (b->record.nruns && !b->strips) || b->draw.count >= HQ4_MAX_LIGHTING ||
       runs > HQ4_LIST_RUNS - b->record.nruns)
      return false;
   if (!impact_have_objects(b) || !impact_have_lists(b))
      return false;
   struct impact_lists *cache = b->lists;
   if (!b->record.nruns) {
      b->record.triangles = b->record.textured = 0;
      cache->meshes = cache->boxes = 0;
      memset(cache->bucket, 0, sizeof(cache->bucket));
      b->record.compiled = 0;
      b->strips = true;
   }
   /* Wire storage is in complete triples. Run indices are in vertices. */
   unsigned first = b->record.textured * 3;
   if (total > HQ4_STRIP_VERTICES - first)
      return false;
   unsigned light = b->draw.count;
   const size_t size = 21 * sizeof(*c);
   /* Adjacent chunks can use the same material. */
   if (light && b->record.nruns && b->lists->run[b->record.nruns - 1].light == light &&
       !memcmp(b->objects->shader[light - 1], c, size) &&
       !memcmp(&b->objects->state[light - 1], l, sizeof(*l)))
      --light;
   const bool reverse = rs->front_ccw ^ (rs->cull_face == PIPE_FACE_FRONT);
   unsigned flags = reverse ? HQ4_LIST_CCW : 0;
   if (!rs->cull_face)
      flags |= HQ4_LIST_OPEN;
   if (sp->blend->rt[0].blend_enable)
      flags |= HQ4_STRIP_BLEND;
   if (!sp->depth_stencil->depth.writemask)
      flags |= HQ4_STRIP_KEEP_Z;
   struct hq4_list_run *r = cache->run + b->record.nruns;
   for (unsigned j = 0; j < runs; j++) {
      struct impact_box box;
      for (unsigned i = 0; i < lengths[j]; ++i, base += 8) {
         struct hq4_mapped_vertex *q = cache->mapped + first + i;
         for (unsigned k = 0; k < 8; ++k)
            if ((fui(base[k]) & 0x7fffffffu) > 0x47800000u)
               return false;
         memcpy(q->v.xyz, base + p, sizeof(q->v.xyz));
         memcpy(q->v.normal, base + n, sizeof(q->v.normal));
         memcpy(q->stq, base + t, 2 * sizeof(float));
         q->stq[2] = 0x3f800000u;
         for (unsigned k = 0; k < 3; ++k) {
            float x = base[p + k];
            if (!i)
               box.low[k] = box.high[k] = x;
            else {
               box.low[k] = MIN2(box.low[k], x);
               box.high[k] = MAX2(box.high[k], x);
            }
         }
      }
      r[j].before = b->draw.scene.frame.triangles;
      r[j].first = first;
      r[j].count = lengths[j] - 2;
      r[j].light = light + 1;
      r[j].flags = flags;
      r[j].texture = 1;   /* select the mapped bank for the clip test */
      if (!impact_bounds(&box, c, r + j, cache, first, lengths[j]))
         return false;
      first += lengths[j];
   }
   unsigned image = impact_snapshot(b, sp);
   if (!image)
      return false;
   for (unsigned j = 0; j < runs; ++j)
      r[j].texture = image;
   while (first % 3) {
      cache->mapped[first] = cache->mapped[first - 1];
      ++first;
   }
   b->record.textured = first / 3;
   b->objects->state[light] = *l;
   /* Other lighting programs use more constants. Define all bytes used
    * when comparing against an ordinary lit primitive later in this batch. */
   memcpy(b->objects->shader[light], c, size);
   memset(b->objects->shader[light] + 21, 0,
          sizeof(b->objects->shader[light]) - size);
   b->pair.alpha[light] = fui(c[8][3]);
   b->draw.count = light + 1;
   b->record.nruns += runs;
   if (!b->draw.scene.frame.triangles) {
      b->color->impact = b->depth->impact = b;
      softpipe_resource(fb->cbufs[0]->texture)->held_rows = b->color;
      softpipe_resource(fb->zsbuf->texture)->held_rows = b->depth;
   }
   return true;
}
