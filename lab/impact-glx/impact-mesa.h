/* Included by Mesa softpipe sp_setup.c after its edge and plane setup.
 * Keep the existing softpipe edges, texture images,
 * depth plane and perspective coefficients until both attachments are
 * cleared, so a read, clipped swap or mixed draw can still use the CPU.
 */
#include "hq4io.h"
#include "impact-texture.h"

struct impact_primitive {
   struct edge major, bottom, top;
   struct tgsi_interp_coef pos, color, coord;
   bool left, uniform;
};

struct impact_batch {
   struct hq4_material_frame draw;
   struct hq4_material *materials;
   struct pipe_resource *source[HQ4_MAX_TEXTURES];
   unsigned stamp[HQ4_MAX_TEXTURES];
   struct hq4_vertex *vertices;
   struct impact_primitive *primitives;
   unsigned capacity;
   bool offered;
   struct softpipe_tile_cache *color, *depth;
};

static bool
impact_blend(const struct pipe_rt_blend_state *rt)
{
   return !rt->blend_enable ||
          (rt->rgb_func == PIPE_BLEND_ADD && rt->alpha_func == PIPE_BLEND_ADD &&
           rt->rgb_src_factor == PIPE_BLENDFACTOR_SRC_ALPHA &&
           rt->rgb_dst_factor == PIPE_BLENDFACTOR_INV_SRC_ALPHA &&
           rt->alpha_src_factor == PIPE_BLENDFACTOR_SRC_ALPHA &&
           rt->alpha_dst_factor == PIPE_BLENDFACTOR_INV_SRC_ALPHA);
}

/* Keep an immutable image for fallback, even if the client replaces or
 * deletes the texture before a swap or read. Hold a resource reference
 * until unlink so recycling a pointer cannot alias a different texture. */
static unsigned
impact_snapshot(struct impact_batch *b, const struct softpipe_context *sp)
{
   const struct pipe_sampler_view *view = sp->sampler_views[PIPE_SHADER_FRAGMENT][0];
   struct softpipe_resource *tex = softpipe_resource(view->texture);
   unsigned filter = sp->samplers[PIPE_SHADER_FRAGMENT][0]->min_img_filter ==
                     PIPE_TEX_FILTER_LINEAR ? HQ4_FILTER_LINEAR : HQ4_FILTER_NEAREST;
   for (unsigned i = 0; i < HQ4_MAX_TEXTURES; ++i) {
      struct hq4_texture *t = &b->draw.textures[i];
      if (b->source[i] == view->texture && b->stamp[i] == tex->timestamp &&
          t->filter == filter)
         return i + 1;
      if (t->texels)
         continue;
      unsigned w = tex->base.width0, h = tex->base.height0;
      uint8_t *pixels = malloc(4*w*h);
      if (!pixels)
         return 0;
      /* RGBA bytes are 0xRRGGBBAA words on this big-endian target. */
      util_format_read_4ub(view->format, pixels, 4*w,
                           (const uint8_t *)tex->data + tex->level_offset[0],
                           tex->stride[0], 0, 0, w, h);
      pipe_resource_reference(&b->source[i], view->texture);
      b->stamp[i] = tex->timestamp;
      *t = (struct hq4_texture){ (uintptr_t)pixels, w, h, filter };
      return i + 1;
   }
   return 0;
}

void
sp_impact_free(struct impact_batch *b)
{
   if (b) {
      for (unsigned i = 0; i < HQ4_MAX_TEXTURES; ++i) {
         pipe_resource_reference(&b->source[i], NULL);
         free((void *)(uintptr_t)b->draw.textures[i].texels);
      }
      free(b->materials);
      free(b->vertices);
      free(b->primitives);
      free(b);
   }
}

static void
impact_unlink(struct impact_batch *b)
{
   for (unsigned i = 0; i < HQ4_MAX_TEXTURES; ++i)
      pipe_resource_reference(&b->source[i], NULL);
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
   return &c->impact->draw.frame;
}

static inline float
impact_lerp(float a, float b, float weight)
{
   return a + weight * (b - a);
}

