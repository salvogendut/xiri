/* Included by sp_setup.c after struct setup_context. Keep Mesa's edge
 * walking, clipping, interpolation coefficients and all unsupported draws.
 */
#include "tgsi/tgsi_parse.h"
#include "sp_texture.h"
#include "sp_tile_cache.h"
#include "row-queue.h"
#include <stdio.h>

static bool
row_mapped(struct softpipe_tile_cache *tc, struct pipe_surface *s,
           const struct pipe_framebuffer_state *fb)
{
   return tc && tc->surface == s && s && s->texture &&
          tc->num_maps == 1 && tc->transfer_map && tc->transfer_map[0] &&
          tc->transfer && tc->transfer[0] &&
          tc->transfer[0]->stride >= 4 * fb->width &&
          !(tc->transfer[0]->stride & 3) &&
          s->width == fb->width && s->height == fb->height &&
          s->format == s->texture->format && s->texture->nr_samples <= 1 &&
          s->texture->target == PIPE_TEXTURE_2D;
}

/* Return a constant color or a perspective-correct primary color. Reject
 * all side effects, partial writes, nonidentity swizzles and modifiers.
 */
static unsigned
row_shader(struct softpipe_context *sp, const float **uniform)
{
   const struct tgsi_exec_machine *m = sp->fs_machine;
   const struct tgsi_shader_info *info = &sp->fs_variant->info;
   if (!m || m->Tokens != sp->fs_variant->tokens || !m->Instructions || m->NumInstructions != 2 ||
       info->num_outputs != 1 || info->output_semantic_name[0] != TGSI_SEMANTIC_COLOR ||
       info->output_semantic_index[0] != 0 ||
       m->Instructions[1].Instruction.Opcode != TGSI_OPCODE_END ||
       m->Instructions[1].Instruction.NumDstRegs || m->Instructions[1].Instruction.NumSrcRegs)
      return 0;
   const struct tgsi_full_instruction *mov = &m->Instructions[0];
   const struct tgsi_instruction op = mov->Instruction;
   const struct tgsi_src_register src = mov->Src[0].Register;
   const struct tgsi_dst_register dst = mov->Dst[0].Register;
   if (op.Opcode != TGSI_OPCODE_MOV || op.Saturate || op.Precise || op.Memory ||
       op.Texture || op.Label || op.NumSrcRegs != 1 || op.NumDstRegs != 1 ||
       dst.File != TGSI_FILE_OUTPUT || dst.Index || dst.Dimension || dst.Indirect ||
       dst.WriteMask != TGSI_WRITEMASK_XYZW ||
       src.Indirect || src.Absolute || src.Negate || src.SwizzleX != 0 ||
       src.SwizzleY != 1 || src.SwizzleZ != 2 || src.SwizzleW != 3)
      return 0;
   if (src.File == TGSI_FILE_CONSTANT && !info->num_inputs && src.Index >= 0 &&
       (!src.Dimension || (!mov->Src[0].Dimension.Indirect &&
                           !mov->Src[0].Dimension.Dimension &&
                           !mov->Src[0].Dimension.Index)) &&
       sp->mapped_constants[PIPE_SHADER_FRAGMENT][0] &&
       sp->const_buffer_size[PIPE_SHADER_FRAGMENT][0] >= (src.Index + 1u) * 4 * sizeof(float)) {
      *uniform = (const float *)sp->mapped_constants[PIPE_SHADER_FRAGMENT][0] + src.Index * 4;
      return 1;
   }
   if (src.File == TGSI_FILE_INPUT && !src.Index && !src.Dimension &&
       info->num_inputs == 1 && info->input_semantic_name[0] == TGSI_SEMANTIC_COLOR &&
       info->input_semantic_index[0] == 0 &&
       info->input_interpolate_loc[0] == TGSI_INTERPOLATE_LOC_CENTER &&
       !info->input_cylindrical_wrap[0] &&
       (info->input_interpolate[0] == TGSI_INTERPOLATE_PERSPECTIVE ||
        (info->input_interpolate[0] == TGSI_INTERPOLATE_COLOR &&
         !sp->rasterizer->flatshade)))
      return 2;
   return 0;
}

static inline uint32_t
row_pack(const float *rgba, bool alpha)
{
   return (uint32_t)float_to_ubyte(rgba[0]) |
          ((uint32_t)float_to_ubyte(rgba[1]) << 8) |
          ((uint32_t)float_to_ubyte(rgba[2]) << 16) |
          (alpha ? (uint32_t)float_to_ubyte(rgba[3]) << 24 : 0);
}

