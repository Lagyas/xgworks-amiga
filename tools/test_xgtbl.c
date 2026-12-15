/* XG Editor data test (PC): a made-up table in XGworks' .tbl format (the
 * real ones are Yamaha's, not in this repository) - blocks, multi-byte
 * parameters, per-part defaults, effect types and lists, the effect
 * addresses; the values of a song (Parameter Change, Bulk Dump, reset, the
 * parts' setup messages); the edits written into the song and read back.
 * Given .tbl files (XG4/XGEditor) are read and checked too.
 *   test_xgtbl [model.tbl]... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/edit.h"
#include "../src/xgtbl.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("  FAIL %s: %s\n", name, msg); fails++; } } while (0)

static const char TBL[] =
    "; a made-up table\r\n"
    "[XGBLK]\r\nsize=3\r\n00=System\r\n01=Var_1\r\n02=Part_1\r\n\r\n"
    "[System]\r\nadrHML=00,00,00,00,00\r\nsize=7\r\n"
    "00=4,0000,00,00,-400,1,3,0,Master Tune (cent)\t;comment\r\n"
    "01=0,0000,07,04,-400,1,0,0,\r\n02=0,0000,0F,00,-400,1,0,0,\r\n03=0,0000,0F,00,-400,1,0,0,\r\n"
    "04=1,0,7F,7F,0,0,0,0,Master Volume\r\n06=1,28,58,40,-40,0,0,0,Transpose (semitones)\r\n\r\n"
    "[Var_1]\r\nadrHML=02,02,01,01,40\r\nsize=21\r\n"
    "40=2,0,7f,05,0,0,2,0,Var Type\r\n41=0,0,7f,00,0,0,2,0,\r\n"
    "42=2,0,0,0,0,0,4,0,effect#1\r\n56=1,00,7f,40,0,0,0,0,Variation Return\r\n57=1,01,7f,40,0,9,0,0,Variation Pan\r\n\r\n"
    "[Part_1]\r\nadrHML=08,08,00,0F,00\r\nsize=29\r\n"
    "04=1,00,7f,00.01.02.03.04.05.06.07.08.09.0A.0B.0C.0D.0E.0F,0,0,0,1,Rcv Ch\r\n"
    "0b=1,00,7f,64,0,0,0,1,Vol\r\n0e=1,00,7f,40,0,9,0,1,Pan\r\n0f=1,00,7f,00,0,9,0,1,Note Limit Lo\r\n\r\n"
    "[VarType]\r\nsize=2\r\n00=0500,*Delay\r\n01=4100,*Chorus\r\n\r\n"
    "[EffectTypeList]\r\nsize=2\r\n00=0500,DELAY L,C,R,*Delay,0A,0B\r\n01=4100,CHORUS1,*Chorus,06,36\r\n\r\n"
    "[*Delay]\r\n01=2,0,3FF,0,0,Lch Delay\r\n02=0,0,0,0,0,\r\n03=1,0,7F,0,0,Feedback Level\r\n\r\n"
    "[*Chorus]\r\n01=1,0,7F,0,0,LFO Frequency\r\n";

static void made_up(void)
{
    const char *name = "made-up table";
    XgTbl t;
    char *text = (char *)malloc(sizeof TBL);
    const XtBlock *b;
    const XtList *l;
    const XtSlotType *st;
    uint8_t a[3], by[4], v;
    char s[40];
    memcpy(text, TBL, sizeof TBL);
    CHECK(xt_parse(&t, text), "parsed");
    CHECK(t.nblk == 3, "three blocks");
    b = xt_block(&t, "System");
    CHECK(b && b->np == 3, "System: tune (4 bytes), volume, transpose");
    if (b && b->np == 3) {
        const XtParam *p = &t.par[b->p0];
        CHECK(p->n == 4 && !strcmp(p->name, "Master Tune (cent)"), "tune: 4 nibbles, its name");
        CHECK(xt_default(&t, p, 0) == 0x0400 && xt_max(p) == 0x07FF, "tune default / max");
        xt_display(p, 0x0400 + 15, s, sizeof s);
        CHECK(!strcmp(s, "+1.5 cent"), "tune shown in cents");
        xt_split(p, 0x0412, by);
        CHECK(by[0] == 0 && by[1] == 4 && by[2] == 1 && by[3] == 2 && xt_combine(p, by) == 0x412, "nibbles");
        xt_display(&t.par[b->p0 + 2], 0x40 - 3, s, sizeof s);
        CHECK(!strcmp(s, "-3"), "transpose -3");
    }
    b = xt_block(&t, "Part_1");
    CHECK(b && xt_instances(b) == 16, "16 parts");
    if (b) {
        uint8_t h, m;
        xt_hm(b, 9, &h, &m);
        CHECK(h == 8 && m == 9, "part 10 at 08 09");
        CHECK(xt_default(&t, &t.par[b->p0], 9) == 9 && xt_default(&t, &t.par[b->p0 + 1], 9) == 0x64, "per-part defaults");
        xt_display(&t.par[b->p0 + 2], 0, s, sizeof s);
        CHECK(!strcmp(s, "Rnd"), "pan 0 = random");
        xt_display(&t.par[b->p0 + 2], 40, s, sizeof s);
        CHECK(!strcmp(s, "L24"), "pan L24");
        xt_display(&t.par[b->p0 + 3], 60, s, sizeof s);
        CHECK(!strcmp(s, "C3"), "note C3");
    }
    b = xt_block(&t, "Var_1");
    CHECK(b && xt_is_fx_slot(&t.par[b->p0]) && xt_is_fx_slot(&t.par[b->p0 + 1]) && !xt_is_fx_slot(&t.par[b->p0 + 2]), "type and effect# on the effect page");
    CHECK(xt_slot_types(&t, XS_VAR, &st) == 2 && st[1].msb == 0x41, "variation types");
    CHECK(xt_type(&t, 5, 0) && !strcmp(xt_type(&t, 5, 0)->name, "DELAY L"), "type name");
    l = xt_type_list(&t, XS_VAR, 5, 0);
    CHECK(l && l->p[0].used && l->p[0].max == 0x3FF && !l->p[1].used && l->p[2].used && !strcmp(l->p[2].name, "Feedback Level"), "the type's parameters");
    CHECK(xt_fx_addr(XS_VAR, 0, 0, a) == 2 && a[2] == 0x42, "variation param 1 at 42 (2 bytes)");
    CHECK(xt_fx_addr(XS_VAR, 10, 0, a) == 1 && a[2] == 0x70, "variation param 11 at 70");
    CHECK(xt_fx_addr(XS_REV, 9, 0, a) == 1 && a[2] == 0x0B, "reverb param 10 at 0B");
    CHECK(xt_fx_addr(XS_INS2, 2, 1, a) == 2 && a[0] == 3 && a[1] == 1 && a[2] == 0x34, "insertion 2 param 3 wide at 03 01 34");
    /* the values: a change, a new variation type clears its params, a reset clears all */
    {
        XgMem m;
        static const uint8_t vol[] = {0x43, 0x10, 0x4C, 0x08, 0x02, 0x0B, 0x50, 0xF7};
        static const uint8_t vp[] = {0x43, 0x10, 0x4C, 0x02, 0x01, 0x42, 0x01, 0x10, 0xF7};
        static const uint8_t vt[] = {0x43, 0x10, 0x4C, 0x02, 0x01, 0x40, 0x41, 0x00, 0xF7};
        static const uint8_t on[] = {0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7};
        uint8_t bulk[16] = {0x43, 0x00, 0x4C, 0x00, 0x02, 0x00, 0x00, 0x04, 0x60, 0x3D};
        uint8_t pa[3] = {8, 2, 0x0B};
        int i, sum = 0;
        memset(&m, 0, sizeof m);
        CHECK(xm_apply_sysex(&m, vol, sizeof vol) && xm_get(&m, pa, &v) && v == 0x50, "part 3 volume");
        CHECK(xm_apply_sysex(&m, vp, sizeof vp) && m.n == 3, "variation param");
        CHECK(xm_apply_sysex(&m, vt, sizeof vt) && m.n == 3, "a new type: its params go, the type comes");
        for (i = 3; i < 10; i++) sum += bulk[i];
        bulk[10] = (uint8_t)((0x80 - (sum & 0x7F)) & 0x7F);
        bulk[11] = 0xF7;
        a[0] = 0; a[1] = 0; a[2] = 5;
        CHECK(xm_apply_sysex(&m, bulk, 12) && xm_get(&m, a, &v) && v == 0x3D, "bulk dump");
        bulk[10] ^= 1;
        CHECK(!xm_apply_sysex(&m, bulk, 12), "a bad checksum is no dump");
        CHECK(xm_apply_sysex(&m, on, sizeof on) && m.n == 0, "XG System On clears");
        xm_free(&m);
    }
    xt_free(&t);
    printf("%s made-up table\n", fails ? "FAIL" : "OK  ");
}