/* Only repeat, one level and identical min/mag filters can reach here. */
static void
impact_modulate(const struct hq4_texture *t, float u, float v, float *rgba)
{
   const uint8_t *data = (const uint8_t *)(uintptr_t)t->texels;
   const bool linear = t->filter == HQ4_FILTER_LINEAR;
   const float s = (u - floorf(u)) * t->width - (linear ? .5f : 0);
   const float r = (v - floorf(v)) * t->height - (linear ? .5f : 0);
   const unsigned x = (int)floorf(s) & (t->width-1);
   const unsigned y = (int)floorf(r) & (t->height-1);
   const uint8_t *a = data + 4*(y*t->width + x);
   if (!linear) {
      for (unsigned k = 0; k < 4; ++k)
         rgba[k] *= ubyte_to_float(a[k]);
      return;
   }
   const unsigned x1 = (x+1) & (t->width-1), y1 = (y+1) & (t->height-1);
   const uint8_t *b = data + 4*(y*t->width + x1);
   const uint8_t *c = data + 4*(y1*t->width + x);
   const uint8_t *d = data + 4*(y1*t->width + x1);
   const float fx = s - floorf(s), fy = r - floorf(r);
   for (unsigned k = 0; k < 4; ++k) {
      float top = impact_lerp(ubyte_to_float(a[k]), ubyte_to_float(b[k]), fx);
      float bottom = impact_lerp(ubyte_to_float(c[k]), ubyte_to_float(d[k]), fx);
      rgba[k] *= impact_lerp(top, bottom, fy);
   }
}

/* The edges have the pixel-centre adjustment from setup_tri_edges.
 * Advance the long edge exactly as subtriangle does. */
