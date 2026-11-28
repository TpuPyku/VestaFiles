// fsact.h - the bar's buttons: may one act now, and if not - why (the user 2026-11-28: files picked and nothing could
// be done with them - the buttons were grey and said nothing). The places' rights are fsmodel.h FsMay's: *May with
// "Защита системы" as it is, *Open - as it would be with it off (FSA_NO there too: never - the root, a volume's folder).
#ifndef FSACT_H
#define FSACT_H

enum { FSB_COPY, FSB_MOVE, FSB_DELETE, FSB_RENAME, FSB_NEWDIR, FSB_PROPS, FSB_ALL, FSB_OTHER };
enum { FSW_OK, FSW_NONE_PICKED, FSW_ONE_ONLY, FSW_EMPTY,
       FSW_PICKED_LOCKED, FSW_PICKED_FIXED,   // the picked ones: protected / never changed
       FSW_HERE_LOCKED, FSW_HERE_FIXED,       // this panel's folder
       FSW_THERE_LOCKED, FSW_THERE_FIXED };   // the other panel's folder (copy, move into it)

struct FsActState {
    int picked;                  // ticked in this panel
    int pickedMay, pickedOpen;   // the strictest of theirs (FSA_*)
    int here, hereOpen;          // this folder's (what may be put into it)
    int there, thereOpen;        // the other panel's folder
    int entries;                 // this folder's
};

// FSW_OK, or the place's reason: locked (the protection's switch would open it) or fixed
inline int FsWhyPlace(int may, int open, int locked)
{
    if (may != FSA_NO)
        return FSW_OK;
    return open == FSA_NO ? locked + 1 : locked;
}

// What each button needs (FSB_* order): picked ones, only one, entries; the places it writes to
enum { FSN_PICK = 1, FSN_ONE = 2, FSN_ENTRIES = 4, FSN_HERE = 8, FSN_PICKED = 16, FSN_THERE = 32 };
static const unsigned char kFsNeeds[FSB_OTHER + 1] = {
    FSN_PICK | FSN_THERE,                // copy
    FSN_PICK | FSN_PICKED | FSN_THERE,   // move
    FSN_PICK | FSN_PICKED,               // delete
    FSN_PICK | FSN_ONE | FSN_PICKED,     // rename
    FSN_HERE,                            // a new folder
    FSN_PICK,                            // properties
    FSN_ENTRIES,                         // all / none
    0 };                                 // the view, close

inline int FsActCounts(int n, const FsActState* s)
{
    if ((n & FSN_PICK) && !s->picked)
        return FSW_NONE_PICKED;
    if ((n & FSN_ONE) && s->picked > 1)
        return FSW_ONE_ONLY;
    if ((n & FSN_ENTRIES) && !s->entries)
        return FSW_EMPTY;
    return FSW_OK;
}

inline int FsActPlaces(int n, const FsActState* s)
{
    int w = n & FSN_HERE ? FsWhyPlace(s->here, s->hereOpen, FSW_HERE_LOCKED) : FSW_OK;
    if (!w && (n & FSN_PICKED))
        w = FsWhyPlace(s->pickedMay, s->pickedOpen, FSW_PICKED_LOCKED);
    if (!w && (n & FSN_THERE))
        w = FsWhyPlace(s->there, s->thereOpen, FSW_THERE_LOCKED);
    return w;
}

inline int FsActWhy(int act, const FsActState* s)
{
    int n = kFsNeeds[act], w = FsActCounts(n, s);
    return w ? w : FsActPlaces(n, s);
}

#endif
