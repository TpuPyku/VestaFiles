// test_fsthumb.cpp - the previews' slots (fsthumb.cpp) on the PC (test_fsthumb.bat), with a made-up maker.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fsthumb.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static int s_freed;   // the made-up pictures freed

void PicFree(Pic* p)   // (vpic.cpp's, here: the made-up pictures)
{
    s_freed += p->px != NULL;
    free(p->px);
    p->px = NULL;
}

static wchar_t s_made[64][MAX_PATH];   // what the maker was asked for, in order
static int     s_madeN;
static FsThumbs* s_during;             // the maker asks the slots too (the window while the worker decodes)

static int Make(const wchar_t* path, int w, int h, Pic* out)
{
    wcscpy(s_made[s_madeN++ % 64], path);
    if (s_during) {
        bool f;
        FsThumbGet(s_during, path, &f);   // (must not wait for the lock the worker would hold)
    }
    memset(out, 0, sizeof(*out));
    if (wcsstr(path, L"bad"))
        return PIC_FORMAT;
    out->w = w;
    out->h = h;
    out->px = (unsigned short*)malloc(w * h * 2);
    out->px[0] = (unsigned short)wcslen(path);
    return PIC_OK;
}

static void Path(wchar_t* p, int i)
{
    _snwprintf(p, MAX_PATH, L"\\SDMemory\\Фото\\%03d.jpg", i);
}

static void TestBasic()
{
    FsThumbs t;
    FsThumbInit(&t, Make);
    s_madeN = 0;
    bool failed = true;
    Check(!FsThumbGet(&t, L"\\a.jpg", &failed) && !failed, "get: not made yet - wanted, not failed");
    Check(FsThumbWork(&t) && s_madeN == 1 && !wcscmp(s_made[0], L"\\a.jpg"), "work: the wanted one made");
    Check(!FsThumbWork(&t), "work: nothing more wanted");
    const Pic* p = FsThumbGet(&t, L"\\a.jpg", &failed);
    Check(p && p->w == kFsThumbW && p->h == kFsThumbH && p->px[0] == 6 && !failed, "get: the made picture");
    Check(FsThumbGet(&t, L"\\A.JPG", &failed) == p, "get: the path's letters' case is the same file");
    Check(!FsThumbWork(&t) && s_madeN == 1, "get again: not made twice");

    Check(!FsThumbGet(&t, L"\\bad.jpg", &failed) && !failed, "bad: wanted first");
    FsThumbWork(&t);
    Check(!FsThumbGet(&t, L"\\bad.jpg", &failed) && failed, "bad: could not be made - said so");
    Check(!FsThumbWork(&t) && s_madeN == 2, "bad: not tried again");
    FsThumbFree(&t);
}

static void TestOrder()   // the newest asked made first (the tiles on the screen now, not the folder left)
{
    FsThumbs t;
    FsThumbInit(&t, Make);
    s_madeN = 0;
    bool f;
    FsThumbGet(&t, L"\\old.jpg", &f);
    FsThumbGet(&t, L"\\new.jpg", &f);
    FsThumbWork(&t);
    Check(!wcscmp(s_made[0], L"\\new.jpg"), "order: the newest wanted first");
    FsThumbGet(&t, L"\\old.jpg", &f);   // asked again (scrolled back): now the newest
    FsThumbGet(&t, L"\\other.jpg", &f);
    FsThumbGet(&t, L"\\old.jpg", &f);
    FsThumbWork(&t);
    Check(!wcscmp(s_made[1], L"\\old.jpg"), "order: asked again - first again");
    FsThumbFree(&t);
}

static void TestReuse()   // more pictures than slots: the least recently asked go, the shown ones stay
{
    FsThumbs t;
    FsThumbInit(&t, Make);
    bool f;
    wchar_t p[MAX_PATH];
    for (int i = 0; i < kFsThumbs; i++) {
        Path(p, i);
        FsThumbGet(&t, p, &f);
        FsThumbWork(&t);
    }
    Path(p, 0);
    Check(FsThumbGet(&t, p, &f) != NULL, "reuse: all made while there is room");   // (0 asked again: the newest)
    s_madeN = 0;
    Path(p, kFsThumbs);
    FsThumbGet(&t, p, &f);
    FsThumbWork(&t);
    Check(FsThumbGet(&t, p, &f) != NULL && s_madeN == 1, "reuse: one more made in a reused slot");
    Path(p, 1);
    Check(!FsThumbGet(&t, p, &f), "reuse: the least recently asked one gone");
    Path(p, 0);
    Check(FsThumbGet(&t, p, &f) != NULL, "reuse: the one asked again kept");
    int used = 0;
    for (int i = 0; i < kFsThumbs; i++)
        used += t.s[i].state != FTS_FREE;
    Check(used == kFsThumbs, "reuse: still only the slots there are");
    FsThumbFree(&t);
}

