/* Match (unsigned)((double)z * UINT32_MAX). For binary32 z in
 * [2^-9, 1], n = z * 2^32 is integral. Truncating n - z gives n - 1,
 * including at z = 1 where the unsigned shift wraps to zero. */
static inline uint32_t
z32_from_float(float z)
{
   union fi value = { .f = z };
   if (value.ui >= 0x3b000000u && value.ui <= 0x3f800000u) {
      unsigned exponent = value.ui >> 23;
      uint32_t significand = (value.ui & 0x7fffffu) | 0x800000u;
      return (significand << (exponent - 118)) - 1;
   }
   /* An edge quad may evaluate lanes outside the clipped primitive.
    * Do not convert a nonfinite or out-of-range value to unsigned. */
   if (!(z > 0.0f))
      return 0;
   if (z >= 1.0f)
      return UINT32_MAX;
   return (uint32_t)((double)z * UINT32_MAX);
}