static void
row_prepare(struct setup_context *setup)
{
   struct softpipe_context *sp = setup->softpipe;
   const struct pipe_framebuffer_state *fb = &sp->framebuffer;
   struct pipe_surface *cs = fb->cbufs[0], *zs = fb->zsbuf;
   const struct pipe_depth_stencil_alpha_state *ds = sp->depth_stencil;
   struct softpipe_tile_cache *c = sp->cbuf_cache[0], *z = sp->zsbuf_cache;
   const float *uniform = NULL;
   struct newport_frame *f;
   setup->rows = NULL;
   if (fb->nr_cbufs != 1 || !cs || !cs->texture)
      return;
   f = softpipe_resource(cs->texture)->newport;
   if (!f || !f->rows || !f->cleared || !zs || !ds || !sp->blend ||
       !sp->fs_variant || !sp->rasterizer || sp->no_rast ||
       sp->active_query_count || sp->active_statistics_queries ||
       sp->layer_slot > 0 || sp->viewport_index_slot > 0 ||
       sp->blend->logicop_enable || sp->blend->rt[0].blend_enable ||
       sp->blend->rt[0].colormask != PIPE_MASK_RGBA ||
       ds->alpha.enabled || ds->stencil[0].enabled || ds->stencil[1].enabled ||
       !ds->depth.enabled || !ds->depth.writemask || ds->depth.func != PIPE_FUNC_LEQUAL ||
       !sp->rasterizer->depth_clip_near || !sp->rasterizer->depth_clip_far ||
       sp->rasterizer->poly_stipple_enable || sp->rasterizer->poly_smooth ||
       sp->rasterizer->rasterizer_discard ||
       (cs->format != PIPE_FORMAT_RGBX8888_UNORM && cs->format != PIPE_FORMAT_RGBA8888_UNORM) ||
       zs->format != PIPE_FORMAT_Z32_UNORM ||
       !row_mapped(c, cs, fb) || !row_mapped(z, zs, fb) ||
       !row_shader(sp, &uniform))
      return;
   setup->rows = f;
   setup->row_alpha = cs->format == PIPE_FORMAT_RGBA8888_UNORM;
   setup->row_uniform = uniform != NULL;
   if (uniform)
      setup->row_color = row_pack(uniform, setup->row_alpha);
}

/* Resolve all pending clears and evict dirty tiles before direct writes.
 * A later ordinary tile access reloads the mapped pixels and disables
 * this shortcut until the cache has been drained again.
 */
static inline uint32_t *
row_buffer(struct softpipe_tile_cache *tc, unsigned y)
{
   if (!tc->rows_current) {
      sp_flush_tile_cache(tc);
      tc->rows_current = true;
   }
   return (uint32_t *)((uint8_t *)tc->transfer_map[0] + (size_t)y * tc->transfer[0]->stride);
}

/* Match Mesa's 2x2 quad evaluation, especially for odd x or y. */
static inline float
row_plane(const struct tgsi_interp_coef *c, unsigned k, int x, int y)
{
   float value = c->a0[k] + c->dadx[k] * (float)(x & ~1) + c->dady[k] * (float)(y & ~1);
   if (x & 1)
      value += c->dadx[k];
   if (y & 1)
      value += c->dady[k];
   return value;
}

static inline uint32_t
row_shade(const struct setup_context *setup, int x, int y)
{
   const struct tgsi_interp_coef *rgb = &setup->coef[0];
   float rgba[4];
   float w = row_plane(&setup->posCoef, 3, x, y);
   for (unsigned k = 0; k < (setup->row_alpha ? 4 : 3); ++k)
      rgba[k] = row_plane(rgb, k, x, y) / w;
   return row_pack(rgba, setup->row_alpha);
}

/* The vertex bounds are merely an optimization. Recheck every emitted
 * row against them, including the half-pixel and scissor edge cases. */
static void
row_color_prepare(struct setup_context *setup, float det)
{
   const struct pipe_framebuffer_state *fb = &setup->softpipe->framebuffer;
   struct row_bounds *b = &setup->row_box;
   setup->row_constant = setup->row_uniform;
   if (setup->row_uniform || !(fabsf(det) >= 16.0f))
      return;
   float x0 = MIN3(setup->vmin[0][0], setup->vmid[0][0], setup->vmax[0][0]);
   float x1 = MAX3(setup->vmin[0][0], setup->vmid[0][0], setup->vmax[0][0]);
   b->x0 = (int)CLAMP(x0 - 2, 0, (int)fb->width);
   b->x1 = (int)CLAMP(x1 + 2, 0, (int)fb->width);
   b->y0 = (int)CLAMP(setup->vmin[0][1] - 2, 0, (int)fb->height);
   b->y1 = (int)CLAMP(setup->vmax[0][1] + 2, 0, (int)fb->height);
   if (b->x1 > b->x0 && b->y1 > b->y0)
      setup->row_constant = row_constant(&setup->coef[0], &setup->posCoef, *b,
                                         setup->row_alpha, &setup->row_color);
}

