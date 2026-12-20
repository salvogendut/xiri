/*
 * One directional light plus one positional light in MesaLib.old's
 * fixed-function TGSI. The generated back colour and texture variants
 * are distinct programs. Only an exact match may bypass the interpreter.
 * Included by the IP30 build of draw_vs_exec.c after transform.h.
 */
#define OD(f,i,m) { .File = TGSI_FILE_##f, .Index = i, .WriteMask = TGSI_WRITEMASK_##m }
#define OS(f,i,d,x,y,z,w,a,n) { .File = TGSI_FILE_##f, .Index = i, .Dimension = d, \
   .SwizzleX = x, .SwizzleY = y, .SwizzleZ = z, .SwizzleW = w, .Absolute = a, .Negate = n }
#define TD(i) OD(TEMPORARY,i,XYZW)
#define TR(i) OS(TEMPORARY,i,0,0,1,2,3,0,0)
#define CR(i) OS(CONSTANT,i,1,0,1,2,3,0,0)
#define S1(op,d,a) { TGSI_OPCODE_##op, 1, d, { a } }
#define S2(op,d,a,b) { TGSI_OPCODE_##op, 2, d, { a, b } }
#define S3(op,d,a,b,c) { TGSI_OPCODE_##op, 3, d, { a, b, c } }
#define MATRIX(file,i,c,tmp,df,di) \
   S2(MUL, TD(tmp), OS(file,i,0,0,0,0,0,0,0), CR(c)), \
   S3(MAD, TD(tmp), OS(file,i,0,1,1,1,1,0,0), CR(c+1), TR(tmp)), \
   S3(MAD, TD(tmp), OS(file,i,0,2,2,2,2,0,0), CR(c+2), TR(tmp)), \
   S3(MAD, OD(df,di,XYZW), OS(file,i,0,3,3,3,3,0,0), CR(c+3), TR(tmp))
#define ACCUM(c,acc,df,di,mask) \
   S2(ADD, TD(acc), CR(c), TR(acc)), \
   S3(MAD, TD(acc), OS(TEMPORARY,1,0,1,1,1,1,0,0), CR(c+1), TR(acc)), \
   S3(MAD, OD(df,di,mask), OS(TEMPORARY,1,0,2,2,2,2,0,0), CR(c+2), TR(acc))
#define POINT(t,c) \
   MATRIX(INPUT,0,c+1,t,TEMPORARY,t), \
   S2(ADD, TD(t+1), CR(c), OS(TEMPORARY,t,0,0,1,2,3,0,1)), \
   S2(DP3, TD(t+2), TR(t+1), TR(t+1)), \
   S1(RSQ, TD(t+2), OS(TEMPORARY,t+2,0,0,1,2,3,1,0)), \
   S2(MUL, TD(t+1), TR(t+1), TR(t+2)), \
   S2(ADD, TD(t+2), TR(t+1), OS(IMMEDIATE,0,0,0,0,1,0,0,0)), \
   S2(DP3, OD(TEMPORARY,t+3,X), TR(t+2), TR(t+2)), \
   S1(RSQ, OD(TEMPORARY,t+3,X), OS(TEMPORARY,t+3,0,0,1,2,3,1,0)), \
   S2(MUL, TD(t+2), TR(t+2), OS(TEMPORARY,t+3,0,0,0,0,0,0,0)), \
   S2(DP3, OD(TEMPORARY,2,X), TR(0), TR(t+1)), \
   S2(DP3, OD(TEMPORARY,2,Y), TR(0), TR(t+2)), \
   S1(LIT, TD(1), TR(2))
#define GENERATE(f,i) \
   S2(DP4, OD(f,i,X), OS(INPUT,0,0,0,1,2,3,0,0), CR(25)), \
   S2(DP4, OD(f,i,Y), OS(INPUT,0,0,0,1,2,3,0,0), CR(26)), \
   S1(MOV, OD(f,i,ZW), CR(27))

/* Each path shares the position transform and normal preparation with
 * transform_two_lights. Front-only also shares the first light. */
static const struct transform_op point_front[] = {
   POINT(4,15),
   ACCUM(22,3,OUTPUT,1,XYZ)
};
static const struct transform_op point_both[] = {
   S1(MOV, OD(TEMPORARY,2,Z), OS(CONSTANT,9,1,0,0,0,0,0,1)),
   S1(MOV, TD(4), CR(10)),
   S1(MOV, OD(OUTPUT,1,XYZW), TR(3)),
   S1(MOV, OD(OUTPUT,2,XYZW), TR(4)),
   S2(DP3, OD(TEMPORARY,2,X), TR(0), CR(11)),
   S2(DP3, OD(TEMPORARY,2,Y), TR(0), CR(13)),
   S1(LIT, TD(1), TR(2)),
   ACCUM(14,3,TEMPORARY,3,XYZW),
   S1(LIT, TD(1), OS(TEMPORARY,2,0,0,1,3,2,0,1)),
   ACCUM(17,4,TEMPORARY,4,XYZW),
   POINT(5,20),
   ACCUM(27,3,OUTPUT,1,XYZ),
   S1(LIT, TD(1), OS(TEMPORARY,2,0,0,1,3,2,0,1)),
   ACCUM(30,4,OUTPUT,2,XYZ)
};
static const struct transform_op point_tex[] = {
   S1(MOV, OD(OUTPUT,2,XYZW), OS(INPUT,2,0,0,1,2,3,0,0))
};
static const struct transform_op point_matrix[] = {
   MATRIX(INPUT,2,25,1,OUTPUT,2)
};
static const struct transform_op point_generate[] = {
   GENERATE(OUTPUT,2)
};
static const struct transform_op point_generate_matrix[] = {
   GENERATE(TEMPORARY,1),
   MATRIX(TEMPORARY,1,28,2,OUTPUT,2)
};
#undef GENERATE
#undef POINT
#undef ACCUM
#undef MATRIX
#undef S3
#undef S2
#undef S1
#undef CR
#undef TR
#undef TD
#undef OS
#undef OD

