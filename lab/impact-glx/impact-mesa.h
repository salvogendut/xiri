/* Included by Mesa softpipe sp_setup.c after its edge and plane setup.
 * Save the sorted inputs instead of constructing CPU rasterization
 * planes for every hardware triangle. A read, clipped swap or mixed
 * draw can still reconstruct them after all GL state has changed.
 */
#include "impact-object.h"
#include "impact-texture.h"
#include "impact-words.h"

struct impact_primitive {
   struct edge major, bottom, top;
   struct tgsi_interp_coef pos, color, coord;
   bool left, uniform;
};

/* Thin lines already have coverage and a constant value per pixel.
 * Triangles need the original floats, not HQ4's quantized colors. */
struct impact_pending {
   bool pixel;
   union {
      struct impact_primitive point;
      struct {
         float v[3][3][4]; /* sorted vertex, position/color/STQ, component */
         float oneoverarea;
         uint8_t order[3]; /* sorted slot -> original vertex for relighting */
         bool uniform;
      } tri;
   };
};

#include "impact-store.h"

struct impact_batch {
   union {
      struct hq4_lit_scene draw;
      struct hq4_list_scene record;
      struct hq4_strip_scene pair;
   };
   bool strips;
   struct impact_lists *lists;
   struct {
      struct hq4_lighting state[HQ4_MAX_LIGHTING];
      float shader[HQ4_MAX_LIGHTING][IMPACT_LIGHT_VECTORS][4];
   } *objects;
   struct hq4_material *materials;
   struct pipe_resource *source[HQ4_SCENE_TEXTURES];
   unsigned stamp[HQ4_SCENE_TEXTURES];
   struct {
      uint8_t *pixels;
      unsigned width, height, image;
      enum pipe_format format;
   } snapshot[HQ4_SCENE_TEXTURES];
   struct hq4_vertex *vertices;
   struct impact_pending *primitives;
   unsigned capacity, texels;
   uint32_t *rgb444;
   bool offered;
   struct softpipe_tile_cache *color, *depth;
};

#define IMPACT_Z24_MASK 0x00ffffffu

/* A full depth clear of Z24S8 keeps the high stencil byte of every
 * pixel. Use the existing exclusive mapping. A second transfer would
 * make the resource shared and prevent subsequent GE submissions.
 *
 * A discarded GE batch never touched the mapped depth or stencil.
 * The existing clear is therefore still valid until a tile access,
 * flush, new surface or software draw invalidates row_clear. */
bool
sp_impact_clear_z24(struct softpipe_context *sp)
{
   const struct pipe_framebuffer_state *fb = &sp->framebuffer;
   struct pipe_surface *zs = fb->zsbuf;
   struct softpipe_tile_cache *z = sp->zsbuf_cache;
   if (!row_mapped(z, zs, fb) || zs->format != PIPE_FORMAT_Z24_UNORM_S8_UINT ||
       !softpipe_resource(zs->texture)->private_rows || z->impact)
      return false;
   if (z->row_clear && (z->clear_val & IMPACT_Z24_MASK) == IMPACT_Z24_MASK)
      return true;

   /* First make any pending stencil writes visible, including an
    * earlier full clear still represented by the tile flags. */
   sp_flush_tile_cache(z);
   for (unsigned y = 0; y < fb->height; y++) {
      uint32_t *p = (uint32_t *)((uint8_t *)z->transfer_map[0] +
                                 y * z->transfer[0]->stride);
      for (unsigned x = 0; x < fb->width; x++)
         p[x] |= IMPACT_Z24_MASK;
   }
   /* The tile flags stay empty. Only the depth bits are uniform. */
   z->clear_val = IMPACT_Z24_MASK;
   z->row_clear = true;
   return true;
}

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

/* A big-endian B4G4R4X4 texel is 0xXRGB. Expand the twelve colour
 * bits to 0xRRGGBBFF once per back buffer. Fall back to the regular
 * converter for small or unaligned images and on allocation failure. */
static bool
impact_rgb444(struct impact_batch *b, uint32_t *dst, const uint8_t *base,
              unsigned stride, unsigned w, unsigned h)
{
   if (w * h < 4096 || (((uintptr_t)base | stride) & 1))
      return false;
   if (!b->rgb444) {
      b->rgb444 = malloc(4096 * sizeof(*b->rgb444));
      if (!b->rgb444)
         return false;
      for (unsigned j = 0; j < 4096; ++j)
         b->rgb444[j] = impact_expand_rgb444(j);
   }
   for (unsigned y = 0; y < h; ++y) {
      const uint16_t *src = (const uint16_t *)(base + y * stride);
      for (unsigned x = 0; x < w; ++x)
         *dst++ = b->rgb444[src[x] & 4095];
   }
   return true;
}

/* Keep an immutable image for fallback, even if the client replaces or
 * deletes the texture before a swap or read. Hold a resource reference
 * until unlink so recycling a pointer cannot alias a different texture. */
