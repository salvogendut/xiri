/* A compact path for non-indexed, entirely unclipped triangle batches.
 * Retain the application's vertex order. Anything outside the checked
 * layout passes through normal fetch, shader, clip and emit. */
#include "draw_vbuf.h"
#include "draw_vertex.h"
#include "draw_fs.h"
#include "pipe/p_context.h"
#include "pipe/p_screen.h"

/* Softpipe has growable storage. Its regular fetch/clip/emit path also
 * lets the primitive splitter send up to 4096 vertices to this renderer.
 * The two-light shaders also accept interleaved XYZ, normal and ST.
 * The order in the buffer can change between draws. Mesa can leave ST
 * in the source buffer when the current program only reads XYZ and N. */
static const float *
batch_input(struct draw_context *draw, unsigned start, unsigned count,
            enum transform_kind kind, unsigned slots)
{
   unsigned elements = draw->pt.nr_vertex_elements;
   const bool pair = kind == TRANSFORM_TWO_LIGHTS || kind == TRANSFORM_TWO_LIGHTS_TEX;
   if (draw->pt.nr_vertex_buffers != 1 ||
       (elements != slots && !(kind == TRANSFORM_TWO_LIGHTS && elements == 3)))
      return NULL;
   const struct pipe_vertex_buffer *b = &draw->pt.vertex_buffer[0];
   const struct draw_vertex_buffer *v = &draw->pt.user.vbuffer[0];
   if (!v->map || b->stride != (elements == 3 ? 32 : elements * 12))
      return NULL;
   unsigned used = 0;
   for (unsigned i = 0; i < elements; ++i) {
      const struct pipe_vertex_element *e = &draw->pt.vertex_element[i];
      unsigned bytes = i == 2 ? 8 : 12;
      if (e->vertex_buffer_index || e->instance_divisor || (e->src_offset & 3) ||
          (!pair && e->src_offset != 12*i) ||
          e->src_offset > b->stride - bytes ||
          e->src_format != (i == 2 ? PIPE_FORMAT_R32G32_FLOAT : PIPE_FORMAT_R32G32B32_FLOAT))
         return NULL;
      /* No overlaps or holes in the packed record. */
      unsigned words = (i == 2 ? 3u : 7u) << (e->src_offset / 4);
      if (used & words)
         return NULL;
      used |= words;
   }
   uint64_t offset = (uint64_t)b->buffer_offset + (uint64_t)b->stride * start;
   if (offset + count * b->stride > v->size)
      return NULL;
   const uint8_t *base = (const uint8_t *)v->map + (unsigned)offset;
   return (uintptr_t)base & 3 ? NULL : (const float *)base;
}