enum point_kind {
   POINT_NONE, POINT_FRONT, POINT_TEX, POINT_MATRIX, POINT_GENERATE,
   POINT_GENERATE_MATRIX, POINT_BOTH
};
static const struct point_variant {
   enum point_kind kind;
   unsigned constants, suffix_count;
   const struct transform_op *suffix;
} point_variants[] = {
   {POINT_FRONT, 25, 0, NULL},
   {POINT_TEX, 25, ARRAY_SIZE(point_tex), point_tex},
   {POINT_MATRIX, 29, ARRAY_SIZE(point_matrix), point_matrix},
   {POINT_GENERATE, 28, ARRAY_SIZE(point_generate), point_generate},
   {POINT_GENERATE_MATRIX, 32, ARRAY_SIZE(point_generate_matrix), point_generate_matrix},
   {POINT_BOTH, 33, 0, NULL}
};

static const struct point_variant *
point_match(const struct tgsi_exec_machine *m, const struct tgsi_shader_info *info)
{
   static const float immediate[] = {0, 1, 0, 0};
   if (!m->Instructions || info->immediate_count != 1 || m->ImmLimit != 1 ||
       !m->Imms || memcmp(m->Imms[0], immediate, sizeof(immediate)) ||
       info->output_semantic_name[0] != TGSI_SEMANTIC_POSITION ||
       info->output_semantic_name[1] != TGSI_SEMANTIC_COLOR ||
       info->output_semantic_index[1] ||
       !debug_get_bool_option("XIRI_IMPACT", FALSE))
      return NULL;
   for (unsigned j = 0; j < ARRAY_SIZE(point_variants); ++j) {
      const struct point_variant *p = &point_variants[j];
      const bool both = p->kind == POINT_BOTH;
      const unsigned prefix = both ? 12 : 19;
      const unsigned n = both ? ARRAY_SIZE(point_both) : ARRAY_SIZE(point_front);
      const unsigned end = prefix + n + p->suffix_count;
      if (m->NumInstructions != end + 1)
         continue;
      const unsigned inputs = p->kind == POINT_TEX || p->kind == POINT_MATRIX ? 3 : 2;
      if (info->num_inputs != inputs || info->num_outputs != (p->kind == POINT_FRONT ? 2 : 3) ||
          (info->num_outputs == 3 && (info->output_semantic_index[2] ||
            info->output_semantic_name[2] != (both ? TGSI_SEMANTIC_BCOLOR : TGSI_SEMANTIC_GENERIC))))
         return NULL;
      for (unsigned i = 0; i <= end; ++i) {
         const struct transform_op *op =
            i < 4 ? &transform_program[i] :
            i < prefix ? &transform_two_lights[i-4] :
            i < prefix+n ? &(both ? point_both : point_front)[i-prefix] :
            i < end ? &p->suffix[i-prefix-n] : NULL;
         if (!transform_op_matches(m->Instructions+i, op))
            return NULL;
      }
      return p;
   }
   return NULL;
}

/* Keep the binary32 operation order of DP3, DP4, MAD, RSQ and LIT.
 * The point light's half vector uses an eye direction of (0,0,1). */
static inline void
point_mul(float *out, const float *v, const float (*matrix)[4])
{
   for (unsigned j = 0; j < 4; ++j) {
      float t = v[0] * matrix[0][j];
      for (unsigned k = 1; k < 4; ++k)
         t = v[k] * matrix[k][j] + t;
      out[j] = t;
   }
}

static inline void
point_normalize(float *v)
{
   const float r = 1.0f / sqrtf(fabsf(transform_dot(v, v)));
   for (unsigned i = 0; i < 3; ++i)
      v[i] *= r;
}

static inline void
point_add(float *out, const float (*light)[4], float power, float x, float y)
{
   /* For 0 <= power <= 128 and 0 <= base <= 1.5, the specular
    * factor is finite and nonnegative. Preserve the signed zero in
    * the product when all three specular coefficients are zero. */
   float spec = 0.0f;
   if (x > 0.0f && !(power >= 0.0f && y <= 1.5f && isfinite(y) &&
                     light[2][0] == 0.0f && light[2][1] == 0.0f && light[2][2] == 0.0f))
      spec = powf(MAX2(y, 0.0f), MAX2(MIN2(power, 128.0f), -128.0f));
   for (unsigned k = 0; k < 3; ++k) {
      float t = light[0][k] + out[k];
      t = MAX2(x, 0.0f) * light[1][k] + t;
      out[k] = spec * light[2][k] + t;
   }
}

