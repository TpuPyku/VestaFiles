// VestaFiles' views (fslayout.h) on the PC: where the items are and which one is under the finger.
#include <stdio.h>
#include "fslayout.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Box(int mode, int i, int x, int y, int w)
{
    int bx, by, bw;
    FsItemBox(mode, 400, i, &bx, &by, &bw);
    return bx == x && by == y && bw == w;
}

int main()
{
    Check(FsViewOf(FSM_LIST).cols == 1 && FsViewOf(FSM_LIST).h == 56, "view: list");
    Check(FsViewOf(FSM_TABLE).cols == 1 && FsViewOf(FSM_TABLE).h == 40, "view: table");
    Check(FsViewOf(FSM_TILES).cols == 3 && FsViewOf(FSM_TILES).h == 120, "view: tiles");
    Check(FsViewOf(99).h == 56 && FsViewOf(-1).h == 56 && FsViewOf(FSM_COUNT).h == 56,
          "view: an unknown one is the list");
    Check(FsMaxScroll(FSM_LIST, 1, 55) == 1, "max scroll: one px over");
    Check(FsItemAt(FSM_LIST, 400, 0, 0, 0, 5) == 0, "at: the very corner");

    Check(FsLines(0, 3) == 0 && FsLines(1, 3) == 1 && FsLines(3, 3) == 1 && FsLines(4, 3) == 2, "lines");
    Check(FsMaxScroll(FSM_LIST, 6, 368) == 0, "max scroll: fits");
    Check(FsMaxScroll(FSM_LIST, 10, 368) == 560 - 368, "max scroll: the list");
    Check(FsMaxScroll(FSM_TILES, 10, 368) == 480 - 368, "max scroll: tiles by lines");

    Check(FsItemAt(FSM_LIST, 400, 10, 0, 0, 5) == 0, "at: the first");
    Check(FsItemAt(FSM_LIST, 400, 390, 57, 0, 5) == 1, "at: the second");
    Check(FsItemAt(FSM_LIST, 400, 10, 10, 56, 5) == 1, "at: scrolled");
    Check(FsItemAt(FSM_LIST, 400, 10, 56 * 5, 0, 5) == -1, "at: below the last");
    Check(FsItemAt(FSM_LIST, 400, 10, -1, 0, 5) == -1, "at: above the list");
    Check(FsItemAt(FSM_TABLE, 400, 10, 85, 0, 5) == 2, "at: the table");
    Check(FsItemAt(FSM_TILES, 400, 10, 10, 0, 5) == 0, "at: a tile");
    Check(FsItemAt(FSM_TILES, 400, 399, 10, 0, 5) == 2, "at: the line's last tile");
    Check(FsItemAt(FSM_TILES, 400, 200, 130, 0, 5) == 4, "at: the next line");
    Check(FsItemAt(FSM_TILES, 400, 350, 130, 0, 5) == -1, "at: past the last tile in its line");
    Check(FsItemAt(FSM_TILES, 400, 400, 10, 0, 5) == -1 && FsItemAt(FSM_TILES, 400, -1, 10, 0, 5) == -1,
          "at: outside the panel");

    Check(Box(FSM_LIST, 2, 0, 112, 400), "box: the list");
    Check(Box(FSM_TABLE, 2, 0, 80, 400), "box: the table");
    Check(Box(FSM_TILES, 0, 0, 0, 133) && Box(FSM_TILES, 2, 266, 0, 134) && Box(FSM_TILES, 4, 133, 120, 133),
          "box: tiles fill the width");

    Check(FsScrollFor(FSM_LIST, 10, 368) == 560 - 184 + 28, "scroll for: the middle");
    Check(FsScrollFor(FSM_TILES, 7, 368) == 240 - 184 + 60, "scroll for: a tile's line");

    // the scroll bar (the list 364 px high: 13 rows of 56 - twice the view, 20 rows - 1120 px, 756 to scroll)
    Check(FsListW(FSM_LIST, 6, 364, 400) == 400, "list width: no bar when it fits");
    Check(FsListW(FSM_LIST, 20, 364, 400) == 400 - kFsBarW, "list width: the bar's room");
    Check(kFsBarW >= 40 && kFsBarW <= 48, "bar: a finger's width");
    Check(FsThumbOf(FSM_LIST, 6, 364, 0).h == 0 && FsThumbOf(FSM_LIST, 6, 364, 0).y == 0, "thumb: none when it fits");
    Check(FsThumbOf(FSM_LIST, 13, 364, 0).h == 182 && FsThumbOf(FSM_LIST, 13, 364, 0).y == 0, "thumb: half the bar");
    Check(FsThumbOf(FSM_LIST, 13, 364, 182).y == 91, "thumb: the middle");
    Check(FsThumbOf(FSM_LIST, 13, 364, 364).y == 182, "thumb: the end");
    Check(FsThumbOf(FSM_LIST, 13, 364, 999).y == 182 && FsThumbOf(FSM_LIST, 13, 364, -5).y == 0,
          "thumb: a scroll out of range kept in the bar");
    Check(FsThumbOf(FSM_LIST, 36, 364, 0).h == 65 && FsThumbOf(FSM_LIST, 37, 364, 0).h == kFsThumbMin,
          "thumb: by the share down to its least");
    Check(FsThumbOf(FSM_LIST, 100, 364, 0).h == kFsThumbMin && FsThumbOf(FSM_LIST, 100, 364, 5600 - 364).y ==
          364 - kFsThumbMin, "thumb: a long list's at its least");
    Check(FsThumbOf(FSM_TILES, 12, 364, 0).h == 364 * 364 / 480, "thumb: tiles by lines");

    Check(FsThumbOf(FSM_LIST, 20, 364, 364).y == 118 && FsThumbOf(FSM_LIST, 20, 364, 364).h == 118, "thumb: 20 rows");
    Check(FsBarTap(FSM_LIST, 20, 364, 0, 200) == 364, "tap: below the thumb - a page down");
    Check(FsBarTap(FSM_LIST, 20, 364, 364, 236) == 728, "tap: just below the thumb");
    Check(FsBarTap(FSM_LIST, 20, 364, 364, 117) == 0, "tap: just above the thumb - a page up");
    Check(FsBarTap(FSM_LIST, 20, 364, 364, 118) == 364 && FsBarTap(FSM_LIST, 20, 364, 364, 235) == 364,
          "tap: on the thumb - stays");
    Check(FsBarTap(FSM_LIST, 20, 364, 700, 363) == 756, "tap: a page down stops at the end");
    Check(FsBarTap(FSM_LIST, 20, 364, 100, 0) == 0, "tap: a page up stops at the top");
    Check(FsBarTap(FSM_LIST, 6, 364, 0, 300) == 0, "tap: no bar - no scroll");

    Check(FsBarDrag(FSM_LIST, 20, 364, 0, 123) == 378, "drag: half the track - half the list");
    Check(FsBarDrag(FSM_LIST, 20, 364, 378, -123) == 0, "drag: back up");
    Check(FsBarDrag(FSM_LIST, 20, 364, 0, -10) == 0, "drag: not above the top");
    Check(FsBarDrag(FSM_LIST, 20, 364, 0, 1000) == 756, "drag: not past the end");
    Check(FsBarDrag(FSM_LIST, 6, 364, 0, 50) == 0, "drag: no bar - no scroll");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