static void
row_depth_prepare(struct setup_context *setup)
{
   struct softpipe_context *sp = setup->softpipe;
   struct softpipe_tile_cache *z = sp->zsbuf_cache;
   const struct tgsi_interp_coef *c = &setup->posCoef;
   setup->row_plane_index = 0;
   if (!setup->rows->intervals)
      return;
   if (z->row_clear && (uint32_t)z->clear_val == UINT32_MAX &&
       sp->framebuffer.width <= ROW_WIDTH && sp->framebuffer.height <= ROW_HEIGHT) {
      if (!z->visibility)
         z->visibility = MALLOC_STRUCT(row_visibility);
      if (!z->visibility)
         return;
      row_reset(z->visibility, sp->framebuffer.width, sp->framebuffer.height);
      memset(z->clear_flags, 0, z->clear_flags_size);
      z->row_clear = false;
      z->row_pending = true;
      softpipe_resource(z->transfer[0]->resource)->held_rows = z;
      struct softpipe_tile_cache *cbuf = sp->cbuf_cache[0];
      if (setup->rows->compose && cbuf->row_clear) {
         memset(cbuf->clear_flags, 0, cbuf->clear_flags_size);
         cbuf->row_clear = false;
         softpipe_resource(cbuf->transfer[0]->resource)->held_rows = cbuf;
         cbuf->row_partner = z;
         z->row_partner = cbuf;
      }
   }
   if (z->row_pending) {
      unsigned i = row_add_plane(z->visibility, c->a0[2], c->dadx[2], c->dady[2]);
      setup->row_plane_index = i;
      if (i && z->row_partner)
         z->visibility->paint[i] = (struct row_paint){
            setup->row_constant ? setup->row_color : 0, setup->row_constant
         };
   }
}

static void
row_write(struct setup_context *setup, uint32_t *color, int x, int end, int y)
{
   struct newport_frame *f = setup->rows;
   f->passed += end - x;
   if (setup->row_flat) {
      uint32_t v = setup->row_color;
      if (f->fifo)
         row_emit(f, x, end, y, v & 0x00ffffffu);
      for (; x + 7 < end; x += 8) {
         color[x] = color[x+1] = color[x+2] = color[x+3] = v;
         color[x+4] = color[x+5] = color[x+6] = color[x+7] = v;
      }
      for (; x < end; ++x)
         color[x] = v;
      return;
   }
   int run = x;
   uint32_t rgb = 0;
   for (; x < end; ++x) {
      color[x] = row_shade(setup, x, y);
      uint32_t v = color[x] & 0x00ffffffu;
      if (f->fifo && rgb != v) {
         if (run < x)
            row_emit(f, run, x, y, rgb);
         run = x;
         rgb = v;
      }
   }
   if (f->fifo)
      row_emit(f, run, end, y, rgb);
}

static bool
row_intervals(struct setup_context *setup, uint32_t *color, int x, int end, int y)
{
   struct row_visibility *v = setup->softpipe->zsbuf_cache->visibility;
   struct row_hits *hits = &v->hits;
   if (!row_visible(v, setup->row_plane_index, x, end, y, hits))
      return false;
   if (setup->softpipe->zsbuf_cache->row_partner) {
      if (!setup->row_flat || setup->rows->stats) {
         for (unsigned i = 0; i < hits->count; i += 2) {
            setup->rows->passed += hits->ends[i+1] - hits->ends[i];
            if (!setup->row_flat)
               for (int k = hits->ends[i]; k < hits->ends[i+1]; ++k)
                  color[k] = row_shade(setup, k, y);
         }
      }
   } else {
      for (unsigned i = 0; i < hits->count; i += 2)
         row_write(setup, color, hits->ends[i], hits->ends[i+1], y);
   }
   ++setup->rows->compressed;
   return true;
}

/* Do not approximate the depth slope by incrementing a row accumulator.
 * Re-evaluate the even pixel of each pair, just as the TGSI quad does.
 */
static inline void
row_solid_pixel(struct newport_frame *f, int x, int y, uint32_t v,
                uint32_t *color, uint32_t *depth, uint32_t value,
                int *run, unsigned *passed)
{
   if (v <= depth[x]) {
      depth[x] = v;
      color[x] = value;
      ++*passed;
      if (*run < 0)
         *run = x;
   } else if (*run >= 0) {
      if (f->fifo)
         row_emit(f, *run, x, y, value & 0x00ffffffu);
      *run = -1;
   }
}

