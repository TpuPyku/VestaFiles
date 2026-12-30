// note.cpp - VestaNote, the text editor of the Lada Vesta head unit (PLAN stage 4; PROJECT.md "VestaFiles и
// VestaNote", the user 2026-11-27: a second exe beside VestaFiles, fuller than VestaHome's line editor). One file, all
// of it: the finger scrolls it, long lines wrap, a tap puts the cursor; typing on the shared keyboard (VestaCore vkbd,
// its "Ввод" a new line), search, saved as it was read (notedoc.h: UTF-8 / its BOM / 1251, CRLF / LF), the old one as
// .bak. Started with the file's path (VestaFiles); VestaHome's look (vtheme), its font.
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "notedoc.h"
#include "fsread.h"   // FsReadFile, the save dialog's folders
#include "fsops.h"    // FsNameOk
#include "notename.h"
#include "vfkeys.h"
#include "vfgdi.h"
#include "vkeys.h"
#include "vkbd.h"
#include "vtheme.h"
#include "vfont.h"
#include "vtouch.h"
#include "vclip.h"

static const wchar_t* kVer = L"0.2";
#define NOTE_CLASS L"VestaNote_Wnd"

enum { kW = 800, kH = 480, kTopH = 56, kKbTop = 230, kPadX = 14, kRowH = 30, kBtnW = 132 };
enum { TIMER_LONG = 1, TIMER_NOTE = 2, TIMER_HOLD = 3, kLongMs = 600, kNoteMs = 3000 };
enum { M_EDIT, M_FIND };
enum { B_FIND, B_SAVE, B_KEYS, B_CLOSE, B_COUNT };   // the top bar's buttons, right to left from B_CLOSE
enum { C_PASTE, C_LINE, C_ALL, C_COUNT };          // the clipboard's menu (a long press on the text)
enum { kMenuW = 220, kMenuH = 56, kMenuGap = 8 };

static NoteDoc  s_doc;
static wchar_t  s_path[MAX_PATH], s_name[MAX_PATH];
static VTheme   s_t;
static HFONT    s_fText, s_fBold, s_fSmall;
static wchar_t  s_fontFile[2][MAX_PATH];
static const wchar_t* s_face = L"Tahoma";
static HWND     s_wnd;
static HBITMAP  s_back;
static unsigned short* s_bits;
static HDC      s_mdc;                 // the measuring DC (the text's font)
static int*     s_rows;                // the rows' starts (NoteRows)
static int      s_nrows, s_rowsCap;
static bool     s_rowsOld = true;      // the text or the width changed: the rows anew
static int      s_scroll, s_downScroll;
static bool     s_kbOn;
static int      s_mode = M_EDIT;
static VKbd     s_kb;
static bool     s_keyDown;             // the finger came down on a key
static wchar_t  s_find[VKEYS_MAX];
static int      s_hit = -1;            // where it was found (marked while the cursor stays there)
static bool     s_ask;                 // "Сохранить изменения?" over all
static wchar_t  s_note[96];
static VTouch   s_touch;
static int      s_cw[0x500];           // the text font's widths of the first characters (0: not measured yet)
static bool     s_menu;                // the clipboard's menu shown (s_menuY its top)
static int      s_menuY;
static bool     s_held;                // the finger held still on the text: its lift does nothing more

// ---------------------------------------------------------------- the text's measure and rows

static int CharW(const wchar_t* s, int n, void*)   // NoteWidthFn
{
    int w = 0;
    for (int i = 0; i < n; i++) {
        wchar_t c = s[i] == L'\t' ? L' ' : s[i];
        if (c < 0x500 && s_cw[c])
            w += s_cw[c];
        else {
            int cw = TextW(s_mdc, s_fText, &c, 1);
            if (c < 0x500)
                s_cw[c] = cw ? cw : 1;
            w += cw;
        }
    }
    return w;
}

static int TextBottom()
{
    return s_kbOn ? kKbTop - 6 : kH;
}

