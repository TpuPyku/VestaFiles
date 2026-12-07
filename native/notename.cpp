// notename.cpp - VestaNote's "Сохранить как" without the screen (notename.h).
#include <string.h>
#include <wchar.h>
#include "notename.h"
#include "fsops.h"

const wchar_t kNoteNewName[] = L"Новый файл.txt";

bool NoteFileName(const wchar_t* typed, wchar_t* out)
{
    if (!FsNameOk(typed))
        return false;
    bool ext = FsExt(typed) >= 0;
    if (wcslen(typed) + (ext ? 0 : 4) >= kFsPath)
        return false;
    wcscpy(out, typed);
    if (!ext)
        wcscat(out, L".txt");
    return true;
}

int NoteStartVol(const FsVol* v, int n)
{
    for (int i = 0; i < n; i++)
        if (v[i].kind == FSV_SD)
            return i;
    wchar_t p[kFsPath];
    for (int i = 0; i < n; i++)
        if (FsJoin(v[i].path, L"x", p) && FsGuard(p) == FSG_FREE)
            return i;
    return -1;
}

void NoteDirUp(const wchar_t* dir, wchar_t* out)
{
    wchar_t child[kFsPath];
    if (!FsUp(dir, out, child) || !wcscmp(out, L"\\"))
        out[0] = 0;
}
