// fsmodel.cpp - VestaFiles: a panel's model (fsmodel.h).
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdio.h>
#include "fsmodel.h"

// ---------------------------------------------------------------- paths

bool FsIsRoot(const wchar_t* path)
{
    return !wcscmp(path, L"\\") || (path[0] && path[1] == L':' && path[2] == L'\\' && !path[3]);
}

bool FsJoin(const wchar_t* dir, const wchar_t* name, wchar_t* out)
{
    int nd = (int)wcslen(dir), nn = (int)wcslen(name);
    bool slash = nd && dir[nd - 1] == L'\\';
    if (nd + !slash + nn >= kFsPath)
        return false;
    wcscpy(out, dir);
    if (!slash)
        out[nd++] = L'\\';
    wcscpy(out + nd, name);
    return true;
}

bool FsUp(const wchar_t* path, wchar_t* out, wchar_t* child)
{
    if (FsIsRoot(path))
        return false;
    const wchar_t* s = wcsrchr(path, L'\\');
    if (!s)
        return false;
    wcscpy(child, s + 1);
    int n = (int)(s - path);
    bool drive = n == 2 && path[1] == L':';
    if (!n || drive)   // the root keeps its slash
        n++;
    wcsncpy(out, path, n);
    out[n] = 0;
    return true;
}

int FsExt(const wchar_t* name)
{
    const wchar_t* d = wcsrchr(name, L'.');
    return !d || d == name || !d[1] ? -1 : (int)(d - name);
}

int FsTypeOf(const wchar_t* name)
{
    struct Kind { int type; const wchar_t* exts; };   // ",ext," lists
    static const Kind kinds[] = {
        { FST_MUSIC, L",mp3,flac,ogg,wav,wma,m4a,aac,ape,opus," },
        { FST_IMAGE, L",jpg,jpeg,png,bmp,gif," },
        { FST_VIDEO, L",mp4,avi,mkv,mov,wmv,3gp,mpg,mpeg,flv,ts,m4v," },
        { FST_TEXT, L",txt,ini,cfg,log,md,csv,xml,json,nmea,inf,reg,bat," },
        { FST_ARCHIVE, L",zip,rar,7z,cab,gz,tar," },
        { FST_EXE, L",exe," } };
    int e = FsExt(name);
    if (e < 0)
        return FST_FILE;
    wchar_t key[10];   // (a longer extension cut here is longer than any listed one: matches none)
    _snwprintf(key, 10, L",%s,", name + e + 1);
    key[9] = 0;
    _wcslwr(key);
    for (int i = 0; i < (int)(sizeof(kinds) / sizeof(kinds[0])); i++)
        if (wcsstr(kinds[i].exts, key))
            return kinds[i].type;
    return FST_FILE;
}

// The first folder of the path (after the root) and the rest: "\SDMemory\a" -> "SDMemory", the rest "\a"
static int FsTop(const wchar_t* path, const wchar_t** rest)
{
    const wchar_t* p = path[0] && path[1] == L':' ? path + 2 : path;
    if (*p == L'\\')
        p++;
    const wchar_t* e = wcschr(p, L'\\');
    *rest = e ? e : p + wcslen(p);
    return (int)(*rest - p);
}

static bool FsTopIs(const wchar_t* path, int n, const wchar_t* name, bool digits)   // the top folder's name
{
    const wchar_t* p = path[0] && path[1] == L':' ? path + 3 : path + 1;
    int k = (int)wcslen(name);
    if (n < k || _wcsnicmp(p, name, k))
        return false;
    for (int i = k; i < n; i++)
        if (!digits || p[i] < L'0' || p[i] > L'9')
            return false;
    return true;
}

// The user's disks (the user 2026-11-28: "\SDMMC \StorageFlash это пользовательские диски, зачем их блокировать"; the
// emulator's \StaticStore too): the cards, the built-in card and memory. \ResidentFlash is the system's (VestaHome, the
// navigation, the firmware's DLLs)
static bool FsUserDisk(const wchar_t* path, int n)
{
    return FsTopIs(path, n, L"SDMemory", true) || FsTopIs(path, n, L"USBDevice", true) ||
           FsTopIs(path, n, L"SDMMC", false) || FsTopIs(path, n, L"StorageFlash", false) ||
           FsTopIs(path, n, L"StaticStore", false);
}

