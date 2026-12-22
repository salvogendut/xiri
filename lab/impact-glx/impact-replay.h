static float calc_det(const float (*)[4], const float (*)[4], const float (*)[4]);

/* A list can be read, clipped, or followed by an unsupported draw long
 * after the application has changed objects and GL state. Fold it into
 * the ordinary software image at the same insertion point as the GE. */
static void
impact_replay(struct impact_batch *b, const struct hq4_list_run *r)
{
   const float (*c)[4] = b->objects->shader[r->light - 1];
   const struct hq4_frame *f = &b->draw.scene.frame;
   const bool mapped = r->texture != 0;
   const bool cull = !(r->flags & (HQ4_LIST_OPEN | HQ4_LIST_TWO_SIDE));
   const bool both = r->flags & HQ4_LIST_TWO_SIDE, ccw = r->flags & HQ4_LIST_CCW;
   struct setup_context s;
   const struct hq4_material opaque = { .texture = r->texture };

   for (unsigned i = 0; i < r->count; ++i) {
      const unsigned first = 3 * (r->first + i);
      const struct hq4_object_vertex *v[3];
      float pos[3][4];
      for (unsigned k = 0; k < 3; ++k) {
         v[k] = mapped ? &b->lists->mapped[first + k].v :
                         b->lists->saved + first + k;
         impact_reproject(c, v[k]->xyz, f, pos[k]);
      }
      const float det = calc_det(pos, pos + 1, pos + 2);
      if ((cull && (det < 0) != ccw) ||
          !setup_sort_positions(&s, pos, pos + 1, pos + 2))
         continue;
      const uint32_t flip = both && (ccw ? det > 0 : det < 0) ? 0x80000000u : 0;
      const float (*sorted[3])[4] = {s.vmin, s.vmid, s.vmax};
      struct impact_pending saved;
      saved.tri.oneoverarea = s.oneoverarea;
      saved.tri.uniform = false;
      for (unsigned k = 0; k < 3; ++k) {
         const unsigned index = sorted[k] - pos;
         const struct hq4_object_vertex *p = v[index];
         if (mapped) {
            const uint32_t *stq = b->lists->mapped[first + index].stq;
            float vals[3];
            memcpy(vals, stq, sizeof(vals));
            ASSIGN_4V(saved.tri.v[k][2], vals[0], vals[1], 0, vals[2]);
         }
         uint32_t normal[3];
         for (unsigned j = 0; j < 3; ++j)
            normal[j] = p->normal[j] ^ flip;
         COPY_4V(saved.tri.v[k][0], *sorted[k]);
         impact_relight(c, p->xyz, normal, saved.tri.v[k]);
      }
      struct impact_primitive tri;
      impact_planes(&saved, mapped, &tri);
      struct edge major = tri.major;
      impact_half(b, &tri, &opaque, &major, &tri.bottom);
      impact_half(b, &tri, &opaque, &major, &tri.top);
   }
}