static inline void
point_colors(const float (*c)[4], const float *position, const float *normal,
             bool both, boolean clamp, float (*out)[4])
{
   const unsigned dir = both ? 11 : 9, pos = both ? 20 : 15;
   float n[3], eye[4], light[3], half[3];
   for (unsigned i = 0; i < 3; ++i)
      n[i] = transform_dot(normal, c[4+i]);
   point_normalize(n);
   point_mul(eye, position, c + pos + 1);
   for (unsigned i = 0; i < 3; ++i)
      light[i] = c[pos][i] - eye[i];
   point_normalize(light);
   for (unsigned i = 0; i < 3; ++i)
      half[i] = light[i] + (i == 2 ? 1.0f : 0.0f);
   point_normalize(half);

   const float x = transform_dot(n, c[dir]), y = transform_dot(n, c[dir+2]);
   const float u = transform_dot(n, light), v = transform_dot(n, half);
   COPY_4V(out[1], c[8]);
   point_add(out[1], c + dir + 3, c[7][0], x, y);
   point_add(out[1], c + pos + 7, c[7][0], u, v);
   if (both) {
      COPY_4V(out[2], c[10]);
      point_add(out[2], c + 17, c[9][0], -x, -y);
      point_add(out[2], c + 30, c[9][0], -u, -v);
   }
   if (clamp)
      for (unsigned i = 1; i <= (both ? 2 : 1); ++i)
         for (unsigned k = 0; k < 4; ++k)
            out[i][k] = CLAMP(out[i][k], 0.0f, 1.0f);
}

static void
point_run(enum point_kind kind, const float (*c)[4], boolean clamp,
          const float (*in)[4], float (*out)[4], unsigned count,
          unsigned input_stride, unsigned output_stride)
{
   for (unsigned i = 0; i < count; ++i) {
      point_mul(out[0], in[0], c);
      point_colors(c, in[0], in[1], kind == POINT_BOTH, clamp, out);
      if (kind == POINT_TEX) {
         COPY_4V(out[2], in[2]);
      } else if (kind == POINT_MATRIX) {
         point_mul(out[2], in[2], c + 25);
      } else if (kind == POINT_GENERATE || kind == POINT_GENERATE_MATRIX) {
         float tc[4] = { 0, 0, c[27][2], c[27][3] };
         for (unsigned j = 0; j < 2; ++j)
            tc[j] = in[0][3]*c[25+j][3] + transform_dot(in[0], c[25+j]);
         if (kind == POINT_GENERATE_MATRIX)
            point_mul(out[2], tc, c + 28);
         else
            COPY_4V(out[2], tc);
      }
      in = (const float (*)[4])((const char *)in + input_stride);
      out = (float (*)[4])((char *)out + output_stride);
   }
}

/* Each invocation sees one constant block, viewport and vertex layout.
 * The caller has checked that the two packed attributes fill 24 bytes.
 * Reuse a result only when all six input words are identical. */
static bool
point_batch(struct draw_context *draw, const float *base, float (*out)[4],
            const float (*c)[4], unsigned count)
{
   const struct pipe_viewport_state *vp = &draw->viewports[0];
   const struct pipe_vertex_element *e = draw->pt.vertex_element;
   const unsigned p = e[0].src_offset / 4, n = e[1].src_offset / 4;
   const boolean clamp = draw->rasterizer->clamp_vertex_color;
   uint16_t seen[256] = {0};

   for (unsigned i = 0; i < count; ++i) {
      const float *record = base + 6*i;
      uint32_t hash = (fui(record[p]) ^ (fui(record[p+1]) << 2) ^
                       (fui(record[p+2]) << 3)) * 0x9e3779b9u;
      unsigned prev = seen[hash >> 24];
      float (*v)[4] = out + 2*i;
      if (prev && !memcmp(record, base + 6*(prev-1), 24)) {
         COPY_4V(v[0], out[2*(prev-1)]);
         COPY_4V(v[1], out[2*(prev-1)+1]);
         continue;
      }
      seen[hash >> 24] = i + 1;
      float pos[4] = { record[p], record[p+1], record[p+2], 1.0f };
      point_mul(v[0], pos, c);
      float w = v[0][3];
      if (!(w > 0x1p-120f && w < 0x1p120f && fabsf(v[0][0]) <= w &&
            fabsf(v[0][1]) <= w && fabsf(v[0][2]) <= w))
         return false;
      float inv = 1.0f / w;
      for (unsigned k = 0; k < 3; ++k)
         v[0][k] = v[0][k] * inv * vp->scale[k] + vp->translate[k];
      v[0][3] = inv;
      point_colors(c, pos, record+n, false, clamp, v);
   }
   return true;
}