int FsGuard(const wchar_t* path)
{
    const wchar_t* rest;
    int n = FsTop(path, &rest);
    if (!n)
        return FSG_FIXED;
    if (FsTopIs(path, n, L"Windows", false))
        return FSG_SYS;
    if (path[1] == L':')
        return FSG_FREE;
    bool user = FsUserDisk(path, n);
    if (!*rest && (user || FsTopIs(path, n, L"ResidentFlash", false)))   // a volume's own folder: its mount point
        return FSG_FIXED;
    return user ? FSG_FREE : FSG_WARN;
}

int FsMay(const wchar_t* path, bool locked)
{
    int g = FsGuard(path);
    return g == FSG_FREE ? FSA_YES : g == FSG_FIXED ? FSA_NO : locked ? FSA_NO : FSA_ASK;
}

// ---------------------------------------------------------------- entries

void FsListInit(FsList* l)
{
    memset(l, 0, sizeof(*l));
}

void FsListFree(FsList* l)
{
    free(l->e);
    free(l->pool);
    FsListInit(l);
}

void FsListClear(FsList* l)
{
    l->n = l->used = 0;
}

static bool Grow(void** p, int* cap, int need, int each, int first)
{
    if (need <= *cap)
        return true;
    int c = *cap ? *cap : first;
    while (c < need)
        c *= 2;
    void* q = realloc(*p, (size_t)c * each);
    if (!q)
        return false;
    *p = q;
    *cap = c;
    return true;
}

bool FsListAdd(FsList* l, const wchar_t* name, DWORD attr, u64 size, u64 time)
{
    int len = (int)wcslen(name) + 1;
    if (l->n >= kFsMaxEntries || !Grow((void**)&l->e, &l->cap, l->n + 1, sizeof(FsEntry), 64) ||
        !Grow((void**)&l->pool, &l->poolCap, l->used + len, sizeof(wchar_t), 2048))
        return false;
    FsEntry* e = &l->e[l->n++];
    e->name = l->used;
    e->attr = attr;
    e->size = size;
    e->time = time;
    e->sel = false;
    wcscpy(l->pool + l->used, name);
    l->used += len;
    return true;
}

const wchar_t* FsName(const FsList* l, int i)
{
    return l->pool + l->e[i].name;
}

