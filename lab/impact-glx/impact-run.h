/* Included by glxcmds.c after impact-loader.h. The client must use the
 * server's byte order. GLX Render headers hold two native 16-bit fields. */
static inline uint32_t
impactHeader(CARD16 size, CARD16 opcode)
{
    const CARD16 h[2] = { size, opcode };
    uint32_t word;
    memcpy(&word, h, sizeof(word));
    return word;
}

/* Return vertices, not bytes. Never scan past this request or over a
 * nonmatching command. A run the driver cannot consume (e.g. a display
 * list) is still dispatched command by command. Save its endpoint so
 * that its suffixes aren't repeatedly scanned on the fallback path. */
static inline unsigned
impactRun(const struct impact_stream *stream, const GLbyte *pc, int left,
          CARD16 opcode, int *next)
{
    const unsigned stride = IMPACT_VERTEX_WORDS * sizeof(uint32_t);
    if (!stream || left > *next || left < (int)stride ||
        (opcode != X_GLrop_TexCoord2fv && opcode != X_GLrop_Normal3fv) ||
        ((uintptr_t)pc & 3))
        return 0;

    const Bool textureFirst = opcode == X_GLrop_TexCoord2fv;
    const unsigned tex = textureFirst ? 0 : 4;
    const unsigned normal = textureFirst ? 3 : 0;
    const uint32_t *start = (const uint32_t *)pc;
    unsigned count = 0;
    int remaining = left;
    do {
        const uint32_t *p = start + count * IMPACT_VERTEX_WORDS;
        uint32_t t, n, v;
        memcpy(&t, p + tex, sizeof(t));
        memcpy(&n, p + normal, sizeof(n));
        memcpy(&v, p + 7, sizeof(v));
        if (t != impactHeader(12, X_GLrop_TexCoord2fv) ||
            n != impactHeader(16, X_GLrop_Normal3fv) ||
            v != impactHeader(16, X_GLrop_Vertex3fv))
            break;
        ++count;
        remaining -= stride;
    } while (remaining >= (int)stride);
    if (!count)
        return 0;
    *next = remaining;
    return stream->submit(GET_DISPATCH(), start + tex + 1, start + normal + 1,
                          start + 8, count);
}

/* Immediately after a native run, accept exactly two complete commands.
 * Mesa must also agree that the active primitive can be closed here. */
static inline Bool
impactRestart(const struct impact_stream *stream, const GLbyte *pc, int left)
{
    uint32_t words[3];
    if (!stream || left < (int)sizeof(words) || ((uintptr_t)pc & 3))
        return FALSE;
    memcpy(words, pc, sizeof(words));
    return words[0] == impactHeader(4, X_GLrop_End) &&
           words[1] == impactHeader(8, X_GLrop_Begin) &&
           words[2] == GL_TRIANGLE_STRIP && stream->restart(GET_DISPATCH());
}
