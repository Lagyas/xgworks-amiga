/* The XG Editor's data (see xgtbl.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xgtbl.h"

/* ---------- the INI text ---------- */

typedef struct { const char *sec; char *key, *val; } Ent;
typedef struct { const char *name; int first, n; } Sec;

static Ent *ents;
static int nent, capent;
static Sec *secs;
static int nsec, capsec;

static char *trim(char *s)
{
    char *e;
    while (*s == ' ' || *s == '\t') s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    return s;
}

static int grow(void **p, int *cap, int need, size_t size)
{
    void *q;
    int c;
    if (need <= *cap) return 1;
    c = *cap ? *cap * 2 : 256;
    while (c < need) c *= 2;
    if (!(q = realloc(*p, (size_t)c * size))) return 0;
    *p = q;
    *cap = c;
    return 1;
}

/* lines into sections of key = value (comments after ';' left out) */
static int ini_parse(char *text)
{
    char *p = text;
    nent = nsec = 0;
    while (*p) {
        char *line = p, *eq;
        while (*p && *p != '\n') p++;
        if (*p) *p++ = 0;
        if ((eq = strchr(line, ';'))) *eq = 0;
        line = trim(line);
        if (!*line) continue;
        if (*line == '[') {
            char *e = strchr(line, ']');
            if (!e) continue;
            *e = 0;
            if (!grow((void **)&secs, &capsec, nsec + 1, sizeof(Sec))) return 0;
            secs[nsec].name = line + 1;
            secs[nsec].first = nent;
            secs[nsec].n = 0;
            nsec++;
        } else if ((eq = strchr(line, '=')) && nsec) {
            *eq = 0;
            if (!grow((void **)&ents, &capent, nent + 1, sizeof(Ent))) return 0;
            ents[nent].sec = secs[nsec - 1].name;
            ents[nent].key = trim(line);
            ents[nent].val = trim(eq + 1);
            nent++;
            secs[nsec - 1].n++;
        }
    }
    return 1;
}

static const Sec *section(const char *name)
{
    int i;
    for (i = 0; i < nsec; i++)
        if (!strcmp(secs[i].name, name)) return &secs[i];
    return NULL;
}

static unsigned long hex(const char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    return strtoul(s, NULL, 16);
}

static long shex(const char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') return -(long)strtoul(s + 1, NULL, 16);
    if (*s == '+') s++;
    return (long)strtoul(s, NULL, 16);
}

/* split at commas (at most max fields; the last one keeps the rest) */
static int fields(char *v, char **f, int max)
{
    int n = 0;
    while (n < max) {
        char *c = n + 1 < max ? strchr(v, ',') : NULL;
        f[n++] = v;
        if (!c) break;
        *c = 0;
        v = c + 1;
    }
    for (max = 0; max < n; max++) f[max] = trim(f[max]);
    return n;
}

/* ---------- the table ---------- */

static int pool_add(XgTbl *t, uint8_t b)
{
    if ((t->npool & 1023) == 0) {
        uint8_t *q = (uint8_t *)realloc(t->pool, t->npool + 1024);
        if (!q) return 0;
        t->pool = q;
    }
    t->pool[t->npool++] = b;
    return 1;
}

static int list_index(const XgTbl *t, const char *name)
{
    int i;
    for (i = 0; i < t->nlst; i++)
        if (!strcmp(t->lst[i].name, name)) return i;
    return -1;
}