static unsigned
row_solid(struct setup_context *setup, int start, int end, int y,
          uint32_t *color, uint32_t *depth)
{
   const struct tgsi_interp_coef *z = &setup->posCoef;
   const float dx = z->dadx[2], dy = z->dady[2], offset = dy * (float)(y & ~1);
   const float odd = y & 1 ? dy : 0.0f;
   const uint32_t value = setup->row_color;
   int x = start, run = -1;
   unsigned passed = 0;
   struct newport_frame *f = setup->rows;
   if (x & 1) {
      row_solid_pixel(f, x, y, z32_from_float(row_plane(z, 2, x, y)),
                      color, depth, value, &run, &passed);
      ++x;
   }
   for (; x + 1 < end; x += 2) {
      const float v = z->a0[2] + dx * (float)x + offset;
      row_solid_pixel(f, x, y, z32_from_float(v + odd),
                      color, depth, value, &run, &passed);
      row_solid_pixel(f, x+1, y, z32_from_float(v + dx + odd),
                      color, depth, value, &run, &passed);
   }
   if (x < end)
      row_solid_pixel(f, x, y, z32_from_float(row_plane(z, 2, x, y)),
                      color, depth, value, &run, &passed);
   if (f->fifo && run >= 0)
      row_emit(f, run, end, y, value & 0x00ffffffu);
   return passed;
}

static __attribute__((noinline)) void
row_draw_general(struct setup_context *setup, int start, int end, int y)
{
   struct softpipe_context *sp = setup->softpipe;
   struct newport_frame *f = setup->rows;
   struct softpipe_tile_cache *c = sp->cbuf_cache[0];
   const struct row_bounds *box = &setup->row_box;
   setup->row_flat = setup->row_uniform || (setup->row_constant &&
      start >= box->x0 && end <= box->x1 && y >= box->y0 && y < box->y1);
   if (c->row_partner && setup->row_constant && !setup->row_flat)
      sp_resolve_rows(c);
   uint32_t *color = c->row_partner ?
      (uint32_t *)((uint8_t *)c->transfer_map[0] + (size_t)y * c->transfer[0]->stride) :
      row_buffer(c, y);
   ++f->runs;
   f->pixels += end - start;
   if (setup->row_alpha)
      f->alpha += end - start;
   if (setup->row_flat)
      f->uniform += end - start;
   if (sp->zsbuf_cache->row_pending && row_intervals(setup, color, start, end, y))
      return;
   uint32_t *depth = row_buffer(sp->zsbuf_cache, y);
   if (setup->row_flat) {
      f->passed += row_solid(setup, start, end, y, color, depth);
      return;
   }
   unsigned passed = 0;
   int run = -1;
   uint32_t rgb = 0;
   for (int x = start; x < end; ++x) {
      uint32_t v = z32_from_float(row_plane(&setup->posCoef, 2, x, y));
      if (v <= depth[x]) {
         depth[x] = v;
         color[x] = row_shade(setup, x, y);
         ++passed;
         if (f->fifo) {
            uint32_t value = color[x] & 0x00ffffffu;
            if (run < 0 || rgb != value) {
               if (run >= 0)
                  row_emit(f, run, x, y, rgb);
               run = x;
               rgb = value;
            }
         }
      } else if (run >= 0) {
         row_emit(f, run, x, y, rgb);
         run = -1;
      }
   }
   if (run >= 0)
      row_emit(f, run, end, y, rgb);
   f->passed += passed;
}

/* A certified solid face needs only a visibility update until first
 * use. Keep the four binary32 edge terms out of the list traversal. */
static __attribute__((noinline)) int
row_sweep(struct setup_context *setup, const struct edge *le, const struct edge *re,
          int sy, int y, int finish, int minx, int maxx)
{
   struct row_visibility *v = setup->softpipe->zsbuf_cache->visibility;
   const struct row_bounds *box = &setup->row_box;
   int x0 = setup->row_uniform ? minx : box->x0;
   int x1 = setup->row_uniform ? maxx : box->x1;
   if (!setup->row_uniform && (sy + y < box->y0 || sy + finish > box->y1))
      return y;
   unsigned plane = setup->row_plane_index;
   if (!plane)
      return y;
   /* Leave clipped rows to Mesa's edge walk. The caller resumes at the
    * first row that needs clipping or a general depth test. */
   if (x0 < minx)
      x0 = minx;
   if (x1 > maxx)
      x1 = maxx;
   const float start = le->sx, finish_x = re->sx;
   const float ls = le->dxdy, rs = re->dxdy;
   for (; y < finish; ++y) {
      int left = (int)(start + y * ls);
      int right = (int)(finish_x + y * rs);
      if (left < right && (left < x0 || right > x1 ||
          !row_visible(v, plane, left, right, y + sy, NULL)))
         break;
   }
   return y;
}
