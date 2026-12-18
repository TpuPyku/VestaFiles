// fsthumb.cpp - the previews' pictures (the "Превью" view): a fixed set of slots, each a picture's thumbnail by its
// path. The window asks (FsThumbGet: the picture when it is made, otherwise it is wanted); a worker thread makes the
// newest wanted one at a time (FsThumbWork) - the decoding (vpic.h PicThumb) outside the lock. The slots least
// recently asked for are reused: the memory stays kFsThumbs pictures (RGB565, the unit's memory is tight).
#pragma once
#include <windows.h>
#include "vpic.h"

enum { kFsThumbs = 36, kFsThumbW = 112, kFsThumbH = 60 };
enum { FTS_FREE, FTS_WANTED, FTS_WORKING, FTS_DONE, FTS_FAILED };

typedef int (*FsThumbMake)(const wchar_t* path, int w, int h, Pic* out);   // PIC_OK: out made

struct FsThumbSlot {
    wchar_t path[MAX_PATH];
    Pic     pic;
    int     state;   // FTS_*
    DWORD   asked;   // the last ask's count (the newest wanted made first, the oldest reused)
};

struct FsThumbs {
    FsThumbSlot      s[kFsThumbs];
    DWORD            asks;
    FsThumbMake      make;
    bool             asp;   // the unit's pixels (VestaCore vaspect.h): each picture asked wider, then narrowed
    CRITICAL_SECTION cs;
};

void FsThumbInit(FsThumbs* t, FsThumbMake make, bool asp = false);
void FsThumbFree(FsThumbs* t);   // the pictures freed (the worker stopped first)
// The window: the thumbnail of path when it is made; NULL - being made, or it could not be (*failed true then).
const Pic* FsThumbGet(FsThumbs* t, const wchar_t* path, bool* failed);
// The worker: the newest wanted one made; false - none wanted.
bool FsThumbWork(FsThumbs* t);
