// vfkeys.cpp - the page for typing a name (vfkeys.h).
#include <stdio.h>
#include "vfkeys.h"
#include "vfgdi.h"
#include "fsops.h"

enum { kW = 800, kH = 480, kFieldX = 20, kFieldY = 78, kFieldW = 760, kFieldH = 60, kCancelX = kW - 167 };

void VfKeysOpen(VKbd* kb, const wchar_t* text)
{
    RECT area = { 0, kVfKeyTop, kW, kH };
    VKbdInit(kb, area, L"Готово");
    VKeysOpen(&kb->k, text, VKEYS_MAX - 1);
}

void VfKeysDraw(HDC dc, VKbd* kb, const wchar_t* title, const VTheme* t, HFONT bold, HFONT font, HFONT hint)
{
    Fill(dc, 0, 0, kW, kH, t->ink);
    Text(dc, kFieldX, 22, kCancelX - kFieldX - 16, title, bold, t->text);
    Round(dc, kCancelX, 9, kW - 13, 69, 12, t->panel2);   // (the field's row: 66 px down)
    TextMid(dc, kCancelX, 29, kW - 13 - kCancelX, L"Отмена", font, t->text);
    Round(dc, kFieldX, kFieldY, kFieldX + kFieldW, kFieldY + kFieldH, 14, t->panel2);
    SelectObject(dc, font);
    int cx = VKeysLayout(&kb->k, dc, kFieldW - 32);
    wchar_t shown[VKEYS_MAX];
    _snwprintf(shown, VKEYS_MAX, L"%.*s", kb->k.visN, kb->k.text + kb->k.view);
    shown[VKEYS_MAX - 1] = 0;
    Text(dc, kFieldX + 16, kFieldY + 19, kFieldW - 24, shown, font, t->text);
    Fill(dc, kFieldX + 16 + cx, kFieldY + 14, kFieldX + 18 + cx, kFieldY + kFieldH - 14, t->accent);
    kb->okLit = FsNameOk(kb->k.text);
    VKbdLook l = { t->panel, t->panel2, t->accent, t->ink, t->text, t->muted, t->line, font, hint, font };
    VKbdDraw(dc, kb, &l);
}

bool VfKeysTap(VKbd* kb, int x, int y)
{
    if (y < kFieldY - 10)
        return x >= kW - 170;
    if (y < kVfKeyTop)
        VKeysCursorAt(&kb->k, x - kFieldX - 16, kFieldW - 32);
    return false;
}
