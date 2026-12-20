/* Fixed-function TGSI specialization for the MesaLib.old draw executor.
 * Included by draw_vs_exec.c. No assumptions about the application, matrix,
 * normal, material, light, vertex stride or input ordering within a draw.
 */
#include <stdio.h>
#include "util/u_debug.h"

enum transform_kind {
   TRANSFORM_NONE, TRANSFORM_POSITION, TRANSFORM_LIT,
   TRANSFORM_TWO_LIGHTS, TRANSFORM_TWO_LIGHTS_TEX
};

struct transform_op {
   unsigned opcode, sources;
   struct tgsi_dst_register dst;
   struct tgsi_src_register src[3];
};

/* Use the register layout of this Mesa version for the pattern, including
 * the separate constant-buffer dimension. Reject all indirect addressing.
 */
#define TX_D(f,i,m) { .File = TGSI_FILE_##f, .Index = i, .WriteMask = TGSI_WRITEMASK_##m }
#define TX_S(f,i,d,x,y,z,w,a) { .File = TGSI_FILE_##f, .Index = i, .Dimension = d, \
   .SwizzleX = x, .SwizzleY = y, .SwizzleZ = z, .SwizzleW = w, .Absolute = a }
#define TX_COORD(n) TX_S(INPUT,0,0,n,n,n,n,0)
#define TX_NORMAL TX_S(INPUT,1,0,0,1,2,3,0)
#define TX_C(i) TX_S(CONSTANT,i,1,0,1,2,3,0)
#define TX_T(i) TX_S(TEMPORARY,i,0,0,1,2,3,0)
#define TX_SCALE(n) TX_S(TEMPORARY,1,0,n,n,n,n,0)
#define TX_TMP(i) TX_D(TEMPORARY,i,XYZW)
#define TX_LIGHT(i, dst) \
   { TGSI_OPCODE_DP3, 2, TX_D(TEMPORARY,2,X), { TX_T(0), TX_C(i) } }, \
   { TGSI_OPCODE_DP3, 2, TX_D(TEMPORARY,2,Y), { TX_T(0), TX_C(i+2) } }, \
   { TGSI_OPCODE_LIT, 1, TX_TMP(1), { TX_T(2) } }, \
   { TGSI_OPCODE_ADD, 2, TX_TMP(3), { TX_C(i+3), TX_T(3) } }, \
   { TGSI_OPCODE_MAD, 3, TX_TMP(3), { TX_SCALE(1), TX_C(i+4), TX_T(3) } }, \
   { TGSI_OPCODE_MAD, 3, dst, { TX_SCALE(2), TX_C(i+5), TX_T(3) } }

static const struct transform_op transform_program[] = {
   { TGSI_OPCODE_MUL, 2, TX_TMP(0), { TX_COORD(0), TX_C(0) } },
   { TGSI_OPCODE_MAD, 3, TX_TMP(0), { TX_COORD(1), TX_C(1), TX_T(0) } },
   { TGSI_OPCODE_MAD, 3, TX_TMP(0), { TX_COORD(2), TX_C(2), TX_T(0) } },
   { TGSI_OPCODE_MAD, 3, TX_D(OUTPUT,0,XYZW), { TX_COORD(3), TX_C(3), TX_T(0) } },
   { TGSI_OPCODE_DP3, 2, TX_D(TEMPORARY,1,X), { TX_NORMAL, TX_NORMAL } },
   { TGSI_OPCODE_RSQ, 1, TX_D(TEMPORARY,1,X), { TX_S(TEMPORARY,1,0,0,1,2,3,1) } },
   { TGSI_OPCODE_MUL, 2, TX_TMP(0), { TX_NORMAL, TX_SCALE(0) } },
   { TGSI_OPCODE_MOV, 1, TX_D(TEMPORARY,2,W), { TX_S(CONSTANT,4,1,0,0,0,0,0) } },
   { TGSI_OPCODE_MOV, 1, TX_TMP(3), { TX_C(5) } },
   { TGSI_OPCODE_MOV, 1, TX_D(OUTPUT,1,XYZW), { TX_T(3) } },
   TX_LIGHT(6, TX_D(OUTPUT,1,XYZ))
};

