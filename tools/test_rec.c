/* Recording test (PC): the MIDI In byte parser and a take written into a
 * track (overdub, replace, held notes, one channel), the song written and
 * read back.
 *   test_rec [song.mid]... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/edit.h"
#include "../src/rec.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("  FAIL %s: %s\n", name, msg); fails++; } } while (0)

/* bytes in, messages out (tick = the byte's index * 10) */
static uint32_t feed(const uint8_t *b, int n, RecMsg *out)
{
    RecParse p;
    uint32_t k = 0;
    int i;
    rec_reset(&p);
    for (i = 0; i < n; i++)
        if (rec_byte(&p, b[i], &out[k])) { out[k].us = out[k].tick = (uint32_t)i * 10; k++; }
    return k;
}

static int notes(const EdSong *s, uint32_t t)
{
    uint32_t i;
    int n = 0;
    for (i = 0; i < s->trk[t].n; i++) n += (s->trk[t].ev[i].st & 0xF0) == 0x90 && s->trk[t].ev[i].d2;
    return n;
}

static int stable(const EdSong *s)
{
    size_t n;
    uint8_t *b = ed_save(s, &n);
    EdSong r;
    uint32_t t;
    int ok = b && ed_load(&r, b, n) && r.ntrk == s->ntrk;
    for (t = 0; ok && t < s->ntrk; t++) ok = notes(&r, t) == notes(s, t);
    if (b) ed_free(&r);
    free(b);
    return ok;
}

static void parser(void)
{
    const char *name = "parser";
    /* note on C3, running status (a second note, its note-off as velocity 0),
       a clock byte in the middle, SysEx skipped, a program change, pitch bend */
    static const uint8_t b[] = {0x90, 60, 100, 64, 90, 0xF8, 60, 0, 0xF0, 0x43, 0x10, 0xF7, 0x45, 0xC1, 5, 0xE0, 0, 0x40, 0x80, 64, 30};
    RecMsg m[16];
    uint32_t n = feed(b, (int)sizeof b, m);
    CHECK(n == 6, "six messages");
    CHECK(m[0].st == 0x90 && m[0].d1 == 60 && m[0].d2 == 100 && m[0].n == 3, "note on");
    CHECK(m[1].st == 0x90 && m[1].d1 == 64 && m[1].d2 == 90, "running status");
    CHECK(m[2].st == 0x90 && m[2].d1 == 60 && m[2].d2 == 0, "clock byte between data bytes");
    CHECK(m[3].st == 0xC1 && m[3].d1 == 5 && m[3].n == 2, "program after SysEx (its data skipped)");
    CHECK(m[4].st == 0xE0 && m[4].d2 == 0x40, "pitch bend");
    CHECK(m[5].st == 0x80 && m[5].d1 == 64, "note off");
    printf("%s parser\n", fails ? "FAIL" : "OK  ");
}

static void take(const char *file)
{
    const char *name = file ? file : "empty song";
    EdSong s;
    uint32_t t, i, n0;
    int k;
    RecMsg m[16];
    static const uint8_t b[] = {0x90, 60, 100, 0xB0, 1, 64, 0x90, 64, 90, 0x80, 60, 0, 0x90, 67, 80};
    uint32_t n = feed(b, (int)sizeof b, m);
    memset(&s, 0, sizeof s);
    if (file) {
        FILE *f = fopen(file, "rb");
        long len;
        uint8_t *buf;
        if (!f) return;
        fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
        buf = (uint8_t *)malloc((size_t)len);
        if (fread(buf, 1, (size_t)len, f) != (size_t)len || !ed_load(&s, buf, (size_t)len)) { fclose(f); free(buf); return; }
        fclose(f);
        free(buf);
    } else {
        s.ppqn = 480;
        if (!ed_add_track(&s, 0) || !ed_add_track(&s, 1)) { printf("FAIL no tracks\n"); fails++; return; }
    }
    t = s.ntrk - 1;
    /* overdub, channel 3: C3 (ends at the note-off), E3 and G3 held to the end (200) */
    n0 = (uint32_t)notes(&s, t);
    k = rec_apply(&s, t, m, n, 2, 0, 0, 200);
    CHECK(k == 3 && (uint32_t)notes(&s, t) == n0 + 3, "three notes overdubbed");
    for (i = 0; i < s.trk[t].n; i++) {
        const EdEv *e = &s.trk[t].ev[i];
        if (e->st == 0x92 && e->d1 == 60 && e->tick == 20) CHECK(e->dur == 90 && e->d2 == 100, "C3 from its note-on to its note-off");
        if (e->st == 0x92 && e->d1 == 64 && e->tick == 80) CHECK(e->dur == 120, "E3 held to the end");
        if (e->st == 0xB0 && e->d1 == 1 && e->tick == 50) CHECK(0, "the controller kept channel 1");
    }
    for (i = 1; i < s.trk[t].n; i++) CHECK(s.trk[t].ev[i - 1].tick <= s.trk[t].ev[i].tick, "time order");
    CHECK(stable(&s), "song after the take");
    /* replace over 0..200: the take again, the same notes, not more */
    /* (the track's notes starting before 200 go, the take's three come) */
    for (i = 0, n0 = 0; i < s.trk[t].n; i++) n0 += (s.trk[t].ev[i].st & 0xF0) == 0x90 && s.trk[t].ev[i].d2 && s.trk[t].ev[i].tick >= 200;
    k = rec_apply(&s, t, m, n, 2, 1, 0, 200);
    CHECK(k == 3 && (uint32_t)notes(&s, t) == n0 + 3, "replaced, not added");
    {
        int cc = 0;
        for (i = 0; i < s.trk[t].n; i++) cc += s.trk[t].ev[i].st == 0xB2 && s.trk[t].ev[i].d1 == 1 && s.trk[t].ev[i].tick == 50;
        CHECK(cc == 1, "one modulation (the old one replaced)");
    }
    /* channels as played */
    n0 = (uint32_t)notes(&s, t);
    k = rec_apply(&s, t, m, n, -1, 0, 1000, 2000);
    CHECK(k == 3, "as played");
    for (i = 0, k = 0; i < s.trk[t].n; i++) k += s.trk[t].ev[i].st == 0xB0 && s.trk[t].ev[i].d1 == 1 && s.trk[t].ev[i].tick == 50;
    CHECK(k == 1, "channel 1 kept");
    CHECK(stable(&s), "song after replace");
    printf("%s %s\n", fails ? "FAIL" : "OK  ", name);
    ed_free(&s);
}

int main(int argc, char **argv)
{
    int i;
    parser();
    take(NULL);
    for (i = 1; i < argc; i++) take(argv[i]);
    return fails ? 1 : 0;
}