static void
impact_half(const struct impact_batch *b, const struct impact_primitive *p,
            struct edge *major, const struct edge *side)
{
   const struct hq4_material *m = &b->materials[p-b->primitives];
   const struct edge *l = p->left ? major : side;
   const struct edge *r = p->left ? side : major;
   for (int dy = 0; dy < side->lines; ++dy) {
      int y = (int)side->sy + dy;
      if ((unsigned)y >= b->draw.frame.height)
         continue;
      int start = (int)(l->sx + dy * l->dxdy);
      int end = (int)(r->sx + dy * r->dxdy);
      uint32_t *color = (uint32_t *)((uint8_t *)b->color->transfer_map[0] +
                                    y * b->color->transfer[0]->stride);
      uint32_t *depth = (uint32_t *)((uint8_t *)b->depth->transfer_map[0] +
                                    y * b->depth->transfer[0]->stride);
      for (int x = MAX2(0, start); x < MIN2((int)b->draw.frame.width, end); ++x) {
         uint32_t z = z32_from_float(row_plane(&p->pos, 2, x, y));
         if (z > depth[x] || (z == depth[x] && b->draw.frame.depth == HQ4_DEPTH_LESS))
            continue;
         if (!(m->flags & HQ4_KEEP_Z))
            depth[x] = z;
         float rgba[4];
         float w = p->uniform ? 1 : row_plane(&p->pos, 3, x, y);
         for (int k = 0; k < 4; ++k)
            rgba[k] = p->uniform ? p->color.a0[k] : row_plane(&p->color, k, x, y) / w;
         if (m->texture) {
            float q = row_plane(&p->coord, 3, x, y);
            float u = row_plane(&p->coord, 0, x, y) / q;
            float v = row_plane(&p->coord, 1, x, y) / q;
            impact_modulate(&b->draw.textures[m->texture-1],
                            isfinite(u) ? u : 0, isfinite(v) ? v : 0, rgba);
         }
         if (m->flags & HQ4_SRC_ALPHA) {
            static const unsigned shift[] = {16, 8, 0, 24};
            float a = CLAMP(rgba[3], 0, 1);
            for (unsigned k = 0; k < 4; ++k) {
               float dst = ubyte_to_float((uint8_t)(color[x] >> shift[k]));
               rgba[k] = CLAMP(rgba[k], 0, 1)*a + dst*(1-a);
            }
         }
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
   for (unsigned i = 0; i < b->draw.frame.triangles; ++i) {
      const struct impact_primitive *p = &b->primitives[i];
      struct edge major = p->major;
      impact_half(b, p, &major, &p->bottom);
      impact_half(b, p, &major, &p->top);
   }
}

static bool
impact_reserve(struct impact_batch *b)
{
   if (b->draw.frame.triangles < b->capacity)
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
   b->draw.frame.vertices = (uintptr_t)v;
   void *m = realloc(b->materials, n * sizeof(*b->materials));
   if (!m)
      return false;
   b->materials = m;
   b->draw.materials = (uintptr_t)m;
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
   int coord = -1;
   if (!spr->impact_back || !spr->private_rows || !color->row_clear ||
       !zs || !z || !z->row_clear || z->clear_val != UINT32_MAX ||
       !ds || !sp->blend || !sp->fs_variant || !sp->rasterizer || s->rows ||
       sp->active_query_count || sp->active_statistics_queries ||
       sp->layer_slot > 0 || sp->viewport_index_slot > 0 ||
       sp->blend->logicop_enable || !impact_blend(&sp->blend->rt[0]) ||
       sp->blend->rt[0].colormask != PIPE_MASK_RGBA ||
       ds->alpha.enabled || ds->stencil[0].enabled || ds->stencil[1].enabled ||
       !ds->depth.enabled ||
       (ds->depth.func != PIPE_FUNC_LEQUAL && ds->depth.func != PIPE_FUNC_LESS) ||
       !sp->rasterizer->depth_clip_near || !sp->rasterizer->depth_clip_far ||
       sp->rasterizer->poly_stipple_enable || sp->rasterizer->poly_smooth ||
       sp->rasterizer->offset_tri || !sp->rasterizer->half_pixel_center ||
       clip->minx || clip->miny || clip->maxx != fb->width || clip->maxy != fb->height ||
       (cs->format != PIPE_FORMAT_BGRX8888_UNORM && cs->format != PIPE_FORMAT_BGRA8888_UNORM) ||
       zs->format != PIPE_FORMAT_Z32_UNORM ||
       !row_mapped(color, cs, fb) || !row_mapped(z, zs, fb) ||
       !softpipe_resource(zs->texture)->private_rows ||
       (!row_shader(sp, &uniform, true) && !impact_texture_shader(sp, &uniform, &coord)) ||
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
      for (unsigned i = 0; i < HQ4_MAX_TEXTURES; ++i) {
         free((void *)(uintptr_t)batch->draw.textures[i].texels);
         batch->draw.textures[i] = (struct hq4_texture){0};
      }
      batch->color = color;
      batch->depth = z;
      batch->draw.frame.version = HQ4_FRAME_VERSION;
      batch->draw.frame.triangles = 0;
      batch->draw.frame.width = fb->width;
      batch->draw.frame.height = fb->height;
      batch->draw.frame.depth = depth;
      for (unsigned j = 0; j < 3; j++)
         batch->draw.frame.clear[j] = impact_rgb(color->clear_color.f[j]);
   }
   /* A repeated swap can reuse a frame. A subsequent partial draw
    * must instead extend the original Mesa image, including its depth.
    */
   if (batch->offered) {
      sp_impact_resolve(batch);
      return false;
   }
   if (batch->depth != z || batch->draw.frame.depth != depth || !impact_reserve(batch))
      return false;
   const float (*v[3])[4] = {a, b, c};
   unsigned n = batch->draw.frame.triangles;
   struct hq4_material *mat = &batch->materials[n];
   mat->flags = (sp->blend->rt[0].blend_enable ? HQ4_SRC_ALPHA : 0) |
                (ds->depth.writemask ? 0 : HQ4_KEEP_Z);
   mat->texture = 0;
   for (unsigned i = 0; i < 3; i++) {
      struct hq4_vertex *out = &batch->vertices[3*n+i];
      const float *pos = v[i][0];
      const float *rgb = uniform ? uniform : v[i][sp->setup_info.attrib[0].src_index];
      if (coord >= 0) {
         const float *tc = v[i][sp->setup_info.attrib[coord].src_index];
         union fi u = { .f = tc[0]*pos[3] }, t = { .f = tc[1]*pos[3] };
         union fi q = { .f = tc[3]*pos[3] };
         if (!(q.f >= 1.0f/65536 && q.f <= 65536 && fabsf(u.f) <= 65536 &&
               fabsf(t.f) <= 65536))
            return false;
         mat->stq[i][0] = u.ui;
         mat->stq[i][1] = t.ui;
         mat->stq[i][2] = q.ui;
      }
      if (!isfinite(rgb[3]))
         return false;
      mat->alpha[i] = impact_rgb(rgb[3]);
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
   /* Acquire a reference only after all fallible vertex checks. A rejected
    * triangle must not leave an unused image in an otherwise valid batch. */
   if (coord >= 0) {
      mat->texture = impact_snapshot(batch, sp);
      if (!mat->texture)
         return false;
   }
   struct impact_primitive *p = &batch->primitives[n];
   if (mat->flags || mat->texture)
      batch->draw.frame.version = HQ4_MATERIAL_VERSION;
   if (coord >= 0)
      p->coord = s->coef[coord];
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
   ++batch->draw.frame.triangles;
   color->impact = z->impact = batch;
   spr->held_rows = color;
   softpipe_resource(zs->texture)->held_rows = z;
   return true;
}
