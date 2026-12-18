/* Included by Mesa softpipe sp_setup.c after its edge and plane setup.
 * The GE gets only positions and RGB. Keep the existing softpipe edges,
 * depth plane and perspective coefficients until both attachments are
 * cleared, so a read, clipped swap or mixed draw can still use the CPU.
 */
#include "hq4io.h"

struct impact_primitive {
   struct edge major, bottom, top;
   struct tgsi_interp_coef pos, color;
   bool left, uniform;
};

struct impact_batch {
   struct hq4_frame frame;
   struct hq4_vertex *vertices;
   struct impact_primitive *primitives;
   unsigned capacity;
   bool offered;
   struct softpipe_tile_cache *color, *depth;
};

void
sp_impact_free(struct impact_batch *b)
{
   if (b) {
      free(b->vertices);
      free(b->primitives);
      free(b);
   }
}

static void
impact_unlink(struct impact_batch *b)
{
   b->color->impact = b->depth->impact = NULL;
   softpipe_resource(b->color->transfer[0]->resource)->held_rows = NULL;
   softpipe_resource(b->depth->transfer[0]->resource)->held_rows = NULL;
}

void
sp_impact_discard(struct softpipe_tile_cache *c, struct softpipe_tile_cache *z)
{
   if (c && z && c->impact && c->impact == z->impact)
      impact_unlink(c->impact);
}

const struct hq4_frame *
sp_impact_frame(struct softpipe_tile_cache *c)
{
   if (!c || !c->impact || c->impact->color != c)
      return NULL;
   c->impact->offered = true;
   return &c->impact->frame;
}

/* The edges have the pixel-centre adjustment from setup_tri_edges.
 * Advance the long edge exactly as subtriangle does. */
static void
impact_half(const struct impact_batch *b, const struct impact_primitive *p,
            struct edge *major, const struct edge *side)
{
   const struct edge *l = p->left ? major : side;
   const struct edge *r = p->left ? side : major;
   for (int dy = 0; dy < side->lines; ++dy) {
      int y = (int)side->sy + dy;
      if ((unsigned)y >= b->frame.height)
         continue;
      int start = (int)(l->sx + dy * l->dxdy);
      int end = (int)(r->sx + dy * r->dxdy);
      uint32_t *color = (uint32_t *)((uint8_t *)b->color->transfer_map[0] +
                                    y * b->color->transfer[0]->stride);
      uint32_t *depth = (uint32_t *)((uint8_t *)b->depth->transfer_map[0] +
                                    y * b->depth->transfer[0]->stride);
      for (int x = MAX2(0, start); x < MIN2((int)b->frame.width, end); ++x) {
         uint32_t z = z32_from_float(row_plane(&p->pos, 2, x, y));
         if (z > depth[x] || (z == depth[x] && b->frame.depth == HQ4_DEPTH_LESS))
            continue;
         depth[x] = z;
         float rgba[4];
         float w = p->uniform ? 1 : row_plane(&p->pos, 3, x, y);
         for (int k = 0; k < 4; ++k)
            rgba[k] = p->uniform ? p->color.a0[k] : row_plane(&p->color, k, x, y) / w;
         color[x] = ((uint32_t)float_to_ubyte(rgba[0]) << 16) |
                    ((uint32_t)float_to_ubyte(rgba[1]) << 8) | float_to_ubyte(rgba[2]) |
                    ((uint32_t)float_to_ubyte(rgba[3]) << 24);
      }
   }
   major->sx += side->lines * major->dxdy;
   major->sy += side->lines;
}

void
sp_impact_resolve(struct impact_batch *b)
{
   impact_unlink(b);
   sp_flush_tile_cache(b->color);
   sp_flush_tile_cache(b->depth);
   for (unsigned i = 0; i < b->frame.triangles; ++i) {
      const struct impact_primitive *p = &b->primitives[i];
      struct edge major = p->major;
      impact_half(b, p, &major, &p->bottom);
      impact_half(b, p, &major, &p->top);
   }
}

static bool
impact_reserve(struct impact_batch *b)
{
   if (b->frame.triangles < b->capacity)
      return true;
   if (b->capacity >= HQ4_MAX_TRIANGLES)
      return false;
   unsigned n = b->capacity ? 2 * b->capacity : 128;
   void *p = realloc(b->primitives, n * sizeof(*b->primitives));
   if (!p)
      return false;
   b->primitives = p;
   void *v = realloc(b->vertices, 3 * n * sizeof(*b->vertices));
   if (!v)
      return false;
   b->vertices = v;
   b->frame.vertices = (uintptr_t)v;
   b->capacity = n;
   return true;
}

static uint32_t
impact_rgb(float v)
{
   union fi f = { .f = v > 0 ? MIN2(v, 1.0f) : 0 };
   return f.ui;
}

