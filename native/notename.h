// notename.h - VestaNote's "Сохранить как" without the screen (test_notename): the typed name, the start folder, the
// folders' way up. Paths as fsmodel.h's; "" is the volumes' list.
#ifndef NOTENAME_H
#define NOTENAME_H

#include "fsmodel.h"
#include "fsread.h"

extern const wchar_t kNoteNewName[];   // a new file's name: "Новый файл.txt"

// The typed name as the file's (FsNameOk), ".txt" added when it has no extension; false - not a name or too long.
bool NoteFileName(const wchar_t* typed, wchar_t* out);
// The volume the dialog opens: the SD card, else the first written without asking (FsGuard FREE); -1 - none.
int  NoteStartVol(const FsVol* v, int n);
// The folder above dir; "" from a volume or a drive (the volumes' list).
void NoteDirUp(const wchar_t* dir, wchar_t* out);

#endif
