/* Private IP30 routines included by vertex-batch.h after the exact
 * Mesa fixed-function program matcher. */
#include "impact-limits.h"
#include "impact-mesh.h"

/* Use the draw pipeline's operand order. Reversing the subtraction
 * or testing a negated comparison can change almost-flat faces. */
static inline float
impact_det(const float *a, const float *b, const float *c)
{
   return (a[0] - c[0]) * (b[1] - c[1]) - (a[1] - c[1]) * (b[0] - c[0]);
}

/* One uncut, smooth lit face. Match the draw pipeline's cull and
 * two-side stages, including the zero determinant case. */
struct impact_face_vertex {
   float attrib[3][4];
};

static inline void
impact_face(float (*out)[4], const struct impact_face_vertex *a,
            const struct impact_face_vertex *b,
            const struct impact_face_vertex *c, bool ccw)
{
   const float *x = a->attrib[0], *y = b->attrib[0], *z = c->attrib[0];
   const float det = impact_det(x, y, z);
   unsigned color = (ccw ? det > 0 : det < 0) ? 2 : 1;
   COPY_4V(out[0], x);
   COPY_4V(out[1], a->attrib[color]);
   COPY_4V(out[2], y);
   COPY_4V(out[3], b->attrib[color]);
   COPY_4V(out[4], z);
   COPY_4V(out[5], c->attrib[color]);
}

static inline bool
impact_project(float *win, const float *pos, const float (*c)[4],
               const struct pipe_viewport_state *vp)
{
   point_mul(win, pos, c);
   const float w = win[3];
   if (!(w > 0x1p-120f && w < 0x1p120f && fabsf(win[0]) <= w &&
         fabsf(win[1]) <= w && fabsf(win[2]) <= w))
      return false;
   float inv = 1.0f / w;
   for (unsigned k = 0; k < 3; ++k)
      win[k] = win[k] * inv * vp->scale[k] + vp->translate[k];
   win[3] = inv;
   return true;
}

/* The exact two-light program and the packed eight-word layout have
 * already been checked. Process adjacent strips together, retaining each
 * corner's own ST even when a seam shares a normal and position. */
static bool
impact_two_light_strips(struct draw_context *draw, const float *base,
                        const float (*c)[4], float (*out)[4], unsigned count)
{
   const struct pipe_viewport_state *vp = &draw->viewports[0];
   const struct pipe_vertex_element *e = draw->pt.vertex_element;
   const unsigned p = e[0].src_offset / 4, n = e[1].src_offset / 4;
   const unsigned t = e[2].src_offset / 4;
   const boolean clamp = draw->rasterizer->clamp_vertex_color;
   uint16_t seen[1024] = {0};

   for (unsigned i = 0; i < count; ++i) {
      const float *v = base + i * 8;
      const float *normal = v + n;
      float (*q)[4] = out + i * 3;
      unsigned h = impact_hash3(normal) >> 22;
      unsigned j = seen[h];
      ASSIGN_4V(q[2], v[t], v[t + 1], 0.0f, 1.0f);
      if (j && impact_equal3(normal, base + (j - 1) * 8 + n)) {
         /* A fixed viewer and directional lights make the colour
          * independent of position. */
         COPY_4V(q[1], out[3 * (j - 1) + 1]);
         if (impact_equal3(v + p, base + (j - 1) * 8 + p)) {
            COPY_4V(q[0], out[3 * (j - 1)]);
            continue;
         }
      } else {
         transform_color(TRANSFORM_TWO_LIGHTS_TEX, normal, c, clamp, q[1]);
      }
      seen[h] = i + 1;
      float pos[4] = { v[p], v[p + 1], v[p + 2], 1.0f };
      if (!impact_project(q[0], pos, c, vp))
         return false;
   }
   return true;
}

/* Smooth quads use the (0,1,3),(1,2,3) diagonal. Indexed triangles
 * arrive in their final order. Only consume a complete batch. */