int xt_parse(XgTbl *t, char *text)
{
    const Sec *xb, *s;
    int i, j, capb = 0, capp = 0, capt = 0, capl = 0, caps[4] = {0, 0, 0, 0};
    static const char *const tsec[4] = {"RevType", "ChoType", "VarType", "InsType"};
    memset(t, 0, sizeof *t);
    t->text = text;
    if (!ini_parse(text) || !(xb = section("XGBLK"))) { xt_free(t); return 0; }
    /* the blocks, in the order XGBLK lists them */
    for (i = 0; i < xb->n; i++) {
        const Ent *k = &ents[xb->first + i];
        XtBlock b;
        char *f[9];
        if (!strcmp(k->key, "size") || !(s = section(k->val))) continue;
        memset(&b, 0, sizeof b);
        b.key = s->name;
        b.p0 = t->npar;
        for (j = 0; j < s->n; j++) {
            Ent *e = &ents[s->first + j];
            if (!strcmp(e->key, "adrHML")) {
                char *a[5];
                if (fields(e->val, a, 5) == 5) {
                    b.h0 = (uint8_t)hex(a[0]); b.h1 = (uint8_t)hex(a[1]);
                    b.m0 = (uint8_t)hex(a[2]); b.m1 = (uint8_t)hex(a[3]);
                }
                continue;
            }
            if (!strcmp(e->key, "size")) continue;
            {
                char *d;
                int nf, size, by;
                XtParam *p;
                if ((nf = fields(e->val, f, 9)) < 8) continue;
                size = (int)hex(f[0]);
                if (size == 0) {
                    /* the next byte of the parameter before */
                    if (t->npar == b.p0 || t->par[t->npar - 1].n >= 4) continue;
                    p = &t->par[t->npar - 1];
                } else {
                    if (!grow((void **)&t->par, &capp, t->npar + 1, sizeof(XtParam))) { xt_free(t); return 0; }
                    p = &t->par[t->npar++];
                    memset(p, 0, sizeof *p);
                    p->lo = (uint8_t)hex(e->key);
                    p->off = (int16_t)shex(f[4]);
                    p->form = (uint8_t)hex(f[5]);
                    p->conv = (uint8_t)hex(f[6]);
                    p->name = nf > 8 ? f[8] : "";
                }
                by = p->n++;
                p->min[by] = (uint8_t)hex(f[1]);
                p->max[by] = (uint8_t)hex(f[2]);
                p->def[by] = t->npool;
                for (d = f[3]; *d; ) {
                    char *dot = strchr(d, '.');
                    if (p->ndef[by] < 255) {
                        if (!pool_add(t, (uint8_t)hex(d))) { xt_free(t); return 0; }
                        p->ndef[by]++;
                    }
                    if (!dot) break;
                    d = dot + 1;
                }
            }
        }
        b.np = t->npar - b.p0;
        if (!grow((void **)&t->blk, &capb, t->nblk + 1, sizeof(XtBlock))) { xt_free(t); return 0; }
        t->blk[t->nblk++] = b;
    }
    /* the effect parameter lists [*Name]: 01..16 = size,min,max,form,?,name */
    for (i = 0; i < nsec; i++) {
        XtList *l;
        if (secs[i].name[0] != '*') continue;
        if (!grow((void **)&t->lst, &capl, t->nlst + 1, sizeof(XtList))) { xt_free(t); return 0; }
        l = &t->lst[t->nlst++];
        memset(l, 0, sizeof *l);
        l->name = secs[i].name;
        for (j = 0; j < secs[i].n; j++) {
            Ent *e = &ents[secs[i].first + j];
            int k = atoi(e->key);
            char *f[6];
            char *v = e->val;
            if (k < 1 || k > 16 || fields(v, f, 6) < 6 || !hex(f[0])) continue;
            l->p[k - 1].used = 1;
            l->p[k - 1].min = (uint16_t)hex(f[1]);
            l->p[k - 1].max = (uint16_t)hex(f[2]);
            l->p[k - 1].form = (uint8_t)hex(f[3]);
            l->p[k - 1].name = f[5];
        }
    }
    /* the effect types: MSBLSB,NAME,*Group,defaults */
    if ((s = section("EffectTypeList")))
        for (j = 0; j < s->n; j++) {
            Ent *e = &ents[s->first + j];
            char *f[19];
            int nf, k;
            XtType *ty;
            if (!strcmp(e->key, "size") || (nf = fields(e->val, f, 19)) < 2) continue;
            if (!grow((void **)&t->ty, &capt, t->nty + 1, sizeof(XtType))) { xt_free(t); return 0; }
            ty = &t->ty[t->nty++];
            memset(ty, 0, sizeof *ty);
            ty->msb = (uint8_t)(hex(f[0]) >> 8);
            ty->lsb = (uint8_t)hex(f[0]);
            ty->name = f[1];
            for (k = 0; k < 16 && k + 3 < nf; k++) ty->def[k] = (uint16_t)hex(f[k + 3]);
        }
    /* the types each effect block offers: MSBLSB,*ParamList */
    for (i = 0; i < 4; i++) {
        if (!(s = section(tsec[i]))) continue;
        for (j = 0; j < s->n; j++) {
            Ent *e = &ents[s->first + j];
            char *f[2];
            XtSlotType *st;
            if (!strcmp(e->key, "size") || fields(e->val, f, 2) < 2) continue;
            if (!grow((void **)&t->st[i], &caps[i], t->nst[i] + 1, sizeof(XtSlotType))) { xt_free(t); return 0; }
            st = &t->st[i][t->nst[i]++];
            st->msb = (uint8_t)(hex(f[0]) >> 8);
            st->lsb = (uint8_t)hex(f[0]);
            st->list = list_index(t, f[1]);
        }
    }
    free(ents); ents = NULL; nent = capent = 0;
    free(secs); secs = NULL; nsec = capsec = 0;
    return t->nblk > 0;
}

