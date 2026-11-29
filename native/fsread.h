// fsread.h - VestaFiles: a folder's entries and the volumes from the file system (test_fsread on a PC folder).
#ifndef FSREAD_H
#define FSREAD_H

#include "fsmodel.h"

// The folder's files and folders into l (cleared first), not sorted; the hidden and system ones only with hidden.
// Their count; -1 - the folder cannot be read (l empty). Full (kFsMaxEntries, no memory): the rest left out, *cut.
int FsRead(FsList* l, const wchar_t* dir, bool hidden, bool* cut);

struct FsVol {
    wchar_t path[16];   // "\SDMemory", the PC's "C:\"
    int     kind;       // FSV_*
    u64     freeB, totalB;
};
// The volumes there are: the unit's mount points at the root (\SDMemory, \USBDevice, \ResidentFlash, \SDMMC,
// \StorageFlash...), the PC's drives. Their count (cap at most).
int FsVolumes(FsVol* v, int cap);
bool FsFree(const wchar_t* path, u64* freeB, u64* totalB);   // the volume's space at a path

// A file's bytes, max at most (malloc'd, one byte more for a 0; the caller frees): *size read, *cut - the file is
// longer. NULL: it cannot be read (or no memory).
char* FsReadFile(const wchar_t* path, unsigned long max, unsigned long* size, bool* cut);

#endif
