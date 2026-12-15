/* The XG Editor window of XGWorks Lite (XGworks' XG Editor, XGEditor.dll):
 * the XG parameters of the chosen tone generator from XGworks' own tables
 * (XG4/XGEditor), page by page - System, Reverb, Chorus, Variation,
 * Insertion 1 / 2, Multi Part, Drum Setup, EQ -, sent at once as XG
 * Parameter Changes; Insert writes the changes into the song. */
#ifndef XG_XGEDWIN_H
#define XG_XGEDWIN_H

#include "app.h"

int  xe_open(App *a);
void xe_close(void);
unsigned long xe_signal(void);
/* 1 = the song changed (Insert). */
int  xe_handle(App *a);
/* Another song: its values are read again. */
void xe_refresh(App *a);

#endif
