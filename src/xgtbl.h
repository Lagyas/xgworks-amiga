/* XGWorks Lite: the XG Editor's data (XGworks' XGEditor.dll): the XG
 * parameter map of a tone generator read from XGworks' own table
 * XG4/XGEditor/<model>.tbl (picked by xgeditor.ini), the song's XG values
 * (XG Parameter Changes, Bulk Dumps and the parts' setup messages), and
 * the edits written back. Format as XGWorks NextGen decoded it (xgtbl.rs).
 * No AmigaOS calls; tested on the PC. */
#ifndef XG_XGTBL_H
#define XG_XGTBL_H

#include <stdint.h>
#include "edit.h"

/* A parameter of a block: `n` bytes from low address `lo` (n > 1: 4-bit
 * nibbles); per byte min / max / default (defaults per instance, e.g. part). */
typedef struct {
    uint8_t lo, n, form, conv;
    int16_t off;                 /* display value = raw + off */
    uint8_t min[4], max[4];
    uint32_t def[4];             /* offset of the byte's default list in the table's pool */
    uint8_t ndef[4];
    const char *name;
} XtParam;

/* A block: its parameters, repeated for H h0..h1 and M m0..m1 (M fastest). */
typedef struct {
    const char *key;
    uint8_t h0, h1, m0, m1;
    int p0, np;
} XtBlock;

/* An effect parameter of a type's list (16 per list; used = 0: none). */
typedef struct { uint8_t used, form; uint16_t min, max; const char *name; } XtFx;
typedef struct { const char *name; XtFx p[16]; } XtList;
/* An effect type: MSB / LSB, its name and parameter defaults. */
typedef struct { uint8_t msb, lsb; const char *name; uint16_t def[16]; } XtType;
/* A type an effect block offers, with its parameter list. */
typedef struct { uint8_t msb, lsb; int list; } XtSlotType;

enum { XS_REV, XS_CHO, XS_VAR, XS_INS1, XS_INS2, XS_N };

typedef struct {
    char *text;                  /* the file (names point into it) */
    XtBlock *blk; int nblk;
    XtParam *par; int npar;
    uint8_t *pool; uint32_t npool;
    XtType *ty; int nty;
    XtList *lst; int nlst;
    XtSlotType *st[4]; int nst[4];   /* rev, cho, var, ins types */
} XgTbl;

/* Read a table (`text` is taken over, NUL-terminated); 0 = not a table. */
int  xt_parse(XgTbl *t, char *text);
void xt_free(XgTbl *t);
const XtBlock *xt_block(const XgTbl *t, const char *key);
int  xt_instances(const XtBlock *b);
void xt_hm(const XtBlock *b, int inst, uint8_t *h, uint8_t *m);
uint32_t xt_min(const XtParam *p);
uint32_t xt_max(const XtParam *p);
uint32_t xt_default(const XgTbl *t, const XtParam *p, int inst);
/* Raw value <-> the parameter's bytes. */
uint32_t xt_combine(const XtParam *p, const uint8_t *b);
void xt_split(const XtParam *p, uint32_t v, uint8_t *b);
/* effect#N placeholders and the type bytes (conv 2 / 4) are edited on the effect page */
int  xt_is_fx_slot(const XtParam *p);
/* The value as XGworks shows it, for the numbers it can be worked out:
 * pan, note names, cents, dB, On / Off, the display offset. */
void xt_display(const XtParam *p, uint32_t raw, char *out, int max);

/* Effect blocks: the type address and the address / width of parameter k (0..15). */
void xt_type_addr(int slot, uint8_t a[3]);
int  xt_fx_addr(int slot, int k, int wide, uint8_t a[3]);
const XtType *xt_type(const XgTbl *t, uint8_t msb, uint8_t lsb);
/* The parameter list of a type in a slot (NULL = none). */
const XtList *xt_type_list(const XgTbl *t, int slot, uint8_t msb, uint8_t lsb);
/* The types a slot offers (the rev / cho / var / ins list). */
int  xt_slot_types(const XgTbl *t, int slot, const XtSlotType **out);

/* The XG values (a byte per address). */
typedef struct { uint8_t a[3], v; } XmByte;
typedef struct { XmByte *e; uint32_t n, cap; } XgMem;
int  xm_get(const XgMem *m, const uint8_t a[3], uint8_t *v);
int  xm_set(XgMem *m, const uint8_t a[3], const uint8_t *d, int n);
void xm_clear(XgMem *m);
void xm_free(XgMem *m);
/* An address + i (in the 7-bit low address space). */
void xm_offset(const uint8_t a[3], int i, uint8_t out[3]);
/* One SysEx (bytes after F0): XG Parameter Change, Bulk Dump, XG / GM
 * System On (clears); 0 = none of these. */
int  xm_apply_sysex(XgMem *m, const uint8_t *d, uint32_t n);
/* The song's XG values: its SysEx in time order and each channel's setup
 * messages before its first note (program, bank, volume, pan, sends,
 * filter, envelope, bend range). */
void xm_from_song(XgMem *m, const EdSong *s);

/* An XG Parameter Change, F0 43 10 4C a a a data F7; returns its length. */
int  xt_msg(const uint8_t a[3], const uint8_t *d, int n, uint8_t out[16]);
/* The edits into the song: track 1 at tick 0 (after what is there), the
 * same addresses' XG Parameter Changes of track 1 deleted first. `ed` holds
 * the edited parameters (address, bytes). Returns how many were written. */
typedef struct { uint8_t a[3], n, d[4]; } XtEdit;
int  xt_write_song(EdSong *s, const XtEdit *ed, int n);

#endif
