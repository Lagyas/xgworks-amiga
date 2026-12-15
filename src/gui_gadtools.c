/* XGWorks Lite: the classic window (GadTools; OS 3.0+, no extra libraries). */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/lists.h>
#include <exec/nodes.h>
#include <intuition/intuition.h>
#include <intuition/gadgetclass.h>
#include <libraries/gadtools.h>
#include <graphics/text.h>
#include <dos/dos.h>
#include <clib/alib_protos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/gadtools.h>
#include <proto/graphics.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gui.h"
#include "mixwin.h"
#include "karawin.h"
#include "edwin.h"
#include "pianoroll.h"
#include "drumwin.h"
#include "lyrwin.h"
#include "editors.h"
#include "xgmwin.h"
#include "lyredwin.h"
#include "staffwin.h"
#include "jobwin.h"
#include "trackview.h"
#include "transport.h"
#include "midisetup.h"
#include "screen.h"

struct Library *GadToolsBase;

enum { G_LIST, G_PREV, G_PLAY, G_STOP, G_NEXT, G_MIX, G_LYR, G_TRK, G_ROLL, G_DRUMS, G_TEXTS, G_XGM, G_LYRED, G_STAFF, G_JOBS, G_TV, G_NEW, G_CLOSE, G_SAVEAS, G_OPEN, G_FOLDER, G_POS, G_TIME, G_TEMPO, G_TRANS, G_RESET, G_OUT, G_SCREEN, G_INFO, G_COUNT };

static struct Gadget *gad[G_COUNT];
static struct Window *win;
static struct List names;
static struct Node *nodes;
static char timebuf[40];
static uint32_t shown_pos;

static void set(int g, ULONG tag, ULONG val)
{
    GT_SetGadgetAttrs(gad[g], win, NULL, tag, val, TAG_DONE);
}

static void fill_list(App *a)
{
    int i;
    set(G_LIST, GTLV_Labels, ~0UL);
    free(nodes);
    NewList(&names);
    nodes = (struct Node *)calloc(a->count ? a->count : 1, sizeof(struct Node));
    for (i = 0; nodes && i < a->count; i++) {
        nodes[i].ln_Name = a->names[i];
        AddTail(&names, &nodes[i]);
    }
    set(G_LIST, GTLV_Labels, (ULONG)&names);
}

static void show(App *a)
{
    char x[16], y[16];
    uint32_t pos = app_playing(a) ? a->pl.pos_us : shown_pos;
    app_time(x, pos);
    app_time(y, a->len_us);
    sprintf(timebuf, "%s / %s", x, y);
    set(G_TIME, GTTX_Text, (ULONG)timebuf);
    if (app_playing(a)) {
        shown_pos = pos;
        set(G_POS, GTSL_Level, pos / 1000000);
    }
    a->pos_us = pos;
    kw_update(a, pos, 0);
    eds_position(a, pos, app_playing(a));
    set(G_INFO, GTTX_Text, (ULONG)a->info);
}

static void start(App *a, int k, uint32_t from)
{
    if (k < 0 || k >= a->count) return;
    if (k != a->cur) {
        if (!app_load(a, k)) { show(a); return; }
        /* a loaded song shows its tracks (as the web / PC main view) */
        if (!tv_is_open()) tv_open(a);
    }
    mixgt_refresh(a);
    eds_refresh(a);
    kw_update(a, from, 1);
    shown_pos = from;
    set(G_POS, GTSL_Max, a->len_us / 1000000 + 1);
    set(G_POS, GTSL_Level, from / 1000000);
    set(G_LIST, GTLV_Selected, k);
    set(G_LIST, GTLV_MakeVisible, k);
    app_play(a, from);
    show(a);
}

static struct Gadget *glist;
static void *gvi;
static WORD win_iw, win_ih;
static int sel = -1, running = 1;
static ULONG secs0, mics0;

/* the window for the requesters: the Songs window, else the Track View */
static struct Window *req_window(void) { return win ? win : tv_window(); }

