/* The Event List's selection and clipboard (XGworks' List window: Select
 * Same Event Alt+F1, Select Similar Event Alt+F2, Invert Selection Alt+F3,
 * Cut / Copy / Paste). The selection is EdEv.sel; `rows` are the event
 * indices the list shows (its filter). No drawing; tested on the PC. */
#ifndef XG_EVSEL_H
#define XG_EVSEL_H

#include "edit.h"

/* The kind of an event (as XGworks NextGen's filter kinds): 0 note,
 * 1 poly pressure, 2 control change, 3 program, 4 channel pressure,
 * 5 pitch bend, 6 SysEx, 7 meta, 8 other. */
int es_kind(const EdEv *e);
/* The rows with the same kind and value as event `base` (note key,
 * controller number, meta type) selected, the other rows not; similar:
 * notes of the same name in any octave. Returns how many are selected. */
int es_same(EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n, uint32_t base, int similar);
/* The rows' selection turned around; returns how many are selected. */
int es_invert(EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n);
int es_count(const EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n);

/* Copied events: times from the first one, with their meta / SysEx data. */
typedef struct { EdEv *ev; uint32_t n; uint8_t *data; uint32_t ndata; } EsClip;
/* The selected rows (none selected: row `cur`) into the clipboard; returns how many. */
int  es_copy(const EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n, long cur, EsClip *c);
/* The clipboard at tick `at`; the pasted events the only ones selected;
 * returns how many (-1 = no memory). */
int  es_paste(EdSong *s, uint32_t trk, const EsClip *c, uint32_t at);
void es_clip_free(EsClip *c);

#endif
