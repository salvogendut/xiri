/* Shortcuts for adjacent, fully validated fixed-function spans. The two
 * immutable Mesa programs identify the exact shaders. Hold references
 * for the entry's lifetime so an allocator cannot recycle either address.
 * Draws still load current parameters and submit current buffer contents.
 * Other state changes, or a new batch, require a fresh validation. */
#include "program/program.h"
#include "state_tracker/st_texture.h"
#define IMPACT_PLANS 64

struct impact_plan {
   struct gl_program *vp, *fp;
   struct pipe_rasterizer_state raster;
   unsigned stride, texture, stamp;
   struct impact_saved saved;
};

struct impact_plans {
   bool ready;
   unsigned next;
   struct impact_plan plan[IMPACT_PLANS];
};

void
st_impact_destroy(struct st_context *st)
{
   if (st->plans) {
      for (unsigned i = 0; i < IMPACT_PLANS; i++) {
         struct impact_plan *p = st->plans->plan + i;
         _mesa_reference_program(st->ctx, &p->vp, NULL);
         _mesa_reference_program(st->ctx, &p->fp, NULL);
      }
      free(st->plans);
      st->plans = NULL;
   }
}

static bool
impact_binding(struct st_context *st, struct impact_binding *bind)
{
   struct gl_context *ctx = st->ctx;
   struct gl_program *vp = ctx->VertexProgram._Current;
   struct gl_program *fp = ctx->FragmentProgram._Current;
   if (!vp || !fp || vp != ctx->VertexProgram._TnlProgram ||
       fp != ctx->FragmentProgram._TexEnvProgram ||
       st->vertdata_edgeflags || st->edgeflag_culls_prims ||
       ctx->Polygon.FrontMode != GL_FILL || ctx->Polygon.BackMode != GL_FILL ||
       ctx->Texture._MaxEnabledTexImageUnit > 0 ||
       ctx->Multisample.SampleShading || ctx->Transform.ClipPlanesEnabled ||
       ctx->DrawBuffer->Visual.samples > 1 || st->clamp_vert_color_in_shader ||
       st->clamp_frag_color_in_shader)
      return false;
   struct gl_texture_object *tex = ctx->Texture.Unit[0]._Current;
   if (tex) {
      if (ctx->Texture.Unit[0].Sampler || tex->Target != GL_TEXTURE_2D ||
          !tex->Name || !st_texture_object(tex)->pt)
         return false;
      /* The sampler lives on this object. Parameter changes bump the
       * shared texture stamp. Softpipe also checks the image serial
       * before accepting any draw, including after delete/re-create. */
      bind->image = st_texture_object(tex)->pt;
      bind->name = tex->Name;
      bind->stamp = ctx->TextureStateTimestamp;
   }
   return true;
}

static struct impact_plan *
impact_find(struct st_context *st, unsigned stride, const struct impact_binding *bind,
            const struct pipe_rasterizer_state *raster)
{
   struct gl_context *ctx = st->ctx;
   if (!st->plans)
      return NULL;
   for (unsigned i = 0; i < IMPACT_PLANS; i++) {
      struct impact_plan *p = st->plans->plan + i;
      if (!p->vp)
         break;
      if (p->vp == ctx->VertexProgram._Current &&
          p->fp == ctx->FragmentProgram._Current &&
          p->stride == stride && p->texture == bind->name &&
          p->stamp == bind->stamp && !memcmp(raster, &p->raster, sizeof(*raster)))
         return p;
   }
   return NULL;
}

static void
impact_remember(struct st_context *st, const struct impact_span *span,
                const struct impact_binding *bind)
{
   if (!st->plans) {
      st->plans = calloc(1, sizeof(*st->plans));
      if (!st->plans)
         return;
   }
   struct impact_plan *p =
      impact_find(st, span->stride, bind, &st->state.rasterizer);
   if (!p) {
      p = st->plans->plan + st->plans->next++ % IMPACT_PLANS;
      _mesa_reference_program(st->ctx, &p->vp, st->ctx->VertexProgram._Current);
      _mesa_reference_program(st->ctx, &p->fp, st->ctx->FragmentProgram._Current);
      p->raster = st->state.rasterizer;
      p->stride = span->stride;
      p->texture = bind->name;
      p->stamp = bind->stamp;
   }
   p->saved = bind->saved;
   st->plans->ready = true;
}

static bool
impact_submit(struct st_context *st, const struct impact_span *span,
              struct impact_binding *bind)
{
   struct gl_program *vp = st->ctx->VertexProgram._Current;
   struct gl_program_parameter_list *params = vp ? vp->Parameters : NULL;
   if (!params || !params->NumParameters)
      return false;
   struct pipe_resource *res = st_buffer_object(span->bo)->buffer;
   if (!res || span->offset > res->width0 ||
       span->count > (res->width0 - span->offset) / (span->stride * sizeof(float)))
      return false;
   if (params->StateFlags)
      _mesa_load_state_parameters(st->ctx, params);
   return sp_impact_span(st->pipe, span, res,
                         (const float (*)[4])params->ParameterValues,
                         params->NumParameterValues / 4, bind);
}

void
st_impact_reset(struct st_context *st)
{
   if (st->plans)
      st->plans->ready = false;
}

bool
st_impact_try(struct st_context *st, const struct impact_span *span)
{
   struct impact_binding bind = { .replay = true };
   if (!st->plans || !st->plans->ready || !impact_binding(st, &bind))
      return false;
   struct pipe_rasterizer_state raster;
   st_impact_rasterizer(st, &raster);
   struct impact_plan *p = impact_find(st, span->stride, &bind, &raster);
   if (!p)
      return false;
   bind.saved = p->saved;
   return impact_submit(st, span, &bind);
}