void xt_free(XgTbl *t)
{
    int i;
    free(t->text); free(t->blk); free(t->par); free(t->pool); free(t->ty); free(t->lst);
    for (i = 0; i < 4; i++) free(t->st[i]);
    memset(t, 0, sizeof *t);
    free(ents); ents = NULL; nent = capent = 0;
    free(secs); secs = NULL; nsec = capsec = 0;
}

const XtBlock *xt_block(const XgTbl *t, const char *key)
{
    int i;
    for (i = 0; i < t->nblk; i++)
        if (!strcmp(t->blk[i].key, key)) return &t->blk[i];
    return NULL;
}

int xt_instances(const XtBlock *b)
{
    return (b->h1 - b->h0 + 1) * (b->m1 - b->m0 + 1);
}

void xt_hm(const XtBlock *b, int inst, uint8_t *h, uint8_t *m)
{
    int mc = b->m1 - b->m0 + 1;
    *h = (uint8_t)(b->h0 + inst / mc);
    *m = (uint8_t)(b->m0 + inst % mc);
}

static int bits(const XtParam *p)
{
    return p->n > 1 ? 4 : 7;
}

uint32_t xt_combine(const XtParam *p, const uint8_t *b)
{
    uint32_t v = 0;
    int i;
    for (i = 0; i < p->n; i++) v = (v << bits(p)) | b[i];
    return v;
}

void xt_split(const XtParam *p, uint32_t v, uint8_t *b)
{
    int i;
    for (i = p->n - 1; i >= 0; i--) { b[i] = (uint8_t)(v & ((1u << bits(p)) - 1)); v >>= bits(p); }
}

uint32_t xt_min(const XtParam *p) { return xt_combine(p, p->min); }
uint32_t xt_max(const XtParam *p) { return xt_combine(p, p->max); }

uint32_t xt_default(const XgTbl *t, const XtParam *p, int inst)
{
    uint8_t b[4];
    int i;
    for (i = 0; i < p->n; i++) b[i] = p->ndef[i] ? t->pool[p->def[i] + (inst < p->ndef[i] ? inst : 0)] : 0;
    return xt_combine(p, b);
}

int xt_is_fx_slot(const XtParam *p)
{
    /* conv 2: an effect type (MSB / LSB), conv 4: a 2-byte effect parameter */
    return !strncmp(p->name, "effect#", 7) || !p->name[0] || p->conv == 2 || p->conv == 4;
}

static int has(const char *name, const char *what)
{
    /* case-insensitive substring */
    size_t n = strlen(what);
    for (; *name; name++) {
        size_t i;
        for (i = 0; i < n; i++) {
            char a = name[i], b = what[i];
            if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
            if (a != b) break;
        }
        if (i == n) return 1;
    }
    return 0;
}

void xt_display(const XtParam *p, uint32_t raw, char *out, int max)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    long v = (long)raw + p->off;
    if (has(p->name, "pan")) {
        /* a part's / drum's pan: 0 = random; else L63 .. C .. R63 */
        if (raw == 0 && xt_min(p) == 0) snprintf(out, (size_t)max, "Rnd");
        else if (raw == 64) snprintf(out, (size_t)max, "C");
        else snprintf(out, (size_t)max, "%c%ld", raw < 64 ? 'L' : 'R', raw < 64 ? 64 - (long)raw : (long)raw - 64);
    } else if (has(p->name, "note limit") || has(p->name, "note asgn") || has(p->name, "low note") || has(p->name, "high note")) {
        snprintf(out, (size_t)max, "%s%ld", NN[raw % 12], (long)raw / 12 - 2);
    } else if (has(p->name, "master tune")) {
        long a = v < 0 ? -v : v;
        snprintf(out, (size_t)max, "%c%ld.%ld cent", v < 0 ? '-' : '+', a / 10, a % 10);
    } else if (has(p->name, "(db)") || has(p->name, "gain")) {
        snprintf(out, (size_t)max, "%+ld dB", v);
    } else if (p->n == 1 && p->max[0] == 1 && p->min[0] == 0 && p->form == 9) {
        snprintf(out, (size_t)max, "%s", raw ? "On" : "Off");
    } else if (p->off < 0) snprintf(out, (size_t)max, "%+ld", v);
    else snprintf(out, (size_t)max, "%ld", v);
}

