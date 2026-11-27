// fsops.cpp - VestaFiles: the operations on files (fsops.h).
#include <string.h>
#include <wchar.h>
#include <stdio.h>
#include "fsops.h"

enum { kPiece = 64 * 1024 };   // a copy's piece: the cancel and the progress between them

// ---------------------------------------------------------------- names

bool FsNameOk(const wchar_t* name)
{
    int n = (int)wcslen(name);
    if (!n || n >= kFsPath || !wcscmp(name, L".") || !wcscmp(name, L"..") || wcspbrk(name, L"\\/:*?\"<>|"))
        return false;
    return name[n - 1] != L'.' && name[n - 1] != L' ';
}

static bool Exists(const wchar_t* path)
{
    return GetFileAttributes(path) != 0xFFFFFFFF;
}

bool FsFreeName(const wchar_t* dir, const wchar_t* name, wchar_t* out)
{
    int e = FsExt(name), stem = e < 0 ? (int)wcslen(name) : e;
    for (int k = 2; k < 1000; k++) {
        wchar_t path[kFsPath];
        int n = _snwprintf(out, kFsPath, L"%.*s (%d)%s", stem, name, k, e < 0 ? L"" : name + e);
        if (n < 0 || n >= kFsPath || !FsJoin(dir, out, path))
            return false;
        if (!Exists(path))
            return true;
    }
    return false;
}

bool FsInside(const wchar_t* path, const wchar_t* dir)
{
    int n = (int)wcslen(dir);
    return !_wcsnicmp(path, dir, n) && (!path[n] || path[n] == L'\\');
}

// ---------------------------------------------------------------- walking

static const wchar_t* LastName(const wchar_t* path)
{
    const wchar_t* s = wcsrchr(path, L'\\');
    return s ? s + 1 : path;
}

static bool IsDir(DWORD attr)
{
    return attr != 0xFFFFFFFF && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

static void Fail(FsOp* op, const wchar_t* path)
{
    if (!op->errors) {
        wcsncpy(op->err, path, kFsPath - 1);
        op->err[kFsPath - 1] = 0;
    }
    op->errors++;
}

struct Tally { u64 bytes; int files, dirs; };

// Each child of dir (not . and ..): fn(op, its path, its find data, arg); stops when fn says false or on cancel.
typedef bool (*Each)(FsOp* op, const wchar_t* path, const WIN32_FIND_DATA* fd, void* arg);
static bool Child(FsOp* op, const wchar_t* dir, const WIN32_FIND_DATA* fd, Each fn, void* arg)   // false - stop
{
    wchar_t path[kFsPath];
    if (!wcscmp(fd->cFileName, L".") || !wcscmp(fd->cFileName, L".."))
        return true;
    if (!FsJoin(dir, fd->cFileName, path)) {
        Fail(op, dir);
        return true;
    }
    return fn(op, path, fd, arg) && !op->cancel;
}

static bool Children(FsOp* op, const wchar_t* dir, Each fn, void* arg)
{
    wchar_t mask[kFsPath];
    WIN32_FIND_DATA fd;
    HANDLE h = FsJoin(dir, L"*", mask) ? FindFirstFile(mask, &fd) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE)
        return true;
    bool go;
    do
        go = Child(op, dir, &fd, fn, arg);
    while (go && FindNextFile(h, &fd));
    FindClose(h);
    return go;
}

static bool TallyOne(FsOp* op, const wchar_t* path, const WIN32_FIND_DATA* fd, void* arg)
{
    Tally* t = (Tally*)arg;
    if (fd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        t->dirs++;
        return Children(op, path, TallyOne, t);
    }
    t->files++;
    t->bytes += ((u64)fd->nFileSizeHigh << 32) | fd->nFileSizeLow;
    return true;
}