static unsigned
impact_pixels(struct impact_batch *b, struct pipe_resource *resource,
              unsigned filter)
{
   struct softpipe_resource *tex = softpipe_resource(resource);
   for (unsigned i = 0; i < HQ4_SCENE_TEXTURES; ++i) {
      struct hq4_texture *t = &b->draw.scene.textures[i];
      if (b->source[i] == resource && b->stamp[i] == tex->timestamp &&
          t->filter == filter)
         return i + 1;
      if (t->texels)
         continue;
      unsigned w = tex->base.width0, h = tex->base.height0;
      if (w*h > HQ4_SCENE_TEXELS - b->texels)
         return 0;
      /* For private uploads, an uninterrupted transfer generation
       * proves equality. Otherwise compare every source byte. */
      const uint8_t *base = (const uint8_t *)tex->data + tex->level_offset[0];
      const unsigned bytes = 4*w*h;
      const unsigned row = util_format_get_stride(resource->format, w);
      unsigned raw = row == tex->stride[0] ? row * h : 0;
      uint8_t *pixels = b->snapshot[i].pixels;
      bool same = pixels && raw && b->snapshot[i].width == w &&
                  b->snapshot[i].height == h && b->snapshot[i].format == resource->format &&
                  ((tex->impact_image && tex->impact_image != UINT_MAX &&
                    tex->impact_image == b->snapshot[i].image) ||
                   !memcmp(pixels + bytes, base, raw));
      if (!same) {
         b->draw.generation = 0;
         pixels = realloc(pixels, bytes + raw);
         if (!pixels && raw) {
            /* The comparison copy is optional. */
            raw = 0;
            pixels = realloc(b->snapshot[i].pixels, bytes);
         }
         if (!pixels)
            return 0;
         b->snapshot[i].pixels = pixels;
         b->snapshot[i].format = resource->format;
         b->snapshot[i].width = raw ? w : 0;
         b->snapshot[i].height = h;
         if (raw)
            memcpy(pixels + bytes, base, raw);
         /* RGBA bytes are 0xRRGGBBAA words on this big-endian target. */
         if (resource->format != PIPE_FORMAT_B4G4R4X4_UNORM ||
             !impact_rgb444(b, (uint32_t *)pixels, base, tex->stride[0], w, h))
            util_format_read_4ub(resource->format, pixels, 4*w, base, tex->stride[0],
                                 0, 0, w, h);
      }
      b->snapshot[i].image = tex->impact_image;
      pipe_resource_reference(&b->source[i], resource);
      b->stamp[i] = tex->timestamp;
      b->texels += w*h;
      *t = (struct hq4_texture){ (uintptr_t)pixels, w, h, filter };
      return i + 1;
   }
   return 0;
}

static unsigned
impact_filter(const struct softpipe_context *sp)
{
   return sp->samplers[PIPE_SHADER_FRAGMENT][0]->min_img_filter ==
          PIPE_TEX_FILTER_LINEAR ? HQ4_FILTER_LINEAR : HQ4_FILTER_NEAREST;
}

static unsigned
impact_snapshot(struct impact_batch *b, const struct softpipe_context *sp)
{
   return impact_pixels(b, sp->sampler_views[PIPE_SHADER_FRAGMENT][0]->texture,
                        impact_filter(sp));
}

void
sp_impact_free(struct impact_batch *b)
{
   if (b) {
      for (unsigned i = 0; i < HQ4_SCENE_TEXTURES; ++i) {
         pipe_resource_reference(&b->source[i], NULL);
         free(b->snapshot[i].pixels);
      }
      free(b->rgb444);
      free(b->objects);
      free(b->lists);
      free(b->materials);
      free(b->vertices);
      free(b->primitives);
      free(b);
   }
}

