/* Recording (XGworks' realtime recording): MIDI In bytes into messages, and
 * a take written into a track - overdubbed or replacing what is there.
 * No AmigaOS calls; tested on the PC. */
#ifndef XG_REC_H
#define XG_REC_H

#include "edit.h"

/* A message as it came in: the song time (microseconds), its tick (set
 * before rec_apply), status and data. */
typedef struct { uint32_t us, tick; uint8_t st, d1, d2, n; } RecMsg;

/* The byte parser: running status; real time bytes (F8..FF) pass by,
 * SysEx and the other system messages are skipped. */
typedef struct { uint8_t st, d[2]; int got, sysex; } RecParse;
void rec_reset(RecParse *p);
/* One byte; 1 = a channel message is complete in `out` (st, d1, d2, n). */
int  rec_byte(RecParse *p, uint8_t b, RecMsg *out);

/* The take into track `trk`: notes (note-on to its note-off, a note still
 * held ends at t1), controllers, programs, pressure, pitch bend. ch >= 0:
 * all on that channel. replace: the track's notes starting in [t0, t1) and
 * its channel messages there are deleted first (XGworks: Replace).
 * Returns the notes written (-1 = no memory). */
int  rec_apply(EdSong *s, uint32_t trk, const RecMsg *m, uint32_t n, int ch, int replace, uint32_t t0, uint32_t t1);

#endif
