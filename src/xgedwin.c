/* XGWorks Lite: the XG Editor window (see xgedwin.h). The tables are
 * XGworks' own (XG4/XGEditor/xgeditor.ini picks <model>.tbl), read when
 * the window opens; nothing of them is in the program. */
#include <exec/types.h>
#include <exec/lists.h>
#include <exec/nodes.h>
#include <intuition/intuition.h>
#include <intuition/gadgetclass.h>
#include <libraries/gadtools.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/gadtools.h>
#include <clib/alib_protos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xgedwin.h"
#include "xgtbl.h"
#include "screen.h"

extern struct Library *GadToolsBase;

enum { X_MODEL = 1, X_PAGE, X_IPREV, X_INST, X_INEXT, X_TPREV, X_TYPE, X_TNEXT, X_XGON, X_READ, X_INSERT, X_LIST, X_SLIDER, X_VALUE, X_INFO, X_N };
static const char *const PAGES[] = {"System", "Reverb", "Chorus", "Variation", "Insertion 1", "Insertion 2", "Multi Part", "Drum Setup", "EQ", NULL};
static const char *const PREFIX[] = {"System", "Rev_", "Cho_", "Var_", "Ins1_", "Ins2_", "Part", "DrumSet", "Eq"};
static const int PSLOT[] = {-1, XS_REV, XS_CHO, XS_VAR, XS_INS1, XS_INS2, -1, -1, -1};

static struct Window *xw;
static struct Gadget *xgl, *gad[X_N];
static void *xvi;

/* the model list of xgeditor.ini and the table read */
static char *ini;
static const char *models[80];
static int nmodels, model = -1;
static XgTbl tbl;
static int have_tbl;
static XgMem mem;
static int page, inst, row = -1, last_cur = -2;
static XtEdit edits[256];
static int nedits;

/* the rows of the page: a table parameter (block, param) or effect parameter k */
#define MAXROWS 160
typedef struct { const XtBlock *b; int p, k; } Row;
static Row rows[MAXROWS];
static int nrows;
static struct List lst;
static struct Node nodes[MAXROWS];
static char lines[MAXROWS][64];
static char vtext[40], itext[40], ttext[40], info[120];
static const char *dir = "PROGDIR:XG4/XGEditor";

unsigned long xe_signal(void) { return xw ? 1UL << xw->UserPort->mp_SigBit : 0; }

static char *read_file(const char *d, const char *file)
{
    char path[300];
    FILE *f;
    long n;
    char *b;
    snprintf(path, sizeof path, "%s/%s", d, file);
    if (!(f = fopen(path, "rb"))) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || !(b = (char *)malloc((size_t)n + 1))) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    b[n] = 0;
    fclose(f);
    return b;
}