static void
impact_unlink(struct impact_batch *b)
{
   for (unsigned i = 0; i < HQ4_SCENE_TEXTURES; ++i) {
      pipe_resource_reference(&b->source[i], NULL);
      /* Retain only the slots used by this frame. A read may still
       * need their immutable pixels to replay the scene below. */
      if (!b->draw.scene.textures[i].texels) {
         free(b->snapshot[i].pixels);
         b->snapshot[i].pixels = NULL;
      }
   }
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

struct hq4_frame *
sp_impact_frame(struct softpipe_tile_cache *c)
{
   if (!c || !c->impact || c->impact->color != c)
      return NULL;
   struct impact_batch *b = c->impact;
   struct hq4_frame *f = &b->draw.scene.frame;
   const struct hq4_texture *t = b->draw.scene.textures;
   /* Keep the established ioctls for small frames. The loader will fall
    * back to swrast if either the DDX or kernel declines a larger one. */
   if (f->triangles > HQ4_MAX_TRIANGLES || t[HQ4_MAX_TEXTURES].texels)
      f->version = HQ4_SCENE_VERSION;
   for (unsigned i = 0; i < HQ4_MAX_TEXTURES; ++i)
      if (t[i].width > HQ4_MAX_SIDE || t[i].height > HQ4_MAX_SIDE)
         f->version = HQ4_SCENE_VERSION;
   if (b->draw.count)
      f->version = HQ4_LIT_VERSION;
   if (b->record.nruns)
      f->version = b->strips ? HQ4_STRIP_VERSION : HQ4_LIST_VERSION;
   b->offered = true;
   return f;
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
            const struct hq4_material *m, struct edge *major, const struct edge *side)
{
   const uint32_t mask = b->depth->surface->format == PIPE_FORMAT_Z24_UNORM_S8_UINT ?
                         IMPACT_Z24_MASK : UINT32_MAX;
   const struct edge *l = p->left ? major : side;
   const struct edge *r = p->left ? side : major;
   for (int dy = 0; dy < side->lines; ++dy) {
      int y = (int)side->sy + dy;
      if ((unsigned)y >= b->draw.scene.frame.height)
         continue;
      int start = (int)(l->sx + dy * l->dxdy);
      int end = (int)(r->sx + dy * r->dxdy);
      uint32_t *color = (uint32_t *)((uint8_t *)b->color->transfer_map[0] +
                                    y * b->color->transfer[0]->stride);
      uint32_t *depth = (uint32_t *)((uint8_t *)b->depth->transfer_map[0] +
                                    y * b->depth->transfer[0]->stride);
      for (int x = MAX2(0, start); x < MIN2((int)b->draw.scene.frame.width, end); ++x) {
         float fz = row_plane(&p->pos, 2, x, y);
         /* Match sp_quad_depth_test's binary32 conversion for Z24.
          * Bound the interpolant before converting, including NaN. */
         uint32_t z = mask == UINT32_MAX ? z32_from_float(fz) :
                      fz > 0 ? (uint32_t)(MIN2(fz, 1.0f) * (float)mask) : 0;
         uint32_t prior = depth[x] & mask;
         if (z > prior || (z == prior && b->draw.scene.frame.depth == HQ4_DEPTH_LESS))
            continue;
         if (!(m->flags & HQ4_KEEP_Z))
            depth[x] = (depth[x] & ~mask) | z;
         float rgba[4];
         float w = p->uniform ? 1 : row_plane(&p->pos, 3, x, y);
         for (int k = 0; k < 4; ++k)
            rgba[k] = p->uniform ? p->color.a0[k] : row_plane(&p->color, k, x, y) / w;
         if (m->texture) {
            float q = row_plane(&p->coord, 3, x, y);
            float u = row_plane(&p->coord, 0, x, y) / q;
            float v = row_plane(&p->coord, 1, x, y) / q;
            impact_modulate(&b->draw.scene.textures[m->texture-1],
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

/* Only half-pixel, unclipped surfaces with a constant or unwrapped
 * perspective color and optional unwrapped texture reach this path.
 * Use Mesa's own edge rounding and interpolation, with no live shader,
 * texture, vertex pointer or mutable draw state needed for replay. */
static void
impact_planes(const struct impact_pending *saved, bool textured,
              struct impact_primitive *p)
{
   struct setup_context s;
   s.vmin = saved->tri.v[0];
   s.vmid = saved->tri.v[1];
   s.vmax = saved->tri.v[2];
   s.oneoverarea = saved->tri.oneoverarea;
   s.pixel_offset = 0.5f;
   setup_tri_deltas(&s);
   setup_tri_edges(&s);
   p->major = s.emaj;
   p->bottom = s.ebot;
   p->top = s.etop;
   p->left = s.oneoverarea < 0;
   p->uniform = saved->tri.uniform;
   if (p->uniform)
      COPY_4V(p->color.a0, s.vmin[1]);
   for (unsigned j = 0; j < 4; ++j) {
      if (j >= 2) {
         float v[] = {s.vmin[0][j], s.vmid[0][j], s.vmax[0][j]};
         tri_linear_coeff(&s, &p->pos, j, v);
      }
      if (!p->uniform) {
         float v[] = {s.vmin[1][j], s.vmid[1][j], s.vmax[1][j]};
         tri_persp_coeff(&s, &p->color, j, v);
      }
      if (textured && j != 2) {
         float v[] = {s.vmin[2][j], s.vmid[2][j], s.vmax[2][j]};
         tri_persp_coeff(&s, &p->coord, j, v);
      }
   }
}

#include "impact-replay.h"

void
sp_impact_resolve(struct impact_batch *b)
{
   impact_unlink(b);
   sp_flush_tile_cache(b->color);
   sp_flush_tile_cache(b->depth);
   unsigned next = 0;
   for (unsigned i = 0; ; ++i) {
      while (next < b->record.nruns && b->lists->run[next].before == i)
         impact_replay(b, &b->lists->run[next++]);
      if (i == b->draw.scene.frame.triangles)
         break;
      struct hq4_material *m = &b->materials[i];
      struct impact_pending *saved = &b->primitives[i];
      if (m->flags == HQ4_LIT) {
         for (unsigned j = 0; j < 3; j++) {
            const unsigned k = saved->tri.order[j];
            impact_relight(b->objects->shader[m->texture - 1],
                           b->vertices[3 * i + k].rgb, m->stq[k], saved->tri.v[j]);
         }
         m->texture = m->flags = 0;
      }
      struct impact_primitive tri;
      const struct impact_primitive *p = &saved->point;
      if (!saved->pixel) {
         impact_planes(saved, m->texture != 0, &tri);
         p = &tri;
      }
      struct edge major = p->major;
      impact_half(b, p, m, &major, &p->bottom);
      impact_half(b, p, m, &major, &p->top);
   }
}

static bool
impact_reserve(struct impact_batch *b, unsigned count)
{
   /* Reserve a whole group before emitting its first triangle. */
   if (b->draw.scene.frame.triangles + count <= b->capacity)
      return true;
   if (count > HQ4_SCENE_TRIANGLES - b->draw.scene.frame.triangles)
      return false;
   unsigned n = b->capacity ? 2 * b->capacity : 128;
   while (n < b->draw.scene.frame.triangles + count)
      n *= 2;
   void *p = realloc(b->primitives, n * sizeof(*b->primitives));
   if (!p)
      return false;
   b->primitives = p;
   void *v = realloc(b->vertices, 3 * n * sizeof(*b->vertices));
   if (!v)
      return false;
   b->vertices = v;
   b->draw.scene.frame.vertices = (uintptr_t)v;
   void *m = realloc(b->materials, n * sizeof(*b->materials));
   if (!m)
      return false;
   b->materials = m;
   b->draw.scene.materials = (uintptr_t)m;
   b->capacity = n;
   return true;
}

static uint32_t
impact_rgb(float v)
{
   union fi f = { .f = v > 0 ? MIN2(v, 1.0f) : 0 };
   return f.ui;
}

static struct impact_batch *
impact_begin(struct setup_context *s, const float **uniform, int *coord,
             unsigned line_pixels)
{
   struct softpipe_context *sp = s->softpipe;
   const struct pipe_framebuffer_state *fb = &sp->framebuffer;
   struct softpipe_tile_cache *color = sp->cbuf_cache[0], *z = sp->zsbuf_cache;
   const struct pipe_depth_stencil_alpha_state *ds = sp->depth_stencil;
   const struct pipe_scissor_state *clip = &sp->cliprect[0];
   struct pipe_surface *cs = fb->cbufs[0], *zs = fb->zsbuf;
   if (fb->nr_cbufs != 1 || !cs || !cs->texture || !zs)
      return NULL;
   struct softpipe_resource *spr = softpipe_resource(cs->texture);
   const bool packed = zs->format == PIPE_FORMAT_Z24_UNORM_S8_UINT;
   const uint32_t mask = packed ? IMPACT_Z24_MASK : UINT32_MAX;
   if (!spr->impact_back || !spr->private_rows || !color || !color->row_clear ||
       !z || !z->row_clear || (z->clear_val & mask) != mask ||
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
       (!packed && zs->format != PIPE_FORMAT_Z32_UNORM) ||
       !row_mapped(color, cs, fb) || !row_mapped(z, zs, fb) ||
       !softpipe_resource(zs->texture)->private_rows ||
       (line_pixels && (!packed || !color->impact || sp->blend->rt[0].blend_enable ||
                        sp->rasterizer->line_width != 1 || sp->rasterizer->line_smooth ||
                        sp->rasterizer->line_stipple_enable || sp->rasterizer->offset_line)) ||
       (!row_shader(sp, uniform, true) &&
        (line_pixels || !impact_texture_shader(sp, uniform, coord))) ||
       (!*uniform && sp->setup_info.attrib[0].interp != SP_INTERP_PERSPECTIVE &&
        sp->setup_info.attrib[0].interp != SP_INTERP_CONSTANT))
      return NULL;

   /* Mesa has already picked the provoking vertex for flat lighting. */
   if (!*uniform && sp->setup_info.attrib[0].interp == SP_INTERP_CONSTANT)
      *uniform = line_pixels ? s->coef[0].a0 :
                 s->vprovoke[sp->setup_info.attrib[0].src_index];
   unsigned depth = ds->depth.func == PIPE_FUNC_LESS ? HQ4_DEPTH_LESS : HQ4_DEPTH_LEQUAL;
   if (!spr->impact)
      spr->impact = calloc(1, sizeof(*spr->impact));
   struct impact_batch *batch = spr->impact;
   if (!batch)
      return NULL;
   if (!color->impact) {
      if (z->impact)
         return NULL;
      batch->offered = false;
      batch->draw.count = 0;
      batch->record.nruns = 0;
      if (batch->lists) {
         struct impact_lists *cache = batch->lists;
         /* For a scene larger than the pool, keep the working subset
          * and draw the excess normally. Recycle once a whole frame
          * with misses has stopped using the previous geometry. */
         if ((batch->strips || (cache->full && cache->previous && !cache->reused)) &&
             batch->record.compiled != UINT64_MAX) {
            batch->record.compiled = 0;
            batch->record.triangles = batch->record.textured = 0;
            cache->meshes = cache->boxes = 0;
            memset(cache->bucket, 0, sizeof(cache->bucket));
         }
         cache->submitted = cache->textured = 0;
         cache->previous = cache->meshes;
         cache->full = cache->reused = false;
         batch->strips = false;
      }
      batch->texels = 0;
      memset(batch->draw.scene.textures, 0, sizeof(batch->draw.scene.textures));
      batch->color = color;
      batch->depth = z;
      batch->draw.scene.frame.version = HQ4_FRAME_VERSION;
      batch->draw.scene.frame.triangles = 0;
      batch->draw.scene.frame.width = fb->width;
      batch->draw.scene.frame.height = fb->height;
      batch->draw.scene.frame.depth = depth;
      for (unsigned j = 0; j < 3; j++)
         batch->draw.scene.frame.clear[j] = impact_rgb(color->clear_color.f[j]);
   }
   /* A repeated swap can reuse a frame. A subsequent partial draw
    * must instead extend the original Mesa image, including its depth.
    */
   if (batch->offered) {
      sp_impact_resolve(batch);
      return NULL;
   }
   if (batch->depth != z || batch->draw.scene.frame.depth != depth ||
       !impact_reserve(batch, line_pixels ? line_pixels : 1))
      return NULL;
   return batch;
}

/* Only the array walkers can prove that the previous triangle belongs
 * to this draw. Across a culled face we can keep its texture alone. */
enum impact_reuse {
   IMPACT_NEW_DRAW, IMPACT_SAME_IMAGE, IMPACT_STRIP_ODD, IMPACT_STRIP_EVEN,
   IMPACT_QUAD_SECOND
};

static ALWAYS_INLINE bool
impact_append(struct setup_context *s, struct impact_batch *batch,
              const float *uniform, int coord, enum impact_reuse reuse,
              const float (*a)[4], const float (*b)[4], const float (*c)[4])
{
   struct softpipe_context *sp = s->softpipe;
   const struct pipe_framebuffer_state *fb = &sp->framebuffer;
   struct softpipe_tile_cache *color = batch->color, *z = batch->depth;
   const struct pipe_depth_stencil_alpha_state *ds = sp->depth_stencil;
   unsigned color_src = sp->setup_info.attrib[0].src_index;
   unsigned tex_src = coord < 0 ? 0 : sp->setup_info.attrib[coord].src_index;
   const float (*v[3])[4] = {a, b, c};
   unsigned n = batch->draw.scene.frame.triangles;
   struct hq4_material *mat = &batch->materials[n];
   mat->flags = (sp->blend->rt[0].blend_enable ? HQ4_SRC_ALPHA : 0) |
                (ds->depth.writemask ? 0 : HQ4_KEEP_Z);
   mat->texture = 0;
   for (unsigned i = 0; i < 3; i++) {
      struct hq4_vertex *out = &batch->vertices[3*n+i];
      unsigned j = 3;
      if (reuse == IMPACT_QUAD_SECOND) {
         /* (0,1,3) then (1,2,3). Only vertex 2 is new. */
         if (i != 1)
            j = i ? 2 : 1;
      } else if (i < 2 && (reuse == IMPACT_STRIP_ODD || reuse == IMPACT_STRIP_EVEN)) {
         j = reuse == IMPACT_STRIP_ODD ? 2 - i : 2 * i;
      }
      if (j < 3) {
         *out = batch->vertices[3 * (n - 1) + j];
         mat->alpha[i] = mat[-1].alpha[j];
         for (unsigned k = 0; k < 3; ++k)
            mat->stq[i][k] = mat[-1].stq[j][k];
         continue;
      }
      const float *pos = v[i][0];
      const float *rgb = uniform ? uniform : v[i][color_src];
      if (coord >= 0) {
         const float *tc = v[i][tex_src];
         union fi u = { .f = tc[0]*pos[3] }, t = { .f = tc[1]*pos[3] };
         union fi q = { .f = tc[3]*pos[3] };
         if (!(q.f >= 1.0f/65536 && q.f <= 65536 && fabsf(u.f) <= 65536 &&
               fabsf(t.f) <= 65536))
            return false;
         mat->stq[i][0] = u.ui;
         mat->stq[i][1] = t.ui;
         mat->stq[i][2] = q.ui;
      }
      /* The GE takes binary32 words. Values in [0,1] already have
       * the required encoding. Preserve the existing rejection of
       * non-finite colours and the clipping tolerance at +/-1. */
      uint32_t color[4];
      for (unsigned k = 0; k < 4; ++k)
         color[k] = fui(rgb[k]);
      if (!impact_rgba_words(color))
         return false;
      mat->alpha[i] = color[3];
      uint32_t xyz[3] = { fui(2 * pos[0] / fb->width - 1),
                          fui(1 - 2 * pos[1] / fb->height),
                          fui(2 * pos[2] - 1) };
      for (unsigned j = 0; j < 3; j++) {
         if (!impact_clip_word(&xyz[j], fui(1.00001f)))
            return false;
         out->xyz[j] = xyz[j];
         out->rgb[j] = color[j];
      }
   }
   /* Acquire a reference only after all fallible vertex checks. A rejected
    * triangle must not leave an unused image in an otherwise valid batch. */
   if (coord >= 0) {
      mat->texture = reuse == IMPACT_NEW_DRAW ?
                     impact_snapshot(batch, sp) : mat[-1].texture;
      if (!mat->texture)
         return false;
   }
   if (mat->flags || mat->texture)
      batch->draw.scene.frame.version = HQ4_MATERIAL_VERSION;
   struct impact_pending *saved = &batch->primitives[n];
   const float (*sorted[3])[4] = {s->vmin, s->vmid, s->vmax};
   saved->pixel = false;
   saved->tri.oneoverarea = s->oneoverarea;
   saved->tri.uniform = uniform != NULL;
   for (unsigned i = 0; i < 3; i++) {
      float (*dst)[4] = saved->tri.v[i];
      COPY_4V(dst[0], sorted[i][0]);
      if (!uniform)
         COPY_4V(dst[1], sorted[i][color_src]);
      if (coord >= 0)
         COPY_4V(dst[2], sorted[i][tex_src]);
   }
   if (uniform)
      COPY_4V(saved->tri.v[0][1], uniform);
   ++batch->draw.scene.frame.triangles;
   if (n == 0) {
      color->impact = z->impact = batch;
      softpipe_resource(fb->cbufs[0]->texture)->held_rows = color;
      softpipe_resource(fb->zsbuf->texture)->held_rows = z;
   }
   return true;
}

static bool
impact_tri(struct setup_context *s, const float (*a)[4], const float (*b)[4],
           const float (*c)[4])
{
   const float *uniform = NULL;
   int coord = -1;
   struct impact_batch *batch = impact_begin(s, &uniform, &coord, 0);
   if (!batch)
      return false;
   return impact_append(s, batch, uniform, coord, IMPACT_NEW_DRAW, a, b, c);
}

static float calc_det(const float (*)[4], const float (*)[4], const float (*)[4]);

/* Walk one array or a series of independent strips. Each restart resets
 * winding and vertex reuse. A prepared group has already reserved space
 * for the whole call. A rejected triangle and its suffix still have to
 * go through the ordinary draw path, exactly once. */
static ALWAYS_INLINE unsigned
impact_array(struct setup_context *s, const void *base, unsigned stride,
             unsigned count, bool strip, struct impact_batch *ready, int coord)
{
   const unsigned cull = s->cull_face;
   const bool ccw = s->softpipe->rasterizer->front_ccw;
   struct impact_batch *batch = ready;
   const float *uniform = NULL;
   unsigned last = 0;
   const uint8_t *input = base;
   const unsigned step = strip ? 1 : 3;
   for (unsigned i = 2; i < count; i += step, input += step * stride) {
      const bool flip = strip && (i & 1);
      const float (*a)[4] = (const float (*)[4])(input + flip * stride);
      const float (*b)[4] = (const float (*)[4])(input + !flip * stride);
      const float (*c)[4] = (const float (*)[4])(input + 2 * stride);
      const float det = calc_det(a, b, c);
      const unsigned face = ((det < 0) ^ ccw) ? PIPE_FACE_BACK : PIPE_FACE_FRONT;
      if ((face & cull) || !setup_sort_vertices(s, det, a, b, c))
         continue;
      if (!ready) {
         if (!batch) {
            batch = impact_begin(s, &uniform, &coord, 0);
            if (!batch || uniform || (strip && coord < 0))
               return i;
         } else if (!impact_reserve(batch, 1)) {
            return i;
         }
      }
      enum impact_reuse reuse = last ? IMPACT_SAME_IMAGE : IMPACT_NEW_DRAW;
      if (strip && last == i - 1)
         reuse = flip ? IMPACT_STRIP_ODD : IMPACT_STRIP_EVEN;
      if (!impact_append(s, batch, NULL, coord, reuse, a, b, c))
         return i;
      last = i;
   }
   return count;
}

unsigned
sp_setup_impact_array(struct setup_context *s, const void *base,
                      unsigned stride, unsigned count, bool strip)
{
   struct softpipe_context *sp = s->softpipe;
   if (count < 4 || sp->no_rast || sp->rasterizer->rasterizer_discard ||
       sp->rasterizer->flatshade ||
       sp->setup_info.attrib[0].interp != SP_INTERP_PERSPECTIVE ||
       !sp->framebuffer.cbufs[0] || !sp->framebuffer.cbufs[0]->texture ||
       !softpipe_resource(sp->framebuffer.cbufs[0]->texture)->impact_back)
      return 2;
   return impact_array(s, base, stride, count, strip, NULL, -1);
}

/* The draw module has validated the full strip or quad run, transformed all
 * vertices and checked clipping. Only smooth position / colour / texture
 * groups can share setup. Keep the ordinary last-vertex convention. */
bool
sp_impact_groups(struct setup_context *s, const float (*p)[4],
                 const uint16_t *lengths, unsigned runs, unsigned total)
{
   if (!s)
      return false;
   struct softpipe_context *sp = s->softpipe;
   if (sp->no_rast || sp->rasterizer->rasterizer_discard ||
       sp->rasterizer->flatshade || sp->rasterizer->flatshade_first ||
       sp->vertex_info.size != 12 ||
       sp->setup_info.attrib[0].interp != SP_INTERP_PERSPECTIVE ||
       sp->setup_info.attrib[0].src_index != 1)
      return false;

   const float *uniform = NULL;
   int coord = -1;
   struct impact_batch *batch = impact_begin(s, &uniform, &coord, 0);
   if (!batch || uniform || coord < 0 ||
       sp->setup_info.attrib[coord].src_index != 2 || !impact_reserve(batch, total))
      return false;

   if (!lengths) {
      /* Complete, unindexed quads. Follow sp_vbuf_draw_arrays and
       * keep vertex 3 last for triangles (0,1,3) and (1,2,3). */
      bool have_image = false;
      for (unsigned i = 0; i < total; i += 4, p += 12) {
         /* A culled first half cannot supply the shared edge. */
         enum impact_reuse reuse = have_image ? IMPACT_SAME_IMAGE : IMPACT_NEW_DRAW;
         for (unsigned k = 0; k < 2; ++k) {
            const float (*a)[4] = p + 3 * k;
            const float (*b)[4] = a + 3;
            const float (*c)[4] = p + 9;
            if (batch) {
               if (!setup_sort_vertices(s, calc_det(a, b, c), a, b, c))
                  continue;
               if (impact_append(s, batch, NULL, coord, reuse, a, b, c)) {
                  have_image = true;
                  reuse = IMPACT_QUAD_SECOND;
                  continue;
               }
               batch = NULL;
            }
            sp_setup_tri(s, a, b, c);
         }
      }
      return true;
   }
   for (unsigned j = 0; j < runs; ++j) {
      unsigned n = lengths[j];
      unsigned i = batch ? impact_array(s, p, 3 * sizeof(*p), n, true,
                                        batch, coord) : 2;
      if (i < n) {
         /* A software draw can resolve and detach the pending batch. */
         batch = NULL;
         for (; i < n; ++i)
            sp_setup_tri(s, p + 3 * (i - 2 + (i & 1)),
                         p + 3 * (i - 1 - (i & 1)), p + 3 * i);
      }
      p += 3 * n;
   }
   return true;
}

/* Preserve softpipe's clipped Bresenham coverage, including the omitted
 * last endpoint. Each covered sample becomes one triangle wholly inside
 * its pixel. This keeps the original draw order and depth test on the GE.
 * The equivalent one-pixel span is retained for readback and fallback. */
static bool
impact_line_quad(struct setup_context *s, const struct quad_header *q)
{
   const float *uniform = NULL;
   int coord = -1;
   struct impact_batch *b = impact_begin(s, &uniform, &coord, util_bitcount(q->inout.mask));
   if (!b)
      return false;
   struct hq4_frame *f = &b->draw.scene.frame;
   unsigned n = f->triangles;
   const unsigned flags = s->softpipe->depth_stencil->depth.writemask ? 0 : HQ4_KEEP_Z;
   for (unsigned j = 0; j < 4; ++j) {
      if (!(q->inout.mask & (1u << j)))
         continue;
      int x = q->input.x0 + (j & 1);
      int y = q->input.y0 + (j >> 1);
      float z = row_plane(&s->posCoef, 2, x, y);
      if ((unsigned)x >= f->width || (unsigned)y >= f->height || !(z >= 0 && z <= 1))
         return false;
      float w = uniform ? 1 : row_plane(&s->posCoef, 3, x, y);
      if (!isfinite(w) || w <= 0)
         return false;
      b->primitives[n].pixel = true;
      struct impact_primitive *p = &b->primitives[n].point;
      *p = (struct impact_primitive){
         .major = { .sx = x, .sy = y },
         .bottom = { .sx = x+1, .sy = y, .lines = 1 },
         .left = true, .uniform = true,
      };
      p->pos.a0[2] = z;
      for (unsigned k = 0; k < 4; k++) {
         float v = uniform ? uniform[k] : row_plane(&s->coef[0], k, x, y) / w;
         if (!isfinite(v))
            return false;
         p->color.a0[k] = v;
      }
      struct hq4_material *m = &b->materials[n];
      *m = (struct hq4_material){ .flags = flags };
      for (unsigned k = 0; k < 3; k++) {
         struct hq4_vertex *v = &b->vertices[3*n+k];
         float u = x + (k == 2 ? .5f : (float)k);
         float t = y + (k == 2);
         union fi vx = { .f = 2*u/f->width - 1 };
         union fi vy = { .f = 1 - 2*t/f->height };
         union fi vz = { .f = 2*z - 1 };
         v->xyz[0] = vx.ui;
         v->xyz[1] = vy.ui;
         v->xyz[2] = vz.ui;
         for (unsigned i = 0; i < 3; i++)
            v->rgb[i] = impact_rgb(p->color.a0[i]);
         m->alpha[k] = impact_rgb(p->color.a0[3]);
      }
      ++n;
   }
   /* Publish the entire quad together so a rejected lane is never drawn twice. */
   if (flags)
      f->version = HQ4_MATERIAL_VERSION;
   f->triangles = n;
   return true;
}

/* Only predict coverage for a matrix product identical to the one
 * GE11 uses. The calculation is column-major, in binary32, with
 * separate multiply and add. */
static inline bool
impact_same_product(const float (*c)[4], const struct hq4_lighting *l)
{
   float p[4][4], mv[4][4];
   memcpy(p, l->projection, sizeof(p));
   memcpy(mv, l->view, sizeof(mv));
   for (unsigned i = 0; i < 4; i++) {
      const float *v = mv[i];
      for (unsigned j = 0; j < 4; j++) {
         float t = p[0][j] * v[0];
         t += p[1][j] * v[1];
         t += p[2][j] * v[2];
         t += p[3][j] * v[3];
         if (t != c[i][j])
            return false;
      }
   }
   return true;
}

static bool
impact_have_objects(struct impact_batch *b)
{
   if (!b->objects) {
      b->objects = malloc(sizeof(*b->objects));
      if (!b->objects)
         return false;
      b->draw.lighting = (uintptr_t)b->objects->state;
   }
   return true;
}

static bool
impact_have_lists(struct impact_batch *b)
{
   struct hq4_list_scene *rec = &b->record;
   if (!b->lists) {
      b->lists = calloc(1, sizeof(*b->lists));
      if (!b->lists)
         return false;
      rec->objects = (uintptr_t)b->lists->saved;
      rec->mapped = (uintptr_t)b->lists->mapped;
      rec->runs = (uintptr_t)b->lists->run;
   }
   return true;
}

#include "impact-list.h"
#include "impact-pairs.h"

/* Queue a saved list or ordinary XYZ+normal triangles. Retain the
 * original shader and vertex data until unlink. For a list, leave
 * projection and two-sided lighting to the GE until a CPU read. */
bool
sp_impact_objects(struct setup_context *s, const struct hq4_lighting *l,
                  const float (*c)[4], const float *base, unsigned p,
                  const float (*pos)[4], unsigned count, bool both,
                  const uint16_t *idx, const struct impact_key *key)
{
   struct softpipe_context *sp = s->softpipe;
   const struct pipe_framebuffer_state *fb = &sp->framebuffer;
   const struct pipe_viewport_state *vp = sp->viewports;
   const struct pipe_rasterizer_state *rs = sp->rasterizer;
   const float *uniform = NULL;
   int coord = -1;
   const bool quads = both && !idx;
   const unsigned tris = key ? key->span->triangles :
                         count / (quads ? 2 : 3);
   const bool test_samples = fb->width <= 1280 && fb->height <= 1024 &&
                             impact_same_product(c, l);
   struct impact_batch *b;
   if (key && key->bind->replay) {
      /* Only append to the same live list batch. A read, clear or
       * fallback can detach the color or depth tile cache. */
      b = sp->cbuf_cache[0]->impact;
      if (!b || b->offered || b->depth != sp->zsbuf_cache || b->depth->impact != b ||
          !b->record.nruns || !b->objects || s->rows ||
          !test_samples || !impact_reserve(b, 1))
         return false;
   } else {
      if (sp->no_rast || !rs || !sp->depth_stencil || !sp->blend ||
          rs->rasterizer_discard || rs->flatshade ||
          !sp->depth_stencil->depth.writemask || sp->blend->rt[0].blend_enable ||
          sp->setup_info.attrib[0].interp != SP_INTERP_PERSPECTIVE ||
          sp->setup_info.attrib[0].src_index != 1 ||
          vp->scale[0] != fb->width * 0.5f || vp->scale[1] != fb->height * -0.5f ||
          vp->translate[0] != fb->width * 0.5f || vp->translate[1] != fb->height * 0.5f ||
          vp->scale[2] != 0.5f || vp->translate[2] != 0.5f)
         return false;
      b = impact_begin(s, &uniform, &coord, 0);
      if (!b || uniform || (key && key->texture ?
          coord < 0 || sp->setup_info.attrib[coord].src_index != 2 : coord >= 0) ||
          (key ? !test_samples : !impact_reserve(b, tris)))
         return false;
   }
   if (!impact_have_objects(b))
      return false;
   unsigned index = b->draw.count;
   const size_t size = sizeof(b->objects->shader[0]);
   if (!index || memcmp(b->objects->shader[index - 1], c, size) ||
       memcmp(&b->objects->state[index - 1], l, sizeof(*l))) {
      if (index >= HQ4_MAX_LIGHTING)
         return false;
      b->objects->state[index] = *l;
      memcpy(b->objects->shader[index], c, size);
      index++;
   }
   const bool reverse = rs->front_ccw ^ (rs->cull_face == PIPE_FACE_FRONT);
   const unsigned first = b->draw.scene.frame.triangles;
   if (key) {
      unsigned flags = reverse ? HQ4_LIST_CCW : 0;
      if (both)
         flags |= HQ4_LIST_TWO_SIDE;
      else if (!rs->cull_face)
         flags |= HQ4_LIST_OPEN;
      if (key->bind->replay)
         flags = key->bind->saved.flags;
      else
         key->bind->saved.flags = flags;
      if (!impact_queue(b, key, base, tris, c, index, flags, sp))
         return false;
      b->draw.count = index;
      if (!first) {
         b->color->impact = b->depth->impact = b;
         softpipe_resource(fb->cbufs[0]->texture)->held_rows = b->color;
         softpipe_resource(fb->zsbuf->texture)->held_rows = b->depth;
      }
      return true;
   }
   const float scale = 2.0f / fb->height;
   for (unsigned t = 0; t < tris; ++t) {
      /* Softpipe's quads use the (0,1,3), (1,2,3) diagonal. */
      const unsigned j = quads ? (t / 2) * 4 + (t & 1) : 3 * t;
      const float (*v[3])[4] = {
         pos + (idx ? idx[j] : j),
         pos + (idx ? idx[j + 1] : j + 1),
         pos + (idx ? idx[j + 2] : j + 2 + (quads && !(t & 1)))
      };
      const float det = calc_det(v[0], v[1], v[2]);
      if (!both && (det < 0) != reverse)
         continue;
      if (test_samples &&
          impact_misses_samples(*v[0], *v[1], *v[2]) &&
          (*v[0])[3] <= 65536 && (*v[1])[3] <= 65536 && (*v[2])[3] <= 65536)
         continue;
      if (!setup_sort_vertices(s, det, v[0], v[1], v[2]))
         continue;
      const bool flip = both && (rs->front_ccw ? det > 0 : det < 0);
      const unsigned n = b->draw.scene.frame.triangles++;
      struct hq4_material *m = &b->materials[n];
      m->flags = HQ4_LIT;
      m->texture = index;
      struct impact_pending *saved = &b->primitives[n];
      saved->pixel = false;
      saved->tri.oneoverarea = s->oneoverarea;
      saved->tri.uniform = false;
      const float (*sorted[3])[4] = { s->vmin, s->vmid, s->vmax };
      for (unsigned k = 0; k < 3; ++k) {
         /* The packed record is either position, normal or the reverse. */
         const float *src = base + 6 * (v[k] - pos);
         struct hq4_vertex *obj = &b->vertices[3 * n + k];
         obj->xyz[0] = obj->xyz[2] = 0;
         obj->xyz[1] = fui(CLAMP(1.0f - scale * (*v[k])[1], -1.0f, 1.0f));
         /* Both triples are word aligned. Make that visible to the
          * MIPS compiler so it can avoid unaligned byte-copy pairs. */
         const float *position = src + p, *normal = src + (3 - p);
         const uint32_t sign = flip ? 0x80000000u : 0;
         obj->rgb[0] = fui(position[0]);
         obj->rgb[1] = fui(position[1]);
         obj->rgb[2] = fui(position[2]);
         m->stq[k][0] = fui(normal[0]) ^ sign;
         m->stq[k][1] = fui(normal[1]) ^ sign;
         m->stq[k][2] = fui(normal[2]) ^ sign;
         m->alpha[k] = fui(1.0f);
         COPY_4V(saved->tri.v[k][0], sorted[k][0]);
         saved->tri.order[k] = sorted[k] == v[0] ? 0 : sorted[k] == v[1] ? 1 : 2;
      }
   }
   if (first != b->draw.scene.frame.triangles) {
      b->draw.count = index;
      if (!first) {
         b->color->impact = b->depth->impact = b;
         softpipe_resource(fb->cbufs[0]->texture)->held_rows = b->color;
         softpipe_resource(fb->zsbuf->texture)->held_rows = b->depth;
      }
   }
   return true;
}