/* The two-light variant shares the four position instructions above.
 * The final texture coordinate copy is optional. */
static const struct transform_op transform_two_lights[] = {
   { TGSI_OPCODE_DP3, 2, TX_D(TEMPORARY,0,X), { TX_NORMAL, TX_C(4) } },
   { TGSI_OPCODE_DP3, 2, TX_D(TEMPORARY,0,Y), { TX_NORMAL, TX_C(5) } },
   { TGSI_OPCODE_DP3, 2, TX_D(TEMPORARY,0,Z), { TX_NORMAL, TX_C(6) } },
   { TGSI_OPCODE_DP3, 2, TX_D(TEMPORARY,1,X), { TX_T(0), TX_T(0) } },
   { TGSI_OPCODE_RSQ, 1, TX_D(TEMPORARY,1,X), { TX_S(TEMPORARY,1,0,0,1,2,3,1) } },
   { TGSI_OPCODE_MUL, 2, TX_TMP(0), { TX_T(0), TX_SCALE(0) } },
   { TGSI_OPCODE_MOV, 1, TX_D(TEMPORARY,2,W), { TX_S(CONSTANT,7,1,0,0,0,0,0) } },
   { TGSI_OPCODE_MOV, 1, TX_TMP(3), { TX_C(8) } },
   { TGSI_OPCODE_MOV, 1, TX_D(OUTPUT,1,XYZW), { TX_T(3) } },
   TX_LIGHT(9, TX_TMP(3)),
   TX_LIGHT(15, TX_D(OUTPUT,1,XYZ)),
   { TGSI_OPCODE_MOV, 1, TX_D(OUTPUT,2,XYZW), { TX_S(INPUT,2,0,0,1,2,3,0) } }
};

#undef TX_LIGHT
#undef TX_D
#undef TX_S
#undef TX_COORD
#undef TX_NORMAL
#undef TX_C
#undef TX_T
#undef TX_SCALE
#undef TX_TMP

static bool
transform_op_matches(const struct tgsi_full_instruction *op, const struct transform_op *want)
{
   const struct tgsi_instruction *h = &op->Instruction;
   if (h->Saturate || h->Precise || h->Memory || h->Texture || h->Label)
      return false;
   if (!want)
      return h->Opcode == TGSI_OPCODE_END && !h->NumDstRegs && !h->NumSrcRegs;
   if (h->Opcode != want->opcode || h->NumSrcRegs != want->sources ||
       h->NumDstRegs != 1 || memcmp(&op->Dst[0].Register, &want->dst, sizeof(want->dst)))
      return false;
   for (unsigned j = 0; j < want->sources; ++j) {
      const struct tgsi_full_src_register *s = &op->Src[j];
      if (memcmp(&s->Register, &want->src[j], sizeof(s->Register)) ||
          (s->Register.Dimension && (s->Dimension.Index != 0 ||
           s->Dimension.Indirect || s->Dimension.Dimension)))
         return false;
   }
   return true;
}

static enum transform_kind
transform_match(const struct tgsi_exec_machine *m, const struct tgsi_shader_info *info)
{
   const unsigned count = m->NumInstructions;
   enum transform_kind kind;
   const unsigned pair = 4 + ARRAY_SIZE(transform_two_lights);
   if (count == 5)
      kind = TRANSFORM_POSITION;
   else if (count == ARRAY_SIZE(transform_program) + 1)
      kind = TRANSFORM_LIT;
   else if ((count == pair || count == pair + 1) &&
            debug_get_bool_option("XIRI_IMPACT", FALSE))
      kind = count == pair ? TRANSFORM_TWO_LIGHTS : TRANSFORM_TWO_LIGHTS_TEX;
   else
      return TRANSFORM_NONE;
   const unsigned slots = kind == TRANSFORM_POSITION ? 1 :
                          kind == TRANSFORM_TWO_LIGHTS_TEX ? 3 : 2;
   unsigned i;
   if (!m->Instructions || info->num_inputs != slots || info->num_outputs != slots ||
       info->output_semantic_name[0] != TGSI_SEMANTIC_POSITION ||
       (slots >= 2 && info->output_semantic_name[1] != TGSI_SEMANTIC_COLOR) ||
       (slots == 3 && (info->output_semantic_name[2] != TGSI_SEMANTIC_GENERIC ||
                       info->output_semantic_index[2] != 0)))
      return TRANSFORM_NONE;
   for (i = 0; i < count; ++i) {
      const struct transform_op *want = i == count - 1 ? NULL :
         i >= 4 && count >= pair ? &transform_two_lights[i-4] : &transform_program[i];
      if (!transform_op_matches(m->Instructions + i, want))
         return TRANSFORM_NONE;
   }
   return kind;
}

