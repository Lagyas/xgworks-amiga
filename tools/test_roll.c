/* Piano Roll operations test (PC): on each song's first note track -
 * hit test, rectangle selection, moving (time and key), lengthening,
 * velocity, copying, deleting, a new note; the song written and read back
 * after each step with the expected notes.
 *   test_roll <song.mid>... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/edit.h"
#include "../src/rollops.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("  FAIL %s: %s\n", name, msg); fails++; } } while (0)

static int notes(const EdSong *s, uint32_t t)
{
    uint32_t i;
    int n = 0;
    for (i = 0; i < s->trk[t].n; i++) n += ro_is_note(&s->trk[t].ev[i], -1);
    return n;
}

/* written and read back: the same notes */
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

static void one(const char *name)
{
    FILE *f = fopen(name, "rb");
    long n;
    uint8_t *b;
    EdSong s;
    uint32_t t;
    long i;
    int k, before, ch;
    EdEv first;
    if (!f) return;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = (uint8_t *)malloc((size_t)n);
    if (fread(b, 1, (size_t)n, f) != (size_t)n || !ed_load(&s, b, (size_t)n)) { fclose(f); free(b); return; }
    fclose(f);
    for (t = 0; t < s.ntrk && !notes(&s, t); t++) {}
    if (t == s.ntrk) { ed_free(&s); free(b); return; }
    for (i = 0; !ro_is_note(&s.trk[t].ev[i], -1); i++) {}
    first = s.trk[t].ev[i];
    ch = first.st & 0x0F;
    before = notes(&s, t);
    /* hit: inside the note, not after it */
    CHECK(ro_hit(&s, t, ch, first.tick + first.dur / 2, first.d1) >= 0, "hit inside");
    CHECK(ro_hit(&s, t, ch, first.tick, (first.d1 + 1) & 127) != i || first.d1 == 127, "hit other key");
    /* select the first bar of notes, move them a beat later and two keys up */
    k = ro_select_rect(&s, t, -1, 0, first.tick + 1, 0, 127, 0);
    CHECK(k >= 1, "select rect");
    CHECK(ro_move_sel(&s, t, s.ppqn, 2) == k, "move");
    for (i = 1; i < (long)s.trk[t].n; i++) CHECK(s.trk[t].ev[i - 1].tick <= s.trk[t].ev[i].tick, "order after move");
    CHECK(ro_hit(&s, t, ch, first.tick + s.ppqn, (first.d1 + 2) & 127) >= 0 || first.d1 > 125, "moved note there");
    CHECK(stable(&s), "song after move");
    /* longer, softer */
    CHECK(ro_size_sel(&s, t, s.ppqn, 10) == k, "size");
    CHECK(ro_vel_sel(&s, t, 33) == k, "velocity");
    /* copy a bar later: more notes */
    CHECK(ro_copy_sel(&s, t, (long)s.ppqn * 4) == k, "copy");
    CHECK(notes(&s, t) == before + k, "copies there");
    CHECK(stable(&s), "song after copy");
    /* delete the copies */
    CHECK(ro_delete_sel(&s, t) == k, "delete");
    CHECK(notes(&s, t) == before, "back to the notes before");
    /* the pencil's line in the velocity lane: from 20 to 120 over the first bar */
    {
        uint32_t t0 = first.tick, t1 = first.tick + s.ppqn * 4;
        int m = ro_vel_line(&s, t, ch, t1, 120, t0, 20), bad = 0;
        CHECK(m >= 1, "velocity line");
        for (i = 0; i < (long)s.trk[t].n; i++) {
            const EdEv *e = &s.trk[t].ev[i];
            long want;
            if (!ro_is_note(e, ch) || e->tick < t0 || e->tick > t1) continue;
            want = 20 + (100L * (long)(e->tick - t0) * 2 + (long)(t1 - t0)) / (2 * (long)(t1 - t0));
            bad += e->d2 != want;
        }
        CHECK(!bad, "velocities on the line");
        /* below the lane: velocity 1, the notes stay notes */
        m = notes(&s, t);
        ro_vel_line(&s, t, ch, t0, -5, t1, -5);
        for (i = 0, bad = 0; i < (long)s.trk[t].n; i++) {
            const EdEv *e = &s.trk[t].ev[i];
            bad += (e->st & 0xF0) == 0x90 && (e->st & 0x0F) == ch && e->tick >= t0 && e->tick <= t1 && e->d2 != 1;
        }
        CHECK(!bad && notes(&s, t) == m, "velocity at least 1");
        CHECK(stable(&s), "song after velocity line");
    }
    /* the clipboard: the selected notes copied, pasted two bars on (channel kept), cut */
    {
        RoClip c = { 0 };
        uint32_t at = first.tick + s.ppqn * 8;
        int m = notes(&s, t), sel = ro_select_rect(&s, t, -1, 0, first.tick + s.ppqn * 4, 0, 127, 0);
        CHECK(ro_clip_take(&s, t, &c) == sel && sel >= 1, "clip take");
        CHECK(c.ev[0].tick == 0, "clip from 0");
        CHECK(ro_clip_paste(&s, t, &c, at, -1) == sel && notes(&s, t) == m + sel, "paste");
        CHECK(ro_count_sel(&s, t) == sel, "the pasted notes selected");
        for (i = 0; i < (long)s.trk[t].n; i++) if (s.trk[t].ev[i].sel) break;
        CHECK(i < (long)s.trk[t].n && s.trk[t].ev[i].tick == at, "pasted there");
        CHECK(stable(&s), "song after paste");
        CHECK(ro_delete_sel(&s, t) == sel && notes(&s, t) == m, "pasted notes cut");
        /* with a channel shown: pasted on that channel */
        CHECK(ro_clip_paste(&s, t, &c, at, 9) == sel, "paste on a channel");
        for (i = 0, m = 0; i < (long)s.trk[t].n; i++) m += s.trk[t].ev[i].sel && (s.trk[t].ev[i].st & 0x0F) != 9;
        CHECK(!m, "all on that channel");
        ro_delete_sel(&s, t);
        ro_clip_free(&c);
        CHECK(!c.ev && !c.n && ro_clip_paste(&s, t, &c, 0, -1) == 0, "empty clipboard");
    }
    /* controllers in the lane: a modulation line over a bar, a pitch bend line, select, erase */
    {
        uint32_t q = s.ppqn, k2, total = s.trk[t].n;
        long last = -1;
        int m = ro_ctl_line(&s, t, ch, 1, q * 4, 127, 0, 0, q / 4), up = 1, cnt = 0, pb;
        CHECK(m == 17, "17 modulation events (every 16th and the end)");
        for (k2 = 0; k2 < s.trk[t].n; k2++) {
            long v = ro_ctl_val(&s.trk[t].ev[k2], 1, ch);
            if (v < 0 || s.trk[t].ev[k2].tick > q * 4) continue;
            cnt++;
            if (v < last) up = 0;
            last = v;
        }
        CHECK(cnt == 17 && up && last == 127, "rising to 127");
        for (k2 = 1; k2 < s.trk[t].n; k2++) CHECK(s.trk[t].ev[k2 - 1].tick <= s.trk[t].ev[k2].tick, "order after line");
        /* again over the same range: replaced, not added */
        total = s.trk[t].n;
        CHECK(ro_ctl_line(&s, t, ch, 1, 0, 64, q * 4, 64, q / 4) == 17 && s.trk[t].n == total, "line replaces");
        pb = ro_ctl_line(&s, t, ch, RO_PB, q, 8192, q * 2, 16383, q / 2);
        CHECK(pb == 3, "pitch bend line");
        for (k2 = 0, last = -1; k2 < s.trk[t].n; k2++) {
            long v = ro_ctl_val(&s.trk[t].ev[k2], RO_PB, ch);
            if (v >= 0 && s.trk[t].ev[k2].tick == q * 2) last = v;
        }
        CHECK(last == 16383, "pitch bend to the top");
        CHECK(stable(&s), "song after controllers");
        CHECK(ro_ctl_select(&s, t, ch, 1, 0, q * 4 + 1, 0) == 17, "select modulation");
        CHECK(ro_ctl_erase(&s, t, ch, 1, 0, q * 4) == 17 && ro_ctl_erase(&s, t, ch, RO_PB, q, q * 2) == 3, "erase");
        CHECK(ro_ctl_select(&s, t, ch, 1, 0, q * 4 + 1, 0) == 0, "erased");
        ro_select_none(&s, t);
    }
    /* markers: one added on the master track, found by time, next / previous */
    {
        static EdMark mk[256];
        int m0 = ed_marks(&s, mk, 256), m1, k3, ok = 1;
        uint32_t at = s.ppqn * 4 * 3 + 7, nt = 0;
        CHECK(ed_add_mark(&s, at, "Verse") >= 0, "marker added");
        m1 = ed_marks(&s, mk, 256);
        CHECK(m1 == m0 + 1, "one more marker");
        for (k3 = 1; k3 < m1; k3++) if (mk[k3 - 1].tick > mk[k3].tick) ok = 0;
        CHECK(ok, "markers by time");
        for (k3 = 0; k3 < m1 && !(mk[k3].tick == at && mk[k3].trk == 0); k3++) {}
        CHECK(k3 < m1 && s.trk[0].ev[mk[k3].i].len == 5 && !memcmp(s.pool + s.trk[0].ev[mk[k3].i].data, "Verse", 5), "the marker's name");
        CHECK(ed_near_mark(&s, at - 1, 1, &nt) && nt == at, "next marker");
        CHECK(ed_near_mark(&s, at + 1, -1, &nt) && nt == at, "previous marker");
        CHECK(!ed_near_mark(&s, 0, -1, &nt), "none before the start");
        CHECK(stable(&s), "song after marker");
    }
    /* a new note, then everything selected */
    CHECK(ro_add_note(&s, t, ch, ro_snap(1000, s.ppqn / 4), 60, 99, s.ppqn) >= 0, "add");
    CHECK(ro_count_sel(&s, t) == 1 && notes(&s, t) == before + 1, "the new note alone selected");
    CHECK(ro_select_all(&s, t, -1) == before + 1, "select all");
    CHECK(stable(&s), "song after add");
    /* move before the start: stops at 0 */
    ro_move_sel(&s, t, -100000000L, 0);
    {
        uint32_t m = 0xFFFFFFFFUL;
        for (i = 0; i < (long)s.trk[t].n; i++)
            if (s.trk[t].ev[i].sel && s.trk[t].ev[i].tick < m) m = s.trk[t].ev[i].tick;
        CHECK(m == 0, "moved to 0, not before");
    }
    printf("%s %s: track %lu, %d notes, %d moved / sized / copied / deleted\n", fails ? "FAIL" : "OK  ", name, (unsigned long)t + 1, before, k);
    ed_free(&s);
    free(b);
}

