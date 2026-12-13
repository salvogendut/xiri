/* Private to the two matching Newport GLX lab modules' drawing paths. */
#ifndef XIRI_NEWPORT_PRESENTATION_H
#define XIRI_NEWPORT_PRESENTATION_H
#include "postdepth.h"

enum { TABLE_BASE = 0x1800, TABLE_WORDS = 0x800 };

struct rex_state {
    unsigned dm0, dm1, mask, clip, xy, end, xsave;
    unsigned color, red, green, blue, dr, dg, db;
};

struct rex_state NewportSaveDrawing(NewportRegsPtr);
void NewportRestoreDrawing(NewportRegsPtr, const struct rex_state *);
void NewportTableAddress(NewportRegsPtr, unsigned);
void NewportWriteTable(NewportRegsPtr, const uint16_t *, size_t);
void NewportSpanMode(NewportRegsPtr);
Bool NewportMatchesFrame(const struct newport_frame *, DrawablePtr, const char *, unsigned, Bool, const char *);
void NewportSubmitFrame(NewportRegsPtr, DrawablePtr, BoxPtr, int, const struct newport_frame *, unsigned);
#endif
