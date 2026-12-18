// vf_thumb.inc - part of files.cpp (included after vf_open.inc): the pictures' previews in "Превью" (the user
// 2026-11-27, stage 3). The slots: fsthumb.h; the decoding: VestaCore vpic (a 12 MP JPEG at 1/8 while decoding, the
// EXIF thumbnail when there is one). One worker thread, woken when a tile asks; a made one - the window redrawn.

#define WM_THUMB (WM_APP + 4)   // the worker made one: the window redrawn

static FsThumbs s_thumbs;
static HANDLE   s_thumbWake, s_thumbThread;
static LONG    s_thumbQuit;

static int ThumbMake(const wchar_t* path, int w, int h, Pic* out)
{
    return PicThumb(path, w, h, true, out);
}

static DWORD WINAPI ThumbThread(LPVOID)
{
    while (WaitForSingleObject(s_thumbWake, INFINITE) == WAIT_OBJECT_0 && !s_thumbQuit)
        while (!s_thumbQuit && FsThumbWork(&s_thumbs))
            PostMessage(s_wnd, WM_THUMB, 0, 0);
    return 0;
}

static void ThumbStart()
{
    FsThumbInit(&s_thumbs, ThumbMake, s_asp);
    s_thumbWake = CreateEvent(NULL, FALSE, FALSE, NULL);
    s_thumbThread = s_thumbWake ? CreateThread(NULL, 0, ThumbThread, NULL, 0, NULL) : NULL;
    if (s_thumbThread)
        SetThreadPriority(s_thumbThread, THREAD_PRIORITY_BELOW_NORMAL);   // (the window's touch first)
}

static void ThumbStop()   // (WM_DESTROY: the picture being made finished, then all freed)
{
    if (s_thumbThread) {
        InterlockedExchange(&s_thumbQuit, 1);   // (read by the worker)
        SetEvent(s_thumbWake);
        WaitForSingleObject(s_thumbThread, 10000);
        CloseHandle(s_thumbThread);
        s_thumbThread = NULL;
        FsThumbFree(&s_thumbs);
    }
    if (s_thumbWake)
        CloseHandle(s_thumbWake);
    s_thumbWake = NULL;
}

// A picture's tile: its preview centred at the top of the tile (only the list's rows: the heads stay), true; false -
// not a picture, or not made (yet): the icon instead.
static bool ThumbDraw(const Item* it, int x, int y, int w)
{
    if (it->dir || !s_thumbThread || !PicIsName(FsName(&it->p->l, it->i)))
        return false;
    wchar_t path[kFsPath];
    bool failed;
    if (!FsJoin(it->p->dir, FsName(&it->p->l, it->i), path))
        return false;
    const Pic* pic = FsThumbGet(&s_thumbs, path, &failed);
    if (!pic) {
        if (!failed)
            SetEvent(s_thumbWake);
        return false;
    }
#ifndef UNDER_CE
    GdiFlush();
#endif
    int x0 = x + (w - pic->w) / 2, y0 = y + 6;
    for (int r = 0; r < pic->h; r++) {
        int py = y0 + r;
        if (py < kListTop || py >= kH)
            continue;
        memcpy(s_bits + (kH - 1 - py) * kW + x0, pic->px + r * pic->w, pic->w * 2);
    }
    return true;
}
