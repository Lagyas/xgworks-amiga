/* Event List selection / clipboard test (PC): on each song's first track
 * with notes - Select Same / Similar, Invert, Copy / Paste with the meta
 * data, Cut; the song written and read back.
 *   test_evsel <song.mid>... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/edit.h"
#include "../src/evsel.h"
#include "../src/rollops.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("  FAIL %s: %s\n", name, msg); fails++; } } while (0)

static uint32_t rows[200000];

static uint32_t all_rows(const EdSong *s, uint32_t t)
{
    uint32_t i;
    for (i = 0; i < s->trk[t].n && i < 200000; i++) rows[i] = i;
    return i;
}

static int stable(const EdSong *s)
{
    size_t n;
    uint8_t *b = ed_save(s, &n);
    EdSong r;
    uint32_t t;
    int ok = b && ed_load(&r, b, n) && r.ntrk == s->ntrk;
    for (t = 0; ok && t < s->ntrk; t++) ok = r.trk[t].n == s->trk[t].n;
    if (b) ed_free(&r);
    free(b);
    return ok;
}

static void one(const char *name)
{
    FILE *f = fopen(name, "rb");
    long len;
    uint8_t *b;
    EdSong s;
    uint32_t t, i, n, base = 0, want = 0, wsim = 0, n0;
    int k, f0 = fails;
    EsClip c;
    if (!f) return;
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    b = (uint8_t *)malloc((size_t)len);
    if (fread(b, 1, (size_t)len, f) != (size_t)len || !ed_load(&s, b, (size_t)len)) { fclose(f); free(b); return; }
    fclose(f);
    for (t = 0; t < s.ntrk; t++) {
        for (i = 0; i < s.trk[t].n && !ro_is_note(&s.trk[t].ev[i], -1); i++) {}
        if (i < s.trk[t].n) { base = i; break; }
    }
    if (t == s.ntrk) { ed_free(&s); free(b); return; }
    n = all_rows(&s, t);
    for (i = 0; i < n; i++) {
        const EdEv *e = &s.trk[t].ev[i];
        if (!ro_is_note(e, -1)) continue;
        want += e->d1 == s.trk[t].ev[base].d1;
        wsim += e->d1 % 12 == s.trk[t].ev[base].d1 % 12;
    }
    /* Same: that key only; Similar: that note in every octave */
    k = es_same(&s, t, rows, n, base, 0);
    CHECK(k == (int)want && s.trk[t].ev[base].sel, "same key");
    k = es_same(&s, t, rows, n, base, 1);
    CHECK(k == (int)wsim && wsim >= want, "same note name, any octave");
    CHECK(es_invert(&s, t, rows, n) == (int)(n - wsim), "inverted");
    /* a meta event's Same: the same meta type */
    for (i = 0; i < n && s.trk[t].ev[i].st != 0xFF; i++) {}
    if (i < n) {
        uint32_t m = 0, j;
        for (j = 0; j < n; j++) m += s.trk[t].ev[j].st == 0xFF && s.trk[t].ev[j].d1 == s.trk[t].ev[i].d1;
        CHECK(es_same(&s, t, rows, n, i, 0) == (int)m, "same meta type");
    }
    /* copy the selected notes (Same), paste them 4 bars after the song's last event */
    k = es_same(&s, t, rows, n, base, 0);
    memset(&c, 0, sizeof c);
    CHECK(es_copy(&s, t, rows, n, -1, &c) == k && c.ev[0].tick == 0, "copied from 0");
    {
        uint32_t at = s.trk[t].ev[s.trk[t].n - 1].tick + s.ppqn * 16;
        n0 = s.trk[t].n;
        CHECK(es_paste(&s, t, &c, at) == k && s.trk[t].n == n0 + (uint32_t)k, "pasted");
        n = all_rows(&s, t);
        CHECK(es_count(&s, t, rows, n) == k, "the pasted ones selected");
        for (i = 0; i < n; i++) if (s.trk[t].ev[i].sel) CHECK(s.trk[t].ev[i].tick >= at, "pasted there");
        CHECK(stable(&s), "song after paste");
        /* cut them (the copies) */
        CHECK(ro_delete_sel(&s, t) == k && s.trk[t].n == n0, "cut");
    }
    /* nothing selected: the cursor row is copied (a meta event with its data) */
    n = all_rows(&s, t);
    for (i = 0; i < n; i++) s.trk[t].ev[i].sel = 0;
    for (i = 0; i < n && !(s.trk[t].ev[i].st == 0xFF && s.trk[t].ev[i].len > 0); i++) {}
    if (i < n) {
        const EdEv *src = &s.trk[t].ev[i];
        uint8_t keep[64];
        uint32_t l = src->len < 64 ? src->len : 64;
        uint8_t ty = src->d1;
        memcpy(keep, s.pool + src->data, l);
        CHECK(es_copy(&s, t, rows, n, (long)i, &c) == 1, "the cursor row");
        CHECK(es_paste(&s, t, &c, 7) == 1, "pasted the meta");
        for (i = 0; i < s.trk[t].n && !s.trk[t].ev[i].sel; i++) {}
        CHECK(i < s.trk[t].n && s.trk[t].ev[i].tick == 7 && s.trk[t].ev[i].d1 == ty && !memcmp(s.pool + s.trk[t].ev[i].data, keep, l), "with its data");
        CHECK(stable(&s), "song after the meta paste");
    }
    es_clip_free(&c);
    printf("%s %s: track %lu, %lu same, %lu similar\n", fails > f0 ? "FAIL" : "OK  ", name, (unsigned long)t + 1, (unsigned long)want, (unsigned long)wsim);
    ed_free(&s);
    free(b);
}

int main(int argc, char **argv)
{
    int i;
    for (i = 1; i < argc; i++) one(argv[i]);
    return fails ? 1 : 0;
}