/* "key=value" of a [section] in the ini text (copied into out) */
static int ini_get(const char *sec, const char *key, char *out, int max)
{
    char head[64];
    const char *p;
    size_t kl = strlen(key);
    snprintf(head, sizeof head, "[%s]", sec);
    if (!ini || !(p = strstr(ini, head))) return 0;
    p += strlen(head);
    while (*p) {
        while (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t') p++;
        if (*p == '[') return 0;
        if (!strncmp(p, key, kl) && p[kl] == '=') {
            int n = 0;
            p += kl + 1;
            while (*p && *p != '\r' && *p != '\n' && *p != ';' && n < max - 1) out[n++] = *p++;
            while (n && (out[n - 1] == ' ' || out[n - 1] == '\t')) n--;
            out[n] = 0;
            return 1;
        }
        while (*p && *p != '\n') p++;
    }
    return 0;
}

static void say(const char *t)
{
    snprintf(info, sizeof info, "%s", t);
    if (xw) GT_SetGadgetAttrs(gad[X_INFO], xw, NULL, GTTX_Text, (ULONG)info, TAG_DONE);
}

/* the model list (once), then the chosen model's table */
static int load_ini(void)
{
    char v[16], *p;
    int i, line;
    if (ini) return 1;
    if (!(ini = read_file(dir, "xgeditor.ini"))) {
        dir = "XG4/XGEditor";
        if (!(ini = read_file(dir, "xgeditor.ini"))) return 0;
    }
    line = ini_get("TG_Model_List", "line", v, sizeof v) ? atoi(v) : 0;
    if (line > 79) line = 79;
    for (i = 0; i < line; i++) {
        char key[8], name[32];
        snprintf(key, sizeof key, "%d", i);
        if (!ini_get("TG_Model_List", key, name, sizeof name)) break;
        if (!(p = (char *)malloc(strlen(name) + 1))) break;
        strcpy(p, name);
        models[nmodels++] = p;
    }
    if (model < 0) model = ini_get("TG_Model_List", "def", v, sizeof v) ? atoi(v) : 0;
    if (model >= nmodels) model = 0;
    return nmodels > 0;
}

static int load_model(void)
{
    char prm[64];
    char *text;
    if (have_tbl) xt_free(&tbl);
    have_tbl = 0;
    if (model < 0 || model >= nmodels) return 0;
    if (!ini_get(models[model], "prmfile", prm, sizeof prm)) { say("This model has no parameter table."); return 0; }
    if (!(text = read_file(dir, prm))) { say("Its table is not in XG4/XGEditor."); return 0; }
    if (!xt_parse(&tbl, text)) { say("The table cannot be read."); return 0; }
    have_tbl = 1;
    return 1;
}

static int prefix(const char *key, const char *p)
{
    while (*p) {
        char a = *key++, b = *p++;
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0;
    }
    return 1;
}

/* the first block of the page (its instances are the page's) */
static const XtBlock *page_block(void)
{
    int i;
    for (i = 0; i < tbl.nblk; i++)
        if (prefix(tbl.blk[i].key, PREFIX[page])) return &tbl.blk[i];
    return NULL;
}

static int page_instances(void)
{
    const XtBlock *b = have_tbl ? page_block() : NULL;
    return b ? xt_instances(b) : 1;
}

/* a block's address and bytes of parameter p at the page's instance */
static void param_addr(const XtBlock *b, const XtParam *p, uint8_t a[3], int *in)
{
    int n = xt_instances(b);
    int i = n > 1 ? inst % n : 0;
    xt_hm(b, i, &a[0], &a[1]);
    a[2] = p->lo;
    *in = i;
}

static uint32_t param_value(const XtBlock *b, const XtParam *p)
{
    uint8_t a[3], by[4];
    int i, in;
    param_addr(b, p, a, &in);
    for (i = 0; i < p->n; i++) {
        uint8_t at[3];
        xm_offset(a, i, at);
        if (!xm_get(&mem, at, &by[i])) by[i] = p->ndef[i] ? tbl.pool[p->def[i] + (in < p->ndef[i] ? in : 0)] : 0;
    }
    return xt_combine(p, by);
}

/* the effect type of the page's slot: in the song, else the table's default */
static void cur_type(uint8_t *msb, uint8_t *lsb)
{
    uint8_t a[3], a1[3];
    int i;
    *msb = *lsb = 0;
    xt_type_addr(PSLOT[page], a);
    xm_offset(a, 1, a1);
    /* the default: the type parameter of the page's blocks */
    for (i = 0; i < tbl.nblk; i++) {
        const XtBlock *b = &tbl.blk[i];
        int k;
        if (!prefix(b->key, PREFIX[page])) continue;
        for (k = 0; k < b->np; k++) {
            const XtParam *p = &tbl.par[b->p0 + k];
            if (p->conv == 2 && p->lo == a[2] && p->ndef[0]) { *msb = tbl.pool[p->def[0]]; *lsb = p->n > 1 && p->ndef[1] ? tbl.pool[p->def[1]] : 0; }
        }
    }
    xm_get(&mem, a, msb);
    xm_get(&mem, a1, lsb);
}

static uint32_t fx_value(int k, int *w, const XtList *l, const XtType *ty)
{
    uint8_t a[3], a1[3], b0, b1;
    int wide = PSLOT[page] >= XS_INS1 && l->p[k].max > 0x7F;
    *w = xt_fx_addr(PSLOT[page], k, wide, a);
    xm_offset(a, 1, a1);
    if (!xm_get(&mem, a, &b0)) return ty ? ty->def[k] : 0;
    if (*w == 1) return b0;
    if (!xm_get(&mem, a1, &b1)) b1 = 0;
    return ((uint32_t)b0 << 7) | b1;
}

static void row_text(int r)
{
    char v[32];
    if (rows[r].b) {
        const XtParam *p = &tbl.par[rows[r].p];
        xt_display(p, param_value(rows[r].b, p), v, sizeof v);
        snprintf(lines[r], sizeof lines[r], "%-30.30s %s", p->name, v);
    } else {
        uint8_t msb, lsb;
        const XtList *l;
        int w;
        cur_type(&msb, &lsb);
        l = xt_type_list(&tbl, PSLOT[page], msb, lsb);
        if (!l) { lines[r][0] = 0; return; }
        snprintf(lines[r], sizeof lines[r], "%-30.30s %lu", l->p[rows[r].k].name, (unsigned long)fx_value(rows[r].k, &w, l, xt_type(&tbl, msb, lsb)));
    }
}

/* the page's rows: its blocks' parameters, the effect type's parameters */
static void build(void)
{
    int i, k, r;
    nrows = 0;
    if (!have_tbl) return;
    if (PSLOT[page] >= 0) {
        uint8_t msb, lsb;
        const XtList *l;
        cur_type(&msb, &lsb);
        if ((l = xt_type_list(&tbl, PSLOT[page], msb, lsb)))
            for (k = 0; k < 16 && nrows < MAXROWS; k++)
                if (l->p[k].used) { rows[nrows].b = NULL; rows[nrows].p = -1; rows[nrows].k = k; nrows++; }
    }
    for (i = 0; i < tbl.nblk; i++) {
        const XtBlock *b = &tbl.blk[i];
        if (!prefix(b->key, PREFIX[page])) continue;
        for (k = 0; k < b->np && nrows < MAXROWS; k++) {
            const XtParam *p = &tbl.par[b->p0 + k];
            if (xt_is_fx_slot(p)) continue;
            rows[nrows].b = b; rows[nrows].p = b->p0 + k; rows[nrows].k = -1;
            nrows++;
        }
    }
    NewList(&lst);
    for (r = 0; r < nrows; r++) {
        row_text(r);
        nodes[r].ln_Name = lines[r];
        AddTail(&lst, &nodes[r]);
    }
}

static void show_list(void)
{
    if (!xw) return;
    GT_SetGadgetAttrs(gad[X_LIST], xw, NULL, GTLV_Labels, ~0UL, TAG_DONE);
    build();
    GT_SetGadgetAttrs(gad[X_LIST], xw, NULL, GTLV_Labels, (ULONG)&lst, GTLV_Selected, row >= 0 && row < nrows ? row : ~0UL, TAG_DONE);
}

static void show_head(void)
{
    int n = page_instances();
    if (!xw) return;
    if (!prefix("Part", PREFIX[page]) && !prefix("DrumSet", PREFIX[page])) snprintf(itext, sizeof itext, "-");
    else if (page == 6) snprintf(itext, sizeof itext, "Part %d", inst % n + 1);
    else {
        static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        const XtBlock *b = page_block();
        uint8_t h = 0, m = 0;
        if (b) xt_hm(b, inst % n, &h, &m);
        snprintf(itext, sizeof itext, "Setup %d  %s%d", h - (b ? b->h0 : 0) + 1, NN[m % 12], m / 12 - 2);
    }
    GT_SetGadgetAttrs(gad[X_INST], xw, NULL, GTTX_Text, (ULONG)itext, TAG_DONE);
    if (PSLOT[page] >= 0 && have_tbl) {
        uint8_t msb, lsb;
        const XtType *ty;
        cur_type(&msb, &lsb);
        ty = xt_type(&tbl, msb, lsb);
        if (ty) snprintf(ttext, sizeof ttext, "%s", ty->name);
        else snprintf(ttext, sizeof ttext, "%02X %02X", msb, lsb);
    } else snprintf(ttext, sizeof ttext, "-");
    GT_SetGadgetAttrs(gad[X_TYPE], xw, NULL, GTTX_Text, (ULONG)ttext, TAG_DONE);
}

/* the slider for the chosen row */
static void show_slider(void)
{
    long lo = 0, hi = 0, v = 0;
    if (!xw) return;
    vtext[0] = 0;
    if (row >= 0 && row < nrows) {
        if (rows[row].b) {
            const XtParam *p = &tbl.par[rows[row].p];
            lo = (long)xt_min(p); hi = (long)xt_max(p); v = (long)param_value(rows[row].b, p);
            xt_display(p, (uint32_t)v, vtext, sizeof vtext);
        } else {
            uint8_t msb, lsb;
            const XtList *l;
            int w;
            cur_type(&msb, &lsb);
            if ((l = xt_type_list(&tbl, PSLOT[page], msb, lsb))) {
                lo = l->p[rows[row].k].min; hi = l->p[rows[row].k].max;
                v = (long)fx_value(rows[row].k, &w, l, xt_type(&tbl, msb, lsb));
                snprintf(vtext, sizeof vtext, "%ld", v);
            }
        }
    }
    if (hi < lo) hi = lo;
    GT_SetGadgetAttrs(gad[X_SLIDER], xw, NULL, GTSL_Min, lo, GTSL_Max, hi, GTSL_Level, v, GA_Disabled, row < 0 || row >= nrows, TAG_DONE);
    GT_SetGadgetAttrs(gad[X_VALUE], xw, NULL, GTTX_Text, (ULONG)vtext, TAG_DONE);
}

static void show_all(void)
{
    show_head();
    show_list();
    show_slider();
}

/* a change: sent, kept, remembered for Insert (the latest last) */
static void put(App *a, const uint8_t ad[3], const uint8_t *d, int n)
{
    uint8_t m[16];
    int len = xt_msg(ad, d, n, m), i;
    app_sysex(a, m);
    xm_apply_sysex(&mem, m + 1, (uint32_t)len - 1);
    for (i = 0; i < nedits; i++)
        if (!memcmp(edits[i].a, ad, 3)) { memmove(edits + i, edits + i + 1, (size_t)(nedits - i - 1) * sizeof(XtEdit)); nedits--; break; }
    if (nedits == 256) { memmove(edits, edits + 1, 255 * sizeof(XtEdit)); nedits--; }
    memcpy(edits[nedits].a, ad, 3);
    edits[nedits].n = (uint8_t)n;
    memcpy(edits[nedits].d, d, (size_t)n);
    nedits++;
}

static void set_row(App *a, long v)
{
    uint8_t ad[3], by[4];
    if (row < 0 || row >= nrows) return;
    if (rows[row].b) {
        const XtParam *p = &tbl.par[rows[row].p];
        int in;
        param_addr(rows[row].b, p, ad, &in);
        xt_split(p, (uint32_t)v, by);
        put(a, ad, by, p->n);
    } else {
        int wide;
        uint8_t msb, lsb;
        const XtList *l;
        cur_type(&msb, &lsb);
        if (!(l = xt_type_list(&tbl, PSLOT[page], msb, lsb))) return;
        wide = PSLOT[page] >= XS_INS1 && l->p[rows[row].k].max > 0x7F;
        if (xt_fx_addr(PSLOT[page], rows[row].k, wide, ad) == 2) { by[0] = (uint8_t)((v >> 7) & 0x7F); by[1] = (uint8_t)(v & 0x7F); put(a, ad, by, 2); }
        else { by[0] = (uint8_t)(v & 0x7F); put(a, ad, by, 1); }
    }
    row_text(row);
    GT_SetGadgetAttrs(gad[X_LIST], xw, NULL, GTLV_Labels, ~0UL, TAG_DONE);
    GT_SetGadgetAttrs(gad[X_LIST], xw, NULL, GTLV_Labels, (ULONG)&lst, TAG_DONE);
    show_slider();
}

/* the next / previous effect type of the slot */
static void step_type(App *a, int d)
{
    const XtSlotType *st;
    int n = xt_slot_types(&tbl, PSLOT[page], &st), i;
    uint8_t msb, lsb, ad[3], by[2];
    if (PSLOT[page] < 0 || !n) return;
    cur_type(&msb, &lsb);
    for (i = 0; i < n && !(st[i].msb == msb && st[i].lsb == lsb); i++) {}
    i = i == n ? 0 : (i + d + n) % n;
    xt_type_addr(PSLOT[page], ad);
    by[0] = st[i].msb; by[1] = st[i].lsb;
    put(a, ad, by, 2);
    row = -1;
    show_all();
}

static void read_song(App *a)
{
    xm_clear(&mem);
    if (a->cur >= 0) xm_from_song(&mem, &a->ed);
    nedits = 0;
    last_cur = a->cur;
}

void xe_refresh(App *a)
{
    if (!xw) return;
    if (a->cur != last_cur) { read_song(a); row = -1; }
    show_all();
}

int xe_open(App *a)
{
    struct Screen *scr;
    struct NewGadget ng;
    struct Gadget *g;
    WORD fh, ih, x0, y, w = 580;
    if (xw) { WindowToFront(xw); ActivateWindow(xw); xe_refresh(a); return 1; }
    if (!load_ini()) { snprintf(a->info, sizeof a->info, "XG Editor: copy XGworks' XGEditor folder into XG4 (xgeditor.ini and the .tbl files)."); return 0; }
    if (!have_tbl && !load_model()) snprintf(a->info, sizeof a->info, "XG Editor: %s", info);
    if (!(scr = LockPubScreen((CONST_STRPTR)scr_pubname()))) return 0;
    xvi = GetVisualInfo(scr, TAG_DONE);
    fh = scr->Font->ta_YSize;
    ih = (WORD)(fh + 6);
    x0 = (WORD)(scr->WBorLeft + 8);
    y = (WORD)(scr->WBorTop + fh + 1 + 6);
    memset(&ng, 0, sizeof ng);
    ng.ng_TextAttr = scr->Font;
    ng.ng_VisualInfo = xvi;
    g = CreateContext(&xgl);
    ng.ng_Height = ih; ng.ng_TopEdge = y;
    ng.ng_LeftEdge = (WORD)(x0 + 48); ng.ng_Width = 120; ng.ng_GadgetText = (UBYTE *)"Model"; ng.ng_Flags = PLACETEXT_LEFT; ng.ng_GadgetID = X_MODEL;
    models[nmodels] = NULL;
    g = gad[X_MODEL] = CreateGadget(CYCLE_KIND, g, &ng, GTCY_Labels, (ULONG)models, GTCY_Active, model, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 220); ng.ng_Width = 116; ng.ng_GadgetText = (UBYTE *)"Page"; ng.ng_GadgetID = X_PAGE;
    g = gad[X_PAGE] = CreateGadget(CYCLE_KIND, g, &ng, GTCY_Labels, (ULONG)PAGES, GTCY_Active, page, TAG_DONE);
    ng.ng_Flags = PLACETEXT_IN;
    ng.ng_LeftEdge = (WORD)(x0 + 344); ng.ng_Width = 20; ng.ng_GadgetText = (UBYTE *)"<"; ng.ng_GadgetID = X_IPREV;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 366); ng.ng_Width = 120; ng.ng_GadgetText = NULL; ng.ng_GadgetID = X_INST;
    g = gad[X_INST] = CreateGadget(TEXT_KIND, g, &ng, GTTX_Border, TRUE, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 488); ng.ng_Width = 20; ng.ng_GadgetText = (UBYTE *)">"; ng.ng_GadgetID = X_INEXT;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    y += ih + 4;
    ng.ng_TopEdge = y;
    ng.ng_LeftEdge = (WORD)(x0 + 48); ng.ng_Width = 20; ng.ng_GadgetText = (UBYTE *)"<"; ng.ng_GadgetID = X_TPREV;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 70); ng.ng_Width = 180; ng.ng_GadgetText = (UBYTE *)"Type"; ng.ng_Flags = PLACETEXT_LEFT; ng.ng_GadgetID = X_TYPE;
    ng.ng_LeftEdge = (WORD)(x0 + 70);
    g = gad[X_TYPE] = CreateGadget(TEXT_KIND, g, &ng, GTTX_Border, TRUE, TAG_DONE);
    ng.ng_Flags = PLACETEXT_IN;
    ng.ng_LeftEdge = (WORD)(x0 + 252); ng.ng_Width = 20; ng.ng_GadgetText = (UBYTE *)">"; ng.ng_GadgetID = X_TNEXT;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 300); ng.ng_Width = 64; ng.ng_GadgetText = (UBYTE *)"XG On"; ng.ng_GadgetID = X_XGON;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 368); ng.ng_Width = 64; ng.ng_GadgetText = (UBYTE *)"Read"; ng.ng_GadgetID = X_READ;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 436); ng.ng_Width = 72; ng.ng_GadgetText = (UBYTE *)"Insert"; ng.ng_GadgetID = X_INSERT;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    y += ih + 6;
    NewList(&lst);
    ng.ng_TopEdge = y; ng.ng_LeftEdge = x0; ng.ng_Width = w; ng.ng_Height = (WORD)(14 * (fh + 1) + 4); ng.ng_GadgetText = NULL; ng.ng_GadgetID = X_LIST;
    g = gad[X_LIST] = CreateGadget(LISTVIEW_KIND, g, &ng, GTLV_Labels, (ULONG)&lst, GTLV_ShowSelected, 0, TAG_DONE);
    y += (WORD)(14 * (fh + 1) + 8);
    ng.ng_TopEdge = y; ng.ng_Height = ih; ng.ng_LeftEdge = x0; ng.ng_Width = 380; ng.ng_GadgetID = X_SLIDER;
    g = gad[X_SLIDER] = CreateGadget(SLIDER_KIND, g, &ng, GTSL_Min, 0, GTSL_Max, 127, GTSL_Level, 0, GA_RelVerify, TRUE, GA_Disabled, TRUE, TAG_DONE);
    ng.ng_LeftEdge = (WORD)(x0 + 388); ng.ng_Width = w - 388; ng.ng_GadgetID = X_VALUE;
    g = gad[X_VALUE] = CreateGadget(TEXT_KIND, g, &ng, GTTX_Border, TRUE, TAG_DONE);
    y += ih + 4;
    ng.ng_TopEdge = y; ng.ng_LeftEdge = x0; ng.ng_Width = w; ng.ng_GadgetID = X_INFO;
    g = gad[X_INFO] = CreateGadget(TEXT_KIND, g, &ng, GTTX_Text, (ULONG)"Choose a line, then move the slider: sent at once. Insert: into the song.", GTTX_Border, TRUE, TAG_DONE);
    y += ih + 6;
    if (!g) { FreeGadgets(xgl); xgl = NULL; FreeVisualInfo(xvi); xvi = NULL; UnlockPubScreen(NULL, scr); return 0; }
    xw = OpenWindowTags(NULL, WA_Title, (ULONG)"XG Editor", WA_Left, 30, WA_Top, 20,
        WA_InnerWidth, w + 16, WA_InnerHeight, y - scr->WBorTop - fh - 1,
        WA_Gadgets, (ULONG)xgl, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_Activate, TRUE,
        WA_PubScreen, (ULONG)scr,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | IDCMP_VANILLAKEY | CYCLEIDCMP | BUTTONIDCMP | LISTVIEWIDCMP | SLIDERIDCMP | TEXTIDCMP,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    if (!xw) { FreeGadgets(xgl); xgl = NULL; FreeVisualInfo(xvi); xvi = NULL; return 0; }
    GT_RefreshWindow(xw, NULL);
    read_song(a);
    row = -1;
    show_all();
    if (info[0]) say(info);
    return 1;
}

