/* Recording (see rec.h). */
#include <stdlib.h>
#include <string.h>
#include "rec.h"

void rec_reset(RecParse *p)
{
    memset(p, 0, sizeof *p);
}

/* the data bytes of a channel message */
static int need(uint8_t st)
{
    uint8_t k = st & 0xF0;
    return k == 0xC0 || k == 0xD0 ? 1 : 2;
}

int rec_byte(RecParse *p, uint8_t b, RecMsg *out)
{
    if (b >= 0xF8) return 0;                       /* clock, active sensing ... */
    if (b >= 0xF0) {
        /* SysEx and system common: no running status after them */
        p->sysex = b == 0xF0;
        p->st = 0;
        p->got = 0;
        return 0;
    }
    if (b & 0x80) {
        p->st = b;
        p->got = 0;
        p->sysex = 0;
        return 0;
    }
    if (p->sysex || !p->st) return 0;
    p->d[p->got++] = b;
    if (p->got < need(p->st)) return 0;
    p->got = 0;
    out->st = p->st;
    out->d1 = p->d[0];
    out->d2 = need(p->st) == 2 ? p->d[1] : 0;
    out->n = (uint8_t)(need(p->st) + 1);
    return 1;
}

int rec_apply(EdSong *s, uint32_t trk, const RecMsg *m, uint32_t n, int ch, int replace, uint32_t t0, uint32_t t1)
{
    /* the open notes: index into m of their note-on, per channel and key */
    static long open[16][128];
    uint32_t i;
    int c, k, notes = 0;
    EdEv e;
    if (trk >= s->ntrk) return 0;
    if (replace) {
        EdTrack *t = &s->trk[trk];
        uint32_t o = 0;
        for (i = 0; i < t->n; i++) {
            const EdEv *x = &t->ev[i];
            if (x->st >= 0x80 && x->st < 0xF0 && x->tick >= t0 && x->tick < t1) continue;
            t->ev[o++] = *x;
        }
        t->n = o;
    }
    for (c = 0; c < 16; c++)
        for (k = 0; k < 128; k++) open[c][k] = -1;
    for (i = 0; i <= n; i++) {
        const RecMsg *r = i < n ? &m[i] : NULL;
        uint8_t kind = r ? r->st & 0xF0 : 0;
        int rc = r ? (ch >= 0 ? ch : r->st & 0x0F) : 0;
        int on = kind == 0x90 && r->d2, off = kind == 0x80 || (kind == 0x90 && !r->d2);
        if (!r) {
            /* the end: the notes still held end at t1 */
            for (c = 0; c < 16; c++)
                for (k = 0; k < 128; k++)
                    if (open[c][k] >= 0) {
                        const RecMsg *o = &m[open[c][k]];
                        memset(&e, 0, sizeof e);
                        e.tick = o->tick; e.st = (uint8_t)(0x90 | c); e.d1 = (uint8_t)k; e.d2 = o->d2;
                        e.dur = t1 > o->tick ? t1 - o->tick : 1;
                        if (!ed_insert(s, trk, &e)) return -1;
                        notes++;
                    }
            break;
        }
        if (on || off) {
            long o = open[rc][r->d1 & 127];
            if (o >= 0) {
                /* the note before ends here (also a second note-on of the key) */
                memset(&e, 0, sizeof e);
                e.tick = m[o].tick; e.st = (uint8_t)(0x90 | rc); e.d1 = (uint8_t)(r->d1 & 127); e.d2 = m[o].d2;
                e.dur = r->tick > m[o].tick ? r->tick - m[o].tick : 1;
                e.offv = (uint8_t)(kind == 0x80 ? 0x80 | (r->d2 & 127) : 0);
                if (!ed_insert(s, trk, &e)) return -1;
                notes++;
                open[rc][r->d1 & 127] = -1;
            }
            if (on) open[rc][r->d1 & 127] = (long)i;
            continue;
        }
        memset(&e, 0, sizeof e);
        e.tick = r->tick; e.st = (uint8_t)(kind | rc); e.d1 = (uint8_t)(r->d1 & 127); e.d2 = (uint8_t)(r->d2 & 127);
        if (!ed_insert(s, trk, &e)) return -1;
    }
    return notes;
}