static bool
impact_faces(struct draw_context *draw, const float *base, const uint16_t *idx,
             float (*out)[4], const float (*c)[4], unsigned count,
             struct exec_vertex_shader *evs)
{
   const unsigned p = draw->pt.vertex_element[0].src_offset / 4;
   const unsigned n = draw->pt.vertex_element[1].src_offset / 4;
   const struct pipe_viewport_state *vp = &draw->viewports[0];
   const bool ccw = draw->rasterizer->front_ccw;
   const boolean clamp = draw->rasterizer->clamp_vertex_color;
   if (!evs->faces) {
      evs->faces = MALLOC(IMPACT_FACE_COUNT * sizeof(*evs->faces));
      if (!evs->faces)
         return false;
   }
   struct impact_face_vertex *v = evs->faces;
   uint16_t seen[256] = {0};
   const unsigned step = idx ? 3 : 4;
   for (unsigned i = 0; i < count; i += step) {
      const struct impact_face_vertex *face[4];
      for (unsigned j = 0; j < step; ++j) {
         const unsigned k = idx ? idx[i + j] : i+j;
         if (idx && k > draw->pt.user.max_index)
            return false;
         const float *record = base + k * 6;
         unsigned slot = impact_hash3(record + p) >> 24;
         unsigned prev = seen[slot];
         if (prev) {
            unsigned h = idx ? idx[prev - 1] : prev - 1;
            const float *stored = base + h * 6;
            if (h == k || (impact_equal3(record, stored) &&
                           impact_equal3(record + 3, stored + 3))) {
               face[j] = v + prev - 1;
               continue;
            }
         }
         struct impact_face_vertex *a = v + i + j;
         float pos[4] = { record[p], record[p + 1], record[p + 2], 1.0f };
         if (!impact_project(a->attrib[0], pos, c, vp))
            return false;
         point_colors(c, pos, record + n, true, clamp, a->attrib);
         face[j] = a;
         seen[slot] = i + j + 1;
      }
      impact_face(out, face[0], face[1], face[step - 1], ccw);
      out += 6;
      if (!idx) {
         impact_face(out, face[1], face[2], face[3], ccw);
         out += 6;
      }
   }
   return true;
}

/* A POSITION + COLOR program with one positional light. For packed
 * independent triangles, do the same winding test as softpipe before
 * computing any lighting. Each accepted face keeps its original order.
 * No vertices from a partially clipped chunk are submitted. */
static bool
impact_front(struct draw_context *draw, const float *base, float (*out)[4],
             const float (*c)[4], unsigned count, unsigned *emit)
{
   const struct pipe_viewport_state *vp = &draw->viewports[0];
   const struct pipe_rasterizer_state *rs = draw->rasterizer;
   const unsigned p = draw->pt.vertex_element[0].src_offset / 4;
   const unsigned n = draw->pt.vertex_element[1].src_offset / 4;
   const bool reverse = rs->front_ccw ^ (rs->cull_face == PIPE_FACE_FRONT);
   struct entry {
      const float *record;
      float (*value)[4];
   } seen[256] = {{0}};
   unsigned kept = 0;
   for (unsigned i = 0; i < count; i += 3, base += 18) {
      struct entry *miss[3];
      for (unsigned j = 0; j < 3; ++j) {
         const float *v = base + j * 6;
         struct entry *e = seen + (impact_hash3(v + p) >> 24);
         float (*a)[4] = out + j * 2;
         if (e->record && impact_equal3(v, e->record) &&
             impact_equal3(v + 3, e->record + 3)) {
            COPY_4V(a[0], e->value[0]);
            COPY_4V(a[1], e->value[1]);
            miss[j] = NULL;
            continue;
         }
         miss[j] = e;
         float pos[4] = {v[p], v[p + 1], v[p + 2], 1.0f};
         if (!impact_project(a[0], pos, c, vp))
            return false;
      }
      const float det = impact_det(out[0], out[2], out[4]);
      if ((det < 0) != reverse)
         continue;
      for (unsigned j = 0; j < 3; ++j) {
         if (!miss[j])
            continue;
         const float *v = base + j * 6;
         float pos[4] = {v[p], v[p + 1], v[p + 2], 1.0f};
         point_colors(c, pos, v + n, false, rs->clamp_vertex_color, out + j * 2);
         miss[j]->record = v;
         miss[j]->value = out + j * 2;
      }
      out += 6;
      kept += 3;
   }
   *emit = kept;
   return true;
}