static void Rows()
{
    if (!s_rowsOld)
        return;
    for (;;) {
        s_nrows = s_rowsCap ? NoteRows(&s_doc, kW - 2 * kPadX, CharW, NULL, s_rows, s_rowsCap) : 0;
        if (s_nrows < s_rowsCap)
            break;
        int cap = s_rowsCap ? s_rowsCap * 2 : 1024;
        int* r = (int*)realloc(s_rows, cap * sizeof(int));
        if (!r)
            break;   // (no memory: the rows that fit)
        s_rows = r;
        s_rowsCap = cap;
    }
    s_rowsOld = false;
}

static int Clamp0(int v, int most)   // v in 0..most (most below 0: 0)
{
    v = v > most ? most : v;
    return v < 0 ? 0 : v;
}

static void ClampScroll()
{
    s_scroll = Clamp0(s_scroll, s_nrows * kRowH - (TextBottom() - kTopH) + kRowH);
}

static void ShowCursor()   // the cursor's row in sight
{
    Rows();
    int y = NoteRowOf(s_rows, s_nrows, s_doc.cur) * kRowH, h = TextBottom() - kTopH;
    if (y < s_scroll)
        s_scroll = y;
    else if (y + kRowH > s_scroll + h)
        s_scroll = y + kRowH - h;
    ClampScroll();
}

static void Note(const wchar_t* s)
{
    wcsncpy(s_note, s, 95);
    s_note[95] = 0;
    SetTimer(s_wnd, TIMER_NOTE, kNoteMs, NULL);
}

static void Redraw()
{
    InvalidateRect(s_wnd, NULL, FALSE);
}

// ---------------------------------------------------------------- the file

static void Open(const wchar_t* path)
{
    s_hit = -1;
    wcsncpy(s_path, path, MAX_PATH - 1);
    const wchar_t* slash = wcsrchr(s_path, L'\\');
    wcsncpy(s_name, slash ? slash + 1 : s_path, MAX_PATH - 1);
    unsigned long size = 0;
    bool cut = false;
    char* b = s_path[0] ? FsReadFile(s_path, ND_MAX * 3 + 3, &size, &cut) : NULL;
    if (!NoteLoad(&s_doc, b ? b : "", b ? (int)size : 0))
        Note(L"Не хватило памяти");
    s_doc.ro = s_doc.ro || cut;
    free(b);
    if (!b && s_path[0] && GetFileAttributes(s_path) != 0xFFFFFFFF) {
        s_doc.ro = true;   // (there but not read: never written over)
        Note(L"Файл не читается");
    } else if (s_doc.ro) {
        Note(L"Файл большой, показано только начало");
    }
    s_rowsOld = true;
}

static bool WriteAll(const wchar_t* path, const char* b, int n)
{
    HANDLE h = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD put = 0;
    bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, b, n, &put, NULL) && (int)put == n;
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    return ok;
}

static bool Save()   // the old one as .bak; failed - the old one back
{
    char* b = NULL;
    int n = NoteSave(&s_doc, &b);
    if (n < 0)
        return false;
    wchar_t bak[MAX_PATH + 8];
    _snwprintf(bak, MAX_PATH + 8, L"%s.bak", s_path);
    bak[MAX_PATH + 7] = 0;
    DeleteFile(bak);
    bool had = MoveFile(s_path, bak) != 0;
    bool ok = WriteAll(s_path, b, n);
    free(b);
    if (!ok) {
        DeleteFile(s_path);
        if (had)
            MoveFile(bak, s_path);
    }
    s_doc.dirty = s_doc.dirty && !ok;
    Note(!ok ? L"Не удалось записать" : had ? L"Сохранено (прежний — .bak)" : L"Сохранено");
    return ok;
}

// ---------------------------------------------------------------- drawing

static void BtnRect(int b, RECT* r)   // the top bar's button b: from the right
{
    int x = kW - 8 - (B_COUNT - b) * (kBtnW + 6) + 6;
    SetRect(r, x, 8, x + kBtnW, kTopH - 8);
}

static const wchar_t* BtnLabel(int b)
{
    static const wchar_t* kLabel[B_COUNT] = { L"Найти", L"Сохранить", L"Клавиатура", L"Закрыть" };
    return kLabel[b];
}