static bool
impact_tri(struct setup_context *s, const float (*a)[4], const float (*b)[4],
           const float (*c)[4])
{
   struct softpipe_context *sp = s->softpipe;
   const struct pipe_framebuffer_state *fb = &sp->framebuffer;
   struct softpipe_tile_cache *color = sp->cbuf_cache[0], *z = sp->zsbuf_cache;
   const struct pipe_depth_stencil_alpha_state *ds = sp->depth_stencil;
   const struct pipe_scissor_state *clip = &sp->cliprect[0];
   struct pipe_surface *cs = fb->cbufs[0], *zs = fb->zsbuf;
   if (fb->nr_cbufs != 1 || !cs || !cs->texture)
      return false;
   struct softpipe_resource *spr = softpipe_resource(cs->texture);
   const float *uniform = NULL;
   if (!spr->impact_back || !spr->private_rows || !color->row_clear ||
       !zs || !z || !z->row_clear || z->clear_val != UINT32_MAX ||
       !ds || !sp->blend || !sp->fs_variant || !sp->rasterizer || s->rows ||
       sp->active_query_count || sp->active_statistics_queries ||
       sp->layer_slot > 0 || sp->viewport_index_slot > 0 ||
       sp->blend->logicop_enable || sp->blend->rt[0].blend_enable ||
       sp->blend->rt[0].colormask != PIPE_MASK_RGBA ||
       ds->alpha.enabled || ds->stencil[0].enabled || ds->stencil[1].enabled ||
       !ds->depth.enabled || !ds->depth.writemask ||
       (ds->depth.func != PIPE_FUNC_LEQUAL && ds->depth.func != PIPE_FUNC_LESS) ||
       !sp->rasterizer->depth_clip_near || !sp->rasterizer->depth_clip_far ||
       sp->rasterizer->poly_stipple_enable || sp->rasterizer->poly_smooth ||
       sp->rasterizer->offset_tri || !sp->rasterizer->half_pixel_center ||
       clip->minx || clip->miny || clip->maxx != fb->width || clip->maxy != fb->height ||
       (cs->format != PIPE_FORMAT_BGRX8888_UNORM && cs->format != PIPE_FORMAT_BGRA8888_UNORM) ||
       zs->format != PIPE_FORMAT_Z32_UNORM ||
       !row_mapped(color, cs, fb) || !row_mapped(z, zs, fb) ||
       !softpipe_resource(zs->texture)->private_rows || !row_shader(sp, &uniform, true) ||
       (!uniform && sp->setup_info.attrib[0].interp != SP_INTERP_PERSPECTIVE &&
        sp->setup_info.attrib[0].interp != SP_INTERP_CONSTANT))
      return false;

   /* Mesa has already picked the provoking vertex for flat lighting. */
   if (!uniform && sp->setup_info.attrib[0].interp == SP_INTERP_CONSTANT)
      uniform = s->coef[0].a0;
   unsigned depth = ds->depth.func == PIPE_FUNC_LESS ? HQ4_DEPTH_LESS : HQ4_DEPTH_LEQUAL;
   if (!spr->impact)
      spr->impact = calloc(1, sizeof(*spr->impact));
   struct impact_batch *batch = spr->impact;
   if (!batch)
      return false;
   if (!color->impact) {
      if (z->impact)
         return false;
      batch->offered = false;
      batch->color = color;
      batch->depth = z;
      batch->frame.version = HQ4_FRAME_VERSION;
      batch->frame.triangles = 0;
      batch->frame.width = fb->width;
      batch->frame.height = fb->height;
      batch->frame.depth = depth;
      for (unsigned j = 0; j < 3; j++)
         batch->frame.clear[j] = impact_rgb(color->clear_color.f[j]);
   }
   /* A repeated swap can reuse a frame. A subsequent partial draw
    * must instead extend the original Mesa image, including its depth.
    */
   if (batch->offered) {
      sp_impact_resolve(batch);
      return false;
   }
   if (batch->depth != z || batch->frame.depth != depth || !impact_reserve(batch))
      return false;
   const float (*v[3])[4] = {a, b, c};
   unsigned n = batch->frame.triangles;
   for (unsigned i = 0; i < 3; i++) {
      struct hq4_vertex *out = &batch->vertices[3*n+i];
      const float *pos = v[i][0];
      const float *rgb = uniform ? uniform : v[i][sp->setup_info.attrib[0].src_index];
      float xyz[3] = {2 * pos[0] / fb->width - 1, 1 - 2 * pos[1] / fb->height,
                      2 * pos[2] - 1};
      for (unsigned j = 0; j < 3; j++) {
         if (!(xyz[j] >= -1.00001f && xyz[j] <= 1.00001f) || !isfinite(rgb[j]))
            return false;
         union fi f = { .f = CLAMP(xyz[j], -1, 1) };
         out->xyz[j] = f.ui;
         out->rgb[j] = impact_rgb(rgb[j]);
      }
   }
   struct impact_primitive *p = &batch->primitives[n];
   p->major = s->emaj;
   p->bottom = s->ebot;
   p->top = s->etop;
   p->left = s->oneoverarea < 0;
   p->pos = s->posCoef;
   p->uniform = uniform != NULL;
   if (uniform)
      memcpy(p->color.a0, uniform, 4 * sizeof(float));
   else
      p->color = s->coef[0];
   ++batch->frame.triangles;
   color->impact = z->impact = batch;
   spr->held_rows = color;
   softpipe_resource(zs->texture)->held_rows = z;
   return true;
}
