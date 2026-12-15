/* What the Piano Roll does to the notes of a track (no drawing; tested on the PC).
 * `ch` = the channel shown (-1 = all). The selection is EdEv.sel. */
#ifndef XG_ROLLOPS_H
#define XG_ROLLOPS_H

#include "edit.h"

int  ro_is_note(const EdEv *e, int ch);
/* The note at tick / key (the last one drawn there), -1 = none. */
long ro_hit(const EdSong *s, uint32_t trk, int ch, uint32_t tick, int key);
void ro_select_none(EdSong *s, uint32_t trk);
int  ro_select_all(EdSong *s, uint32_t trk, int ch);
/* Notes starting in [t0, t1) with keys k0..k1; add = keep the others. */
int  ro_select_rect(EdSong *s, uint32_t trk, int ch, uint32_t t0, uint32_t t1, int k0, int k1, int add);
int  ro_count_sel(const EdSong *s, uint32_t trk);
/* Move the selected notes by dt ticks and dk keys (kept in 0..127, not before 0). */
int  ro_move_sel(EdSong *s, uint32_t trk, long dt, int dk);
/* Lengthen / shorten the selected notes by dd ticks (at least `min`). */
int  ro_size_sel(EdSong *s, uint32_t trk, long dd, uint32_t min);
int  ro_vel_sel(EdSong *s, uint32_t trk, int vel);
/* The pencil in the velocity lane: notes starting in [t0, t1] (either order)
 * get the velocity on the straight line from (t0, v0) to (t1, v1), 1..127. */
int  ro_vel_line(EdSong *s, uint32_t trk, int ch, uint32_t t0, int v0, uint32_t t1, int v1);
int  ro_delete_sel(EdSong *s, uint32_t trk);
/* A new note, the only one selected; returns its index (-1 = no memory). */
long ro_add_note(EdSong *s, uint32_t trk, int ch, uint32_t tick, int key, int vel, uint32_t dur);
/* Copy the selected notes `dt` ticks later (the copies selected); returns how many. */
int  ro_copy_sel(EdSong *s, uint32_t trk, long dt);
/* Controllers in the lane under the notes (XGworks' control section):
 * ctl 0..127 = that control change, RO_PB = pitch bend (0..16383, centre 8192). */
#define RO_PB 128
/* The value of an event of that controller (channel ch, -1 = any), else -1. */
long ro_ctl_val(const EdEv *e, int ctl, int ch);
/* Its events in [t0, t1) selected (add = keep the others); returns how many are selected. */
int  ro_ctl_select(EdSong *s, uint32_t trk, int ch, int ctl, uint32_t t0, uint32_t t1, int add);
/* The pencil: its events of channel ch in [t0, t1] replaced by a straight
 * line from (t0, v0) to (t1, v1), an event every `step` ticks and at t1 (a
 * click, t0 == t1: one event); returns the events written (-1 = no memory). */
int  ro_ctl_line(EdSong *s, uint32_t trk, int ch, int ctl, uint32_t t0, long v0, uint32_t t1, long v1, uint32_t step);
/* The eraser: its events (channel ch, -1 = any) in [t0, t1] deleted; returns how many. */
int  ro_ctl_erase(EdSong *s, uint32_t trk, int ch, int ctl, uint32_t t0, uint32_t t1);
/* The clipboard (Amiga+C / X / V): the selected notes, ticks from the first. */
typedef struct { EdEv *ev; uint32_t n; } RoClip;
/* The selected notes into the clipboard (the old content freed); returns how many. */
int  ro_clip_take(const EdSong *s, uint32_t trk, RoClip *c);
/* The clipboard at tick `at` (ch >= 0: on that channel), the pasted notes
 * the only ones selected; returns how many (-1 = no memory). */
int  ro_clip_paste(EdSong *s, uint32_t trk, const RoClip *c, uint32_t at, int ch);
void ro_clip_free(RoClip *c);
/* Grid: tick rounded down to the grid g (g <= 1: as it is). */
uint32_t ro_snap(uint32_t tick, uint32_t g);

/* The Staff's Display Quantize (XGworks: Setup > Display Quantize, 16th by
 * default): a note as shown with start and end on the grid of a 1/div note
 * (div 4, 8, 16, 32), at least one step long. u = length in 32nds (1..32,
 * longer = a whole note); dot, open head, stem, flags of that value. */
typedef struct { uint32_t tick; int u, dot, open, stem, flags; } RoShown;
void ro_staff_shown(uint32_t tick, uint32_t dur, uint32_t ppqn, int div, RoShown *o);

#endif
