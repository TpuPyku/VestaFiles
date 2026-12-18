// files.cpp - VestaFiles: the file manager of the Lada Vesta head unit (PROJECT.md "VestaFiles и VestaNote", the
// user 2026-11-27): two panels as Total Commander's, big buttons for a finger, VestaHome's look (VestaCore vtheme).
// The bar on top: copy, move (into the other panel), delete, rename, a new folder, properties, all, the view. A long
// press ticks a file and starts choosing, then taps tick more (fsmodel.h FsPick). The panels, the volumes, the view
// (stage 1); the operations in a thread of their own with their dialogs and the keyboard (stage 2: vf_ops.inc,
// vf_keys.inc). "Защита системы" (on at every start): the unit's memory read only (fsmodel.h FsMay).
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdarg.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG   // (VestaCore vpic: the previews' progressive JPEGs, BMP)
#define STBI_ONLY_BMP
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#define STBI_ASSERT(x) ((void)0)
#include "stb_image.h"
#include "fsmodel.h"
#include "fsact.h"     // the bar's buttons: may they act, and why not
#include "fsread.h"
#include "fslayout.h"
#include "fsops.h"
#include "vkeys.h"    // VestaCore: the keyboard's text and cursor
#include "vkbd.h"     // VestaCore: the keyboard's keys
#include "vfkeys.h"   // the name's page (VestaNote's too)
#include "vtheme.h"   // VestaCore: VestaHome's colours
#include "vfont.h"    // VestaCore: the unsmoothed font
#include "vtouch.h"   // VestaCore: the finger on the resistive panel
#include "vhap.h"     // VestaCore: VestaHome's commands (a file opened there)
#include "fsthumb.h"  // the previews (VestaCore vpic)
#include "vfgdi.h"    // the GDI helpers (VestaNote's too)
#include "vaspect.h"  // VestaCore: the unit's pixels wider than tall - round and square things drawn narrower

// The pixels' aspect corrected (vaspect.h): always on the unit; the PC's square pixels as they are unless started
// with /aspect (to see the unit's look in a screenshot).
#ifdef UNDER_CE
static const bool s_asp = true;
#else
static bool s_asp;
#endif

static const wchar_t* kVer = L"0.1";
#define APP_CLASS L"VestaFiles_Wnd"
#define WM_FILES_SHOW (WM_APP + 1)

enum { kW = 800, kH = 480, kBarH = 64, kHeadH = 52, kPanelW = 400, kListTop = kBarH + kHeadH,
       kListH = kH - kListTop, kBack = 16 };
enum { TIMER_LONG = 1, TIMER_FLING = 2, TIMER_NOTE = 3, kLongMs = 600, kFlingMs = 16, kNoteMs = 3000 };

// ---------------------------------------------------------------- icons

enum Icon { IC_COPY, IC_MOVE, IC_DELETE, IC_RENAME, IC_NEWDIR, IC_PROPS, IC_ALL, IC_VIEW, IC_CLOSE, IC_FOLDER,
            IC_FILE, IC_MUSIC, IC_IMAGE, IC_VIDEO, IC_TEXT, IC_ARCHIVE, IC_EXE, IC_UP, IC_SD, IC_USB, IC_FLASH,
            IC_TICK, IC_WARN, IC_BACKSPACE, IC_COUNT };
static const wchar_t* kIconKey[IC_COUNT] = { L"copy", L"move", L"delete", L"rename", L"newdir", L"props", L"all",
    L"view", L"close", L"folder", L"file", L"music", L"image", L"video", L"text", L"archive", L"exe", L"up", L"sd",
    L"usb", L"flash", L"tick", L"warn", L"backspace" };
static const Icon kTypeIcon[] = { IC_FILE, IC_MUSIC, IC_IMAGE, IC_VIDEO, IC_TEXT, IC_ARCHIVE, IC_EXE };   // FST_*
static const Icon kVolIcon[] = { IC_SD, IC_USB, IC_FLASH };                                              // FSV_*

struct Img { int w, h; unsigned char* px; };   // premultiplied RGBA
static Img s_icon[IC_COUNT];

// ---------------------------------------------------------------- state

struct Panel {
    wchar_t dir[kFsPath];
    FsList  l;
    FsPick  pick;
    int     scroll;          // px from the list's top
    bool    bad, cut;        // the folder could not be read; not all of it fits
    wchar_t back[kBack][kFsPath];
    int     nback;
    u64     freeB, totalB;
};
static Panel s_p[2];
static int   s_act;          // the panel the finger was last in: the operations' source

enum { MENU_NONE, MENU_VOLS, MENU_VIEW };
static int   s_menu, s_menuPanel;
static FsVol s_vols[12];
static int   s_nvols;

static bool  s_hidden, s_ext = true;   // the view: hidden files shown, extensions shown
static bool  s_wrap;                   // the view: long names in lines (the user 2026-12-09; fslayout.h FSM_WRAP)
static bool  s_locked = true;          // "Защита системы": the unit's memory, \Windows read only (fsmodel.h FsMay)
static int   s_sort = FSS_NAME;
static bool  s_desc;
static int   s_mode = FSM_LIST;           // the view: FSM_* (fslayout.h)

static int Mode()   // the view with its flag: what fslayout lays out
{
    return s_mode | (s_wrap ? FSM_WRAP : 0);
}

static VTheme  s_t;
static wchar_t s_dir[MAX_PATH], s_ini[MAX_PATH];
static wchar_t s_fontFile[2][MAX_PATH];
static const wchar_t* s_face = L"Tahoma";
static HFONT   s_fName, s_fSmall, s_fBold, s_fCap;
static HWND    s_wnd;
static HBITMAP s_back;
static unsigned short* s_bits;
static wchar_t s_note[96];

static VTouch s_touch;
static int    s_downZone;     // where the finger came down: Z_*
static int    s_downPanel, s_downScroll;
static bool   s_longDone;     // the long press acted: the lift does nothing
static double s_flingV;       // px/ms, the list under the lifted finger
static int    s_flingPanel;
static DWORD  s_flingT;
static bool   s_barDrag;     // the finger came down on the scroll bar's thumb: it drags it
static int    s_downY;       // the finger's shown y at the press (the thumb follows it from there)
enum { Z_NONE, Z_BAR, Z_HEAD, Z_LIST, Z_SBAR, Z_MENU, Z_DLG };

// ---------------------------------------------------------------- drawing

// The icons' top edge: the list's rows draw them under the panel's head no more (the user 2026-11-28: folder icons over
// the back arrow - GDI's clip region does not hold for pixels written straight into the DIB)
static int s_iconTop;