/* ---------- effects ---------- */

void xt_type_addr(int slot, uint8_t a[3])
{
    static const uint8_t T[3][3] = {{2, 1, 0x00}, {2, 1, 0x20}, {2, 1, 0x40}};
    if (slot >= XS_INS1) { a[0] = 3; a[1] = (uint8_t)(slot - XS_INS1); a[2] = 0; }
    else memcpy(a, T[slot], 3);
}

int xt_fx_addr(int slot, int k, int wide, uint8_t a[3])
{
    uint8_t base;
    xt_type_addr(slot, a);
    base = a[2];
    if (k < 10) {
        if (slot == XS_VAR) { a[2] = (uint8_t)(0x42 + 2 * k); return 2; }
        if (slot >= XS_INS1 && wide) { a[2] = (uint8_t)(0x30 + 2 * k); return 2; }
        a[2] = (uint8_t)(base + 2 + k);
        return 1;
    }
    a[2] = (uint8_t)((slot == XS_REV ? 0x10 : slot == XS_CHO ? 0x30 : slot == XS_VAR ? 0x70 : 0x20) + k - 10);
    return 1;
}

const XtType *xt_type(const XgTbl *t, uint8_t msb, uint8_t lsb)
{
    int i;
    for (i = 0; i < t->nty; i++)
        if (t->ty[i].msb == msb && t->ty[i].lsb == lsb) return &t->ty[i];
    return NULL;
}

int xt_slot_types(const XgTbl *t, int slot, const XtSlotType **out)
{
    int i = slot >= XS_INS1 ? 3 : slot;
    *out = t->st[i];
    return t->nst[i];
}

const XtList *xt_type_list(const XgTbl *t, int slot, uint8_t msb, uint8_t lsb)
{
    const XtSlotType *st;
    int n = xt_slot_types(t, slot, &st), i;
    for (i = 0; i < n; i++)
        if (st[i].msb == msb && st[i].lsb == lsb) return st[i].list >= 0 ? &t->lst[st[i].list] : NULL;
    return NULL;
}

/* ---------- the values ---------- */

void xm_offset(const uint8_t a[3], int i, uint8_t out[3])
{
    int lo = a[2] + i;
    out[0] = a[0];
    out[1] = (uint8_t)(a[1] + (lo >> 7));
    out[2] = (uint8_t)(lo & 0x7F);
}

static long find(const XgMem *m, const uint8_t a[3])
{
    uint32_t i;
    for (i = 0; i < m->n; i++)
        if (!memcmp(m->e[i].a, a, 3)) return (long)i;
    return -1;
}

int xm_get(const XgMem *m, const uint8_t a[3], uint8_t *v)
{
    long i = find(m, a);
    if (i < 0) return 0;
    *v = m->e[i].v;
    return 1;
}

int xm_set(XgMem *m, const uint8_t a[3], const uint8_t *d, int n)
{
    int k;
    for (k = 0; k < n; k++) {
        uint8_t at[3];
        long i;
        xm_offset(a, k, at);
        if ((i = find(m, at)) < 0) {
            if (m->n == m->cap) {
                uint32_t c = m->cap ? m->cap * 2 : 256;
                XmByte *q = (XmByte *)realloc(m->e, c * sizeof(XmByte));
                if (!q) return 0;
                m->e = q;
                m->cap = c;
            }
            i = (long)m->n++;
            memcpy(m->e[i].a, at, 3);
        }
        m->e[i].v = (uint8_t)(d[k] & 0x7F);
    }
    return 1;
}