/* a song: XG On, part 1 volume by SysEx, part 2 pan and program by channel
 * messages before its note, a later CC (after the note) not taken */
static void song(void)
{
    const char *name = "song values";
    EdSong s;
    EdEv e;
    XgMem m;
    uint8_t a[3], v;
    static const uint8_t on[] = {0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7};
    static const uint8_t vol[] = {0x43, 0x10, 0x4C, 0x08, 0x00, 0x0B, 0x33, 0xF7};
    XtEdit ed[2];
    uint32_t i;
    int n;
    memset(&s, 0, sizeof s);
    memset(&m, 0, sizeof m);
    s.ppqn = 480;
    ed_add_track(&s, 0);
    ed_add_track(&s, 1);
    memset(&e, 0, sizeof e); e.st = 0xF0; e.len = sizeof on; e.data = ed_pool_add(&s, on, sizeof on); ed_insert(&s, 0, &e);
    e.tick = 10; e.len = sizeof vol; e.data = ed_pool_add(&s, vol, sizeof vol); ed_insert(&s, 0, &e);
    memset(&e, 0, sizeof e); e.st = 0xB1; e.d1 = 10; e.d2 = 0; ed_insert(&s, 1, &e);
    e.st = 0xC1; e.d1 = 24; ed_insert(&s, 1, &e);
    e.tick = 480; e.st = 0x91; e.d1 = 60; e.d2 = 100; e.dur = 240; ed_insert(&s, 1, &e);
    e.tick = 960; e.st = 0xB1; e.d1 = 7; e.d2 = 5; e.dur = 0; ed_insert(&s, 1, &e);
    xm_from_song(&m, &s);
    a[0] = 8; a[1] = 0; a[2] = 0x0B;
    CHECK(xm_get(&m, a, &v) && v == 0x33, "part 1 volume (SysEx)");
    a[1] = 1; a[2] = 0x0E;
    CHECK(xm_get(&m, a, &v) && v == 1, "part 2 pan hard left (CC 10 = 0, not random)");
    a[2] = 0x03;
    CHECK(xm_get(&m, a, &v) && v == 24, "part 2 program");
    a[2] = 0x0B;
    CHECK(!xm_get(&m, a, &v), "a volume after the first note is no setup");
    /* the edits: part 1 volume again (replaced), master volume (new) */
    memset(ed, 0, sizeof ed);
    ed[0].a[0] = 8; ed[0].a[1] = 0; ed[0].a[2] = 0x0B; ed[0].n = 1; ed[0].d[0] = 0x60;
    ed[1].a[0] = 0; ed[1].a[1] = 0; ed[1].a[2] = 0x04; ed[1].n = 1; ed[1].d[0] = 0x70;
    n = xt_write_song(&s, ed, 2);
    CHECK(n == 2, "two written");
    {
        int same = 0;
        for (i = 0; i < s.trk[0].n; i++) {
            const EdEv *x = &s.trk[0].ev[i];
            const uint8_t *d = s.pool + x->data;
            if (x->st == 0xF0 && x->len >= 7 && d[3] == 8 && d[4] == 0 && d[5] == 0x0B) same++;
        }
        CHECK(same == 1, "the old part 1 volume replaced");
        CHECK(s.trk[0].ev[0].st == 0xF0 && s.pool[s.trk[0].ev[0].data + 5] == 0x7E, "XG System On stays first");
    }
    {
        size_t len;
        uint8_t *b = ed_save(&s, &len);
        EdSong r;
        CHECK(b && ed_load(&r, b, len), "saved and read");
        if (b && r.ntrk) {
            xm_from_song(&m, &r);
            a[0] = 8; a[1] = 0; a[2] = 0x0B;
            CHECK(xm_get(&m, a, &v) && v == 0x60, "part 1 volume back from the file");
            a[0] = 0; a[1] = 0; a[2] = 0x04;
            CHECK(xm_get(&m, a, &v) && v == 0x70, "master volume back from the file");
            ed_free(&r);
        }
        free(b);
    }
    xm_free(&m);
    ed_free(&s);
    printf("%s song values\n", fails ? "FAIL" : "OK  ");
}

