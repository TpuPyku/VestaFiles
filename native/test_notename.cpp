// test_notename.cpp - VestaNote's "Сохранить как" without the screen (notename.cpp) on the PC (test_notename.bat).
#include <windows.h>
#include <stdio.h>
#include "notename.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void TestName()
{
    wchar_t out[kFsPath];
    Check(NoteFileName(L"Список.md", out) && !wcscmp(out, L"Список.md"), "typed with its extension: as it is");
    Check(NoteFileName(L"Список", out) && !wcscmp(out, L"Список.txt"), "no extension: .txt");
    Check(NoteFileName(L"a.b.ini", out) && !wcscmp(out, L"a.b.ini"), "the last dot's extension kept");
    Check(!NoteFileName(L"", out) && !NoteFileName(L"a/b", out) && !NoteFileName(L"a:b.txt", out) &&
          !NoteFileName(L"a?", out) && !NoteFileName(L"имя.", out) && !NoteFileName(L"..", out), "not a name: false");
    wchar_t lng[kFsPath + 4];
    for (int i = 0; i < kFsPath - 4; i++)
        lng[i] = L'x';
    lng[kFsPath - 4] = 0;   // (kFsPath - 4 characters: with ".txt" kFsPath - does not fit)
    Check(!NoteFileName(lng, out), "too long with .txt: false");
    lng[kFsPath - 5] = 0;   // (with ".txt" kFsPath - 1: fits)
    Check(NoteFileName(lng, out) && wcslen(out) == kFsPath - 1, "the longest with .txt");
    lng[kFsPath - 5] = L'.';   // (with its extension: kFsPath - 1 as it is)
    lng[kFsPath - 4] = L'm';
    lng[kFsPath - 3] = L'd';
    lng[kFsPath - 2] = 0;
    Check(NoteFileName(lng, out) && wcslen(out) == kFsPath - 2, "its own extension: no .txt");
    lng[kFsPath - 2] = L'x';
    lng[kFsPath - 1] = 0;
    Check(NoteFileName(lng, out) && wcslen(out) == kFsPath - 1, "the longest with its own extension");
    Check(!wcscmp(kNoteNewName, L"Новый файл.txt"), "a new file's name");
}

static FsVol Vol(const wchar_t* path, int kind)
{
    FsVol v;
    memset(&v, 0, sizeof(v));
    wcscpy(v.path, path);
    v.kind = kind;
    return v;
}

static void TestStart()
{
    FsVol v[4] = { Vol(L"\\ResidentFlash", FSV_FLASH), Vol(L"\\SDMMC", FSV_FLASH), Vol(L"\\USBDevice", FSV_USB),
                   Vol(L"\\SDMemory", FSV_SD) };
    Check(NoteStartVol(v, 4) == 3, "the card first");
    Check(NoteStartVol(v + 3, 1) == 0, "the card the only one");
    Check(NoteStartVol(v, 3) == 1, "no card: the first written without asking (not \\ResidentFlash)");
    Check(NoteStartVol(v, 1) == -1 && NoteStartVol(v, 0) == -1, "none: -1 (the volumes' list)");
    FsVol pc[1] = { Vol(L"C:\\", FSV_FLASH) };
    Check(NoteStartVol(pc, 1) == 0, "a PC's drive");
}

static void TestUp()
{
    wchar_t out[kFsPath];
    NoteDirUp(L"\\SDMemory\\a\\b", out);
    Check(!wcscmp(out, L"\\SDMemory\\a"), "up a folder");
    NoteDirUp(L"\\SDMemory", out);
    Check(!out[0], "up from a volume: the volumes' list");
    NoteDirUp(L"C:\\a", out);
    Check(!wcscmp(out, L"C:\\"), "the PC: up to the drive");
    NoteDirUp(L"C:\\", out);
    Check(!out[0], "up from a drive: the volumes' list");
    NoteDirUp(L"", out);
    Check(!out[0], "the list: stays");
}

int main()
{
    TestName();
    TestStart();
    TestUp();
    printf("test_notename: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