void xm_clear(XgMem *m) { m->n = 0; }

void xm_free(XgMem *m)
{
    free(m->e);
    memset(m, 0, sizeof *m);
}

/* an effect type set: that effect's parameters go back to the type's defaults */
static void clear_fx(XgMem *m, const uint8_t a[3])
{
    int slot, k, w;
    for (slot = 0; slot < XS_N; slot++) {
        uint8_t ta[3];
        xt_type_addr(slot, ta);
        if (memcmp(ta, a, 3)) continue;
        for (k = 0; k < 16; k++)
            for (w = 0; w < 2; w++) {
                uint8_t pa[3], at[3];
                int i, n = xt_fx_addr(slot, k, w, pa);
                for (i = 0; i < n; i++) {
                    long j;
                    xm_offset(pa, i, at);
                    if ((j = find(m, at)) >= 0) m->e[j] = m->e[--m->n];
                }
            }
    }
}

int xm_apply_sysex(XgMem *m, const uint8_t *d, uint32_t n)
{
    if (n && d[n - 1] == 0xF7) n--;
    if (n >= 4 && d[0] == 0x7E && d[2] == 0x09 && d[3] == 0x01) { xm_clear(m); return 1; }   /* GM On */
    if (n >= 7 && d[0] == 0x43 && (d[1] & 0xF0) == 0x10 && d[2] == 0x4C) {
        uint8_t a[3];
        memcpy(a, d + 3, 3);
        if (a[0] == 0 && a[1] == 0 && (a[2] == 0x7E || a[2] == 0x7F)) { xm_clear(m); return 1; }
        clear_fx(m, a);
        return xm_set(m, a, d + 6, (int)(n - 6));
    }
    if (n >= 9 && d[0] == 0x43 && (d[1] & 0xF0) == 0x00 && d[2] == 0x4C) {
        /* a Bulk Dump: count, address, data, checksum */
        uint32_t c = ((uint32_t)d[3] << 7) | d[4], i, sum = 0;
        if (8 + c + 1 > n) return 0;
        for (i = 3; i < 8 + c + 1; i++) sum += d[i];
        if (sum & 0x7F) return 0;
        return xm_set(m, d + 5, d + 8, (int)c);
    }
    return 0;
}

/* the Multi Part parameter a setup controller sets */
static int cc_part(int cc)
{
    switch (cc) {
    case 0: return 0x01;  case 32: return 0x02; case 7: return 0x0B;  case 10: return 0x0E;
    case 93: return 0x12; case 91: return 0x13; case 94: return 0x14; case 74: return 0x18;
    case 71: return 0x19; case 73: return 0x1A; case 75: return 0x1B; case 72: return 0x1C;
    }
    return -1;
}

typedef struct { uint32_t tick, order; uint16_t trk; uint8_t reset; uint32_t i; } Ref;

static int ref_cmp(const void *x, const void *y)
{
    const Ref *a = (const Ref *)x, *b = (const Ref *)y;
    if (a->tick != b->tick) return a->tick < b->tick ? -1 : 1;
    if (a->reset != b->reset) return a->reset ? -1 : 1;
    return a->order < b->order ? -1 : a->order > b->order;
}

static int is_reset(const EdSong *s, const EdEv *e)
{
    const uint8_t *d = s->pool + e->data;
    if (e->st != 0xF0) return 0;
    if (e->len >= 4 && d[0] == 0x7E && d[2] == 0x09 && d[3] == 0x01) return 1;
    return e->len >= 7 && d[0] == 0x43 && (d[1] & 0xF0) == 0x10 && d[2] == 0x4C && !d[3] && !d[4] && (d[5] == 0x7E || d[5] == 0x7F);
}