/* the Staff's Display Quantize */
static void staff_shown(void)
{
    const char *name = "display quantize";
    RoShown o;
    /* 16th grid at 480: a note at 130 for 50 ticks is a 16th at 120 */
    ro_staff_shown(130, 50, 480, 16, &o);
    CHECK(o.tick == 120 && o.u == 2 && o.flags == 2 && !o.dot, "16th");
    /* a slightly short quarter is a quarter */
    ro_staff_shown(479, 430, 480, 16, &o);
    CHECK(o.tick == 480 && o.u == 8 && o.flags == 0 && !o.open && o.stem, "quarter");
    /* a 32nd: shown on the 32nd grid, a 16th on the 16th grid, an 8th on the quarter grid is a quarter */
    ro_staff_shown(0, 60, 480, 32, &o);
    CHECK(o.u == 1 && o.flags == 3, "32nd");
    ro_staff_shown(0, 60, 480, 16, &o);
    CHECK(o.u == 2, "32nd on the 16th grid");
    ro_staff_shown(0, 240, 480, 4, &o);
    CHECK(o.u == 8, "8th on the quarter grid");
    /* dotted quarter, dotted half (open), whole (no stem) */
    ro_staff_shown(0, 720, 480, 16, &o);
    CHECK(o.u == 12 && o.dot && !o.open, "dotted quarter");
    ro_staff_shown(0, 1440, 480, 16, &o);
    CHECK(o.u == 24 && o.dot && o.open, "dotted half");
    ro_staff_shown(0, 4000, 480, 16, &o);
    CHECK(o.u == 32 && o.open && !o.stem, "whole");
    printf("%s display quantize\n", fails ? "FAIL" : "OK  ");
}

int main(int argc, char **argv)
{
    int i;
    staff_shown();
    for (i = 1; i < argc; i++) one(argv[i]);
    return fails ? 1 : 0;
}
