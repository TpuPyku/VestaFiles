// VestaFiles' folder reading (fsread.h) on the PC: a made folder with a hidden file and a subfolder.
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "fsread.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Make(const wchar_t* path, int bytes, DWORD attr)
{
    HANDLE f = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    char b[64] = { 0 };
    DWORD put;
    WriteFile(f, b, bytes, &put, NULL);
    CloseHandle(f);
    SetFileAttributes(path, attr);
}

static int Find(const FsList* l, const wchar_t* name)
{
    for (int i = 0; i < l->n; i++)
        if (!wcscmp(FsName(l, i), name))
            return i;
    return -1;
}

int main()
{
    const wchar_t* d = L"obj\\fsread";
    CreateDirectory(d, NULL);
    CreateDirectory(L"obj\\fsread\\sub", NULL);
    Make(L"obj\\fsread\\a.txt", 10, FILE_ATTRIBUTE_NORMAL);
    Make(L"obj\\fsread\\h.dat", 20, FILE_ATTRIBUTE_HIDDEN);
    CreateDirectory(L"obj\\fsread\\empty", NULL);
    FsList l;
    FsListInit(&l);
    bool cut = true;
    Check(FsRead(&l, d, false, &cut) == 3 && !cut, "read: the hidden left out");
    int a = Find(&l, L"a.txt"), s = Find(&l, L"sub");
    Check(a >= 0 && l.e[a].size == 10 && !FsIsDir(&l, a) && l.e[a].time, "read: a file, its size and time");
    Check(s >= 0 && FsIsDir(&l, s), "read: a folder");
    Check(Find(&l, L".") < 0 && Find(&l, L"..") < 0, "read: no . and ..");
    Check(FsRead(&l, d, true, &cut) == 4 && Find(&l, L"h.dat") >= 0, "read: the hidden too");
    Check(FsRead(&l, L"obj\\fsread\\empty", false, &cut) == 0, "read: an empty folder");
    Check(FsRead(&l, L"obj\\nothere", false, &cut) == -1 && l.n == 0, "read: no folder");
    SetFileAttributes(L"obj\\fsread\\h.dat", FILE_ATTRIBUTE_NORMAL);

    u64 fr = 0, tot = 0;
    Check(FsFree(L"obj", &fr, &tot) && tot > 0 && fr <= tot, "free: the volume's space");
    FsVol v[8];
    int n = FsVolumes(v, 8);
    Check(n >= 1 && v[0].path[1] == L':' && v[0].totalB > 0, "volumes: the PC's drives");
    Check(FsVolumes(v, 1) == 1, "volumes: cap");
    FsListFree(&l);

    unsigned long size = 99;
    bool cutf = true;
    char* b = FsReadFile(L"obj\\fsread\\a.txt", 100, &size, &cutf);
    Check(b && size == 10 && !cutf, "a file: all its bytes");
    free(b);
    b = FsReadFile(L"obj\\fsread\\a.txt", 4, &size, &cutf);
    Check(b && size == 4 && cutf, "longer than max: its start, cut");
    free(b);
    b = FsReadFile(L"obj\\fsread\\a.txt", 10, &size, &cutf);
    Check(b && size == 10 && !cutf, "exactly max: all of it");
    free(b);
    Check(!FsReadFile(L"obj\\nothere.txt", 100, &size, &cutf), "no file: NULL");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
