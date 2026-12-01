// fslayout.cpp - VestaFiles: a panel's items on the screen by the view (fslayout.h).
#include "fslayout.h"

FsView FsViewOf(int mode)
{
    static const FsView views[FSM_COUNT] = { { 1, 56 }, { 1, 40 }, { 3, 120 } };
    return views[mode >= 0 && mode < FSM_COUNT ? mode : FSM_LIST];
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