static bool BtnOn(int b)   // a button that would act (a new file: saved even empty)
{
    return b != B_SAVE || (!s_doc.ro && (s_doc.dirty || !s_path[0]));
}

static void DrawTop(HDC dc)
{
    Fill(dc, 0, 0, kW, kTopH, s_t.panel);
    RECT r;
    BtnRect(0, &r);
    wchar_t head[MAX_PATH + 16];
    if (s_kbOn && s_mode == M_FIND)
        _snwprintf(head, MAX_PATH + 16, L"Найти: %s", s_kb.k.text);
    else
        _snwprintf(head, MAX_PATH + 16, L"%s%s%s", s_doc.dirty ? L"• " : L"", s_name[0] ? s_name : L"Новый файл",
                   s_doc.ro ? L" (только просмотр)" : L"");
    head[MAX_PATH + 15] = 0;
    Text(dc, kPadX, 16, r.left - kPadX - 8, head, s_fBold, s_t.text, true);
    for (int b = 0; b < B_COUNT; b++) {
        BtnRect(b, &r);
        bool lit = (b == B_KEYS && s_kbOn && s_mode == M_EDIT) || (b == B_FIND && s_kbOn && s_mode == M_FIND);
        Round(dc, r.left, r.top, r.right, r.bottom, 12, lit ? s_t.accent : s_t.panel2);
        TextMid(dc, r.left, r.top + 10, kBtnW, BtnLabel(b), s_fSmall, lit ? s_t.ink : BtnOn(b) ? s_t.text : s_t.off);
    }
}

static void DrawRow(HDC dc, int i, int y)
{
    int s = s_rows[i], e = i + 1 < s_nrows ? s_rows[i + 1] : s_doc.n;
    while (e > s && (s_doc.t[e - 1] == L'\n' || s_doc.t[e - 1] == L'\r'))
        e--;
    SelectObject(dc, s_fText);
    SetTextColor(dc, s_t.text);
    SetBkMode(dc, TRANSPARENT);
    ExtTextOut(dc, kPadX, y + 4, 0, NULL, s_doc.t + s, e - s, NULL);
    int a, b;
    if (s_mode == M_FIND && s_hit == s_doc.cur && NoteHitIn(s_hit, (int)wcslen(s_find), s, e, &a, &b)) {
        int x = kPadX + CharW(s_doc.t + s, a - s, NULL);
        Fill(dc, x, y + 3, x + CharW(s_doc.t + a, b - a, NULL), y + kRowH - 3, s_t.accent);
        SetTextColor(dc, s_t.ink);
        ExtTextOut(dc, x, y + 4, 0, NULL, s_doc.t + a, b - a, NULL);
    }
    int cur = s_doc.cur;
    bool here = cur >= s && (cur < e || (cur == e && (i + 1 == s_nrows || s_rows[i + 1] > cur)));
    if (here && s_kbOn && s_mode == M_EDIT) {
        int x = kPadX + CharW(s_doc.t + s, cur - s, NULL);
        Fill(dc, x, y + 3, x + 2, y + kRowH - 3, s_t.accent);
    }
}

static void DrawText_(HDC dc)
{
    Rows();
    int bottom = TextBottom(), first = s_scroll / kRowH;
    HRGN clip = CreateRectRgn(0, kTopH, kW, bottom);
    SelectClipRgn(dc, clip);
    for (int i = first; i < s_nrows; i++) {
        int y = kTopH + i * kRowH - s_scroll;
        if (y >= bottom)
            break;
        DrawRow(dc, i, y);
    }
    SelectClipRgn(dc, NULL);
    DeleteObject(clip);
}

static void DrawAsk(HDC dc)
{
    Fill(dc, 0, 0, kW, kH, s_t.ink);
    Round(dc, 120, 120, kW - 120, 340, 20, s_t.panel);
    TextMid(dc, 120, 150, kW - 240, L"Сохранить изменения?", s_fBold, s_t.text);
    static const wchar_t* kAsk[3] = { L"Сохранить", L"Не сохранять", L"Отмена" };
    for (int i = 0; i < 3; i++) {
        int x = 140 + i * 176;
        Round(dc, x, 250, x + 168, 310, 14, i ? s_t.panel2 : s_t.accent);
        TextMid(dc, x, 268, 168, kAsk[i], s_fSmall, i ? s_t.text : s_t.ink);
    }
}

