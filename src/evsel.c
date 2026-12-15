/* The Event List's selection and clipboard (see evsel.h). */
#include <stdlib.h>
#include <string.h>
#include "evsel.h"

int es_kind(const EdEv *e)
{
    switch (e->st & 0xF0) {
    case 0x90: return e->d2 ? 0 : 8;
    case 0xA0: return 1;
    case 0xB0: return 2;
    case 0xC0: return 3;
    case 0xD0: return 4;
    case 0xE0: return 5;
    }
    if (e->st == 0xF0 || e->st == 0xF7) return 6;
    if (e->st == 0xFF) return 7;
    return 8;
}

/* the value compared: the key, the controller, the meta type */
static int value(const EdEv *e)
{
    int k = es_kind(e);
    return k == 0 || k == 1 || k == 2 || k == 7 ? e->d1 : 0;
}

int es_same(EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n, uint32_t base, int similar)
{
    const EdEv *b;
    int bk, bv, c = 0;
    uint32_t r;
    if (trk >= s->ntrk || base >= s->trk[trk].n) return 0;
    b = &s->trk[trk].ev[base];
    bk = es_kind(b);
    bv = value(b);
    for (r = 0; r < n; r++) {
        EdEv *e = &s->trk[trk].ev[rows[r]];
        int k = es_kind(e), v = value(e);
        e->sel = (uint8_t)(k == bk && (v == bv || (similar && k == 0 && v % 12 == bv % 12)));
        c += e->sel;
    }
    return c;
}

int es_invert(EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n)
{
    uint32_t r;
    int c = 0;
    if (trk >= s->ntrk) return 0;
    for (r = 0; r < n; r++) {
        EdEv *e = &s->trk[trk].ev[rows[r]];
        e->sel = (uint8_t)!e->sel;
        c += e->sel;
    }
    return c;
}

int es_count(const EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n)
{
    uint32_t r;
    int c = 0;
    if (trk >= s->ntrk) return 0;
    for (r = 0; r < n; r++) c += s->trk[trk].ev[rows[r]].sel != 0;
    return c;
}

void es_clip_free(EsClip *c)
{
    free(c->ev);
    free(c->data);
    memset(c, 0, sizeof *c);
}

int es_copy(const EdSong *s, uint32_t trk, const uint32_t *rows, uint32_t n, long cur, EsClip *c)
{
    const EdTrack *t;
    uint32_t r, k = 0, nd = 0, first = 0xFFFFFFFFUL;
    int any;
    es_clip_free(c);
    if (trk >= s->ntrk) return 0;
    t = &s->trk[trk];
    any = es_count(s, trk, rows, n) > 0;
    for (r = 0; r < n; r++) {
        const EdEv *e = &t->ev[rows[r]];
        if (any ? !e->sel : (long)r != cur) continue;
        k++;
        if (e->st >= 0xF0) nd += e->len;
        if (e->tick < first) first = e->tick;
    }
    if (!k || !(c->ev = (EdEv *)malloc(k * sizeof(EdEv))) || !(c->data = (uint8_t *)malloc(nd + 1))) { es_clip_free(c); return 0; }
    for (r = 0; r < n; r++) {
        EdEv e = t->ev[rows[r]];
        if (any ? !e.sel : (long)r != cur) continue;
        e.tick -= first;
        e.sel = 1;
        if (e.st >= 0xF0) {
            memcpy(c->data + c->ndata, s->pool + e.data, e.len);
            e.data = c->ndata;
            c->ndata += e.len;
        }
        c->ev[c->n++] = e;
    }
    return (int)c->n;
}

int es_paste(EdSong *s, uint32_t trk, const EsClip *c, uint32_t at)
{
    uint32_t i;
    if (trk >= s->ntrk || !c->n) return 0;
    for (i = 0; i < s->trk[trk].n; i++) s->trk[trk].ev[i].sel = 0;
    for (i = 0; i < c->n; i++) {
        EdEv e = c->ev[i];
        e.tick += at;
        e.sel = 1;
        if (e.st >= 0xF0 && (e.data = ed_pool_add(s, c->data + c->ev[i].data, e.len)) == 0xFFFFFFFFUL) return -1;
        if (!ed_insert(s, trk, &e)) return -1;
    }
    return (int)c->n;
}
