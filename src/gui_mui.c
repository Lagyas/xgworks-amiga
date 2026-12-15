/* XGWorks Lite: the MUI window (when muimaster.library is installed). */
#include <exec/types.h>
#include <libraries/mui.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <clib/alib_protos.h>
#include <stdio.h>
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

struct Library *MUIMasterBase;

#ifndef MAKE_ID
#define MAKE_ID(a, b, c, d) ((ULONG)(a) << 24 | (ULONG)(b) << 16 | (ULONG)(c) << 8 | (ULONG)(d))
#endif

enum { ID_PLAY = 1, ID_STOP, ID_PREV, ID_NEXT, ID_OPEN, ID_FOLDER, ID_LIST, ID_POS, ID_TEMPO, ID_TRANS, ID_RESET, ID_OUT, ID_MIX, ID_LYR, ID_TRK, ID_ROLL, ID_DRUMS, ID_TEXTS, ID_XGM, ID_LYRED, ID_STAFF, ID_JOBS, ID_TV, ID_NEW, ID_CLOSE, ID_SAVEAS, ID_SCREEN, ID_HIDE, ID_SONGS, ID_SAVE, ID_PLAYCUR };

static Object *app, *win, *list, *spos, *ttime, *stempo, *strans, *creset, *cout, *tinfo, *lv;
static Object *bprev, *bplay, *bstop, *bnext, *bopen, *bdir, *bmix, *blyr, *btrk, *broll, *bdrum, *btext, *bxgm, *blyred, *bstaff, *bjobs, *btv, *bnew, *bclose, *bsaveas;

static ULONG getv(Object *o, ULONG attr)
{
    ULONG v = 0;
    GetAttr(attr, o, &v);
    return v;
}

static void fill_list(App *a)
{
    int i;
    DoMethod(list, MUIM_List_Clear);
    SetAttrs(list, MUIA_List_Quiet, TRUE, TAG_DONE);
    for (i = 0; i < a->count; i++) DoMethod(list, MUIM_List_InsertSingle, (ULONG)a->names[i], MUIV_List_Insert_Bottom);
    SetAttrs(list, MUIA_List_Quiet, FALSE, TAG_DONE);
}

static uint32_t stop_pos;   /* the position while stopped (exact, the slider has seconds) */

static void show(App *a)
{
    static char t[40];
    char x[16], y[16];
    uint32_t pos = app_playing(a) ? a->pl.pos_us : stop_pos;
    if (app_playing(a)) stop_pos = pos;
    app_time(x, pos);
    app_time(y, a->len_us);
    sprintf(t, "%s / %s", x, y);
    SetAttrs(ttime, MUIA_Text_Contents, (ULONG)t, TAG_DONE);
    if (app_playing(a)) SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Value, a->pl.pos_us / 1000000, TAG_DONE);
    a->pos_us = pos;
    kw_update(a, pos, 0);
    eds_position(a, pos, app_playing(a));
    SetAttrs(tinfo, MUIA_Text_Contents, (ULONG)a->info, TAG_DONE);
}

/* Load song k (when not loaded yet) and start it at `from`. */
static Object *cscreen;

static void start(App *a, int k, uint32_t from)
{
    if (k < 0) return;
    if (k != a->cur) {
        if (!app_load(a, k)) { show(a); return; }
        /* a loaded song shows its tracks (as the web / PC main view) */
        if (!tv_is_open()) tv_open(a);
    }
    mixmui_refresh(a);
    eds_refresh(a);
    kw_update(a, from, 1);
    SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Max, a->len_us / 1000000 + 1, MUIA_Numeric_Value, from / 1000000, TAG_DONE);
    SetAttrs(list, MUIA_NoNotify, TRUE, MUIA_List_Active, k, TAG_DONE);
    stop_pos = from;
    app_play(a, from);
    show(a);
}

