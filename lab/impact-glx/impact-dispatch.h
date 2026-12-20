/* Included by Xorg's glxcmds.c. These three fixed-width entries have no
 * variable-size calculation. Use exactly the calls in indirect_dispatch.c
 * after the enclosing request, context, header and payload bounds checks.
 * The ordinary decoder handles swapped clients, bad sizes and other GL
 * operations, including changes to the current dispatch table. */
static inline Bool
impactVector(Bool swapped, CARD16 opcode, CARD16 length, const GLbyte *pc)
{
    if (swapped)
        return FALSE;
    const GLfloat *v = (const GLfloat *)(pc + __GLX_RENDER_HDR_SIZE);
    if (opcode == X_GLrop_Normal3fv &&
        length == __GLX_RENDER_HDR_SIZE + 3 * sizeof(GLfloat))
        CALL_Normal3fv(GET_DISPATCH(), (v));
    else if (opcode == X_GLrop_TexCoord2fv &&
             length == __GLX_RENDER_HDR_SIZE + 2 * sizeof(GLfloat))
        CALL_TexCoord2fv(GET_DISPATCH(), (v));
    else if (opcode == X_GLrop_Vertex3fv &&
             length == __GLX_RENDER_HDR_SIZE + 3 * sizeof(GLfloat))
        CALL_Vertex3fv(GET_DISPATCH(), (v));
    else
        return FALSE;
    return TRUE;
}
