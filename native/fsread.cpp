// fsread.cpp - VestaFiles: a folder's entries and the volumes from the file system (fsread.h).
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "fsread.h"

static u64 Join64(DWORD hi, DWORD lo)
{
    return ((u64)hi << 32) | lo;
}

static bool Listed(const WIN32_FIND_DATA* fd, bool hidden)   // not "." / "..", not hidden unless asked
{
    if (!wcscmp(fd->cFileName, L".") || !wcscmp(fd->cFileName, L".."))
        return false;
    return hidden || !(fd->dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM));
}

int FsRead(FsList* l, const wchar_t* dir, bool hidden, bool* cut)
{
    FsListClear(l);
    *cut = false;
    wchar_t mask[kFsPath];
    if (!FsJoin(dir, L"*", mask))
        return -1;
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(mask, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_NO_MORE_FILES || GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
    do {
        if (!Listed(&fd, hidden))
            continue;
        if (!FsListAdd(l, fd.cFileName, fd.dwFileAttributes, Join64(fd.nFileSizeHigh, fd.nFileSizeLow),
                       Join64(fd.ftLastWriteTime.dwHighDateTime, fd.ftLastWriteTime.dwLowDateTime))) {
            *cut = true;
            break;
        }
    } while (FindNextFile(h, &fd));
    FindClose(h);
    return l->n;
}

bool FsFree(const wchar_t* path, u64* freeB, u64* totalB)
{
    ULARGE_INTEGER fr, tot, all;
    if (!GetDiskFreeSpaceEx(path, &fr, &tot, &all))
        return false;
    *freeB = fr.QuadPart;
    *totalB = tot.QuadPart;
    return true;
}

static void AddVol(FsVol* v, int* n, const wchar_t* path, const wchar_t* name)
{
    FsVol* o = &v[(*n)++];
    wcsncpy(o->path, path, 15);
    o->path[15] = 0;
    o->kind = FsVolKind(name);
    if (!FsFree(path, &o->freeB, &o->totalB))
        o->freeB = o->totalB = 0;
}

char* FsReadFile(const wchar_t* path, unsigned long max, unsigned long* size, bool* cut)
{
    HANDLE h = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    DWORD all = GetFileSize(h, NULL), n = all < max ? all : max, got = 0;
    char* b = (char*)malloc(n + 1);
    if (b && (!ReadFile(h, b, n, &got, NULL) || got != n)) {
        free(b);
        b = NULL;
    }
    CloseHandle(h);
    *size = n;
    *cut = all > max;
    return b;
}

#ifdef UNDER_CE
int FsVolumes(FsVol* v, int cap)   // the mount points at the root
{
    int n = 0;
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(L"\\*", &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do {
        wchar_t path[16];
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_TEMPORARY) || wcslen(fd.cFileName) > 13)   // (a mount point)
            continue;
        path[0] = L'\\';
        wcscpy(path + 1, fd.cFileName);
        AddVol(v, &n, path, fd.cFileName);
    } while (n < cap && FindNextFile(h, &fd));
    FindClose(h);
    return n;
}
#else
int FsVolumes(FsVol* v, int cap)   // the PC's fixed drives, C: on
{
    int n = 0;
    DWORD drives = GetLogicalDrives();
    for (int d = 2; d < 26 && n < cap; d++) {
        wchar_t path[4] = { (wchar_t)(L'A' + d), L':', L'\\', 0 }, name[3] = { path[0], L':', 0 };
        if ((drives >> d & 1) && GetDriveType(path) == DRIVE_FIXED)
            AddVol(v, &n, path, name);
    }
    return n;
}
#endif
