// vf_open.inc - part of files.cpp (included after vf_keys.inc): a tapped file opened (the user 2026-11-27). Music,
// video, photos, text go to VestaHome's own player / viewer / editor ("open" by WM_COPYDATA - VestaHome's
// OpenOutside, its answer: opened or not); a program starts after a question; anything else - said so.

static wchar_t s_run[kFsPath];   // the program asked about

static void RunAsked()
{
    PROCESS_INFORMATION pi;
#ifdef UNDER_CE
    BOOL ok = CreateProcess(s_run, NULL, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi);
#else
    STARTUPINFO si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    BOOL ok = CreateProcess(s_run, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
#endif
    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    Note(ok ? L"Программа запущена" : L"Программа не запустилась");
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
        Note(L"Такие файлы не открываются");
    } else {
        HWND vh = FindWindow(L"VestaHome_Wnd", NULL);
        if (!vh)
            Note(L"Открывает VestaHome, а он не запущен");
        else if (!VhapSend(vh, s_wnd, L"open\tpath=%s", path))
            Note(L"VestaHome такой файл не открывает");
    }
}
