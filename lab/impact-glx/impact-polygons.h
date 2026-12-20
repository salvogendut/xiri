/* Included by st_draw.c in the private IMPACT softpipe build.
 *
 * Display lists can store many independent polygons in a single draw.
 * For smooth, filled, two-sided lighting, the draw module decomposes each
 * into triangles before clipping and face selection. Match its (j,j+1,0)
 * order, including winding. Only the edge flags differ and filled faces
 * do not consume them. Leave split polygons and observable vertex counts
 * on the ordinary path. */
#include "pipe/p_screen.h"
#include "util/u_debug.h"

static unsigned
impact_polygons(struct gl_context *ctx, struct st_context *st,
                const struct _mesa_prim *p, unsigned count)
{
   const struct pipe_rasterizer_state *r = &st->state.rasterizer;
   struct pipe_screen *screen = st->pipe->screen;
   if (count < 2 || ctx->RenderMode != GL_RENDER ||
       ctx->VertexProgram._VPMode != VP_MODE_FF ||
       ctx->VertexProgram.Enabled || ctx->FragmentProgram.Enabled ||
       !r->light_twoside || r->flatshade || r->rasterizer_discard ||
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

   /* A polygon of k vertices consumes 3*(k-2) indices, at least k.
    * The fixed index budget therefore also bounds the vertex range. */
   uint16_t indices[768];
   unsigned n = 0, polys = 0, end = p->start;
   if (end > INT_MAX - ARRAY_SIZE(indices))
      return 0;
   while (polys < count) {
      const struct _mesa_prim *q = p + polys;
      if (q->mode != GL_POLYGON || q->start != end || q->count < 3 ||
          !q->begin || !q->end || q->indexed || q->is_indirect ||
          q->basevertex || q->num_instances != 1 || q->base_instance ||
          q->draw_id || q->count - 2 > (ARRAY_SIZE(indices) - n) / 3)
         break;
      unsigned first = end - p->start;
      for (unsigned i = 1; i < q->count - 1; ++i) {
         indices[n++] = first + i;
         indices[n++] = first + i + 1;
         indices[n++] = first;
      }
      ++polys;
      end += q->count;
   }
   if (polys < 2)
      return 0;

   /* Softpipe consumes user indices synchronously. */
   struct pipe_draw_info info = {0};
   info.index_size = sizeof(indices[0]);
   info.index.user = indices;
   info.has_user_indices = true;
   info.index_bias = p->start;
   info.max_index = end - p->start - 1;
   info.mode = PIPE_PRIM_TRIANGLES;
   info.count = n;
   info.instance_count = 1;
   cso_draw_vbo(st->cso_context, &info);
   static bool reported;
   if (!reported && debug_get_bool_option("XIRI_IMPACT_TIMING", FALSE)) {
      fprintf(stderr, "IMPACT GLX polygon batch %u\n", polys);
      reported = true;
   }
   return polys;
}