// An icon scaled to size at (x, y), painted in c (the picture is its mask: VestaHome's icons are white); on the unit
// narrower, centred: square there (fslayout.h FsNarrow).
static void Icon_(Icon ic, int x, int y, int size, COLORREF c)
{
    const Img& im = s_icon[ic];
    if (!im.px)
        return;
    int w = FsNarrow(&x, size, s_asp);
#ifndef UNDER_CE
    GdiFlush();   // the desktop's GDI batches its drawing: finished before the pixels are touched
#endif
    for (int dy = 0; dy < size; dy++) {
        int py = y + dy;
        if (py < s_iconTop || py >= kH)
            continue;
        const unsigned char* row = im.px + (dy * im.h / size) * im.w * 4;
        unsigned short* dst = s_bits + (kH - 1 - py) * kW;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx, a = row[(dx * im.w / w) * 4 + 3];
            if (px < 0 || px >= kW || !a)
                continue;
            unsigned p = dst[px];
            int inv = 255 - a;
            int r = (GetRValue(c) * a + ((p >> 8) & 0xF8) * inv) / 255;
            int g = (GetGValue(c) * a + ((p >> 3) & 0xFC) * inv) / 255;
            int b = (GetBValue(c) * a + ((p << 3) & 0xF8) * inv) / 255;
            dst[px] = RGB565(r, g, b);
        }
    }
}

// ---------------------------------------------------------------- panels

static bool HasUp(const Panel* p)
{
    return !FsIsRoot(p->dir);
}

static int Items(const Panel* p)   // the entries (no ".." among them: the head's button goes up, the user 2026-11-28)
{
    return p->l.n;
}

static int MaxScroll(const Panel* p)
{
    return FsMaxScroll(Mode(), Items(p), kListH);
}

static int ListW(const Panel* p)   // the items' width: the panel's less its scroll bar (fslayout.h FsListW)
{
    return FsListW(Mode(), Items(p), kListH, kPanelW);
}

static void Clamp(Panel* p)
{
    if (p->scroll > MaxScroll(p))
        p->scroll = MaxScroll(p);
    if (p->scroll < 0)
        p->scroll = 0;
}

// The ticked names (a pool of them, zero-separated) before the folder is read again: ticked again after it.
// The ticked ones (malloc, zero-separated, an empty one ends them): their names, or their full paths (an operation's
// sources); NULL - none ticked, no memory. Sized by the names themselves (8000 ticked must not take MBs).
static wchar_t* Ticked(const Panel* p, bool full)
{
    if (!p->pick.n)
        return NULL;
    int dir = full ? (int)wcslen(p->dir) + 1 : 0;
    wchar_t* all = (wchar_t*)malloc((p->l.used + p->pick.n * dir + 1) * sizeof(wchar_t));
    int k = 0;
    for (int i = 0; all && i < p->l.n; i++)
        if (p->l.e[i].sel && (full ? FsJoin(p->dir, FsName(&p->l, i), all + k) : wcscpy(all + k, FsName(&p->l, i)) != NULL))
            k += (int)wcslen(all + k) + 1;
    if (all)
        all[k] = 0;
    return all;
}

static void TickAgain(Panel* p, const wchar_t* names)
{
    for (const wchar_t* s = names; s && *s; s += wcslen(s) + 1)
        for (int i = 0; i < p->l.n; i++)
            if (!wcscmp(FsName(&p->l, i), s))
                FsPickLong(&p->l, &p->pick, i);
}

static void Load(Panel* p, bool keepTicks = false)   // the folder read again, sorted
{
    wchar_t* ticked = keepTicks ? Ticked(p, false) : NULL;
    p->bad = FsRead(&p->l, p->dir, s_hidden, &p->cut) < 0;
    FsListSort(&p->l, s_sort, s_desc);
    p->pick.on = false;
    p->pick.n = 0;
    TickAgain(p, ticked);
    free(ticked);
    if (!FsFree(p->dir, &p->freeB, &p->totalB))
        p->freeB = p->totalB = 0;
    Clamp(p);
}

static void ScrollTo(Panel* p, const wchar_t* name)   // the row of name in view (the folder we came up from)
{
    for (int i = 0; i < p->l.n; i++)
        if (!_wcsicmp(FsName(&p->l, i), name)) {
            p->scroll = FsScrollFor(Mode(), i, kListH);
            break;
        }
    Clamp(p);
}

static void Go(Panel* p, const wchar_t* dir, bool remember)
{
    if (remember && wcscmp(p->dir, dir)) {
        if (p->nback == kBack) {
            memmove(p->back[0], p->back[1], sizeof(p->back[0]) * (kBack - 1));
            p->nback--;
        }
        wcscpy(p->back[p->nback++], p->dir);
    }
    wcsncpy(p->dir, dir, kFsPath - 1);
    p->dir[kFsPath - 1] = 0;
    p->scroll = 0;
    Load(p);
}

static void GoUp(Panel* p)
{
    wchar_t up[kFsPath], child[kFsPath];
    if (!FsUp(p->dir, up, child))
        return;
    Go(p, up, true);
    ScrollTo(p, child);
}

static void GoBack(Panel* p)
{
    if (!p->nback)
        return;
    wchar_t dir[kFsPath];
    wcscpy(dir, p->back[--p->nback]);
    Go(p, dir, false);
}

static void Note(const wchar_t* s)
{
    wcsncpy(s_note, s, 95);
    s_note[95] = 0;
    SetTimer(s_wnd, TIMER_NOTE, kNoteMs, NULL);
}

static void OpenFile(const Panel* p, int i);   // (vf_open.inc)

static void Open(Panel* p, int i)   // a tap, not choosing: into a folder, a file opened
{
    wchar_t path[kFsPath];
    if (!FsIsDir(&p->l, i)) {
        OpenFile(p, i);
        return;
    }
    if (FsJoin(p->dir, FsName(&p->l, i), path))
        Go(p, path, true);
    else
        Note(L"Слишком длинный путь");
}

static void ResortAll()   // (the view changed: the ticks kept)
{
    for (int k = 0; k < 2; k++)
        Load(&s_p[k], true);
}

// ---------------------------------------------------------------- settings (VestaFiles.ini beside the exe, UTF-8)

