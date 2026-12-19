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
 * Only accept tightly packed, aligned XYZ or XYZ+normal float streams. */
static const float *
batch_input(struct draw_context *draw, unsigned start, unsigned count, unsigned slots)
{
   if (draw->pt.nr_vertex_buffers != 1 || draw->pt.nr_vertex_elements != slots)
      return NULL;
   for (unsigned i = 0; i < slots; ++i) {
      const struct pipe_vertex_element *e = &draw->pt.vertex_element[i];
      if (e->vertex_buffer_index || e->instance_divisor || e->src_offset != 12*i ||
          e->src_format != PIPE_FORMAT_R32G32B32_FLOAT)
         return NULL;
   }
   const struct pipe_vertex_buffer *b = &draw->pt.vertex_buffer[0];
   const struct draw_vertex_buffer *v = &draw->pt.user.vbuffer[0];
   if (!v->map || b->stride != slots * 12)
      return NULL;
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
   /* The direct emitter handles only XYZ or XYZ plus a normal. The
    * two-light programs need the normal matrix and full vertex fetch. */
   if ((evs->kind != TRANSFORM_POSITION && evs->kind != TRANSFORM_LIT) ||
       evs->machine->Tokens != vs->state.tokens || !constants ||
       draw->pt.user.vs_constants_size[0] <
          transform_constants(evs->kind) * 4 * sizeof(float))
      return false;
   const unsigned slots = evs->kind == TRANSFORM_LIT ? 2 : 1;
   const unsigned stride = 16 * slots;
   const float *input = batch_input(draw, start, count, slots);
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
   bool complete = true;
   const float *last = NULL;
   float lit[4];
   for (unsigned i = 0; i < count; ++i, input += slots * 3) {
      float *p = out[i * slots];
      for (unsigned k = 0; k < 4; ++k) {
         float t = input[0] * constants[0][k];
         t = input[1] * constants[1][k] + t;
         t = input[2] * constants[2][k] + t;
         p[k] = constants[3][k] + t;
      }
      if (slots == 2) {
         const float *n = input + 3;
         if (!last || memcmp(last, n, 12)) {
            transform_light(n, constants + 4, 1, draw->rasterizer->clamp_vertex_color, lit);
            last = n;
         }
         memcpy(out[i * slots + 1], lit, sizeof(lit));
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
         evs->expected = MALLOC(4096 * 32);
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