int gui_mui(App *a)
{
    ULONG sigs = 0, id;
    int running = 1;
    if (!(MUIMasterBase = OpenLibrary((CONST_STRPTR)MUIMASTER_NAME, 19))) return -1;
    app = ApplicationObject,
        MUIA_Application_Title, (ULONG)"XGWorks Lite",
        MUIA_Application_Version, (ULONG)"$VER: XGWorks Lite 0.2 (07.11.2026)",
        MUIA_Application_Copyright, (ULONG)"Lagyas",
        MUIA_Application_Description, (ULONG)"MIDI / XG song player",
        MUIA_Application_Base, (ULONG)"XGWORKSLITE",
        MUIA_Application_HelpFile, (ULONG)"PROGDIR:XGWorksLite.guide",
        SubWindow, win = WindowObject,
            scr_pubname() ? MUIA_Window_PublicScreen : TAG_IGNORE, (ULONG)scr_pubname(),
            MUIA_Window_Title, (ULONG)"XGWorks Lite - Songs",
            MUIA_Window_ID, MAKE_ID('X', 'G', 'W', 'L'),
            MUIA_HelpNode, (ULONG)"Main_Window",
            WindowContents, VGroup,
                Child, lv = ListviewObject,
                    MUIA_Listview_List, list = ListObject,
                        InputListFrame,
                        MUIA_List_ConstructHook, MUIV_List_ConstructHook_String,
                        MUIA_List_DestructHook, MUIV_List_DestructHook_String,
                    End,
                End,
                Child, HGroup,
                    Child, bprev = SimpleButton("|<"),
                    Child, bplay = SimpleButton("_Play"),
                    Child, bstop = SimpleButton("_Stop"),
                    Child, bnext = SimpleButton(">|"),
                    Child, HSpace(0),
                    Child, bnew = SimpleButton("_New"),
                    Child, bclose = SimpleButton("Clos_e"),
                    Child, bopen = SimpleButton("_Open..."),
                    Child, bdir = SimpleButton("_Folder..."),
                End,
                Child, HGroup,
                    Child, bmix = SimpleButton("_Mixer..."),
                    Child, bxgm = SimpleButton("XG_M..."),
                    Child, blyr = SimpleButton("_Lyrics..."),
                    Child, blyred = SimpleButton("L_yr.Edit..."),
                    Child, btext = SimpleButton("Te_xts..."),
                    Child, bsaveas = SimpleButton("Save _as..."),
                End,
                Child, HGroup,
                    Child, btv = SimpleButton("Track _View..."),
                    Child, btrk = SimpleButton("_Tracks..."),
                    Child, broll = SimpleButton("_Roll..."),
                    Child, bdrum = SimpleButton("_Drums..."),
                    Child, bstaff = SimpleButton("St_aff..."),
                    Child, bjobs = SimpleButton("_Jobs..."),
                End,
                Child, ColGroup(2),
                    Child, Label("Position"),
                    Child, HGroup,
                        Child, spos = SliderObject, MUIA_Numeric_Min, 0, MUIA_Numeric_Max, 1, MUIA_Numeric_Value, 0, MUIA_Numeric_Format, (ULONG)"%ld s", End,
                        Child, ttime = TextObject, MUIA_Text_Contents, (ULONG)"0:00 / 0:00", MUIA_Text_SetMin, TRUE, End,
                    End,
                    Child, Label("Tempo"),
                    Child, stempo = SliderObject, MUIA_Numeric_Min, 25, MUIA_Numeric_Max, 400, MUIA_Numeric_Value, a->pl.tempo, MUIA_Numeric_Format, (ULONG)"%ld %%", End,
                    Child, Label("Transpose"),
                    Child, strans = SliderObject, MUIA_Numeric_Min, -12, MUIA_Numeric_Max, 12, MUIA_Numeric_Value, 0, End,
                    Child, Label("Reset"),
                    Child, HGroup,
                        Child, creset = CycleObject, MUIA_Cycle_Entries, (ULONG)app_reset_names, MUIA_Cycle_Active, a->reset, End,
                        Child, Label("Output"),
                        Child, cout = CycleObject, MUIA_Cycle_Entries, (ULONG)app_output_names, MUIA_Cycle_Active, a->output, End,
                    End,
                    Child, Label("Screen"),
                    Child, cscreen = CycleObject, MUIA_Cycle_Entries, (ULONG)scr_names, MUIA_Cycle_Active, a->screen, End,
                End,
                Child, tinfo = TextObject, TextFrame, MUIA_Background, MUII_TextBack, MUIA_Text_Contents, (ULONG)"", End,
            End,
        End,
    End;
    if (!app) {
        CloseLibrary(MUIMasterBase);
        MUIMasterBase = NULL;
        return -1;
    }
    {
        Object *const btn[20] = {bprev, bplay, bstop, bnext, bopen, bdir, bmix, blyr, btrk, broll, bdrum, btext, bxgm, blyred, bstaff, bjobs,
                                 btv, bnew, bclose, bsaveas};
        static const ULONG ids[20] = {ID_PREV, ID_PLAY, ID_STOP, ID_NEXT, ID_OPEN, ID_FOLDER, ID_MIX, ID_LYR, ID_TRK, ID_ROLL, ID_DRUMS, ID_TEXTS, ID_XGM,
                                      ID_LYRED, ID_STAFF, ID_JOBS, ID_TV, ID_NEW, ID_CLOSE, ID_SAVEAS};
        int k;
        mixmui_create(a, app);
        for (k = 0; k < 20; k++) DoMethod(btn[k], MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)app, 2, MUIM_Application_ReturnID, ids[k]);
    }
    /* the Songs window closes (the Track View is the main window) */
    DoMethod(win, MUIM_Notify, MUIA_Window_CloseRequest, TRUE, (ULONG)app, 2, MUIM_Application_ReturnID, ID_HIDE);
    DoMethod(lv, MUIM_Notify, MUIA_Listview_DoubleClick, TRUE, (ULONG)app, 2, MUIM_Application_ReturnID, ID_LIST);
    DoMethod(spos, MUIM_Notify, MUIA_Numeric_Value, MUIV_EveryTime, (ULONG)app, 2, MUIM_Application_ReturnID, ID_POS);
    DoMethod(stempo, MUIM_Notify, MUIA_Numeric_Value, MUIV_EveryTime, (ULONG)app, 2, MUIM_Application_ReturnID, ID_TEMPO);
    DoMethod(strans, MUIM_Notify, MUIA_Numeric_Value, MUIV_EveryTime, (ULONG)app, 2, MUIM_Application_ReturnID, ID_TRANS);
    DoMethod(creset, MUIM_Notify, MUIA_Cycle_Active, MUIV_EveryTime, (ULONG)app, 2, MUIM_Application_ReturnID, ID_RESET);
    DoMethod(cout, MUIM_Notify, MUIA_Cycle_Active, MUIV_EveryTime, (ULONG)app, 2, MUIM_Application_ReturnID, ID_OUT);
    DoMethod(cscreen, MUIM_Notify, MUIA_Cycle_Active, MUIV_EveryTime, (ULONG)app, 2, MUIM_Application_ReturnID, ID_SCREEN);
    fill_list(a);
    /* the main window: the Track View (as the web / PC version), and the Transport */
    if (!tv_open(a)) SetAttrs(win, MUIA_Window_Open, TRUE, TAG_DONE);
    tr_open(a);
    show(a);
    while (running) {
        if (a->want_cmd) {
            /* a command of the Track View / Transport */
            static const ULONG CMD_IDS[] = {0, ID_NEW, ID_OPEN, ID_SAVE, ID_SAVEAS, ID_CLOSE, ID_SONGS, ID_PLAYCUR, ID_STOP,
                                            MUIV_Application_ReturnID_Quit, ID_FOLDER};
            id = a->want_cmd > 0 && a->want_cmd <= APC_FOLDER ? CMD_IDS[a->want_cmd] : 0;
            a->want_cmd = APC_NONE;
        } else id = DoMethod(app, MUIM_Application_NewInput, (ULONG)&sigs);
        switch (id) {
        case ID_HIDE:
            SetAttrs(win, MUIA_Window_Open, FALSE, TAG_DONE);
            break;
        case ID_SONGS:
            SetAttrs(win, MUIA_Window_Open, TRUE, TAG_DONE);
            break;
        case ID_SAVE:
            if (a->cur >= 0) app_save(a); else snprintf(a->info, sizeof a->info, "No song to save.");
            show(a);
            break;
        case ID_PLAYCUR: {
            int k = a->cur >= 0 ? a->cur : (int)(LONG)getv(list, MUIA_List_Active);
            if (k < 0) k = 0;
            if (k < a->count) start(a, k, k == a->cur ? stop_pos : 0);
            else snprintf(a->info, sizeof a->info, "No songs: Open or Songs.");
            show(a);
            break;
        }
        case MUIV_Application_ReturnID_Quit:
            running = 0;
            break;
        case ID_LIST:
            start(a, (int)(LONG)getv(list, MUIA_List_Active), 0);
            break;
        case ID_PLAY: {
            int k = (int)(LONG)getv(list, MUIA_List_Active);
            if (k < 0) k = a->cur >= 0 ? a->cur : 0;
            start(a, k, k == a->cur ? stop_pos : 0);
            break;
        }
        case ID_STOP:
            app_stop(a);
            show(a);
            break;
        case ID_PREV:
        case ID_NEXT: {
            int k = a->cur + (id == ID_NEXT ? 1 : -1);
            if (k >= 0 && k < a->count) start(a, k, 0);
            break;
        }
        case ID_OPEN:
        case ID_FOLDER: {
            struct Window *w = NULL;
            int r;
            GetAttr(MUIA_Window_Window, win, (ULONG *)&w);
            if (!w) w = tv_window();
            SetAttrs(app, MUIA_Application_Sleep, TRUE, TAG_DONE);
            r = id == ID_OPEN ? app_ask_file(a, w) : app_ask_folder(a, w);
            SetAttrs(app, MUIA_Application_Sleep, FALSE, TAG_DONE);
            if (r) fill_list(a);
            if (r >= 2) start(a, r - 2, 0);
            show(a);
            break;
        }
        case ID_POS:
            stop_pos = getv(spos, MUIA_Numeric_Value) * 1000000UL;
            if (app_playing(a)) app_play(a, stop_pos);
            show(a);
            break;
        case ID_TEMPO:
            app_set_tempo(a, (int)(LONG)getv(stempo, MUIA_Numeric_Value));
            break;
        case ID_TRANS:
            app_set_transpose(a, (int)(LONG)getv(strans, MUIA_Numeric_Value));
            break;
        case ID_RESET:
            a->reset = (int)getv(creset, MUIA_Cycle_Active);
            app_names_std(a);
            eds_refresh(a);
            mixmui_refresh(a);
            break;
        case ID_OUT:
            a->output = (int)getv(cout, MUIA_Cycle_Active);
            app_output_changed(a);
            ms_refresh(a);
            break;
        case ID_SCREEN:
            a->screen = (int)getv(cscreen, MUIA_Cycle_Active);
            app_save_prefs(a);
            snprintf(a->info, sizeof a->info, "%s", a->screen ? "Screen: on the next start XGWorks Lite opens its own screen with these colours." : "Screen: on the next start on the Workbench.");
            show(a);
            break;
        case ID_MIX:
            mixmui_refresh(a);
            mixmui_open(1);
            break;
        case ID_LYR:
            kw_open(a);
            break;
        case ID_TRK:
            edw_tracks_open(a);
            show(a);
            break;
        case ID_ROLL:
            pr_open(a);
            show(a);
            break;
        case ID_DRUMS:
            dw_open(a);
            show(a);
            break;
        case ID_TEXTS:
            lw_open(a);
            show(a);
            break;
        case ID_XGM:
            xw_open(a);
            break;
        case ID_LYRED:
            yw_open(a);
            show(a);
            break;
        case ID_STAFF:
            sw_open(a);
            show(a);
            break;
        case ID_JOBS:
            jw_open(a);
            show(a);
            break;
        case ID_TV:
            tv_open(a);
            show(a);
            break;
        case ID_NEW:
        case ID_CLOSE:
        case ID_SAVEAS: {
            struct Window *w = NULL;
            app_stop(a);
            if (id == ID_NEW) app_new(a);
            else if (id == ID_CLOSE) app_close(a);
            else {
                GetAttr(MUIA_Window_Window, win, (ULONG *)&w);
                if (!w) w = tv_window();
                app_save_as(a, w);
            }
            fill_list(a);
            if (a->cur >= 0) SetAttrs(list, MUIA_NoNotify, TRUE, MUIA_List_Active, a->cur, TAG_DONE);
            SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Max, a->len_us / 1000000 + 1, MUIA_Numeric_Value, 0, TAG_DONE);
            mixmui_refresh(a);
            eds_refresh(a);
            kw_update(a, 0, 1);
            show(a);
            break;
        }
        default:
            if (mixmui_handle(a, id)) {
                if (a->cur >= 0) SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Max, a->len_us / 1000000 + 1, TAG_DONE);
                show(a);
            }
            break;
        }
        if (running && sigs) {
            sigs = Wait(sigs | pl_signal() | kw_signal() | eds_signal() | SIGBREAKF_CTRL_C);
            if (sigs & eds_signal()) {
                if (eds_handle(a, sigs)) {
                    mixmui_refresh(a);
                    if (a->cur >= 0) {
                        SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Max, a->len_us / 1000000 + 1, TAG_DONE);
                        SetAttrs(list, MUIA_NoNotify, TRUE, MUIA_List_Active, a->cur, TAG_DONE);
                    }
                    kw_update(a, 0, 1);
                }
                show(a);
            }
            if (sigs & SIGBREAKF_CTRL_C) running = 0;
            if (sigs & kw_signal()) {
                if (kw_handle(a, app_playing(a) ? a->pl.pos_us : getv(spos, MUIA_Numeric_Value) * 1000000UL)) {
                    mixmui_refresh(a);
                    eds_refresh(a);
                    if (a->cur >= 0) SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Max, a->len_us / 1000000 + 1, TAG_DONE);
                }
                show(a);
            }
            if (a->want_mixer) { a->want_mixer = 0; mixmui_open(1); }
            if (a->locate_us >= 0) {
                /* a window moved the song position */
                uint32_t t = (uint32_t)a->locate_us;
                a->locate_us = -1;
                if (app_playing(a)) app_play(a, t);
                stop_pos = t;
                SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Value, t / 1000000, TAG_DONE);
                show(a);
            }
            if (sigs & pl_signal()) {
                if (app_poll(a) && a->autonext && a->cur + 1 < a->count) start(a, a->cur + 1, 0);
                else show(a);
            }
            if (a->rec_done) {
                /* a take was written into the song */
                a->rec_done = 0;
                mixmui_refresh(a);
                eds_refresh(a);
                if (a->cur >= 0) SetAttrs(spos, MUIA_NoNotify, TRUE, MUIA_Numeric_Max, a->len_us / 1000000 + 1, TAG_DONE);
                show(a);
            }
            sigs &= ~(pl_signal() | SIGBREAKF_CTRL_C);
            if (kw_is_open() || (sigs & kw_signal())) sigs &= ~kw_signal();
            sigs &= ~eds_signal();
        }
    }
    app_stop(a);
    kw_close();
    eds_close();
    SetAttrs(win, MUIA_Window_Open, FALSE, TAG_DONE);
    MUI_DisposeObject(app);
    CloseLibrary(MUIMasterBase);
    MUIMasterBase = NULL;
    return 0;
}