static unsigned
transform_constants(enum transform_kind kind)
{
   return kind == TRANSFORM_POSITION ? 4 : kind == TRANSFORM_LIT ? 12 : 21;
}

static inline float
transform_dot(const float *a, const float *b)
{
   float t = a[0] * b[0];
   t = a[1] * b[1] + t;
   return a[2] * b[2] + t;
}

/* Mirror micro_mul/mad, exec_dp3, exec_lit and the final color clamp in
 * this build, including the original alpha and the order of the additions.
 */
static inline void
transform_light(const float *normal, const float (*c)[4], unsigned lights,
                boolean clamp, float *out)
{
   /* c starts at shininess, followed by the material colour and
    * six constant vectors for each directional light. */
   float inv = 1.0f / sqrtf(fabsf(transform_dot(normal, normal)));
   float n[3] = { normal[0] * inv, normal[1] * inv, normal[2] * inv };
   float power = MIN2(c[0][0], 128.0f);
   unsigned k;
   memcpy(out, c[1], 4 * sizeof(float));
   for (unsigned j = 0; j < lights; ++j) {
      const float (*light)[4] = c + 2 + 6*j;
      float diffuse = transform_dot(n, light[0]);
      float halfway = transform_dot(n, light[2]);
      float specular = diffuse > 0.0f ?
         powf(MAX2(halfway, 0.0f), MAX2(power, -128.0f)) : 0.0f;
      for (k = 0; k < 3; ++k) {
         float t = light[3][k] + out[k];
         t = MAX2(diffuse, 0.0f) * light[4][k] + t;
         out[k] = specular * light[5][k] + t;
      }
   }
   if (clamp)
      for (k = 0; k < 4; ++k)
         out[k] = CLAMP(out[k], 0.0f, 1.0f);
}

static inline void
transform_color(enum transform_kind kind, const float *normal,
                const float (*c)[4], boolean clamp, float *lit)
{
   if (kind == TRANSFORM_LIT) {
      transform_light(normal, c + 4, 1, clamp, lit);
   } else {
      float eye[3];
      for (unsigned k = 0; k < 3; ++k)
         eye[k] = transform_dot(normal, c[4+k]);
      transform_light(eye, c + 7, 2, clamp, lit);
   }
}

static void
transform_run(enum transform_kind kind, const float (*c)[4], boolean clamp,
              const float (*in)[4], float (*out)[4], unsigned count,
              unsigned input_stride, unsigned output_stride)
{
   const float *last = NULL;
   float lit[4];
   unsigned i, k;
   for (i = 0; i < count; ++i) {
      for (k = 0; k < 4; ++k) {
         float t = in[0][0] * c[0][k];
         t = in[0][1] * c[1][k] + t;
         t = in[0][2] * c[2][k] + t;
         out[0][k] = in[0][3] * c[3][k] + t;
      }
      if (kind != TRANSFORM_POSITION) {
         /* A run of flat faces may share normals. Never reuse lighting
          * across calls, where the material or light can have changed.
          */
         if (!last || memcmp(last, in[1], 3 * sizeof(float))) {
            transform_color(kind, in[1], c, clamp, lit);
            last = in[1];
         }
         memcpy(out[1], lit, sizeof(lit));
         if (kind == TRANSFORM_TWO_LIGHTS_TEX)
            memcpy(out[2], in[2], 4 * sizeof(float));
      }
      in = (const float (*)[4])((const char *)in + input_stride);
      out = (float (*)[4])((char *)out + output_stride);
   }
}
