// fslayout.h - VestaFiles: a panel's items on the screen by the view (the user 2026-11-27: a list, a table,
// previews). The items: ".." first when not at the root, then the entries; they go in lines of `cols`, each line
// `h` px, the list scrolled by `scroll` px. Pure (test_fslayout).
#ifndef FSLAYOUT_H
#define FSLAYOUT_H

enum { FSM_LIST, FSM_TABLE, FSM_TILES, FSM_COUNT };

struct FsView { int cols, h; };
FsView FsViewOf(int mode);   // list: 1 x 56 px; table: 1 x 40; tiles: 3 x 120

int FsLines(int items, int cols);
int FsMaxScroll(int mode, int items, int listH);   // 0: all of it fits
// The item at (x, y) in the list (from its top-left, the panel w px wide); -1 none (below the last).
int FsItemAt(int mode, int w, int x, int y, int scroll, int items);
// The item's box in the list (its left, its top before the scroll, its width).
void FsItemBox(int mode, int w, int i, int* x, int* y, int* iw);
int FsScrollFor(int mode, int i, int listH);   // a scroll with item i near the middle (not clamped)

#endif