void xe_close(void)
{
    if (!xw) return;
    CloseWindow(xw);
    xw = NULL;
    FreeGadgets(xgl); xgl = NULL;
    FreeVisualInfo(xvi); xvi = NULL;
}

int xe_handle(App *a)
{
    struct IntuiMessage *m;
    int changed = 0, close = 0;
    while (xw && (m = GT_GetIMsg(xw->UserPort))) {
        ULONG cls = m->Class;
        UWORD code = m->Code;
        struct Gadget *src = (struct Gadget *)m->IAddress;
        GT_ReplyIMsg(m);
        switch (cls) {
        case IDCMP_CLOSEWINDOW: close = 1; break;
        case IDCMP_REFRESHWINDOW: GT_BeginRefresh(xw); GT_EndRefresh(xw, TRUE); break;
        case IDCMP_VANILLAKEY: if (code == 27) close = 1; break;
        case IDCMP_MOUSEMOVE:
        case IDCMP_GADGETUP:
        case IDCMP_GADGETDOWN:
            switch (src->GadgetID) {
            case X_MODEL:
                if (cls != IDCMP_GADGETUP) break;
                model = code;
                load_model();
                row = -1; inst = 0;
                show_all();
                if (have_tbl) say(models[model]);
                break;
            case X_PAGE:
                if (cls != IDCMP_GADGETUP) break;
                page = code < 9 ? (int)code : 0;
                row = -1; inst = 0;
                show_all();
                break;
            case X_IPREV: case X_INEXT: {
                int n = page_instances();
                if (cls != IDCMP_GADGETUP || n <= 1) break;
                inst = (inst + (src->GadgetID == X_INEXT ? 1 : n - 1)) % n;
                show_all();
                break;
            }
            case X_TPREV: case X_TNEXT:
                if (cls == IDCMP_GADGETUP && have_tbl) step_type(a, src->GadgetID == X_TNEXT ? 1 : -1);
                break;
            case X_LIST:
                if (cls != IDCMP_GADGETUP) break;
                row = code;
                show_slider();
                break;
            case X_SLIDER:
                if (have_tbl) set_row(a, (WORD)code);
                break;
            case X_XGON: {
                static const uint8_t on[] = {0xF0, 0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7};
                if (cls != IDCMP_GADGETUP) break;
                app_sysex(a, on);
                xm_clear(&mem);
                show_all();
                say("XG System On sent: the module has its defaults (the song's values: Read).");
                break;
            }
            case X_READ:
                if (cls != IDCMP_GADGETUP) break;
                read_song(a);
                show_all();
                say("The song's XG values read (the changes not inserted are gone).");
                break;
            case X_INSERT: {
                char t[80];
                int n;
                if (cls != IDCMP_GADGETUP) break;
                if (a->cur < 0 || !nedits) { say(a->cur < 0 ? "Load a song first." : "Nothing changed to insert."); break; }
                app_ed_begin(a);
                n = xt_write_song(&a->ed, edits, nedits);
                app_ed_commit(a);
                nedits = 0;
                last_cur = a->cur;
                snprintf(t, sizeof t, n < 0 ? "Not enough memory." : "%d XG Parameter Changes written into track 1 (Undo takes them back).", n);
                say(t);
                changed = 1;
                break;
            }
            }
            break;
        }
    }
    if (close) xe_close();
    return changed;
}