static void MenuRect(int i, RECT* r)
{
    int x = (kW - C_COUNT * kMenuW - (C_COUNT - 1) * kMenuGap) / 2 + i * (kMenuW + kMenuGap);
    SetRect(r, x, s_menuY, x + kMenuW, s_menuY + kMenuH);
}

static void DrawMenu(HDC dc)   // over the text by the finger: paste (none when read only), the line, all
{
    static const wchar_t* kLabel[C_COUNT] = { L"Вставить", L"Копировать строку", L"Копировать всё" };
    for (int i = 0; i < C_COUNT; i++) {
        RECT r;
        MenuRect(i, &r);
        bool on = i != C_PASTE || !s_doc.ro;
        Round(dc, r.left - 2, r.top - 2, r.right + 2, r.bottom + 2, 14, s_t.line);
        Round(dc, r.left, r.top, r.right, r.bottom, 12, s_t.panel2);
        TextMid(dc, r.left, r.top + 17, kMenuW, kLabel[i], s_fSmall, on ? s_t.text : s_t.off);
    }
}

#include "note_save.inc"

static void Paint(HDC wdc)
{
    HDC dc = CreateCompatibleDC(wdc);
    HGDIOBJ old = SelectObject(dc, s_back);
    Fill(dc, 0, 0, kW, kH, s_t.ink);
    if (s_ask) {
        DrawAsk(dc);
    } else if (s_conf) {
        DrawConf(dc);
    } else if (s_page == P_NAME) {
        DrawName(dc);
    } else if (s_page == P_SAVE) {
        DrawSave(dc);
    } else {
        DrawTop(dc);
        DrawText_(dc);
        if (s_kbOn) {
            s_kb.okLit = true;
            VKbdLook l = { s_t.panel, s_t.panel2, s_t.accent, s_t.ink, s_t.text, s_t.muted, s_t.line, s_fText, s_fSmall,
                           s_fSmall };
            VKbdDraw(dc, &s_kb, &l);
        }
        if (s_menu)
            DrawMenu(dc);
    }
    if (s_note[0]) {
        Round(dc, 120, kTopH + 8, kW - 120, kTopH + 56, 20, s_t.panel2);
        TextMid(dc, 130, kTopH + 20, kW - 260, s_note, s_fText, s_t.text);
    }
    BitBlt(wdc, 0, 0, kW, kH, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteDC(dc);
}

// ---------------------------------------------------------------- the keyboard

static void KeysFor(int mode)   // the keyboard on: typing into the text, or the search's words
{
    s_kbOn = true;
    s_mode = mode;
    RECT area = { 0, kKbTop, kW, kH - 4 };
    VKbdInit(&s_kb, area, mode == M_FIND ? L"Найти" : L"Ввод");
    VKeysOpen(&s_kb.k, mode == M_FIND ? s_find : L"", VKEYS_MAX - 1);
    ShowCursor();
}

static void FindNext()
{
    wcscpy(s_find, s_kb.k.text);
    int at = NoteFind(&s_doc, s_find, s_doc.cur + 1 <= s_doc.n ? s_doc.cur + 1 : 0);
    s_hit = at;
    if (at < 0) {
        Note(L"Не найдено");
        return;
    }
    s_doc.cur = at;
    ShowCursor();
}

static void TypedEdit(int key, int r)   // a key let go while typing into the text
{
    if (r == VKB_OK)
        NoteType(&s_doc, L"\n", 1);
    else if (key == VKB_BACK)
        NoteBack(&s_doc);
    else if (s_kb.k.text[0])
        NoteType(&s_doc, s_kb.k.text, (int)wcslen(s_kb.k.text));
    bool en = s_kb.k.en, shift = s_kb.k.shift;   // (the field emptied for the next key, its state kept)
    VKeysOpen(&s_kb.k, L"", VKEYS_MAX - 1);
    s_kb.k.en = en;
    s_kb.k.shift = shift;
    s_rowsOld = true;
    ShowCursor();
}

static void KeyUp(int x, int y)
{
    int key = s_kb.pressed, r = VKbdUp(&s_kb, x, y);
    if (s_page == P_NAME) {
        if (r == VKB_OK)
            NameDone();
        return;
    }
    if (s_mode == M_FIND) {
        if (r == VKB_OK)
            FindNext();
        return;
    }
    if (r != VKB_NONE)
        TypedEdit(key, r);
}

// ---------------------------------------------------------------- taps

static void Close()
{
    if (s_doc.dirty && !s_doc.ro)
        s_ask = true;
    else
        DestroyWindow(s_wnd);
}

static void TopTap(int x)
{
    RECT first;
    BtnRect(0, &first);
    if (x < first.left - 8) {   // the title: a new file's name (an opened one is renamed in VestaFiles)
        if (!s_path[0] && !s_doc.ro)
            NameOpen();
        return;
    }
    for (int b = 0; b < B_COUNT; b++) {
        RECT r;
        BtnRect(b, &r);
        if (x < r.left || x >= r.right || !BtnOn(b))
            continue;
        int mode = b == B_FIND ? M_FIND : M_EDIT;
        if ((b == B_FIND || b == B_KEYS) && s_kbOn && s_mode == mode)
            s_kbOn = false;   // (its own button again: the keyboard away)
        else if (b == B_KEYS && s_doc.ro)
            Note(L"Только просмотр");
        else if (b == B_FIND || b == B_KEYS)
            KeysFor(mode);
        else if (b == B_SAVE && !s_path[0])
            SaOpen(false);
        else if (b == B_SAVE)
            Save();
        else
            Close();
        ClampScroll();
        return;
    }
}

static void CursorAt(int x, int y)   // the cursor to the finger on the text
{
    Rows();
    int row = (y - kTopH + s_scroll) / kRowH;
    row = row >= s_nrows ? s_nrows - 1 : row;
    s_doc.cur = NoteAtX(&s_doc, s_rows, s_nrows, row, x - kPadX, CharW, NULL);
}

static void TextTap(int x, int y)   // the cursor there (and the keyboard for typing)
{
    CursorAt(x, y);
    if (!s_kbOn && !s_doc.ro)
        KeysFor(M_EDIT);
    ShowCursor();
}

// ---------------------------------------------------------------- the clipboard (VestaCore vclip; the user 2026-12-07)

static void Hold(int x, int y)   // held still on the text: the cursor there, the menu over the finger
{
    CursorAt(x, y);
    s_held = true;
    s_menu = true;
    int top = y - kMenuH - 24, low = TextBottom() - kMenuH - 4;
    s_menuY = top < kTopH + 4 ? (y + 24 < low ? y + 24 : low) : top;   // (no room above: under it)
}

static void CopyOut(int from, int to)
{
    int n = NoteCopy(&s_doc, from, to, NULL);
    wchar_t* s = n ? (wchar_t*)malloc((n + 1) * sizeof(wchar_t)) : NULL;
    if (s)
        NoteCopy(&s_doc, from, to, s);
    Note(!n ? L"Строка пустая" : s && VClipPut(s_wnd, s) ? L"Скопировано" : L"Не скопировано");
    free(s);
}

static void Paste()
{
    wchar_t* clip = s_doc.ro ? NULL : VClipGet(s_wnd);
    int n = clip ? NotePaste(&s_doc, clip) : 0;
    free(clip);
    Note(n ? L"Вставлено" : s_doc.ro ? L"Только просмотр" : s_doc.n >= ND_MAX ? L"Не вставлено: файл полон" :
         L"В буфере нет текста");
    s_rowsOld = true;
    ShowCursor();
}

static void MenuTap(int x, int y)   // a button, or anywhere else: the menu away
{
    s_menu = false;
    for (int i = 0; i < C_COUNT; i++) {
        RECT r;
        MenuRect(i, &r);
        if (x < r.left || x >= r.right || y < r.top || y >= r.bottom)
            continue;
        int from = 0, to = s_doc.n;
        if (i == C_PASTE)
            Paste();
        else if (i == C_LINE)
            NoteLineAt(&s_doc, s_doc.cur, &from, &to);
        if (i != C_PASTE)
            CopyOut(from, to);
    }
}

static void AskTap(int x, int y)
{
    if (y < 250 || y >= 310 || x < 140 || x >= 140 + 3 * 176)
        return;
    int i = (x - 140) / 176;
    s_ask = false;
    if (i == 0 && !s_path[0])
        SaOpen(true);   // (a new file: saved there, then closed)
    if (i == 0 && (!s_path[0] || !Save()))
        return;
    if (i < 2)
        DestroyWindow(s_wnd);
}

static void Tap(int x, int y)
{
    if (s_ask)
        AskTap(x, y);
    else if (s_conf)
        ConfTap(x, y);
    else if (s_page == P_NAME)
        s_page = VfKeysTap(&s_kb, x, y) ? s_nameBack : P_NAME;   // ("Отмена", the field's cursor)
    else if (s_page == P_SAVE)
        SaTap(x, y);
    else if (s_menu)
        MenuTap(x, y);
    else if (y < kTopH)
        TopTap(x);
    else if (y < TextBottom())
        TextTap(x, y);
}

// ---------------------------------------------------------------- the finger

static void Down(int x, int y)
{
    VTouchDown(&s_touch, GetTickCount(), x, y);
    s_downScroll = s_scroll;
    s_saDown = s_saScroll;
    bool keys = s_page == P_NAME ? y >= kVfKeyTop : s_page == P_TEXT && s_kbOn && y >= kKbTop;
    s_keyDown = !s_ask && !s_conf && keys && VKbdDown(&s_kb, x, y);
    if (s_keyDown && VKbdHoldable(&s_kb))
        SetTimer(s_wnd, TIMER_LONG, kLongMs, NULL);
    if (!s_keyDown && !s_ask && !s_menu && s_page == P_TEXT && y >= kTopH && y < TextBottom())
        SetTimer(s_wnd, TIMER_HOLD, kLongMs, NULL);   // held still on the text: the clipboard's menu
    Redraw();
}

static void Move(int x, int y)
{
    if (s_keyDown) {
        if (VKbdMove(&s_kb, x, y))
            Redraw();
        return;
    }
    if (VTouchMove(&s_touch, GetTickCount(), x, y) != VT_DRAG || s_ask || s_held || s_conf)
        return;
    if (s_page == P_SAVE) {   // the folders' list follows the finger
        s_saScroll = s_saDown - s_touch.dy;
        SaClamp();
        Redraw();
        return;
    }
    KillTimer(s_wnd, TIMER_HOLD);   // (dragged: a scroll, not a hold)
    s_scroll = s_downScroll - s_touch.dy;   // the text follows the finger
    ClampScroll();
    Redraw();
}

static void Up(int x, int y)
{
    KillTimer(s_wnd, TIMER_LONG);
    KillTimer(s_wnd, TIMER_HOLD);
    double vx, vy;
    bool drag = VTouchUp(&s_touch, GetTickCount(), &vx, &vy);
    if (s_keyDown) {
        s_keyDown = false;
        KeyUp(x, y);
    } else if (s_held) {
        s_held = false;   // (the menu stays: the next tap picks)
    } else if (!drag) {
        Tap(s_touch.px, s_touch.py);
    }
    Redraw();
}

#ifndef UNDER_CE
static void PcChar(wchar_t c)   // the PC: the keyboard types too (a check without the finger)
{
    if (c == 27 && s_page == P_TEXT) {
        Close();
    } else if (c == 27) {
        s_page = s_page == P_NAME ? s_nameBack : P_TEXT;
    } else if (s_page == P_SAVE) {
        if (c == 13)
            SaGo();
    } else if ((s_kbOn && s_mode == M_FIND) || s_page == P_NAME) {   // the words, as the screen's keys type them
        if (c == 13 && s_page == P_NAME)
            NameDone();
        else if (c == 13)
            FindNext();
        else if (c == 8)
            VKeysBack(&s_kb.k);
        else if (c >= 32)
            VKeysType(&s_kb.k, c);
    } else if (c == 8) {
        NoteBack(&s_doc);
    } else if (c >= 32 || c == 13) {
        wchar_t one = c == 13 ? L'\n' : c;
        NoteType(&s_doc, &one, 1);
    }
    s_rowsOld = true;
    ShowCursor();
    Redraw();
}
#endif

// ---------------------------------------------------------------- start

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
        KillTimer(h, wp);
        if (wp == TIMER_LONG && s_keyDown)
            VKbdHold(&s_kb);
        else if (wp == TIMER_HOLD)
            Hold(s_touch.px, s_touch.py);
        else if (wp == TIMER_NOTE)
            s_note[0] = 0;
        Redraw();
        return 0;
#ifndef UNDER_CE
    case WM_CHAR:
        PcChar((wchar_t)wp);
        return 0;
#endif
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(h, msg, wp, lp);
}

