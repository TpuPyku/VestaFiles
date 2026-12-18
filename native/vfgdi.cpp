// vfgdi.cpp - the GDI helpers of VestaFiles and VestaNote (vfgdi.h).
#include "vfgdi.h"
#include <string.h>
#include <stdio.h>

HBITMAP MakeDib(int w, int h, unsigned short** bits)
{
    struct { BITMAPINFOHEADER h; DWORD masks[3]; } bi;
    memset(&bi, 0, sizeof(bi));
    bi.h.biSize = sizeof(BITMAPINFOHEADER);
    bi.h.biWidth = w;
    bi.h.biHeight = h;
    bi.h.biPlanes = 1;
    bi.h.biBitCount = 16;
    bi.h.biCompression = BI_BITFIELDS;
    bi.masks[0] = 0xF800;
    bi.masks[1] = 0x07E0;
    bi.masks[2] = 0x001F;
    HDC screen = GetDC(NULL);
    HBITMAP bmp = CreateDIBSection(screen, (BITMAPINFO*)&bi, DIB_RGB_COLORS, (void**)bits, NULL, 0);
    ReleaseDC(NULL, screen);
    return bmp;
}

void Fill(HDC dc, int l, int t, int r, int b, COLORREF c)
{
    RECT rc = { l, t, r, b };
    HBRUSH br = CreateSolidBrush(c);
    FillRect(dc, &rc, br);
    DeleteObject(br);
}

void Round(HDC dc, int l, int t, int r, int b, int rad, COLORREF c, int radW)
{
    HBRUSH br = CreateSolidBrush(c);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, l, t, r + 1, b + 1, radW ? radW : rad, rad);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);
}

int TextW(HDC dc, HFONT f, const wchar_t* s, int n)
{
    SelectObject(dc, f);
    SIZE sz;
    GetTextExtentPoint32(dc, s, n, &sz);
    return sz.cx;
}

void Text(HDC dc, int x, int y, int w, const wchar_t* s, HFONT f, COLORREF c, bool head)
{
    int n = (int)wcslen(s);
    wchar_t buf[MAX_PATH + 2];
    const wchar_t* shown = s;
    if (TextW(dc, f, s, n) > w) {
        int k = n < MAX_PATH ? n : MAX_PATH;
        while (k > 0 && TextW(dc, f, head ? s + n - k : s, k) + TextW(dc, f, L"…", 1) > w)
            k--;
        if (head)
            _snwprintf(buf, MAX_PATH + 2, L"…%s", s + n - k);
        else
            _snwprintf(buf, MAX_PATH + 2, L"%.*s…", k, s);
        buf[MAX_PATH + 1] = 0;
        shown = buf;
        n = (int)wcslen(buf);
    }
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    ExtTextOut(dc, x, y, 0, NULL, shown, n, NULL);
}

void TextMid(HDC dc, int x, int y, int w, const wchar_t* s, HFONT f, COLORREF c)
{
    int tw = TextW(dc, f, s, (int)wcslen(s));
    Text(dc, tw < w ? x + (w - tw) / 2 : x, y, w, s, f, c);
}