static void TestDuring()   // the window asks while the worker decodes: no deadlock, the result kept
{
    FsThumbs t;
    FsThumbInit(&t, Make);
    bool f;
    FsThumbGet(&t, L"\\a.jpg", &f);
    s_during = &t;
    FsThumbWork(&t);
    s_during = NULL;
    Check(FsThumbGet(&t, L"\\a.jpg", &f) != NULL, "during: asked while being made - made");
    FsThumbFree(&t);
}

static void TestTaken()   // the slot taken for another while its picture was being made: that picture thrown away
{
    FsThumbs t;
    FsThumbInit(&t, Make);
    bool f;
    wchar_t p[MAX_PATH];
    Path(p, 500);
    FsThumbGet(&t, p, &f);   // wanted - then all the slots asked for others, newer (the folder changed)
    for (int i = 0; i < kFsThumbs; i++) {
        Path(p, i);
        FsThumbGet(&t, p, &f);
    }
    Path(p, 500);
    int working = 0;
    for (int i = 0; i < kFsThumbs; i++)
        working += t.s[i].state == FTS_WANTED && !wcscmp(t.s[i].path, p);
    Check(working == 0, "taken: the oldest wanted one's slot given to a newer one");
    for (int n = 0; FsThumbWork(&t) && n < 100; n++) {
    }
    Path(p, 0);
    Check(FsThumbGet(&t, p, &f) != NULL, "taken: the newer ones made");
    FsThumbFree(&t);
}

static void TestFreeAll()   // the window closed: every picture made freed
{
    FsThumbs t;
    FsThumbInit(&t, Make);
    bool f;
    wchar_t p[MAX_PATH];
    for (int i = 0; i < kFsThumbs; i++) {
        Path(p, i);
        FsThumbGet(&t, p, &f);
        FsThumbWork(&t);
    }
    s_freed = 0;
    FsThumbFree(&t);
    Check(s_freed == kFsThumbs, "free: all the pictures freed");
}

static void TestLongPath()   // a path that does not fit a slot: no slot taken
{
    FsThumbs t;
    FsThumbInit(&t, Make);
    wchar_t p[MAX_PATH + 2];
    for (int i = 0; i < MAX_PATH; i++)
        p[i] = L'a';
    p[MAX_PATH] = 0;
    bool f = true;
    Check(!FsThumbGet(&t, p, &f) && !f && !FsThumbWork(&t), "long path: nothing wanted, nothing made");
    FsThumbFree(&t);
}

static FsThumbs* s_taker;   // the maker asks for a new picture while one is made: its slot not taken

static int MakeTaking(const wchar_t* path, int w, int h, Pic* out)
{
    bool f;
    wchar_t p[MAX_PATH];
    for (int i = 0; i < kFsThumbs; i++) {   // (as many as there are slots: the one being made becomes the oldest)
        _snwprintf(p, MAX_PATH, L"\\a much longer name of a new picture %03d.jpg", i);
        FsThumbGet(s_taker, p, &f);
    }
    return Make(path, w, h, out);
}

static void TestWorkingKept()
{
    FsThumbs t;
    FsThumbInit(&t, MakeTaking);
    s_taker = &t;
    bool f;
    wchar_t p[MAX_PATH];
    for (int i = 0; i < kFsThumbs; i++) {   // all slots taken, made
        Path(p, i);
        FsThumbGet(&t, p, &f);
    }
    t.make = Make;
    while (FsThumbWork(&t)) {
    }
    t.make = MakeTaking;
    for (int i = 0; i < kFsThumbs; i++) {   // all asked again but slot 1's: it is the oldest
        Path(p, i);
        if (i != 1)
            FsThumbGet(&t, p, &f);
    }
    FsThumbGet(&t, L"\\x.jpg", &f);   // into slot 1 (the oldest) - made while another is asked for
    FsThumbWork(&t);
    const Pic* x = FsThumbGet(&t, L"\\x.jpg", &f);
    Check(x && x->px[0] == 6, "working: the slot being made kept its own path, the new one went elsewhere");
    s_taker = NULL;
    FsThumbFree(&t);
}

int main()
{
    TestFreeAll();
    TestLongPath();
    TestWorkingKept();
    TestBasic();
    TestOrder();
    TestReuse();
    TestDuring();
    TestTaken();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