/* a real table: blocks there, every effect type of a slot has a name */
static void real(const char *name)
{
    FILE *f = fopen(name, "rb");
    long n;
    char *b;
    XgTbl t;
    int k, slot, f0 = fails, named = 0, total = 0;
    if (!f) return;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = (char *)malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return; }
    b[n] = 0;
    fclose(f);
    CHECK(xt_parse(&t, b), "parsed");
    CHECK(xt_block(&t, "System") && xt_block(&t, "Part_1"), "System and Part_1");
    for (slot = XS_REV; slot <= XS_VAR; slot++) {
        const XtSlotType *st;
        int nt = xt_slot_types(&t, slot, &st);
        CHECK(nt > 0, "effect types");
        for (k = 0; k < nt; k++) { total++; named += xt_type(&t, st[k].msb, st[k].lsb) != NULL && st[k].list >= 0; }
    }
    CHECK(named == total, "every type named, with its parameter list");
    printf("%s %s: %d blocks, %d parameters, %d effect types, %d lists\n", fails > f0 ? "FAIL" : "OK  ", name, t.nblk, t.npar, t.nty, t.nlst);
    xt_free(&t);
}

int main(int argc, char **argv)
{
    int i;
    made_up();
    song();
    for (i = 1; i < argc; i++) real(argv[i]);
    return fails ? 1 : 0;
}