static void TallyPath(FsOp* op, const wchar_t* path, Tally* t)   // a file or a whole folder
{
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(path, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    FindClose(h);
    fd.dwFileAttributes = GetFileAttributes(path);   // (a folder's own find data is not every system's)
    if (IsDir(fd.dwFileAttributes))
        Children(op, path, TallyOne, t);   // (the folders inside it counted, not itself)
    else
        TallyOne(op, path, &fd, t);
}

static void Done(FsOp* op, const Tally& t)
{
    op->doneN += t.files;
    op->doneB += t.bytes;
}

// ---------------------------------------------------------------- copy, move, delete

static bool DeleteItem(FsOp* op, const wchar_t* path, const WIN32_FIND_DATA* fd, void*);

static bool DeletePath(FsOp* op, const wchar_t* path)
{
    WIN32_FIND_DATA fd;
    memset(&fd, 0, sizeof(fd));
    fd.dwFileAttributes = GetFileAttributes(path);
    if (fd.dwFileAttributes == 0xFFFFFFFF) {
        Fail(op, path);
        return true;
    }
    return DeleteItem(op, path, &fd, NULL);
}

static bool DeleteItem(FsOp* op, const wchar_t* path, const WIN32_FIND_DATA* fd, void*)
{
    wcsncpy(op->cur, LastName(path), kFsPath - 1);
    SetFileAttributes(path, FILE_ATTRIBUTE_NORMAL);   // (a read-only one too)
    if (IsDir(fd->dwFileAttributes)) {
        if (!Children(op, path, DeleteItem, NULL))
            return false;
        if (!RemoveDirectory(path))
            Fail(op, path);
        return true;
    }
    if (!DeleteFile(path))
        Fail(op, path);
    op->doneN++;
    op->doneB += ((u64)fd->nFileSizeHigh << 32) | fd->nFileSizeLow;
    return true;
}

static bool Pump(FsOp* op, HANDLE in, HANDLE out)   // the bytes, piece by piece: false - failed (not the cancel)
{
    static char buf[kPiece];   // (one operation at a time: the screen's one thread)
    DWORD got = 0, put;
    bool ok = true;
    while (ok && !op->cancel && ReadFile(in, buf, kPiece, &got, NULL) && got) {
        ok = WriteFile(out, buf, got, &put, NULL) && put == got;
        op->doneB += got;
    }
    return ok;
}

// The file's bytes into dst (made anew), its time and attributes; false - failed or cancelled (dst removed).
static bool CopyBytes(FsOp* op, const wchar_t* src, const wchar_t* dst)
{
    HANDLE in = CreateFile(src, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (in == INVALID_HANDLE_VALUE)
        return false;
    SetFileAttributes(dst, FILE_ATTRIBUTE_NORMAL);
    HANDLE out = CreateFile(dst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok = out != INVALID_HANDLE_VALUE && Pump(op, in, out) && !op->cancel;
    FILETIME c, a, w;
    if (ok && GetFileTime(in, &c, &a, &w))
        SetFileTime(out, &c, &a, &w);
    CloseHandle(in);
    if (out != INVALID_HANDLE_VALUE)
        CloseHandle(out);
    if (!ok)
        DeleteFile(dst);
    else
        SetFileAttributes(dst, GetFileAttributes(src));
    return ok;
}

// The target has the name: what to do (asked, or the "for all" answer); FSC_BOTH puts a free name into target.
static int Resolve(FsOp* op, const wchar_t* dir, wchar_t* target)
{
    int r = op->policy;
    if (r < 0) {
        bool all = false;
        r = op->ask ? op->ask(op, target, &all) : FSC_SKIP;
        if (all)
            op->policy = r;
    }
    wchar_t name[kFsPath];
    if (r == FSC_BOTH && !(FsFreeName(dir, LastName(target), name) && FsJoin(dir, name, target)))
        r = FSC_SKIP;
    if (r == FSC_CANCEL)
        op->cancel = true;
    return r;
}

static bool PutItem(FsOp* op, const wchar_t* src, const WIN32_FIND_DATA* fd, void* destDir);

static bool PutDir(FsOp* op, const wchar_t* src, const wchar_t* target)   // a folder's contents into target
{
    if (!IsDir(GetFileAttributes(target)) && !CreateDirectory(target, NULL)) {
        Fail(op, target);
        return true;
    }
    if (!Children(op, src, PutItem, (void*)target))
        return false;
    if (op->kind == FSO_MOVE)
        RemoveDirectory(src);   // (left when something was skipped)
    return true;
}

enum { PUT_GO, PUT_SKIP, PUT_STOP };

// Where the file goes (target, changed for a numbered copy): its own folder - a numbered copy; a name there - asked.
static int PutWhere(FsOp* op, const wchar_t* src, const wchar_t* dir, wchar_t* target)
{
    wchar_t name[kFsPath];
    if (!_wcsicmp(src, target))
        return op->kind != FSO_MOVE && FsFreeName(dir, LastName(src), name) && FsJoin(dir, name, target) ? PUT_GO
                                                                                                        : PUT_SKIP;
    if (!Exists(target))
        return PUT_GO;
    int r = Resolve(op, dir, target);
    if (r == FSC_REPLACE) {
        SetFileAttributes(target, FILE_ATTRIBUTE_NORMAL);
        DeleteFile(target);
    }
    return r == FSC_CANCEL ? PUT_STOP : r == FSC_SKIP ? PUT_SKIP : PUT_GO;
}

static bool Transfer(FsOp* op, const wchar_t* src, const wchar_t* target, u64 size)   // false - failed
{
    if (op->kind == FSO_MOVE && MoveFile(src, target)) {
        op->doneB += size;
        return true;
    }
    return CopyBytes(op, src, target) &&
           (op->kind != FSO_MOVE || (SetFileAttributes(src, FILE_ATTRIBUTE_NORMAL) && DeleteFile(src)));
}

static bool PutFile(FsOp* op, const wchar_t* src, const WIN32_FIND_DATA* fd, const wchar_t* dir, wchar_t* target)
{
    u64 size = ((u64)fd->nFileSizeHigh << 32) | fd->nFileSizeLow, before = op->doneB;
    int where = PutWhere(op, src, dir, target);
    if (where == PUT_STOP)
        return false;
    bool failed = where == PUT_GO && !Transfer(op, src, target, size) && !op->cancel;
    if (failed)
        Fail(op, src);
    if (where == PUT_SKIP || failed)
        op->doneB = before + size;   // (the bar goes on over a skipped or failed one)
    op->doneN += !op->cancel;
    return !op->cancel;
}

static bool PutItem(FsOp* op, const wchar_t* src, const WIN32_FIND_DATA* fd, void* destDir)
{
    const wchar_t* dir = (const wchar_t*)destDir;
    wchar_t target[kFsPath];
    wcsncpy(op->cur, LastName(src), kFsPath - 1);
    if (!FsJoin(dir, LastName(src), target)) {
        Fail(op, src);
        return true;
    }
    if (!IsDir(fd->dwFileAttributes))
        return PutFile(op, src, fd, dir, target);
    if (FsInside(dir, src)) {   // a folder into itself
        Fail(op, src);
        return true;
    }
    if (op->kind == FSO_MOVE && !Exists(target) && MoveFile(src, target)) {   // the whole folder at once
        Tally t = { 0, 0, 0 };
        TallyPath(op, target, &t);
        Done(op, t);
        return true;
    }
    return PutDir(op, src, target);
}

// ---------------------------------------------------------------- the operation

void FsOpInit(FsOp* op, int kind, const wchar_t* srcs, const wchar_t* dest)
{
    memset(op, 0, sizeof(*op));
    op->kind = kind;
    op->srcs = srcs;
    wcsncpy(op->dest, dest, kFsPath - 1);
    op->policy = -1;
}

static bool Act(FsOp* op, const wchar_t* src)   // one source: false - stop
{
    if (op->kind == FSO_DELETE)
        return DeletePath(op, src);
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(src, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        Fail(op, src);
        return true;
    }
    FindClose(h);
    fd.dwFileAttributes = GetFileAttributes(src);
    return PutItem(op, src, &fd, op->dest);
}

int FsOpRun(FsOp* op)
{
    Tally all = { 0, 0, 0 };
    for (const wchar_t* s = op->srcs; *s && !op->cancel; s += wcslen(s) + 1)
        TallyPath(op, s, &all);
    op->totalB = all.bytes;
    op->totalN = all.files;
    op->dirs = all.dirs;
    if (op->kind != FSO_SIZE)
        for (const wchar_t* s = op->srcs; *s && !op->cancel; s += wcslen(s) + 1)
            if (!Act(op, s))
                break;
    return op->cancel ? FSR_CANCELLED : op->errors ? FSR_ERRORS : FSR_DONE;
}
