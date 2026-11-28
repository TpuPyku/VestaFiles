// test_fsact.cpp - fsact.h on the PC: when the bar's buttons act, and why not.
#include <windows.h>
#include <stdio.h>
#include "fsmodel.h"
#include "fsact.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static FsActState St(int picked, int pickedMay, int here, int there)
{
    FsActState s;
    s.picked = picked;
    s.pickedMay = pickedMay;
    s.pickedOpen = FSA_YES;
    s.here = here;
    s.hereOpen = FSA_YES;
    s.there = there;
    s.thereOpen = FSA_YES;
    s.entries = 3;
    return s;
}

int main()
{
    FsActState s = St(2, FSA_YES, FSA_YES, FSA_YES);
    for (int a = FSB_COPY; a <= FSB_ALL; a++)
        Check(FsActWhy(a, &s) == (a == FSB_RENAME ? FSW_ONE_ONLY : FSW_OK), "two picked on the cards: all but rename");
    s.picked = 1;
    Check(FsActWhy(FSB_RENAME, &s) == FSW_OK, "one picked: rename");
    Check(FsActWhy(FSB_OTHER, &s) == FSW_OK, "the view, close: always");

    s = St(0, FSA_YES, FSA_YES, FSA_YES);
    int none[5] = { FSB_COPY, FSB_MOVE, FSB_DELETE, FSB_RENAME, FSB_PROPS };
    for (int i = 0; i < 5; i++)
        Check(FsActWhy(none[i], &s) == FSW_NONE_PICKED, "nothing picked: say so");
    Check(FsActWhy(FSB_NEWDIR, &s) == FSW_OK && FsActWhy(FSB_ALL, &s) == FSW_OK, "nothing picked: new folder, all");
    Check(FsActWhy(FSB_OTHER, &s) == FSW_OK, "nothing picked: the view, close");
    s.entries = 0;
    Check(FsActWhy(FSB_ALL, &s) == FSW_EMPTY, "an empty folder: nothing to pick");

    // the other panel read only: while protected / for ever (the root, a volume's own folder)
    s = St(1, FSA_YES, FSA_YES, FSA_NO);
    Check(FsActWhy(FSB_COPY, &s) == FSW_THERE_LOCKED && FsActWhy(FSB_MOVE, &s) == FSW_THERE_LOCKED,
          "the other panel protected: copy, move - the protection's switch named");
    Check(FsActWhy(FSB_DELETE, &s) == FSW_OK, "the other panel does not matter to delete");
    s.thereOpen = FSA_NO;
    Check(FsActWhy(FSB_COPY, &s) == FSW_THERE_FIXED, "the other panel never written: no switch named");
    s.thereOpen = FSA_ASK;
    Check(FsActWhy(FSB_COPY, &s) == FSW_THERE_LOCKED, "unlocked it would ask: protected");

    // the picked ones read only
    s = St(1, FSA_NO, FSA_YES, FSA_YES);
    Check(FsActWhy(FSB_DELETE, &s) == FSW_PICKED_LOCKED && FsActWhy(FSB_MOVE, &s) == FSW_PICKED_LOCKED &&
          FsActWhy(FSB_RENAME, &s) == FSW_PICKED_LOCKED, "the picked protected: delete, move, rename");
    Check(FsActWhy(FSB_COPY, &s) == FSW_OK && FsActWhy(FSB_PROPS, &s) == FSW_OK, "copying out of it: yes");
    s.pickedOpen = FSA_NO;
    Check(FsActWhy(FSB_DELETE, &s) == FSW_PICKED_FIXED, "the picked never changed");
    s.pickedMay = FSA_ASK;
    Check(FsActWhy(FSB_DELETE, &s) == FSW_OK, "asks first: may");

    // this folder
    s = St(0, FSA_YES, FSA_NO, FSA_YES);
    Check(FsActWhy(FSB_NEWDIR, &s) == FSW_HERE_LOCKED, "a new folder here: protected");
    s.hereOpen = FSA_NO;
    Check(FsActWhy(FSB_NEWDIR, &s) == FSW_HERE_FIXED, "a new folder here: never");
    printf("fsact: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