bool FsIsDir(const FsList* l, int i)
{
    return (l->e[i].attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static const wchar_t* s_sortPool;   // qsort's comparison has no context: one sort at a time (the window's thread)
static int s_sortBy, s_sortSign;

static int Cmp64(u64 a, u64 b)
{
    return a < b ? -1 : a > b;
}

static int ExtCmp(const wchar_t* a, const wchar_t* b)
{
    int ea = FsExt(a), eb = FsExt(b);
    return _wcsicmp(ea < 0 ? L"" : a + ea + 1, eb < 0 ? L"" : b + eb + 1);
}

static int KeyCmp(int by, const FsEntry* a, const FsEntry* b, const wchar_t* na, const wchar_t* nb)   // 0: a tie
{
    return by == FSS_SIZE ? Cmp64(a->size, b->size) : by == FSS_TIME ? Cmp64(a->time, b->time)
         : by == FSS_EXT ? ExtCmp(na, nb) : 0;
}

static int SortCmp(const void* pa, const void* pb)
{
    const FsEntry* a = (const FsEntry*)pa;
    const FsEntry* b = (const FsEntry*)pb;
    bool da = (a->attr & FILE_ATTRIBUTE_DIRECTORY) != 0, db = (b->attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (da != db)
        return da ? -1 : 1;
    const wchar_t* na = s_sortPool + a->name;
    const wchar_t* nb = s_sortPool + b->name;
    int c = KeyCmp(da && s_sortBy != FSS_TIME ? FSS_NAME : s_sortBy, a, b, na, nb);   // folders: by name or time
    if (c)
        return c * s_sortSign;
    c = _wcsicmp(na, nb);
    return s_sortBy == FSS_NAME ? c * s_sortSign : c;   // a tie (the folders by size, type): by name, A first
}

void FsListSort(FsList* l, int by, bool desc)
{
    s_sortPool = l->pool;
    s_sortBy = by;
    s_sortSign = desc ? -1 : 1;
    if (l->n > 1)
        qsort(l->e, l->n, sizeof(FsEntry), SortCmp);
}

// ---------------------------------------------------------------- text

void FsShown(const wchar_t* name, bool isDir, bool hideExt, wchar_t* out, int cap)
{
    int n = (int)wcslen(name), e = isDir || !hideExt ? -1 : FsExt(name);
    if (e >= 0)
        n = e;
    if (n > cap - 1)
        n = cap - 1;
    wcsncpy(out, name, n);
    out[n] = 0;
}

void FsSizeText(u64 size, wchar_t* out, int cap)
{
    static const wchar_t* units[5] = { L"Б", L"КБ", L"МБ", L"ГБ", L"ТБ" };
    int u = 0;
    u64 unit = 1;
    while (u < 4 && size >= unit * 1024) {
        unit *= 1024;
        u++;
    }
    u64 tenths = (size * 10 + unit / 2) / unit;
    if (u && tenths < 100 && tenths % 10)
        _snwprintf(out, cap, L"%d,%d %s", (int)(tenths / 10), (int)(tenths % 10), units[u]);
    else
        _snwprintf(out, cap, L"%d %s", (int)((size + unit / 2) / unit), units[u]);
    out[cap - 1] = 0;
}

// ---------------------------------------------------------------- volumes

static bool Named(const wchar_t* name, const wchar_t* base, const wchar_t** tail)   // base, then digits
{
    int k = (int)wcslen(base);
    if (_wcsnicmp(name, base, k))
        return false;
    *tail = name + k;
    for (const wchar_t* p = *tail; *p; p++)
        if (*p < L'0' || *p > L'9')
            return false;
    return true;
}

int FsVolKind(const wchar_t* name)
{
    const wchar_t* t;
    return Named(name, L"SDMemory", &t) ? FSV_SD : Named(name, L"USBDevice", &t) ? FSV_USB : FSV_FLASH;
}

void FsVolLabel(const wchar_t* name, wchar_t* out, int cap)
{
    const wchar_t* t = L"";
    const wchar_t* label = Named(name, L"SDMemory", &t) ? L"SD-карта" : Named(name, L"USBDevice", &t) ? L"USB-диск"
                         : !_wcsicmp(name, L"SDMMC") ? L"Встроенная карта" : !_wcsicmp(name, L"StorageFlash") ? L"Память"
                         : NULL;
    if (label)
        _snwprintf(out, cap, *t ? L"%s %s" : L"%s", label, t);
    else
        wcsncpy(out, name, cap);
    out[cap - 1] = 0;
}

// ---------------------------------------------------------------- the choice

static void Tick(FsList* l, FsPick* p, int i, bool on)
{
    if (l->e[i].sel != on)
        p->n += on ? 1 : -1;
    l->e[i].sel = on;
    p->on = p->n > 0;
}

void FsPickLong(FsList* l, FsPick* p, int i)
{
    Tick(l, p, i, true);
}

int FsPickTap(FsList* l, FsPick* p, int i)
{
    if (!p->on)
        return FSP_OPEN;
    Tick(l, p, i, !l->e[i].sel);
    return FSP_TOGGLED;
}

static void TickAll(FsList* l, FsPick* p, bool on)
{
    for (int i = 0; i < l->n; i++)
        Tick(l, p, i, on);
    p->on = p->n > 0;
}

void FsPickAll(FsList* l, FsPick* p)
{
    TickAll(l, p, true);
}

void FsPickNone(FsList* l, FsPick* p)
{
    TickAll(l, p, false);
}
