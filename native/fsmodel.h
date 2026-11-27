// fsmodel.h - VestaFiles: what a panel holds, without the screen (test_fsmodel). The paths are CE's ("\SDMemory\a",
// the root "\"); the PC build's are a drive's ("C:\a", the root "C:\"). One panel's entries: a folder's files and
// folders (".." is not one: the screen shows it), their names in one pool (the unit's memory is tight).
#ifndef FSMODEL_H
#define FSMODEL_H

#include <windows.h>

typedef unsigned __int64 u64;

enum { kFsPath = MAX_PATH, kFsMaxEntries = 8000 };

// ---- paths
bool FsJoin(const wchar_t* dir, const wchar_t* name, wchar_t* out);   // dir\name; false - longer than kFsPath
// The folder above `path` into out, the name it had there into child (the cursor goes to it); false at the root.
bool FsUp(const wchar_t* path, wchar_t* out, wchar_t* child);
bool FsIsRoot(const wchar_t* path);
int  FsExt(const wchar_t* name);   // the extension's dot (its index); -1 none ("a", ".profile")

// A file's kind by its extension: its icon, what opens it.
enum { FST_FILE, FST_MUSIC, FST_IMAGE, FST_VIDEO, FST_TEXT, FST_ARCHIVE, FST_EXE };
int  FsTypeOf(const wchar_t* name);

// What may be changed at a path (PROJECT.md "VestaFiles": the user 2026-11-27 - warn): FREE - the removable cards
// (\SDMemory..., \USBDevice...); WARN - the unit's own memory and the root (a red confirmation first); RO - \Windows
// (the ROM), the root itself and a volume's own folder (\SDMMC: its mount point).
enum { FSG_FREE, FSG_WARN, FSG_RO };
int FsGuard(const wchar_t* path);

// ---- a folder's entries
struct FsEntry {
    int   name;   // in the pool
    DWORD attr;
    u64   size;
    u64   time;   // FILETIME as one number
    bool  sel;
};
struct FsList {
    FsEntry* e;
    int      n, cap;
    wchar_t* pool;
    int      used, poolCap;
};
void FsListInit(FsList* l);
void FsListFree(FsList* l);
void FsListClear(FsList* l);                 // empty, the memory kept
bool FsListAdd(FsList* l, const wchar_t* name, DWORD attr, u64 size, u64 time);   // false: no memory / too many
const wchar_t* FsName(const FsList* l, int i);
bool FsIsDir(const FsList* l, int i);

enum { FSS_NAME, FSS_EXT, FSS_SIZE, FSS_TIME, FSS_COUNT };
void FsListSort(FsList* l, int by, bool desc);   // the folders first (by name, or time), then the files

// The name as shown: without its extension when hideExt (folders always whole).
void FsShown(const wchar_t* name, bool isDir, bool hideExt, wchar_t* out, int cap);
void FsSizeText(u64 size, wchar_t* out, int cap);   // "512 Б", "1,5 КБ", "12 МБ", "1,2 ГБ"

// ---- the volumes: their kind by the mount point's name (the unit's, VestaHome's volume map in CLAUDE.md)
enum { FSV_SD, FSV_USB, FSV_FLASH };
int FsVolKind(const wchar_t* name);    // "SDMemory" -> FSV_SD
// Its name for people: "SD-карта", "USB-диск", "Встроенная карта" (SDMMC), "Память" (StorageFlash); the others as
// they are (ResidentFlash, a PC's drive)
void FsVolLabel(const wchar_t* name, wchar_t* out, int cap);

// ---- the choice (the user 2026-11-27): a long press puts a tick and starts choosing; then a tap ticks or unticks;
// the last tick gone - choosing ends. Not choosing, a tap opens.
struct FsPick {
    bool on;   // choosing
    int  n;    // ticked
};
enum { FSP_OPEN, FSP_TOGGLED };
void FsPickLong(FsList* l, FsPick* p, int i);
int  FsPickTap(FsList* l, FsPick* p, int i);
void FsPickAll(FsList* l, FsPick* p);    // all ticked (an empty folder: nothing, not choosing)
void FsPickNone(FsList* l, FsPick* p);   // none, choosing ends

#endif