static void LoadFonts()   // VestaHome's (Golos Text), else Tahoma
{
    static const wchar_t* files[2] = { L"GolosText-Regular.ttf", L"GolosText-Bold.ttf" };
    int ok = 0;
    for (int i = 0; i < 2 && s_t.vh[0]; i++) {
        _snwprintf(s_fontFile[i], MAX_PATH, L"%sFonts\\%s", s_t.vh, files[i]);
        s_fontFile[i][MAX_PATH - 1] = 0;
        ok += AddFontResource(s_fontFile[i]) > 0;
    }
    if (ok)
        s_face = L"Golos Text";
    s_fText = VFontMake(s_face, 20, FW_NORMAL);
    s_fBold = VFontMake(s_face, 18, FW_BOLD);
    s_fSmall = VFontMake(s_face, 15, FW_NORMAL);
}

static void ArgPath(const wchar_t* cmd, wchar_t* out)   // the command line's path, quotes taken off
{
    while (*cmd == L' ')
        cmd++;
    bool q = *cmd == L'"';
    wcsncpy(out, cmd + (q ? 1 : 0), MAX_PATH - 1);
    out[MAX_PATH - 1] = 0;
    wchar_t* end = q ? wcschr(out, L'"') : NULL;
    if (end)
        *end = 0;
}

