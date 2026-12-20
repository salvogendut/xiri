/* Included by st_draw.c in the private IMPACT softpipe build.
 *
 * Only group adjacent, complete runs of the same kind. The restart
 * marker keeps strip winding local. Smooth, filled two-sided polygons
 * use the ordinary draw module's (j,j+1,0) triangle order. Only edge
 * flags differ and filled faces do not consume them. Leave split runs
 * and observable vertex counts on the ordinary path. */
#include "impact-limits.h"
#include "pipe/p_screen.h"
#include "util/u_debug.h"

static unsigned
impact_primitives(struct gl_context *ctx, struct st_context *st,
                  const struct _mesa_prim *p, unsigned count)
{
   const struct pipe_rasterizer_state *r = &st->state.rasterizer;
   struct pipe_screen *screen = st->pipe->screen;
   const bool strip = p->mode == GL_TRIANGLE_STRIP;
   if (count < 2 || ctx->RenderMode != GL_RENDER ||
       ctx->VertexProgram._VPMode != VP_MODE_FF ||
       ctx->VertexProgram.Enabled || ctx->FragmentProgram.Enabled ||
       (strip ? r->light_twoside : !r->light_twoside) ||
       r->flatshade || r->rasterizer_discard ||
       r->fill_front != PIPE_POLYGON_MODE_FILL ||
       r->fill_back != PIPE_POLYGON_MODE_FILL ||
       r->offset_tri || r->poly_stipple_enable ||
       ctx->TransformFeedback.CurrentObject->Active ||
       ctx->Query.CurrentOcclusionObject || ctx->Query.CondRenderQuery ||
       !debug_get_bool_option("XIRI_IMPACT", FALSE) ||
       strcmp(screen->get_name(screen), "softpipe"))
      return 0;
   for (unsigned j = 0; j < MESA_SHADER_STAGES; ++j)
      if (ctx->_Shader->CurrentProgram[j])
         return 0;
   for (unsigned j = 0; j < MAX_PIPELINE_STATISTICS; ++j)
      if (ctx->Query.pipeline_stats[j])
         return 0;
   for (unsigned j = 0; j < MAX_VERTEX_STREAMS; ++j)
      if (ctx->Query.PrimitivesGenerated[j] || ctx->Query.PrimitivesWritten[j])
         return 0;

   if (strip && debug_get_bool_option("SOFTPIPE_TRANSFORM_AUDIT", FALSE))
      return 0;

   uint16_t indices[IMPACT_STRIP_INDICES];
   unsigned n = 0, merged = 0, vertices = 0;
   if (p->start > INT_MAX - ARRAY_SIZE(indices))
      return 0;
   for (; merged < count; ++merged) {
      const struct _mesa_prim *q = p + merged;
      if (q->mode != p->mode || q->start != p->start + vertices ||
          q->count < 3 || !q->begin || !q->end || q->indexed ||
          q->is_indirect || q->basevertex || q->num_instances != 1 ||
          q->base_instance || q->draw_id)
         break;
      if (strip) {
         if (merged == IMPACT_STRIPS || q->count > IMPACT_STRIP_VERTICES - vertices)
            break;
         if (n)
            indices[n++] = UINT16_MAX;
         for (unsigned i = 0; i < q->count; ++i)
            indices[n++] = vertices + i;
      } else {
         /* A polygon of k vertices consumes 3*(k-2) indices, at least
          * k. The index budget therefore also bounds the vertex range. */
         if (q->count - 2 > (IMPACT_FACE_COUNT - n) / 3)
            break;
         for (unsigned i = 1; i < q->count - 1; ++i) {
            indices[n++] = vertices + i;
            indices[n++] = vertices + i + 1;
            indices[n++] = vertices;
         }
      }
      vertices += q->count;
   }
   if (merged < 2)
      return 0;

   /* Softpipe consumes user indices synchronously. */
   struct pipe_draw_info info = {0};
   info.index_size = sizeof(indices[0]);
   info.index.user = indices;
   info.has_user_indices = true;
   info.index_bias = p->start;
   info.max_index = vertices - 1;
   info.mode = strip ? PIPE_PRIM_TRIANGLE_STRIP : PIPE_PRIM_TRIANGLES;
   info.count = n;
   info.instance_count = 1;
   if (strip) {
      info.primitive_restart = true;
      info.restart_index = UINT16_MAX;
   }
   cso_draw_vbo(st->cso_context, &info);
   static bool reported;
   if (!strip && !reported && debug_get_bool_option("XIRI_IMPACT_TIMING", FALSE)) {
      fprintf(stderr, "IMPACT GLX polygon batch %u\n", merged);
      reported = true;
   }
   return merged;
}
