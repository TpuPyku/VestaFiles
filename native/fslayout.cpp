// fslayout.cpp - VestaFiles: a panel's items on the screen by the view (fslayout.h).
#include "fslayout.h"
#include "vaspect.h"

FsView FsViewOf(int mode)
{
    static const FsView views[][FSM_COUNT] = { { { 1, 56 }, { 1, 40 }, { 3, 120 } },
                                               { { 1, 80 }, { 1, 62 }, { 3, 130 } } };
    unsigned m = (unsigned)mode & ~FSM_WRAP;   // (a negative one far out of range)
    return m < FSM_COUNT ? views[(mode & FSM_WRAP) != 0][m] : views[0][FSM_LIST];   // an unknown one: the list
}

static bool BreakAfter(wchar_t c)
{
    return c == L' ' || c == L'_' || c == L'-' || c == L'.';
}

// The characters of s to put in one line w px wide: as many as fit, back to a break in their second half
static int LineLen(const wchar_t* s, int n, int w, FsWidthFn width, void* ctx)
{
    int cut = n;
    while (cut > 1 && width(ctx, s, cut) > w)
        cut--;
    if (cut >= n)
        return n;
    for (int b = cut; b * 2 >= cut; b--)   // (cut >= 1: b too)
        if (BreakAfter(s[b - 1]) || (b == cut && s[b] == L' '))
            return b;
    return cut;
}

int FsWrap(const wchar_t* s, int w, int maxLines, FsWidthFn width, void* ctx, int* ends)
{
    int n = 0, start = 0, k = 0;
    while (s[n])
        n++;
    while (k < maxLines - 1) {   // (the rest that fits leaves below, before start reaches n)
        int len = LineLen(s + start, n - start, w, width, ctx);
        if (start + len >= n)
            break;
        ends[k++] = start + len;
        start += len;
        while (s[start] == L' ')
            start++;
    }
    ends[k++] = n;
    return k;
}

int FsLines(int items, int cols)
{
    return (items + cols - 1) / cols;
}

int FsMaxScroll(int mode, int items, int listH)
{
    FsView v = FsViewOf(mode);
    int m = FsLines(items, v.cols) * v.h - listH;
    return m > 0 ? m : 0;
}

int FsItemAt(int mode, int w, int x, int y, int scroll, int items)
{
    FsView v = FsViewOf(mode);
    if (x < 0 || x >= w || y < 0)
        return -1;
    int i = (y + scroll) / v.h * v.cols + x * v.cols / w;
    return i < items ? i : -1;
}

void FsItemBox(int mode, int w, int i, int* x, int* y, int* iw)
{
    FsView v = FsViewOf(mode);
    int c = i % v.cols;
    *x = c * w / v.cols;
    *iw = (c + 1) * w / v.cols - *x;
    *y = i / v.cols * v.h;
}

int FsScrollFor(int mode, int i, int listH)
{
    FsView v = FsViewOf(mode);
    return i / v.cols * v.h - listH / 2 + v.h / 2;
}

static int Within(int s, int m)
{
    return s < 0 ? 0 : s > m ? m : s;
}

int FsListW(int mode, int items, int listH, int w)
{
    return FsMaxScroll(mode, items, listH) ? w - kFsBarW : w;
}

FsThumb FsThumbOf(int mode, int items, int listH, int scroll)
{
    FsThumb t = { 0, 0 };
    int m = FsMaxScroll(mode, items, listH);
    if (!m)
        return t;
    t.h = listH * listH / (m + listH);
    if (t.h < kFsThumbMin)
        t.h = kFsThumbMin;
    t.y = (listH - t.h) * Within(scroll, m) / m;
    return t;
}

int FsBarTap(int mode, int items, int listH, int scroll, int y)
{
    FsThumb t = FsThumbOf(mode, items, listH, scroll);
    int page = y < t.y ? -listH : y >= t.y + t.h ? listH : 0;
    return Within(scroll + page, FsMaxScroll(mode, items, listH));
}

int FsBarDrag(int mode, int items, int listH, int scroll0, int dy)
{
    int m = FsMaxScroll(mode, items, listH);
    if (!m)
        return 0;
    return Within(scroll0 + dy * m / (listH - FsThumbOf(mode, items, listH, scroll0).h), m);
}

int FsNarrow(int* x, int w, bool asp)
{
    int n = PxAspX(w, asp), in = (w - n) / 2;
    *x += in;
    return n;
}
