// fslayout.h - VestaFiles: a panel's items on the screen by the view (the user 2026-11-27: a list, a table,
// previews). The items: ".." first when not at the root, then the entries; they go in lines of `cols`, each line
// `h` px, the list scrolled by `scroll` px. Pure (test_fslayout).
#ifndef FSLAYOUT_H
#define FSLAYOUT_H

enum { FSM_LIST, FSM_TABLE, FSM_TILES, FSM_COUNT };
// A view's flag (the user 2026-12-09, «Вид» -> «Длинные имена»): the names in lines - each view's rows higher
enum { FSM_WRAP = 0x10 };

struct FsView { int cols, h; };
// list: 1 x 56 px; table: 1 x 40; tiles: 3 x 120; with FSM_WRAP 1 x 80 (2 lines), 1 x 62 (2), 3 x 130 (3);
// an unknown one: the list
FsView FsViewOf(int mode);

// A name in lines w px wide, at most maxLines: each line as much as fits (width: n characters' px), broken after a
// space, '_', '-' or '.' in its second half (or at a space right after it) when there is one, else between
// characters (one at least); the last line the rest (cut when drawn). The lines' ends into ends (maxLines of room;
// the spaces at a line's start belong to it - not drawn); their count.
typedef int (*FsWidthFn)(void* ctx, const wchar_t* s, int n);
int FsWrap(const wchar_t* s, int w, int maxLines, FsWidthFn width, void* ctx, int* ends);

int FsLines(int items, int cols);
int FsMaxScroll(int mode, int items, int listH);   // 0: all of it fits
// The item at (x, y) in the list (from its top-left, the panel w px wide); -1 none (below the last).
int FsItemAt(int mode, int w, int x, int y, int scroll, int items);
// The item's box in the list (its left, its top before the scroll, its width).
void FsItemBox(int mode, int w, int i, int* x, int* y, int* iw);
int FsScrollFor(int mode, int i, int listH);   // a scroll with item i near the middle (not clamped)

// The scroll bar at the panel's right edge (the user 2026-12-01: wide ones, for a finger), listH high, kFsBarW wide;
// only when the list does not fit. Its thumb: the share of the list in view (kFsThumbMin at least), placed by the
// scroll. A tap above / below the thumb pages up / down, the thumb dragged scrolls; the scrolls returned are clamped.
enum { kFsBarW = 44, kFsThumbMin = 64 };
struct FsThumb { int y, h; };   // from the bar's top; h 0 - no bar
int     FsListW(int mode, int items, int listH, int w);   // the items' width in a panel w px wide (less the bar's)
FsThumb FsThumbOf(int mode, int items, int listH, int scroll);
int     FsBarTap(int mode, int items, int listH, int scroll, int y);      // y from the bar's top
int     FsBarDrag(int mode, int items, int listH, int scroll0, int dy);   // dy: the finger's way since at scroll0

// A thing w px wide at *x that keeps its proportions (an icon, a box to tick): its width on the screen - on the unit
// (asp: its pixels 1.106 times wider than tall, VestaCore vaspect.h) narrower, *x moved to keep its middle.
int FsNarrow(int* x, int w, bool asp);

#endif