void xm_from_song(XgMem *m, const EdSong *s)
{
    Ref *r;
    uint32_t t, i, n = 0, cap = 0;
    uint8_t rpn[16][2];
    xm_clear(m);
    for (t = 0; t < s->ntrk; t++) cap += s->trk[t].n;
    if (!cap || !(r = (Ref *)malloc(cap * sizeof(Ref)))) return;
    for (t = 0; t < s->ntrk; t++) {
        uint32_t first[16];
        const EdTrack *tr = &s->trk[t];
        int c;
        for (c = 0; c < 16; c++) first[c] = 0xFFFFFFFFUL;
        for (i = 0; i < tr->n; i++) {
            const EdEv *e = &tr->ev[i];
            if ((e->st & 0xF0) == 0x90 && e->d2 && e->tick < first[e->st & 0x0F]) first[e->st & 0x0F] = e->tick;
        }
        for (i = 0; i < tr->n; i++) {
            const EdEv *e = &tr->ev[i];
            int k = e->st & 0xF0;
            if (e->st == 0xF0 || ((k == 0xB0 || k == 0xC0) && e->tick <= first[e->st & 0x0F])) {
                r[n].tick = e->tick; r[n].order = n; r[n].trk = (uint16_t)t; r[n].i = i;
                r[n].reset = (uint8_t)is_reset(s, e);
                n++;
            }
        }
    }
    qsort(r, n, sizeof(Ref), ref_cmp);
    memset(rpn, 0x7F, sizeof rpn);
    for (i = 0; i < n; i++) {
        const EdEv *e = &s->trk[r[i].trk].ev[r[i].i];
        int ch = e->st & 0x0F;
        uint8_t a[3], v;
        a[0] = 0x08; a[1] = (uint8_t)ch;
        if (e->st == 0xF0) { xm_apply_sysex(m, s->pool + e->data, e->len); continue; }
        if ((e->st & 0xF0) == 0xC0) { a[2] = 0x03; xm_set(m, a, &e->d1, 1); continue; }
        if (e->d1 == 101) { rpn[ch][0] = e->d2; continue; }
        if (e->d1 == 100) { rpn[ch][1] = e->d2; continue; }
        if (e->d1 == 6 && !rpn[ch][0] && !rpn[ch][1]) {
            v = (uint8_t)(0x40 + (e->d2 > 24 ? 24 : e->d2));
            a[2] = 0x23;
            xm_set(m, a, &v, 1);
            continue;
        }
        if (cc_part(e->d1) >= 0) {
            v = e->d1 == 10 && !e->d2 ? 1 : e->d2;   /* CC 10 = 0 is hard left; XG pan 0 is random */
            a[2] = (uint8_t)cc_part(e->d1);
            xm_set(m, a, &v, 1);
        }
    }
    free(r);
}

int xt_msg(const uint8_t a[3], const uint8_t *d, int n, uint8_t out[16])
{
    int k = 0, i;
    if (n > 4) n = 4;
    out[k++] = 0xF0; out[k++] = 0x43; out[k++] = 0x10; out[k++] = 0x4C;
    out[k++] = a[0]; out[k++] = a[1]; out[k++] = a[2];
    for (i = 0; i < n; i++) out[k++] = (uint8_t)(d[i] & 0x7F);
    out[k++] = 0xF7;
    return k;
}

int xt_write_song(EdSong *s, const XtEdit *ed, int n)
{
    EdTrack *t;
    uint32_t i, o, limit = 0xFFFFFFFFUL;
    int k, w = 0;
    if (!s->ntrk || n <= 0) return 0;
    t = &s->trk[0];
    for (i = 0; i < t->n; i++)
        if ((t->ev[i].st & 0xF0) == 0x90 && t->ev[i].d2 && t->ev[i].tick < limit) limit = t->ev[i].tick;
    /* the same addresses' changes of the setup go */
    for (i = o = 0; i < t->n; i++) {
        const EdEv *e = &t->ev[i];
        const uint8_t *d = s->pool + e->data;
        int drop = 0;
        if (e->st == 0xF0 && e->tick <= limit && e->len >= 7 && d[0] == 0x43 && (d[1] & 0xF0) == 0x10 && d[2] == 0x4C)
            for (k = 0; k < n && !drop; k++) drop = !memcmp(ed[k].a, d + 3, 3);
        if (!drop) t->ev[o++] = *e;
    }
    t->n = o;
    for (k = 0; k < n; k++) {
        uint8_t m[16];
        EdEv e;
        int len = xt_msg(ed[k].a, ed[k].d, ed[k].n, m);
        memset(&e, 0, sizeof e);
        e.st = 0xF0;
        e.len = (uint32_t)len - 1;
        if ((e.data = ed_pool_add(s, m + 1, e.len)) == 0xFFFFFFFFUL) return -1;
        if (!ed_insert(s, 0, &e)) return -1;
        w++;
    }
    return w;
}
