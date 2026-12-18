// fsthumb.cpp - see fsthumb.h. One lock over the slots; the picture is made outside it. A slot being made is never
// given to another path, so the worker's slot stays its own while it decodes.
#include "fsthumb.h"
#include "vaspect.h"
#include <string.h>

void FsThumbInit(FsThumbs* t, FsThumbMake make, bool asp)
{
    memset(t->s, 0, sizeof(t->s));
    t->asks = 0;
    t->make = make;
    t->asp = asp;
    InitializeCriticalSection(&t->cs);
}

void FsThumbFree(FsThumbs* t)
{
    for (int i = 0; i < kFsThumbs; i++)
        PicFree(&t->s[i].pic);
    DeleteCriticalSection(&t->cs);
}

static int Find(const FsThumbs* t, const wchar_t* path)
{
    for (int i = 0; i < kFsThumbs; i++)
        if (t->s[i].state != FTS_FREE && !_wcsicmp(t->s[i].path, path))
            return i;
    return -1;
}

static int Room(const FsThumbs* t)   // a free slot, else the least recently asked one not being made; -1 none
{
    int best = -1;
    for (int i = 0; i < kFsThumbs; i++) {
        const FsThumbSlot& s = t->s[i];
        if (s.state == FTS_FREE)
            return i;
        if (s.state != FTS_WORKING && (best < 0 || s.asked < t->s[best].asked))
            best = i;
    }
    return best;
}

// (The picture returned stays while the window asks for fewer than kFsThumbs others: the tiles on the screen.)
const Pic* FsThumbGet(FsThumbs* t, const wchar_t* path, bool* failed)
{
    const Pic* got = NULL;
    *failed = false;
    EnterCriticalSection(&t->cs);
    int i = Find(t, path);
    if (i < 0 && wcslen(path) < MAX_PATH && (i = Room(t)) >= 0) {
        FsThumbSlot& s = t->s[i];
        PicFree(&s.pic);
        wcscpy(s.path, path);
        s.state = FTS_WANTED;
    }
    if (i >= 0) {
        FsThumbSlot& s = t->s[i];
        s.asked = ++t->asks;
        got = s.state == FTS_DONE ? &s.pic : NULL;
        *failed = s.state == FTS_FAILED;
    }
    LeaveCriticalSection(&t->cs);
    return got;
}

static void Narrow(Pic* p)   // asked wider (the unit's pixels, vaspect.h): narrowed to the tile's width
{
    PxAspSqueeze(p->px, p->w, p->h, kFsThumbW);
    if (p->w > kFsThumbW)
        p->w = kFsThumbW;
}

bool FsThumbWork(FsThumbs* t)
{
    wchar_t path[MAX_PATH];
    EnterCriticalSection(&t->cs);
    int i = -1;
    for (int k = 0; k < kFsThumbs; k++)
        if (t->s[k].state == FTS_WANTED && (i < 0 || t->s[k].asked > t->s[i].asked))
            i = k;
    if (i >= 0) {
        t->s[i].state = FTS_WORKING;
        wcscpy(path, t->s[i].path);
    }
    LeaveCriticalSection(&t->cs);
    if (i < 0)
        return false;
    Pic pic;
    memset(&pic, 0, sizeof(pic));
    bool ok = t->make(path, PxAspUnX(kFsThumbW, t->asp), kFsThumbH, &pic) == PIC_OK;
    if (ok)
        Narrow(&pic);
    EnterCriticalSection(&t->cs);
    FsThumbSlot& s = t->s[i];
    s.pic = pic;
    s.state = ok ? FTS_DONE : FTS_FAILED;
    LeaveCriticalSection(&t->cs);
    return true;
}
