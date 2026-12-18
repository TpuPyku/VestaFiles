// vfgdi.h - VestaFiles and VestaNote: the GDI helpers both exes draw with (the screen's 16-bit DIB, filled and
// rounded plates, a text's width).
#ifndef VFGDI_H
#define VFGDI_H

#include <windows.h>

#define RGB565(r, g, b) ((unsigned short)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

HBITMAP MakeDib(int w, int h, unsigned short** bits);   // RGB565 bottom-up, the unit's screen format
void    Fill(HDC dc, int l, int t, int r, int b, COLORREF c);
// A plate with rounded corners (radW: the corners' width when narrower than rad - round on the unit; 0: rad).
void    Round(HDC dc, int l, int t, int r, int b, int rad, COLORREF c, int radW = 0);
int     TextW(HDC dc, HFONT f, const wchar_t* s, int n);                 // n characters' width (f selected)
// Text in [x, x + w) at y (its top), cut to fit: its end with "…" (head: its start, for a path's tail).
void    Text(HDC dc, int x, int y, int w, const wchar_t* s, HFONT f, COLORREF c, bool head = false);
void    TextMid(HDC dc, int x, int y, int w, const wchar_t* s, HFONT f, COLORREF c);   // centred in w

#endif