bool
draw_exec_batch(struct draw_context *draw, unsigned prim, unsigned start, unsigned count)
{
   struct draw_vertex_shader *vs = draw->vs.vertex_shader;
   if (!vs || vs->run_linear != vs_exec_run_linear)
      return false;
   struct exec_vertex_shader *evs = exec_vertex_shader(vs);
   struct vbuf_render *r = draw->render;
   if (!evs->batch || !r ||
       !count || count > 4096 || start > draw->pt.max_index ||
       count - 1 > draw->pt.max_index - start || draw->pt.frontend ||
       draw->pt.user.eltSize || draw->pt.user.elts ||
       draw->pt.middle.llvm || draw->gs.geometry_shader || draw->so.num_targets ||
       vs->state.stream_output.num_outputs || draw->collect_statistics ||
       draw->extra_shader_outputs.num || draw->bypass_viewport ||
       draw->clip_user || !draw->clip_xy || !draw->clip_z ||
       draw->rasterizer->clip_halfz || draw->vs.edgeflag_output ||
       draw->vs.position_output != 0 ||
       (draw->fs.fragment_shader && draw->fs.fragment_shader->info.uses_primid) ||
       (prim != PIPE_PRIM_TRIANGLES && prim != PIPE_PRIM_TRIANGLE_STRIP &&
        prim != PIPE_PRIM_TRIANGLE_FAN && prim != PIPE_PRIM_QUADS &&
        prim != PIPE_PRIM_QUAD_STRIP && prim != PIPE_PRIM_POLYGON))
      return false;
   if (evs->expected_count) {
      fprintf(stderr, "Vertex batch audit missed the normal emit path\n");
      evs->batch = false;
      evs->expected_count = 0;
      return false;
   }
   vs_exec_prepare(vs, draw);
   const float (*constants)[4] = draw->pt.user.vs_constants[0];
   if (evs->kind == TRANSFORM_NONE ||
       evs->machine->Tokens != vs->state.tokens || !constants ||
       draw->pt.user.vs_constants_size[0] <
          transform_constants(evs->kind) * 4 * sizeof(float))
      return false;
   const unsigned slots = evs->kind == TRANSFORM_POSITION ? 1 :
                          evs->kind == TRANSFORM_TWO_LIGHTS_TEX ? 3 : 2;
   const unsigned stride = 16 * slots;
   const float *input = batch_input(draw, start, count, evs->kind, slots);
   if (!input || !r->draw_arrays)
      return false;
   draw_do_flush(draw, DRAW_FLUSH_BACKEND);
   r->set_primitive(r, prim);
   const struct vertex_info *layout = r->get_vertex_info(r);
   if (layout->num_attribs != slots || layout->size * 4 != stride)
      return false;
   for (unsigned i = 0; i < slots; ++i)
      if (layout->attrib[i].emit != EMIT_4F || layout->attrib[i].src_index != i)
         return false;
   if (!r->allocate_vertices(r, stride, count))
      return false;
   float (*out)[4] = r->map_vertices(r);
   if (!out) {
      r->release_vertices(r);
      return false;
   }
   const struct pipe_viewport_state *vp = &draw->viewports[0];
   const struct pipe_vertex_element *e = draw->pt.vertex_element;
   const unsigned step = draw->pt.vertex_buffer[0].stride / sizeof(float);
   bool complete = true;
   const float *last = NULL;
   float lit[4];
   for (unsigned i = 0; i < count; ++i, input += step) {
      const float *pos = input + e[0].src_offset / sizeof(float);
      float *p = out[i * slots];
      for (unsigned k = 0; k < 4; ++k) {
         float t = pos[0] * constants[0][k];
         t = pos[1] * constants[1][k] + t;
         t = pos[2] * constants[2][k] + t;
         p[k] = constants[3][k] + t;
      }
      if (slots >= 2) {
         const float *n = input + e[1].src_offset / sizeof(float);
         if (!last || memcmp(last, n, 12)) {
            transform_color(evs->kind, n, constants, draw->rasterizer->clamp_vertex_color, lit);
            last = n;
         }
         memcpy(out[i * slots + 1], lit, sizeof(lit));
      }
      if (slots == 3) {
         /* Expand R32G32_FLOAT exactly as the regular vertex fetch does. */
         const float *st = input + e[2].src_offset / sizeof(float);
         float *tc = out[i * slots + 2];
         tc[0] = st[0];
         tc[1] = st[1];
         tc[2] = 0.0f;
         tc[3] = 1.0f;
      }
      float w = p[3];
      if (!(w > 0x1p-120f && w < 0x1p120f && fabsf(p[0]) <= w &&
            fabsf(p[1]) <= w && fabsf(p[2]) <= w)) {
         complete = false;
         break;
      }
      float inv = 1.0f / w;
      for (unsigned k = 0; k < 3; ++k)
         p[k] = p[k] * inv * vp->scale[k] + vp->translate[k];
      p[3] = inv;
   }
   if (complete && evs->audit) {
      /* Run the ordinary path as well. Compare the packed output after
       * TGSI, clipping, viewport conversion and format translation. */
      if (!evs->expected)
         evs->expected = MALLOC(4096 * 3 * sizeof(*out));
      if (evs->expected) {
         memcpy(evs->expected, out, count * stride);
         evs->expected_count = count;
         evs->expected_stride = stride;
      } else {
         fprintf(stderr, "Vertex batch audit allocation failed\n");
         evs->batch = false;
      }
      complete = false;
   }
   r->unmap_vertices(r, 0, count - 1);
   if (complete)
      r->draw_arrays(r, 0, count);
   r->release_vertices(r);
   return complete;
}

void
draw_exec_verify_batch(struct draw_context *draw, const void *data, unsigned count,
                       unsigned stride)
{
   struct draw_vertex_shader *vs = draw->vs.vertex_shader;
   if (!vs || vs->run_linear != vs_exec_run_linear)
      return;
   struct exec_vertex_shader *evs = exec_vertex_shader(vs);
   if (!evs->expected_count)
      return;
   if (evs->expected_count != count || evs->expected_stride != stride ||
       memcmp(evs->expected, data, count * stride)) {
      fprintf(stderr, "Vertex batch audit mismatch after %u batches\n", evs->checked_batches);
      evs->batch = false;
      evs->expected_count = 0;
      return;
   }
   evs->expected_count = 0;
   unsigned n = ++evs->checked_batches;
   if (!(n & (n - 1)))
      fprintf(stderr, "Vertex batch audit kind=%u batches=%u matched\n", evs->kind, n);
}
