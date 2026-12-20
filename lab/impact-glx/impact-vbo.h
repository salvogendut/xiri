/* Included after the vertex and Begin/End handlers in vbo_exec_api.c. */
#include "impact-loader.h"

/* A GLX run may use the packed buffer only once Mesa has already set up
 * exactly these three attributes. Keep format changes, display lists,
 * mapping, wrap and primitive continuation in the ordinary VBO code. */
unsigned
impact_submit(void *dispatch, const uint32_t *texcoord, const uint32_t *normal,
              const uint32_t *position, unsigned count)
{
   GET_CURRENT_CONTEXT(ctx);
   struct _glapi_table *d = dispatch;
   if (!count || !ctx || !d || ctx->CompileFlag || !_mesa_inside_begin_end(ctx) ||
       d != ctx->BeginEnd || GET_Normal3fv(d) != vbo_Normal3fv ||
       GET_TexCoord2fv(d) != vbo_TexCoord2fv || GET_Vertex3fv(d) != vbo_Vertex3fv)
      return 0;

   struct vbo_exec_context *exec = &vbo_context(ctx)->exec;
   const unsigned p = VBO_ATTRIB_POS, n = VBO_ATTRIB_NORMAL, t = VBO_ATTRIB_TEX0;
   if (exec->vtx.enabled != (BITFIELD64_BIT(p) | BITFIELD64_BIT(n) |
                             BITFIELD64_BIT(t)) ||
       exec->vtx.vertex_size != 8 || exec->vtx.active_sz[p] != 3 ||
       exec->vtx.active_sz[n] != 3 || exec->vtx.active_sz[t] != 2 ||
       exec->vtx.attrtype[p] != GL_FLOAT || exec->vtx.attrtype[n] != GL_FLOAT ||
       exec->vtx.attrtype[t] != GL_FLOAT || !exec->vtx.buffer_ptr ||
       !(ctx->Driver.NeedFlush & FLUSH_UPDATE_CURRENT) ||
       exec->vtx.vert_count + 1 >= exec->vtx.max_vert)
      return 0;

   /* The vertex that fills the buffer must still call vbo_exec_vtx_wrap.
    * Mesa can lay out attributes in the order they were first enabled. */
   const unsigned room = exec->vtx.max_vert - exec->vtx.vert_count - 1;
   count = MIN2(count, room);
   const unsigned ip = exec->vtx.attrptr[p] - exec->vtx.vertex;
   const unsigned in = exec->vtx.attrptr[n] - exec->vtx.vertex;
   const unsigned it = exec->vtx.attrptr[t] - exec->vtx.vertex;
   fi_type *dst = exec->vtx.buffer_ptr;
   for (unsigned i = 0; i < count; ++i, dst += 8) {
      /* GLX checked alignment. Keep the original float bits and use
       * ordinary word accesses on MIPS, including for negative zero. */
      const unsigned off = i * IMPACT_VERTEX_WORDS;
      for (unsigned j = 0; j < 3; ++j) {
         dst[ip+j].u = position[off+j];
         dst[in+j].u = normal[off+j];
      }
      dst[it].u = texcoord[off];
      dst[it+1].u = texcoord[off+1];
   }

   /* Match the final three ATTR_UNION calls, including the current normal
    * and texture coordinates inherited by later standalone vertices. */
   for (unsigned i = 0; i < 8; ++i)
      exec->vtx.vertex[i] = (dst - 8)[i];
   exec->vtx.buffer_ptr = dst;
   exec->vtx.vert_count += count;
   ctx->Driver.NeedFlush |= FLUSH_STORED_VERTICES | FLUSH_UPDATE_CURRENT;
   return count;
}

/* Called only just after impact_submit. A native GLX End immediately
 * followed by Begin(TRIANGLE_STRIP) needs another primitive record, but
 * no change to dispatch tables or attributes. Leave a three-vertex strip
 * to Mesa's triangle conversion and a full buffer to its flush path. */
unsigned
impact_restart(void *dispatch)
{
   GET_CURRENT_CONTEXT(ctx);
   if (!ctx || !dispatch || ctx->Driver.CurrentExecPrimitive != GL_TRIANGLE_STRIP ||
       ctx->NewState || ctx->CompileFlag || dispatch != ctx->BeginEnd ||
       ctx->Exec != ctx->BeginEnd || ctx->CurrentClientDispatch != ctx->Exec ||
       GET_Begin(ctx->OutsideBeginEnd) != vbo_exec_Begin ||
       GET_End(ctx->BeginEnd) != vbo_exec_End ||
       (MESA_DEBUG_FLAGS & DEBUG_ALWAYS_FLUSH))
      return 0;

   struct vbo_exec_context *exec = &vbo_context(ctx)->exec;
   if (!exec->vtx.prim_count || exec->vtx.prim_count >= VBO_MAX_PRIM)
      return 0;
   struct _mesa_prim *prim = &exec->vtx.prim[exec->vtx.prim_count - 1];
   if (!prim->begin || prim->end || prim->mode != GL_TRIANGLE_STRIP ||
       prim->start + 3 >= exec->vtx.vert_count)
      return 0;

   prim[1] = *prim;
   prim[1].start = exec->vtx.vert_count;
   prim[1].count = 0;
   prim->count = exec->vtx.vert_count - prim->start;
   prim->end = 1;
   exec->vtx.prim_count++;
   return 1;
}