/* the Songs window (the list, Position, Tempo, Transpose, Reset, Output, Screen) */
static void open_main(App *a)
{
    struct Screen *scr;
    if (win) { WindowToFront(win); ActivateWindow(win); return; }
    if (!(scr = LockPubScreen((CONST_STRPTR)scr_pubname()))) return;
    win = OpenWindowTags(NULL,
        WA_Title, (ULONG)"XGWorks Lite - Songs",
        WA_InnerWidth, win_iw, WA_InnerHeight, win_ih,
        WA_Left, 40, WA_Top, 30,
        WA_Gadgets, (ULONG)glist,
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_Activate, TRUE,
        WA_PubScreen, (ULONG)scr,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | IDCMP_VANILLAKEY | IDCMP_RAWKEY | LISTVIEWIDCMP | SLIDERIDCMP | BUTTONIDCMP | CYCLEIDCMP,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    if (!win) return;
    GT_RefreshWindow(win, NULL);
    if (a->cur >= 0) set(G_LIST, GTLV_Selected, a->cur);
}

static void close_main(void)
{
    if (!win) return;
    /* the gadgets stay (they are opened again with the window) */
    RemoveGList(win, glist, -1);
    CloseWindow(win);
    win = NULL;
}

/* a gadget of the Songs window (also asked for by the Track View / Transport) */
static void gadget(App *a, int gid, ULONG cls, UWORD code, ULONG secs, ULONG mics)
{
        switch (gid) {
        case G_LIST:
            if (cls != IDCMP_GADGETUP) break;
            /* a double click plays */
            if ((int)code == sel && DoubleClick(secs0, mics0, secs, mics)) start(a, sel, 0);
            sel = code;
            secs0 = secs; mics0 = mics;
            break;
        case G_PLAY: {
            int k = sel >= 0 ? sel : (a->cur >= 0 ? a->cur : 0);
            start(a, k, k == a->cur ? shown_pos : 0);
            break;
        }
        case G_STOP:
            app_stop(a);
            show(a);
            break;
        case G_MIX:
            mixgt_open(a);
            break;
        case G_LYR:
            kw_open(a);
            break;
        case G_TRK:
            edw_tracks_open(a);
            show(a);
            break;
        case G_ROLL:
            pr_open(a);
            show(a);
            break;
        case G_DRUMS:
            dw_open(a);
            show(a);
            break;
        case G_TEXTS:
            lw_open(a);
            show(a);
            break;
        case G_XGM:
            xw_open(a);
            break;
        case G_LYRED:
            yw_open(a);
            show(a);
            break;
        case G_STAFF:
            sw_open(a);
            show(a);
            break;
        case G_JOBS:
            jw_open(a);
            show(a);
            break;
        case G_TV:
            tv_open(a);
            show(a);
            break;
        case G_NEW:
        case G_CLOSE:
        case G_SAVEAS:
            app_stop(a);
            if (gid == G_NEW) app_new(a);
            else if (gid == G_CLOSE) app_close(a);
            else app_save_as(a, req_window());
            fill_list(a);
            sel = a->cur;
            if (a->cur >= 0) set(G_LIST, GTLV_Selected, a->cur);
            shown_pos = 0;
            set(G_POS, GTSL_Max, a->len_us / 1000000 + 1);
            set(G_POS, GTSL_Level, 0);
            mixgt_refresh(a);
            eds_refresh(a);
            kw_update(a, 0, 1);
            show(a);
            break;
        case G_PREV:
        case G_NEXT: {
            int k = a->cur + (gid == G_NEXT ? 1 : -1);
            if (k >= 0 && k < a->count) { sel = k; start(a, k, 0); }
            break;
        }
        case G_OPEN:
        case G_FOLDER: {
            int r = gid == G_OPEN ? app_ask_file(a, req_window()) : app_ask_folder(a, req_window());
            if (r) { fill_list(a); sel = -1; }
            if (r >= 2) { sel = r - 2; start(a, sel, 0); }
            show(a);
            break;
        }
        case G_POS:
            shown_pos = (uint32_t)code * 1000000UL;
            if (cls == IDCMP_GADGETUP && app_playing(a)) app_play(a, shown_pos);
            show(a);
            break;
        case G_TEMPO:
            app_set_tempo(a, (WORD)code);
            break;
        case G_TRANS:
            app_set_transpose(a, (WORD)code);
            break;
        case G_RESET:
            a->reset = code;
            app_names_std(a);
            eds_refresh(a);
            mixgt_refresh(a);
            break;
        case G_OUT:
            a->output = code;
            app_output_changed(a);
            ms_refresh(a);
            break;
        case G_SCREEN:
            a->screen = code;
            app_save_prefs(a);
            snprintf(a->info, sizeof a->info, "%s", code ? "Screen: on the next start XGWorks Lite opens its own screen with these colours." : "Screen: on the next start on the Workbench.");
            show(a);
            break;
        }
}

int gui_gadtools(App *a)
{
    struct Screen *scr;
    struct Gadget *g;
    struct NewGadget ng;
    WORD fh, top, x0, w, y, bh, lh;
    if (!(GadToolsBase = OpenLibrary((CONST_STRPTR)"gadtools.library", 39))) return -1;
    if (!(scr = LockPubScreen((CONST_STRPTR)scr_pubname()))) { CloseLibrary(GadToolsBase); return -1; }
    gvi = GetVisualInfo(scr, TAG_DONE);
    fh = scr->Font->ta_YSize;
    top = scr->WBorTop + fh + 1 + 4;
    x0 = scr->WBorLeft + 8;
    w = 600;
    bh = fh + 6;
    lh = fh * 8 + 4;
    NewList(&names);

    g = CreateContext(&glist);
    memset(&ng, 0, sizeof ng);
    ng.ng_TextAttr = scr->Font;
    ng.ng_VisualInfo = gvi;

    y = top;
    ng.ng_LeftEdge = x0; ng.ng_TopEdge = y; ng.ng_Width = w; ng.ng_Height = lh;
    ng.ng_GadgetID = G_LIST;
    g = gad[G_LIST] = CreateGadget(LISTVIEW_KIND, g, &ng, GTLV_ShowSelected, 0, GTLV_Labels, (ULONG)&names, TAG_DONE);
    y += lh + 4;
    {
        /* two rows: playing and files; the windows */
        static const char *const txt[20] = {"|<", "Play", "Stop", ">|", "New", "Close", "Open...", "Folder...",
                                            "Mixer...", "XGM...", "Lyrics...", "Lyr.Edit...", "Texts...", "Save as...",
                                            "Track View...", "Tracks...", "Roll...", "Drums...", "Staff...", "Jobs..."};
        static const WORD bw[20] = {40, 64, 64, 40, 50, 54, 84, 84, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96, 96};
        static const int ids[20] = {G_PREV, G_PLAY, G_STOP, G_NEXT, G_NEW, G_CLOSE, G_OPEN, G_FOLDER, G_MIX, G_XGM, G_LYR, G_LYRED, G_TEXTS, G_SAVEAS,
                                    G_TV, G_TRK, G_ROLL, G_DRUMS, G_STAFF, G_JOBS};
        WORD x = x0;
        int k;
        for (k = 0; k < 20; k++) {
            if (k == 4) x = x0 + 236;
            if (k == 6) x = x0 + w - 172;
            if (k == 8 || k == 14) { x = x0; y += bh + 4; }
            ng.ng_LeftEdge = x; ng.ng_TopEdge = y; ng.ng_Width = bw[k]; ng.ng_Height = bh;
            ng.ng_GadgetText = (UBYTE *)txt[k]; ng.ng_GadgetID = ids[k]; ng.ng_Flags = PLACETEXT_IN;
            g = gad[ids[k]] = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
            x += bw[k] + 4;
        }
    }
    y += bh + 6;
    ng.ng_Flags = PLACETEXT_LEFT;
    ng.ng_LeftEdge = x0 + 90; ng.ng_TopEdge = y; ng.ng_Width = w - 90 - 100; ng.ng_Height = fh + 4;
    ng.ng_GadgetText = (UBYTE *)"Position"; ng.ng_GadgetID = G_POS;
    g = gad[G_POS] = CreateGadget(SLIDER_KIND, g, &ng, GTSL_Min, 0, GTSL_Max, 1, GTSL_Level, 0, GA_RelVerify, TRUE, TAG_DONE);
    ng.ng_LeftEdge = x0 + w - 96; ng.ng_Width = 96; ng.ng_GadgetText = NULL; ng.ng_GadgetID = G_TIME;
    g = gad[G_TIME] = CreateGadget(TEXT_KIND, g, &ng, GTTX_Text, (ULONG)"0:00 / 0:00", TAG_DONE);
    y += fh + 8;
    ng.ng_LeftEdge = x0 + 90; ng.ng_TopEdge = y; ng.ng_Width = w - 90 - 60;
    ng.ng_GadgetText = (UBYTE *)"Tempo"; ng.ng_GadgetID = G_TEMPO;
    g = gad[G_TEMPO] = CreateGadget(SLIDER_KIND, g, &ng, GTSL_Min, 25, GTSL_Max, 400, GTSL_Level, a->pl.tempo, GTSL_LevelFormat, (ULONG)"%3ld%%", GTSL_MaxLevelLen, 5, GTSL_LevelPlace, PLACETEXT_RIGHT, GA_RelVerify, TRUE, TAG_DONE);
    y += fh + 8;
    ng.ng_TopEdge = y; ng.ng_GadgetText = (UBYTE *)"Transpose"; ng.ng_GadgetID = G_TRANS;
    g = gad[G_TRANS] = CreateGadget(SLIDER_KIND, g, &ng, GTSL_Min, -12, GTSL_Max, 12, GTSL_Level, a->pl.transpose, GTSL_LevelFormat, (ULONG)"%+3ld", GTSL_MaxLevelLen, 4, GTSL_LevelPlace, PLACETEXT_RIGHT, GA_RelVerify, TRUE, TAG_DONE);
    y += fh + 8;
    ng.ng_TopEdge = y; ng.ng_Width = 130; ng.ng_Height = bh; ng.ng_GadgetText = (UBYTE *)"Reset"; ng.ng_GadgetID = G_RESET;
    g = gad[G_RESET] = CreateGadget(CYCLE_KIND, g, &ng, GTCY_Labels, (ULONG)app_reset_names, GTCY_Active, a->reset, TAG_DONE);
    ng.ng_LeftEdge = x0 + w - 150; ng.ng_Width = 150; ng.ng_GadgetText = (UBYTE *)"Output"; ng.ng_GadgetID = G_OUT;
    g = gad[G_OUT] = CreateGadget(CYCLE_KIND, g, &ng, GTCY_Labels, (ULONG)app_output_names, GTCY_Active, a->output, TAG_DONE);
    y += bh + 4;
    ng.ng_LeftEdge = x0 + 90; ng.ng_TopEdge = y; ng.ng_Width = 130; ng.ng_GadgetText = (UBYTE *)"Screen"; ng.ng_GadgetID = G_SCREEN;
    g = gad[G_SCREEN] = CreateGadget(CYCLE_KIND, g, &ng, GTCY_Labels, (ULONG)scr_names, GTCY_Active, a->screen, TAG_DONE);
    y += bh + 6;
    ng.ng_LeftEdge = x0; ng.ng_TopEdge = y; ng.ng_Width = w; ng.ng_Height = fh + 4; ng.ng_GadgetText = NULL; ng.ng_GadgetID = G_INFO;
    g = gad[G_INFO] = CreateGadget(TEXT_KIND, g, &ng, GTTX_Text, (ULONG)a->info, GTTX_Border, TRUE, TAG_DONE);
    y += fh + 8;

    if (!g) {
        FreeGadgets(glist);
        FreeVisualInfo(gvi);
        UnlockPubScreen(NULL, scr);
        return -1;
    }
    win_iw = (WORD)(w + 16);
    win_ih = (WORD)(y - scr->WBorTop - fh - 1 + 2);
    UnlockPubScreen(NULL, scr);
    fill_list(a);
    /* the main window: the Track View (as the web / PC version), and the Transport */
    if (!tv_open(a)) open_main(a);
    tr_open(a);
    show(a);

    while (running) {
        struct IntuiMessage *m;
        ULONG sigs = Wait((win ? 1UL << win->UserPort->mp_SigBit : 0) | pl_signal() | mixgt_signal() | kw_signal() | eds_signal() | SIGBREAKF_CTRL_C);
        if (sigs & eds_signal()) {
            if (eds_handle(a, sigs)) {
                mixgt_refresh(a);
                if (a->cur >= 0) set(G_POS, GTSL_Max, a->len_us / 1000000 + 1);
                kw_update(a, shown_pos, 1);
            }
            show(a);
        }
        if (sigs & kw_signal()) {
            if (kw_handle(a, app_playing(a) ? a->pl.pos_us : shown_pos)) {
                mixgt_refresh(a);
                eds_refresh(a);
                if (a->cur >= 0) set(G_POS, GTSL_Max, a->len_us / 1000000 + 1);
            }
            show(a);
        }
        if (a->want_mixer) { a->want_mixer = 0; mixgt_open(a); }
        if (a->want_cmd) {
            /* a command of the Track View / Transport */
            int cmd = a->want_cmd;
            a->want_cmd = APC_NONE;
            switch (cmd) {
            case APC_NEW: gadget(a, G_NEW, IDCMP_GADGETUP, 0, 0, 0); break;
            case APC_OPEN: gadget(a, G_OPEN, IDCMP_GADGETUP, 0, 0, 0); break;
            case APC_FOLDER: gadget(a, G_FOLDER, IDCMP_GADGETUP, 0, 0, 0); break;
            case APC_SAVEAS: gadget(a, G_SAVEAS, IDCMP_GADGETUP, 0, 0, 0); break;
            case APC_CLOSE: gadget(a, G_CLOSE, IDCMP_GADGETUP, 0, 0, 0); break;
            case APC_SAVE: if (a->cur >= 0) app_save(a); else snprintf(a->info, sizeof a->info, "No song to save."); show(a); break;
            case APC_SONGS: open_main(a); break;
            case APC_PLAY: {
                int k = a->cur >= 0 ? a->cur : sel >= 0 ? sel : 0;
                if (k < a->count) start(a, k, k == a->cur ? shown_pos : 0);
                else snprintf(a->info, sizeof a->info, "No songs: Open or Songs.");
                show(a);
                break;
            }
            case APC_STOP: app_stop(a); show(a); break;
            case APC_QUIT: running = 0; break;
            }
        }
        if (a->locate_us >= 0) {
            /* a window moved the song position */
            uint32_t t = (uint32_t)a->locate_us;
            a->locate_us = -1;
            if (app_playing(a)) app_play(a, t);
            shown_pos = t;
            set(G_POS, GTSL_Level, t / 1000000);
            show(a);
        }
        if (sigs & mixgt_signal()) {
            mixgt_handle(a);
            if (a->cur >= 0) set(G_POS, GTSL_Max, a->len_us / 1000000 + 1);
            show(a);
        }
        if (sigs & SIGBREAKF_CTRL_C) running = 0;
        if (sigs & pl_signal()) {
            if (app_poll(a) && a->autonext && a->cur + 1 < a->count) start(a, a->cur + 1, 0);
            else show(a);
        }
        if (a->rec_done) {
            /* a take was written into the song */
            a->rec_done = 0;
            mixgt_refresh(a);
            eds_refresh(a);
            if (a->cur >= 0) set(G_POS, GTSL_Max, a->len_us / 1000000 + 1);
            show(a);
        }
        while (running && win && (m = GT_GetIMsg(win->UserPort))) {
            ULONG cls = m->Class, secs = m->Seconds, mics = m->Micros;
            UWORD code = m->Code;
            struct Gadget *src = (struct Gadget *)m->IAddress;
            GT_ReplyIMsg(m);
            switch (cls) {
            case IDCMP_CLOSEWINDOW:
                close_main();
                break;
            case IDCMP_REFRESHWINDOW:
                GT_BeginRefresh(win);
                GT_EndRefresh(win, TRUE);
                break;
            case IDCMP_RAWKEY:
                if (code == 0x5F) app_help();   /* the Help key */
                break;
            case IDCMP_VANILLAKEY:
                if (code == 'p' || code == 'P' || code == ' ') start(a, sel >= 0 ? sel : (a->cur >= 0 ? a->cur : 0), sel == a->cur || sel < 0 ? shown_pos : 0);
                else if (code == 's' || code == 'S') { app_stop(a); show(a); }
                else if (code == 27) close_main();
                break;
            case IDCMP_MOUSEMOVE:
            case IDCMP_GADGETUP:
                gadget(a, src->GadgetID, cls, code, secs, mics);
                break;
            }
        }
    }
    app_stop(a);
    mixgt_close();
    kw_close();
    eds_close();
    close_main();
    FreeGadgets(glist);
    FreeVisualInfo(gvi);
    free(nodes);
    nodes = NULL;
    CloseLibrary(GadToolsBase);
    return 0;
}