static void IniLoad()
{
    HANDLE f = CreateFile(s_ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    char buf[2048];
    DWORD got = 0;
    ReadFile(f, buf, sizeof(buf) - 1, &got, NULL);
    CloseHandle(f);
    buf[got] = 0;
    for (char* line = strtok(buf, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char* eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq++ = 0;
        if (!strcmp(line, "hidden"))
            s_hidden = atoi(eq) != 0;
        else if (!strcmp(line, "ext"))
            s_ext = atoi(eq) != 0;
        else if (!strcmp(line, "wrap"))
            s_wrap = atoi(eq) != 0;
        else if (!strcmp(line, "sort"))
            s_sort = atoi(eq) >= 0 && atoi(eq) < FSS_COUNT ? atoi(eq) : FSS_NAME;
        else if (!strcmp(line, "desc"))
            s_desc = atoi(eq) != 0;
        else if (!strcmp(line, "view"))
            s_mode = atoi(eq) >= 0 && atoi(eq) < FSM_COUNT ? atoi(eq) : FSM_LIST;
        else if (!strcmp(line, "left") || !strcmp(line, "right"))
            MultiByteToWideChar(CP_UTF8, 0, eq, -1, s_p[line[0] == 'r'].dir, kFsPath);
    }
}

static void IniSave()
{
    char buf[2048], dirs[2][kFsPath * 3];
    for (int k = 0; k < 2; k++)
        WideCharToMultiByte(CP_UTF8, 0, s_p[k].dir, -1, dirs[k], sizeof(dirs[k]), NULL, NULL);
    int n = _snprintf(buf, sizeof(buf),
                      "hidden=%d\r\next=%d\r\nwrap=%d\r\nsort=%d\r\ndesc=%d\r\nview=%d\r\nleft=%s\r\nright=%s\r\n",
                      s_hidden, s_ext, s_wrap, s_sort, s_desc, s_mode, dirs[0], dirs[1]);
    if (n < 0)
        return;
    HANDLE f = CreateFile(s_ini, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    DWORD put;
    WriteFile(f, buf, n, &put, NULL);
    CloseHandle(f);
}

// ---------------------------------------------------------------- the bar

enum Act { A_COPY = FSB_COPY, A_MOVE = FSB_MOVE, A_DELETE = FSB_DELETE, A_RENAME = FSB_RENAME, A_NEWDIR = FSB_NEWDIR,
           A_PROPS = FSB_PROPS, A_ALL = FSB_ALL, A_VIEW, A_CLOSE, A_COUNT };
static const wchar_t* kActName[A_COUNT] = { L"Копировать", L"Перенести", L"Удалить", L"Имя", L"Папка",
                                            L"Свойства", L"Все", L"Вид", L"Закрыть" };
static const Icon kActIcon[A_COUNT] = { IC_COPY, IC_MOVE, IC_DELETE, IC_RENAME, IC_NEWDIR, IC_PROPS, IC_ALL, IC_VIEW,
                                        IC_CLOSE };
static int s_pressAct = -1;

static int BarX(int a)   // the buttons' left edges: 9 over 800 px
{
    return a * kW / A_COUNT;
}

static int DirMay(const wchar_t* dir, bool locked)   // what may be put into a folder (FSA_*)
{
    wchar_t in[kFsPath];
    return FsJoin(dir, L"x", in) ? FsMay(in, locked) : FSA_NO;
}

static int PickedMay(const Panel* p, bool locked)   // the strictest of the ticked entries'
{
    int worst = FSA_YES;
    wchar_t path[kFsPath];
    for (int i = 0; i < p->l.n; i++)
        if (p->l.e[i].sel) {
            int m = FsJoin(p->dir, FsName(&p->l, i), path) ? FsMay(path, locked) : FSA_NO;
            worst = m > worst ? m : worst;
        }
    return worst;
}

static void ActState(FsActState* st)   // the active panel's, for fsact.h (once a frame: the ticks walked twice)
{
    const Panel* p = &s_p[s_act];
    const wchar_t* there = s_p[!s_act].dir;
    st->picked = p->pick.n;
    st->pickedMay = st->picked ? PickedMay(p, s_locked) : FSA_YES;
    st->pickedOpen = st->picked ? PickedMay(p, false) : FSA_YES;
    st->here = DirMay(p->dir, s_locked);
    st->hereOpen = DirMay(p->dir, false);
    st->there = DirMay(there, s_locked);
    st->thereOpen = DirMay(there, false);
    st->entries = p->l.n;
}

static int ActWhyIn(int a, const FsActState* st)
{
    return FsActWhy(a < A_VIEW ? a : FSB_OTHER, st);
}

static int ActWhy(int a)   // FSW_OK - the button can act now, else why not
{
    FsActState st;
    ActState(&st);
    return ActWhyIn(a, &st);
}

static bool ActOn(int a)
{
    return ActWhy(a) == FSW_OK;
}

// What a grey button says when pressed (the user 2026-11-28: nothing could be done and nothing said why)
static const wchar_t* const kWhyText[] = {
    L"", L"Сначала выберите: долгое нажатие на файл", L"Новое имя — только одному", L"Папка пуста",
    L"Выбранное — только чтение: «Вид» → «Защита системы»", L"Выбранное менять нельзя (корень, папка тома)",
    L"Эта папка — только чтение: «Вид» → «Защита системы»", L"В эту папку ничего не положить (корень)",
    L"Вторая панель — только чтение: «Вид» → «Защита системы»", L"Во вторую панель не положить: откройте в ней папку" };

static void DrawBar(HDC dc)
{
    Fill(dc, 0, 0, kW, kBarH, s_t.panel);
    FsActState st;
    ActState(&st);
    for (int a = 0; a < A_COUNT; a++) {
        int x = BarX(a), w = BarX(a + 1) - x;
        bool on = ActWhyIn(a, &st) == FSW_OK, down = a == s_pressAct;
        if (down)
            Round(dc, x + 3, 4, x + w - 3, kBarH - 4, 14, s_t.accent);
        COLORREF c = down ? s_t.ink : on ? s_t.text : s_t.off;
        Icon_(kActIcon[a], x + (w - 28) / 2, 8, 28, c);
        TextMid(dc, x + 2, 40, w - 4, kActName[a], s_fCap, down ? s_t.ink : on ? s_t.muted : s_t.off);
    }
}

// ---------------------------------------------------------------- a panel on the screen

static void Ago(u64 t, wchar_t* out, int cap)   // the file's time: "27.11.26 14:05"
{
    FILETIME ft = { (DWORD)t, (DWORD)(t >> 32) }, lt;
    SYSTEMTIME st;
    if (!t || !FileTimeToLocalFileTime(&ft, &lt) || !FileTimeToSystemTime(&lt, &st)) {
        out[0] = 0;
        return;
    }
    _snwprintf(out, cap, L"%02d.%02d.%02d %02d:%02d", st.wDay, st.wMonth, st.wYear % 100, st.wHour, st.wMinute);
    out[cap - 1] = 0;
}

static void DrawHead(HDC dc, int k)
{
    const Panel* p = &s_p[k];
    int x0 = k * kPanelW, y = kBarH;
    Fill(dc, x0, y, x0 + kPanelW, y + kHeadH, s_t.ink);
    bool up = HasUp(p) || p->nback;   // up the path, at the top back (HeadTap)
    Round(dc, x0 + 6, y + 6, x0 + 52, y + kHeadH - 6, 12, up ? s_t.panel2 : s_t.panel);
    Icon_(IC_UP, x0 + 15, y + 12, 28, up ? s_t.text : s_t.off);
    Round(dc, x0 + 58, y + 6, x0 + kPanelW - 6, y + kHeadH - 6, 12, s_t.panel2);                // the path
    wchar_t top[32], free_[32], line[48];
    const wchar_t* rest;
    const wchar_t* d = p->dir[0] == L'\\' ? p->dir + 1 : p->dir;
    int n = (int)(wcschr(d, L'\\') ? wcschr(d, L'\\') - d : wcslen(d));
    wchar_t vol[32];
    _snwprintf(vol, 32, L"%.*s", n < 31 ? n : 31, d);
    vol[31] = 0;
    FsVolLabel(vol, top, 32);
    rest = d + n;
    Icon_(kVolIcon[FsVolKind(vol)], x0 + 66, y + 14, 24, s_t.accent);
    Text(dc, x0 + 96, y + 8, 200, n ? top : L"Корень", s_fBold, s_t.text);
    FsSizeText(p->freeB, free_, 32);
    _snwprintf(line, 48, L"своб. %s", free_);
    line[47] = 0;
    int fw = TextW(dc, s_fSmall, line, (int)wcslen(line));
    if (p->totalB)
        Text(dc, x0 + kPanelW - 14 - fw, y + 10, fw, line, s_fSmall, s_t.muted);
    Text(dc, x0 + 96, y + 27, kPanelW - 110, *rest ? rest : L"\\", s_fSmall, s_t.muted, true);
    if (k == s_act)
        Fill(dc, x0 + 58, y + kHeadH - 3, x0 + kPanelW - 6, y + kHeadH, s_t.accent);
}

struct Item {   // an entry as drawn
    const Panel* p;
    int          i;
    bool         dir;
    Icon         icon;
    COLORREF     ic;
    wchar_t      name[kFsPath];
};

static void ItemOf(const Panel* p, int item, Item* it)
{
    it->p = p;
    it->i = item;
    it->dir = FsIsDir(&p->l, it->i);
    it->icon = it->dir ? IC_FOLDER : kTypeIcon[FsTypeOf(FsName(&p->l, it->i))];
    it->ic = it->dir ? s_t.accent : s_t.muted;
    FsShown(FsName(&p->l, it->i), it->dir, !s_ext, it->name, kFsPath);
}

static bool Ticked(const Item* it)
{
    return it->p->l.e[it->i].sel;
}

static COLORREF NameColor(const Item* it)   // (the hidden ones dimmed)
{
    return it->p->l.e[it->i].attr & FILE_ATTRIBUTE_HIDDEN ? s_t.dim : s_t.text;
}

// A box to tick, s px square at x, y (on the unit narrower, centred: square there); on: the accent, the tick in it.
static void TickSquare(HDC dc, int x, int y, int s, bool on)
{
    int bx = x, w = FsNarrow(&bx, s, s_asp), in = s / 8;
    Round(dc, bx, y, bx + w, y + s, 8, on ? s_t.accent : s_t.line, PxAspX(8, s_asp));
    if (on)
        Icon_(IC_TICK, x + in, y + in, s - 2 * in, s_t.ink);
}

static void TickBox(HDC dc, const Item* it, int bx, int by, int s)   // while choosing
{
    if (it->p->pick.on)
        TickSquare(dc, bx, by, s, Ticked(it));
}

struct NameFont {
    HDC dc;
    HFONT f;
};

static int NameWidth(void* ctx, const wchar_t* s, int n)
{
    NameFont* nf = (NameFont*)ctx;
    return TextW(nf->dc, nf->f, s, n);
}

// The name in up to `lines` lines from y (FsWrap), each lineH lower; mid - centred (tiles). The last one gets the "…".
// Returns the lines drawn.
static int NameLines(HDC dc, const Item* it, int x, int y, int w, int lines, int lineH, HFONT f, bool mid)
{
    NameFont nf = { dc, f };
    int ends[3], start = 0;
    int n = FsWrap(it->name, w, lines < 3 ? lines : 3, NameWidth, &nf, ends);
    for (int k = 0; k < n; k++) {
        while (k > 0 && it->name[start] == L' ')
            start++;
        wchar_t one[kFsPath];
        _snwprintf(one, kFsPath, L"%.*s", ends[k] - start, it->name + start);
        one[kFsPath - 1] = 0;
        if (mid)
            TextMid(dc, x, y + k * lineH, w, one, f, NameColor(it));
        else
            Text(dc, x, y + k * lineH, w, one, f, NameColor(it));
        start = ends[k];
    }
    return n;
}

static void ItemList(HDC dc, const Item* it, int x, int y, int w, int h)   // icon, name, size · date under it
{
    Icon_(it->icon, x + 16, y + (h - 32) / 2, 32, it->ic);
    int right = it->p->pick.on ? 52 : 12, lines = s_wrap ? 2 : 1;
    const FsEntry* e = &it->p->l.e[it->i];
    lines = NameLines(dc, it, x + 60, y + 7, w - 60 - right, lines, 24, s_fName, false);   // (the sub line under it)
    wchar_t sub[64], size[32], when[24];
    Ago(e->time, when, 24);
    FsSizeText(e->size, size, 32);
    _snwprintf(sub, 64, it->dir ? L"%s" : L"%s · %s", it->dir ? when : size, when);
    sub[63] = 0;
    Text(dc, x + 60, y + 7 + lines * 24, w - 60 - right, sub, s_fSmall, s_t.dim);
    TickBox(dc, it, x + w - 44, y + (h - 28) / 2, 28);
}

static void ItemTable(HDC dc, const Item* it, int x, int y, int w, int h)   // one line: name | size | date
{
    Icon_(it->icon, x + 10, y + (h - 24) / 2, 24, it->ic);
    int right = it->p->pick.on ? 40 : 8, dateW = 104, sizeW = 64;
    int nameW = w - 42 - right - dateW - sizeW - 8;
    int lines = s_wrap ? 2 : 1;
    NameLines(dc, it, x + 42, y + (h - 19 - (lines - 1) * 22) / 2, nameW, lines, 22, s_fName, false);
    const FsEntry* e = &it->p->l.e[it->i];
    wchar_t size[32], when[24];
    Ago(e->time, when, 24);
    FsSizeText(e->size, size, 32);
    int sw = TextW(dc, s_fSmall, size, (int)wcslen(size));
    if (!it->dir)
        Text(dc, x + w - right - dateW - 8 - sw, y + (h - 14) / 2, sizeW, size, s_fSmall, s_t.muted);
    Text(dc, x + w - right - dateW, y + (h - 14) / 2, dateW, when, s_fSmall, s_t.dim);
    Fill(dc, x + 8, y + h - 1, x + w - 8, y + h, s_t.panel);
    TickBox(dc, it, x + w - 32, y + (h - 24) / 2, 24);
}

static bool ThumbDraw(const Item* it, int x, int y, int w);   // (vf_thumb.inc)

// A tile: a picture's own preview, else the big icon; the name in two lines under it (three with «Длинные имена»).
static void ItemTile(HDC dc, const Item* it, int x, int y, int w, int h)
{
    if (!ThumbDraw(it, x, y, w))
        Icon_(it->icon, x + (w - 52) / 2, y + 12, 52, it->ic);
    NameLines(dc, it, x + 6, y + 70, w - 12, s_wrap ? 3 : 2, 18, s_fSmall, true);
    TickBox(dc, it, x + w - 34, y + 8, 26);
}

static void DrawItem(HDC dc, const Panel* p, int k, int item)
{
    int x, y, w, h = FsViewOf(Mode()).h;
    FsItemBox(Mode(), ListW(p), item, &x, &y, &w);
    x += k * kPanelW;
    y += kListTop - p->scroll;
    Item it;
    ItemOf(p, item, &it);
    if (Ticked(&it))
        Round(dc, x + 4, y + 2, x + w - 4, y + h - 2, 14, s_t.panel2);
    if (s_mode == FSM_TABLE)
        ItemTable(dc, &it, x, y, w, h);
    else if (s_mode == FSM_TILES)
        ItemTile(dc, &it, x, y, w, h);
    else
        ItemList(dc, &it, x, y, w, h);
}

// The panel's scroll bar when its list does not fit (a finger's width, VestaHome's look: the track, the thumb on it;
// held - the accent).
static void DrawScrollBar(HDC dc, int k)
{
    const Panel* p = &s_p[k];
    FsThumb th = FsThumbOf(Mode(), Items(p), kListH, p->scroll);
    if (!th.h)
        return;
    int bx = k * kPanelW + ListW(p) + 4, bw = kFsBarW - 8;
    Round(dc, bx, kListTop + 4, bx + bw, kH - 4, 14, s_t.panel);
    bool held = s_touch.state != VT_UP && s_downZone == Z_SBAR && s_barDrag && s_downPanel == k;
    Round(dc, bx + 4, kListTop + th.y + 8, bx + bw - 4, kListTop + th.y + th.h - 8, 10, held ? s_t.accent : s_t.muted);
}

static void DrawList(HDC dc, int k)
{
    const Panel* p = &s_p[k];
    int x0 = k * kPanelW;
    HRGN clip = CreateRectRgn(x0, kListTop, x0 + kPanelW, kH);
    SelectClipRgn(dc, clip);
    s_iconTop = kListTop;
    Fill(dc, x0, kListTop, x0 + kPanelW, kH, s_t.ink);
    if (p->bad)
        Text(dc, x0 + 20, kListTop + 20, kPanelW - 40, L"Папка не читается", s_fName, s_t.stop);
    FsView v = FsViewOf(Mode());
    for (int item = p->scroll / v.h * v.cols; item < Items(p); item++) {
        if (item / v.cols * v.h - p->scroll >= kListH)
            break;
        DrawItem(dc, p, k, item);
    }
    if (!p->bad && !p->l.n)
        Text(dc, x0 + 60, kListTop + 16, kPanelW - 80, L"Пусто", s_fName, s_t.dim);
    DrawScrollBar(dc, k);
    s_iconTop = 0;
    SelectClipRgn(dc, NULL);
    DeleteObject(clip);
}

// ---------------------------------------------------------------- the menus (over a panel)

enum { kMenuRowH = 56, kMenuW = 380 };
enum { MV_SORT, MV_MODE, MV_HIDDEN, MV_EXT, MV_WRAP, MV_GUARD, MV_SAME, MV_SWAP, MV_COUNT };
static const wchar_t* kSortName[FSS_COUNT] = { L"Имя", L"Тип", L"Размер", L"Дата" };
static const wchar_t* kModeName[FSM_COUNT] = { L"Список", L"Таблица", L"Превью" };

static int MenuX()
{
    return s_menuPanel * kPanelW + (kPanelW - kMenuW) / 2;
}

static int MenuRows()
{
    return s_menu == MENU_VOLS ? s_nvols + 1 : MV_COUNT;
}

static void DrawVols(HDC dc, int x, int y)
{
    for (int r = 0; r <= s_nvols; r++, y += kMenuRowH) {
        if (r == s_nvols) {
            Icon_(IC_FOLDER, x + 16, y + 16, 28, s_t.muted);
            Text(dc, x + 60, y + 18, kMenuW - 76, L"Корень (все папки)", s_fName, s_t.text);
            break;
        }
        const FsVol* v = &s_vols[r];
        wchar_t label[32], fr[32], tot[32], sub[80];
        FsVolLabel(v->path[0] == L'\\' ? v->path + 1 : v->path, label, 32);
        FsSizeText(v->freeB, fr, 32);
        FsSizeText(v->totalB, tot, 32);
        _snwprintf(sub, 80, L"свободно %s из %s", fr, tot);
        sub[79] = 0;
        Icon_(kVolIcon[v->kind], x + 16, y + 16, 28, s_t.accent);
        Text(dc, x + 60, y + 8, kMenuW - 76, label, s_fName, s_t.text);
        Text(dc, x + 60, y + 33, kMenuW - 76, v->totalB ? sub : v->path, s_fSmall, s_t.muted);
        Fill(dc, x + 12, y + kMenuRowH - 1, x + kMenuW - 12, y + kMenuRowH, s_t.line);
    }
}

// A switch at its right end (56 x 28, its knob round): on the unit narrower about its middle, round there (vaspect.h).
static void Toggle(HDC dc, int x, int y, bool on)
{
    int m = x - 28, k = on ? 2 : -24;   // its middle; the knob's left from it
    Round(dc, m - PxAspX(28, s_asp), y + 16, m + PxAspX(28, s_asp), y + 44, 28, on ? s_t.accent : s_t.off,
          PxAspX(28, s_asp));
    Round(dc, m + PxAspX(k, s_asp), y + 20, m + PxAspX(k + 22, s_asp), y + 40, 20, s_t.text, PxAspX(20, s_asp));
}

// A row of n parts (the order, the view), the chosen one in the accent; mark: after the chosen one's name.
static void Segments(HDC dc, int x, int y, const wchar_t* const* names, int n, int chosen, const wchar_t* mark)
{
    int sw = (kMenuW - 24) / n;
    for (int s = 0; s < n; s++) {
        int sx = x + 12 + s * sw;
        bool on = s == chosen;
        Round(dc, sx + 2, y + 10, sx + sw - 2, y + kMenuRowH - 10, 12, on ? s_t.accent : s_t.panel2);
        wchar_t t[24];
        _snwprintf(t, 24, on && mark ? L"%s %s" : L"%s", names[s], mark);
        t[23] = 0;
        TextMid(dc, sx, y + 20, sw, t, s_fSmall, on ? s_t.ink : s_t.text);
    }
}

static int SegmentAt(int mx, int n)   // -1: none
{
    int s = (mx - MenuX() - 12) * n / (kMenuW - 24);
    return s >= 0 && s < n ? s : -1;
}

static bool* ViewToggle(int r)   // the setting a row of "Вид" switches; NULL - a row that acts
{
    return r == MV_HIDDEN ? &s_hidden : r == MV_EXT ? &s_ext : r == MV_WRAP ? &s_wrap : r == MV_GUARD ? &s_locked
           : NULL;
}

static void DrawView(HDC dc, int x, int y)
{
    Segments(dc, x, y, kSortName, FSS_COUNT, s_sort, s_desc ? L"↓" : L"↑");
    Segments(dc, x, y + kMenuRowH, kModeName, FSM_COUNT, s_mode, NULL);
    static const wchar_t* lines[MV_COUNT] = { NULL, NULL, L"Скрытые файлы", L"Расширения",
                                             L"Длинные имена", L"Защита системы",
                                             L"Та же папка напротив", L"Поменять панели" };
    for (int r = MV_HIDDEN; r < MV_COUNT; r++) {
        int ry = y + r * kMenuRowH;
        bool* on = ViewToggle(r);
        Fill(dc, x + 12, ry, x + kMenuW - 12, ry + 1, s_t.line);
        Text(dc, x + 20, ry + 16, kMenuW - 100, lines[r], s_fName, r == MV_GUARD && !s_locked ? s_t.stop : s_t.text);
        if (on)
            Toggle(dc, x + kMenuW - 16, ry - 2, *on);
    }
}

static void DrawMenu(HDC dc)
{
    int x = MenuX(), y = kListTop + 4, h = MenuRows() * kMenuRowH;
    if (y + h > kH - 4)
        y = kH - 4 - h;
    Round(dc, x - 2, y - 2, x + kMenuW + 2, y + h + 2, 20, s_t.line);
    Round(dc, x, y, x + kMenuW, y + h, 18, s_t.panel);
    if (s_menu == MENU_VOLS)
        DrawVols(dc, x, y);
    else
        DrawView(dc, x, y);
}

static int MenuRowAt(int mx, int my)   // the menu's row under the finger; -1 outside
{
    int x = MenuX(), y = kListTop + 4, h = MenuRows() * kMenuRowH;
    if (y + h > kH - 4)
        y = kH - 4 - h;
    if (mx < x || mx >= x + kMenuW || my < y || my >= y + h)
        return -1;
    return (my - y) / kMenuRowH;
}

#include "vf_ops.inc"
#include "vf_keys.inc"
#include "vf_open.inc"
#include "vf_thumb.inc"

static void DrawDialog(HDC dc)
{
    switch (s_dlg) {
    case DLG_QUESTION:
        DrawQuestion(dc);
        break;
    case DLG_CONFLICT:
        DrawConflict(dc);
        break;
    case DLG_PROGRESS:
        DrawProgress(dc);
        break;
    case DLG_PROPS:
        DrawProps(dc);
        break;
    case DLG_KEYS:
        DrawKeys(dc);
        break;
    }
}

// ---------------------------------------------------------------- the frame

static void Paint(HDC wdc)
{
    HDC dc = CreateCompatibleDC(wdc);
    HGDIOBJ old = SelectObject(dc, s_back);
    DrawBar(dc);
    for (int k = 0; k < 2; k++) {
        DrawHead(dc, k);
        DrawList(dc, k);
    }
    Fill(dc, kPanelW - 1, kBarH, kPanelW + 1, kH, s_t.line);
    if (s_menu)
        DrawMenu(dc);
    DrawDialog(dc);
    if (s_note[0]) {
        Round(dc, 120, kH - 64, kW - 120, kH - 16, 20, s_t.panel2);
        TextMid(dc, 130, kH - 52, kW - 260, s_note, s_fName, s_t.text);
    }
    BitBlt(wdc, 0, 0, kW, kH, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteDC(dc);
}

static void Redraw()
{
    InvalidateRect(s_wnd, NULL, FALSE);
}

// ---------------------------------------------------------------- the finger

static int ZoneAt(int x, int y)
{
    if (s_dlg)
        return Z_DLG;
    if (s_menu)
        return Z_MENU;
    if (y < kBarH)
        return Z_BAR;
    if (y < kListTop)
        return Z_HEAD;
    int k = x < kPanelW ? 0 : 1;
    return x - k * kPanelW >= ListW(&s_p[k]) ? Z_SBAR : Z_LIST;
}

static int RowAt(const Panel* p, int k, int x, int y)   // the item under the finger; -1 none
{
    return FsItemAt(Mode(), ListW(p), x - k * kPanelW, y - kListTop, p->scroll, Items(p));
}

static void OpenVols(int k)
{
    s_nvols = FsVolumes(s_vols, 12);
    s_menu = MENU_VOLS;
    s_menuPanel = k;
}

static void PickAllOrNone()
{
    Panel* p = &s_p[s_act];
    if (p->pick.n == p->l.n)
        FsPickNone(&p->l, &p->pick);
    else
        FsPickAll(&p->l, &p->pick);
}

static void DoAct(int a)
{
    int why = ActWhy(a);
    if (why != FSW_OK) {
        Note(kWhyText[why]);
        return;
    }
    switch (a) {
    case A_COPY:
        AskOp(FSO_COPY);
        break;
    case A_MOVE:
        AskOp(FSO_MOVE);
        break;
    case A_DELETE:
        AskOp(FSO_DELETE);
        break;
    case A_RENAME:
        OpenKeys(KEYS_RENAME);
        break;
    case A_NEWDIR:
        OpenKeys(KEYS_NEWDIR);
        break;
    case A_PROPS:
        OpenProps();
        break;
    case A_ALL:
        PickAllOrNone();
        break;
    case A_VIEW:
        s_menu = MENU_VIEW;
        s_menuPanel = s_act;
        break;
    case A_CLOSE:
        DestroyWindow(s_wnd);
        break;
    }
}

static void DlgTap(int x, int y)
{
    switch (s_dlg) {
    case DLG_QUESTION:
        QuestionTap(x, y);
        break;
    case DLG_CONFLICT:
        ConflictTap(x, y);
        break;
    case DLG_PROGRESS:
        ProgressTap(x, y);
        break;
    case DLG_PROPS:
        PropsTap(x, y);
        break;
    case DLG_KEYS:
        KeysTap(x, y);
        break;
    }
}

static void ViewTap(int r, int mx)
{
    if (r == MV_SORT) {
        int s = SegmentAt(mx, FSS_COUNT);
        if (s < 0)
            return;
        s_desc = s == s_sort ? !s_desc : s == FSS_TIME;   // the date: the newest first
        s_sort = s;
        ResortAll();
        return;
    }
    if (r == MV_MODE) {
        int m = SegmentAt(mx, FSM_COUNT);
        if (m >= 0)
            s_mode = m;
        for (int k = 0; k < 2; k++)
            Clamp(&s_p[k]);
        return;
    }
    if (bool* on = ViewToggle(r)) {
        *on = !*on;
        if (r == MV_GUARD)
            Note(s_locked ? L"Защита включена: \\ResidentFlash и \\Windows — только чтение"
                          : L"Защита выключена: изменения в памяти ГУ — после подтверждения");
        else if (r == MV_WRAP)
            for (int k = 0; k < 2; k++)
                Clamp(&s_p[k]);   // (the rows higher or lower: the scroll within the list)
        else
            ResortAll();
        return;
    }
    Panel* a = &s_p[s_act];
    Panel* b = &s_p[!s_act];
    if (r == MV_SAME)
        Go(b, a->dir, true);
    else if (r == MV_SWAP) {
        wchar_t t[kFsPath];
        wcscpy(t, a->dir);
        Go(a, b->dir, true);
        Go(b, t, true);
    }
    s_menu = MENU_NONE;
}

static void MenuTap(int x, int y)
{
    int r = MenuRowAt(x, y);
    if (r < 0) {   // outside: closed
        s_menu = MENU_NONE;
        return;
    }
    if (s_menu == MENU_VIEW) {
        ViewTap(r, x);
        return;
    }
    Panel* p = &s_p[s_menuPanel];
    Go(p, r < s_nvols ? s_vols[r].path : L"\\", true);
    s_menu = MENU_NONE;
}

static void HeadTap(int k, int x)
{
    if (x - k * kPanelW >= 54)
        OpenVols(k);
    else if (HasUp(&s_p[k]))   // up the path (the list has no ".." - the user 2026-11-28), at the top: back
        GoUp(&s_p[k]);
    else
        GoBack(&s_p[k]);
}

static void ListTap(int k, int x, int y)
{
    Panel* p = &s_p[k];
    int r = RowAt(p, k, x, y);
    if (r < 0)
        return;
    if (FsPickTap(&p->l, &p->pick, r) == FSP_OPEN)
        Open(p, r);
}

static void Tap(int x, int y)
{
    int k = x < kPanelW ? 0 : 1;
    switch (s_downZone) {
    case Z_DLG:
        DlgTap(x, y);
        break;
    case Z_MENU:
        MenuTap(x, y);
        break;
    case Z_BAR:
        DoAct(x * A_COUNT / kW);
        break;
    case Z_HEAD:
        s_act = k;
        HeadTap(k, x);
        break;
    case Z_LIST:
        s_act = k;
        ListTap(k, x, y);
        break;
    }
}

static bool s_keysOn;   // the finger down on a key of the keyboard (vf_keys.inc: vkbd has it)

static void LongPress()
{
    if (s_keysOn) {   // a letter held: its others in a bubble
        VKbdHold(&s_kb);
        Redraw();
        return;
    }
    if (s_touch.state != VT_PRESS || s_downZone != Z_LIST)
        return;
    Panel* p = &s_p[s_downPanel];
    int r = RowAt(p, s_downPanel, s_touch.px, s_touch.py);
    if (r < 0)
        return;
    s_act = s_downPanel;
    FsPickLong(&p->l, &p->pick, r);
    s_longDone = true;
    Redraw();
}

// The finger down on the scroll bar: on the thumb it drags it (Move), above / below it a page at once.
static void BarDown(int y)
{
    s_act = s_downPanel;
    Panel* p = &s_p[s_downPanel];
    FsThumb th = FsThumbOf(Mode(), Items(p), kListH, p->scroll);
    s_barDrag = y - kListTop >= th.y && y - kListTop < th.y + th.h;
    s_downY = s_touch.y;
    if (!s_barDrag)
        p->scroll = FsBarTap(Mode(), Items(p), kListH, p->scroll, y - kListTop);
}

static void Down(int x, int y)
{
    KillTimer(s_wnd, TIMER_FLING);
    VTouchDown(&s_touch, GetTickCount(), x, y);
    s_downZone = ZoneAt(x, y);
    s_downPanel = x < kPanelW ? 0 : 1;
    s_downScroll = s_p[s_downPanel].scroll;
    s_longDone = false;
    s_pressAct = s_downZone == Z_BAR && ActOn(x * A_COUNT / kW) ? x * A_COUNT / kW : -1;
    s_keysOn = s_downZone == Z_DLG && KeysDown(x, y);
    if (s_downZone == Z_LIST)
        SetTimer(s_wnd, TIMER_LONG, kLongMs, NULL);
    if (s_downZone == Z_SBAR)
        BarDown(y);
    Redraw();
}

static void BarMove()   // the thumb follows the finger at once (no drag threshold: it was pressed on it)
{
    if (!s_barDrag)
        return;
    Panel* p = &s_p[s_downPanel];
    int s = FsBarDrag(Mode(), Items(p), kListH, s_downScroll, s_touch.y - s_downY);
    if (s != p->scroll) {
        p->scroll = s;
        Redraw();
    }
}

static void Move(int x, int y)
{
    if (s_keysOn) {   // the bubble's pick follows the finger
        if (VKbdMove(&s_kb, x, y))
            Redraw();
        return;
    }
    int state = VTouchMove(&s_touch, GetTickCount(), x, y);
    if (s_downZone == Z_SBAR) {
        BarMove();
        return;
    }
    if (state != VT_DRAG)
        return;
    KillTimer(s_wnd, TIMER_LONG);
    if (s_downZone != Z_LIST || s_longDone)
        return;
    s_act = s_downPanel;   // the list scrolled is the active one (the user 2026-11-28)
    Panel* p = &s_p[s_downPanel];
    p->scroll = s_downScroll - s_touch.dy;
    Clamp(p);
    Redraw();
}

static void Up(int x, int y)
{
    KillTimer(s_wnd, TIMER_LONG);
    double vx, vy;
    bool drag = VTouchUp(&s_touch, GetTickCount(), &vx, &vy);
    s_pressAct = -1;
    if (s_keysOn) {
        s_keysOn = false;
        KeysUp(x, y);
    } else if (drag && s_downZone == Z_LIST && !s_longDone && fabs(vy) > 0.1) {   // the list runs on and slows down
        s_flingV = -vy;
        s_flingPanel = s_downPanel;
        s_flingT = GetTickCount();
        SetTimer(s_wnd, TIMER_FLING, kFlingMs, NULL);
    } else if (!drag && !s_longDone)
        Tap(s_touch.px, s_touch.py);
    Redraw();
}

static void Fling()
{
    DWORD now = GetTickCount();
    Panel* p = &s_p[s_flingPanel];
    int before = p->scroll;
    p->scroll += (int)(s_flingV * (now - s_flingT));
    s_flingT = now;
    s_flingV *= 0.92;
    Clamp(p);
    if (fabs(s_flingV) < 0.05 || p->scroll == before)
        KillTimer(s_wnd, TIMER_FLING);
    Redraw();
}

// ---------------------------------------------------------------- start

static char* ReadAll(const wchar_t* path, DWORD* size)   // a file under 1 MB whole (an icon), else NULL
{
    bool cut;
    char* buf = FsReadFile(path, 1024 * 1024 - 1, size, &cut);
    if (buf && cut) {
        free(buf);
        buf = NULL;
    }
    return buf;
}

static void LoadIcons()   // Skin\<key>.png beside the exe
{
    for (int i = 0; i < IC_COUNT; i++) {
        wchar_t path[MAX_PATH];
        _snwprintf(path, MAX_PATH, L"%sSkin\\%s.png", s_dir, kIconKey[i]);
        path[MAX_PATH - 1] = 0;
        DWORD size;
        char* data = ReadAll(path, &size);
        if (!data)
            continue;
        int comp;
        s_icon[i].px = stbi_load_from_memory((unsigned char*)data, size, &s_icon[i].w, &s_icon[i].h, &comp, 4);
        free(data);
    }
}

static void LoadFonts()   // VestaHome's (Golos Text), else Tahoma
{
    static const wchar_t* files[2] = { L"GolosText-Regular.ttf", L"GolosText-Bold.ttf" };
    int ok = 0;
    for (int i = 0; i < 2 && s_t.vh[0]; i++) {
        _snwprintf(s_fontFile[i], MAX_PATH, L"%sFonts\\%s", s_t.vh, files[i]);
        s_fontFile[i][MAX_PATH - 1] = 0;
        if (AddFontResource(s_fontFile[i]) > 0)
            ok++;
        else
            s_fontFile[i][0] = 0;
    }
    if (ok)
        s_face = L"Golos Text";
    s_fName = VFontMake(s_face, 19, FW_NORMAL);
    s_fSmall = VFontMake(s_face, 14, FW_NORMAL);
    s_fBold = VFontMake(s_face, 16, FW_BOLD);
    s_fCap = VFontMake(s_face, 12, FW_NORMAL);
}

static void StartDirs()   // the ini's, else the card and the partition (the PC: the exe's folder)
{
    for (int k = 0; k < 2; k++) {
        Panel* p = &s_p[k];
        DWORD a = p->dir[0] ? GetFileAttributes(p->dir) : 0xFFFFFFFF;
        if (a == 0xFFFFFFFF || !(a & FILE_ATTRIBUTE_DIRECTORY)) {
#ifdef UNDER_CE
            const wchar_t* d = k ? L"\\ResidentFlash" : L"\\SDMemory";
            wcscpy(p->dir, GetFileAttributes(d) != 0xFFFFFFFF ? d : L"\\");
#else
            wcscpy(p->dir, s_dir);
            if (wcslen(p->dir) > 3)
                p->dir[wcslen(p->dir) - 1] = 0;   // (no trailing slash)
#endif
        }
        Load(p);
    }
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        Paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetCapture(h);
        Down((short)LOWORD(lp), (short)HIWORD(lp));
        return 0;
    case WM_MOUSEMOVE:
        if (wp & MK_LBUTTON)
            Move((short)LOWORD(lp), (short)HIWORD(lp));
        return 0;
    case WM_LBUTTONUP:
        ReleaseCapture();
        Up((short)LOWORD(lp), (short)HIWORD(lp));
        return 0;
    case WM_TIMER:
        if (wp == TIMER_LONG) {
            KillTimer(h, TIMER_LONG);
            LongPress();
        } else if (wp == TIMER_FLING)
            Fling();
        else if (wp == TIMER_OP)
            Redraw();   // (the progress)
        else if (wp == TIMER_NOTE) {
            KillTimer(h, TIMER_NOTE);
            s_note[0] = 0;
            Redraw();
        }
        return 0;
    case WM_FILES_SHOW:
        SetForegroundWindow(h);
        return 0;
#ifndef UNDER_CE
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE)
            DestroyWindow(h);
        return 0;
#endif
    case WM_ERASEBKGND:
        return 1;
    case WM_OP_ASK:
        OpAsked();
        Redraw();
        return 0;
    case WM_OP_DONE:
        OpEnded();
        Redraw();
        return 0;
    case WM_THUMB:
        if (s_mode == FSM_TILES && !s_dlg)
            Redraw();
        return 0;
    case WM_DESTROY:
        if (OpBusy()) {   // (closed while working: stopped at its next piece, a half file removed)
            s_op.cancel = true;
            s_askAnswer = FSC_CANCEL;
            SetEvent(s_askEvent);
            WaitForSingleObject(s_opThread, 10000);
        }
        ThumbStop();
        IniSave();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(h, msg, wp, lp);
}

#ifdef UNDER_CE
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int)
#else
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR cmd, int)
#endif
{
#ifndef UNDER_CE
    s_asp = wcsstr(cmd, L"/aspect") != NULL;
#endif
    CreateMutex(NULL, FALSE, L"VestaFiles_Once");   // one copy: a second start shows the running one
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND prev = FindWindow(APP_CLASS, NULL);
        if (prev)
            PostMessage(prev, WM_FILES_SHOW, 0, 0);
        return 0;
    }
    GetModuleFileName(NULL, s_dir, MAX_PATH);
    wchar_t* slash = wcsrchr(s_dir, L'\\');
    if (slash)
        slash[1] = 0;
    _snwprintf(s_ini, MAX_PATH, L"%sVestaFiles.ini", s_dir);
    wchar_t vh[MAX_PATH];
    VThemeFindVh(vh);
    VThemeLoad(&s_t, vh);
    LoadFonts();
    LoadIcons();
    IniLoad();
    for (int k = 0; k < 2; k++)
        FsListInit(&s_p[k].l);

    WNDCLASS wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = APP_CLASS;
#ifndef UNDER_CE
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
#endif
    RegisterClass(&wc);
#ifdef UNDER_CE
    DWORD style = WS_POPUP | WS_VISIBLE, ex = WS_EX_TOPMOST;   // (over the shell, as VestaHome)
    int x = 0, y = 0, w = kW, hh = kH;
#else
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE, ex = 0;
    RECT rc = { 0, 0, kW, kH };
    AdjustWindowRect(&rc, style, FALSE);
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = rc.right - rc.left, hh = rc.bottom - rc.top;
#endif
    wchar_t title[32];
    _snwprintf(title, 32, L"VestaFiles %s", kVer);
    title[31] = 0;
    s_wnd = CreateWindowEx(ex, APP_CLASS, title, style, x, y, w, hh, NULL, NULL, inst, NULL);
    if (!s_wnd)
        return 1;
    s_back = MakeDib(kW, kH, &s_bits);
    ThumbStart();   // (after the window: the worker posts to it)
    StartDirs();
    ShowWindow(s_wnd, SW_SHOW);
    UpdateWindow(s_wnd);
    SetForegroundWindow(s_wnd);
    MSG m;
    while (GetMessage(&m, NULL, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessage(&m);
    }
    for (int i = 0; i < 2; i++)
        if (s_fontFile[i][0])
            RemoveFontResource(s_fontFile[i]);
    return 0;
}
