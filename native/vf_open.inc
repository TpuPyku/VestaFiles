// vf_open.inc - part of files.cpp (included after vf_keys.inc): a tapped file opened (the user 2026-11-27). Text goes
// to VestaNote (beside VestaFiles: its editor, PLAN stage 4), without it - as music, video, photos to VestaHome's own
// player / viewer / editor ("open" by WM_COPYDATA - VestaHome's OpenOutside, its answer: opened or not); a program
// starts after a question; anything else - said so.

static wchar_t s_run[kFsPath];   // the program asked about

static bool Start(const wchar_t* exe, wchar_t* args)   // a program started (args: its command line, may be NULL)
{
    PROCESS_INFORMATION pi;
#ifdef UNDER_CE
    BOOL ok = CreateProcess(exe, args, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi);
#else
    STARTUPINFO si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    BOOL ok = CreateProcess(exe, args, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
#endif
    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    return ok != 0;
}

static void RunAsked()
{
    Note(Start(s_run, NULL) ? L"Программа запущена" : L"Программа не запустилась");
}

static bool OpenInNote(const wchar_t* path)   // a text in VestaNote, when it is beside VestaFiles
{
    wchar_t exe[MAX_PATH], args[kFsPath + 4];
#ifdef UNDER_CE
    _snwprintf(exe, MAX_PATH, L"%sVestaNote.exe", s_dir);
#else
    _snwprintf(exe, MAX_PATH, L"%sVestaNotePC.exe", s_dir);
#endif
    exe[MAX_PATH - 1] = 0;
    _snwprintf(args, kFsPath + 4, L"\"%s\"", path);
    args[kFsPath + 3] = 0;
    return GetFileAttributes(exe) != 0xFFFFFFFF && Start(exe, args);
}

static void OpenFile(const Panel* p, int i)
{
    const wchar_t* name = FsName(&p->l, i);
    wchar_t path[kFsPath];
    if (!FsJoin(p->dir, name, path)) {
        Note(L"Слишком длинный путь");
        return;
    }
    int t = FsTypeOf(name);
    if (t == FST_EXE) {
        wcscpy(s_run, path);
        Ask(L"Запустить программу?", name, false, RunAsked);
    } else if (t == FST_FILE || t == FST_ARCHIVE) {
        Note(L"Такой файл не поддерживается");
    } else if (t == FST_TEXT && OpenInNote(path)) {
        return;
    } else {
        HWND vh = FindWindow(L"VestaHome_Wnd", NULL);
        if (!vh)
            Note(L"Отсутствует программа для запуска");
        else if (!VhapSend(vh, s_wnd, L"open\tpath=%s", path))
            Note(L"Такой файл не поддерживается");
    }
}