/* Object-space batches retain projected positions for Mesa's winding
 * tests and the board's depth strips. The GE computes colour and XYZ.
 * The original constants are kept for exact software replay. */
#include "impact-object.h"

void
impact_relight(const float (*c)[4], const uint32_t *position,
               const uint32_t *normal, float (*v)[4])
{
   float pos[4] = {0, 0, 0, 1}, n[3];
   memcpy(pos, position, sizeof(n));
   memcpy(n, normal, sizeof(n));
   point_colors(c, pos, n, false, true, v);
}

/* Only the connectivity survives a change of view. A recycled address
 * can predict an old link, so validate the current position words first.
 * Never share a projected vertex or a normal across draws. */
bool
impact_project_mesh(struct impact_mesh *mesh, const float *position,
                    const float (*c)[4], const struct pipe_viewport_state *vp,
                    float (*out)[4], unsigned count, bool *reused)
{
   bool hit;
   const uint16_t *links = impact_links(mesh, position, count, &hit);
   bool shared = false;
   for (unsigned i = 0; i < count; ++i) {
      unsigned j = impact_previous(links, position, i);
      if (j) {
         COPY_4V(out[i], out[j - 1]);
         shared = true;
      } else {
         const float *v = position + i * 6;
         float pos[4] = {v[0], v[1], v[2], 1.0f};
         if (!impact_project(out[i], pos, c, vp))
            return false;
      }
   }
   *reused = hit && shared;
   return true;
}

static bool
impact_objects(struct draw_context *draw, const float *base,
               const float (*src)[4], float (*out)[4], unsigned count,
               bool both, const uint16_t *idx, unsigned fetch)
{
   const struct pipe_rasterizer_state *rs = draw->rasterizer;
   struct setup_context *s = sp_impact_setup(draw->render);
   struct hq4_lighting l;
   const unsigned p = draw->pt.vertex_element[0].src_offset / 4;
   const float (*c)[4] = src;
   float f[IMPACT_LIGHT_VECTORS][4];
   if (both) {
      /* Compare shininess, base colour and all three light products
       * on both faces before replacing the back material by -N. */
      if (src[7][0] != src[9][0] || memcmp(src[8], src[10], sizeof(*src)) ||
          memcmp(src + 14, src + 17, 3 * sizeof(*src)) ||
          memcmp(src + 27, src + 30, 3 * sizeof(*src)))
         return false;
      memcpy(f, src, 9 * sizeof(*src));
      memcpy(f + 9, src + 11, 6 * sizeof(*src));
      memcpy(f + 15, src + 20, 10 * sizeof(*src));
      c = f;
   }
   if (!s || !rs->clamp_vertex_color || c[8][3] != 1.0f ||
       c[9][3] != 0.0f || c[15][3] != 1.0f ||
       !impact_projection(draw->pipe, c, c + 16, l.projection))
      return false;
   memcpy(l.view, c + 16, sizeof(l.view));
   memcpy(l.emission, c[8], sizeof(l.emission));
   l.shininess = fui(c[7][0]);
   for (unsigned k = 0; k < 2; k++) {
      const unsigned j = k ? 22 : 12;
      struct hq4_light *light = &l.source[k];
      memcpy(light->position, c[k ? 15 : 9], sizeof(light->position));
      memcpy(light->ambient, c[j], sizeof(light->ambient));
      memcpy(light->diffuse, c[j + 1], sizeof(light->diffuse));
      memcpy(light->specular, c[j + 2], sizeof(light->specular));
   }
   if (idx)
      for (unsigned i = 0; i < count; ++i)
         if (idx[i] >= fetch)
            return false;
   bool reused = false;
   bool queued = sp_impact_objects(s, &l, c, base, p, out, fetch, count,
                                   both, idx, &reused);
   if (queued && reused && exec_vertex_shader(draw->vs.vertex_shader)->trace_batches) {
      static bool reported;
      if (!reported) {
         fprintf(stderr, "IMPACT GLX mesh reuse active\n");
         reported = true;
      }
   }
   return queued;
}