#ifdef UNDER_CE
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPWSTR cmd, int)
#else
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR cmd, int)
#endif
{
    wchar_t vh[MAX_PATH], path[MAX_PATH];
    VThemeFindVh(vh);
    VThemeLoad(&s_t, vh);
    LoadFonts();
    s_mdc = CreateCompatibleDC(NULL);
    ArgPath(cmd ? cmd : L"", path);
    WNDCLASS wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = NOTE_CLASS;
#ifndef UNDER_CE
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
#endif
    RegisterClass(&wc);
#ifdef UNDER_CE
    DWORD style = WS_POPUP | WS_VISIBLE, ex = WS_EX_TOPMOST;
    int x = 0, y = 0, w = kW, hh = kH;
#else
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE, ex = 0;
    RECT rc = { 0, 0, kW, kH };
    AdjustWindowRect(&rc, style, FALSE);
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = rc.right - rc.left, hh = rc.bottom - rc.top;
#endif
    wchar_t title[32];
    _snwprintf(title, 32, L"VestaNote %s", kVer);
    title[31] = 0;
    s_wnd = CreateWindowEx(ex, NOTE_CLASS, title, style, x, y, w, hh, NULL, NULL, inst, NULL);
    if (!s_wnd)
        return 1;
    s_back = MakeDib(kW, kH, &s_bits);
    Open(path);
    MSG m;
    while (GetMessage(&m, NULL, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessage(&m);
    }
    NoteFree(&s_doc);
    FsListFree(&s_saList);
    free(s_rows);
    for (int i = 0; i < 2; i++)
        if (s_fontFile[i][0])
            RemoveFontResource(s_fontFile[i]);
    return 0;
}
