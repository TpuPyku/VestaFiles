// note_save.inc - part of note.cpp (included there before the taps): "Сохранить как" for a new file (the user
// 2026-12-07: "VestaNote не может сохранить новый файл, предлагать диалог сохранения, по возможности через vestafiles").
// The name with its extension on the shared keyboard (vkbd; no extension - .txt, notename.h), the folder from the
// volumes and folders as VestaFiles reads them (fsread.h, only folders), VestaFiles' protection (fsmodel.h FsMay: the
// unit's memory after a red question, the root and the volumes' own folders never), an existing file - asked to
// replace. A tap on a new file's title: its name.

enum { P_TEXT, P_NAME, P_SAVE };                 // the page shown
enum { CF_NONE, CF_GUARD, CF_REPLACE };          // the question over "Сохранить как"
enum { kSaNameY = 64, kSaDirY = 126, kSaListTop = 178, kSaRowH = 56, kConfY = 140, kConfH = 200 };

static int     s_page = P_TEXT, s_nameBack = P_TEXT;
static int     s_conf;
static bool    s_saClose;                        // saved - the window closes ("Сохранить изменения?" -> "Сохранить")
static wchar_t s_saDir[kFsPath], s_saTo[kFsPath];   // the folder shown ("" - the volumes), the file to write
static FsList  s_saList;                         // its folders first (sorted), s_saN of them
static int     s_saN, s_saScroll, s_saDown;
static FsVol   s_vols[12];
static int     s_nvols;

static const wchar_t* SaName()
{
    return s_name[0] ? s_name : kNoteNewName;
}

static int SaRows()
{
    return s_saDir[0] ? s_saN : s_nvols;
}

static void SaClamp()
{
    s_saScroll = Clamp0(s_saScroll, SaRows() * kSaRowH - (kH - kSaListTop));
}

static void SaLoad(const wchar_t* dir)
{
    wcsncpy(s_saDir, dir, kFsPath - 1);
    s_saN = s_nvols = s_saScroll = 0;
    bool cut = false;
    if (!dir[0]) {
        s_nvols = FsVolumes(s_vols, 12);
        return;
    }
    if (FsRead(&s_saList, dir, false, &cut) < 0)
        Note(L"Папка не читается");
    FsListSort(&s_saList, FSS_NAME, false);   // (the folders first)
    while (s_saN < s_saList.n && FsIsDir(&s_saList, s_saN))
        s_saN++;
}

static void SaStartDir(wchar_t* out)   // the PC: the exe's folder; the unit: the card, else the first written freely
{
    out[0] = 0;
#ifndef UNDER_CE
    GetModuleFileName(NULL, out, kFsPath);
    wchar_t* s = wcsrchr(out, L'\\');
    if (s)
        s[s - out == 2 ? 1 : 0] = 0;   // ("C:\x.exe": the drive keeps its slash)
#else
    FsVol v[12];
    int i = NoteStartVol(v, FsVolumes(v, 12));
    if (i >= 0)
        wcscpy(out, v[i].path);
#endif
}

static void SaOpen(bool thenClose)
{
    s_saClose = thenClose;
    s_kbOn = s_menu = false;
    s_conf = CF_NONE;
    s_page = P_SAVE;
    wchar_t dir[kFsPath];
    if (s_saDir[0])
        wcscpy(dir, s_saDir);   // (the folder of the last time)
    else
        SaStartDir(dir);
    SaLoad(dir);
}

// ---- the name: its own page, VestaFiles' keyboard page

static void NameOpen()
{
    s_nameBack = s_page;
    s_page = P_NAME;
    s_kbOn = s_menu = false;
    VfKeysOpen(&s_kb, SaName());
}

static void NameDone()
{
    wchar_t out[kFsPath];
    if (!NoteFileName(s_kb.k.text, out)) {
        Note(L"Такое имя нельзя: пусто, точка в конце или знаки \\ / : * ? \" < > |");
        return;
    }
    wcscpy(s_name, out);
    s_page = s_nameBack;
}

static void DrawName(HDC dc)
{
    VfKeysDraw(dc, &s_kb, L"Имя файла (без расширения - .txt)", &s_t, s_fBold, s_fText, s_fSmall);
}

// ---- writing

static void SaWrite()   // the file there; then its name is the title, the next saves go there
{
    s_conf = CF_NONE;
    wchar_t old[MAX_PATH];
    wcscpy(old, s_path);
    wcscpy(s_path, s_saTo);
    if (!Save()) {
        wcscpy(s_path, old);
        return;
    }
    wcscpy(s_name, wcsrchr(s_path, L'\\') + 1);
    s_page = P_TEXT;
    if (s_saClose)
        DestroyWindow(s_wnd);
}

static void SaReplaceAsk()   // (after the red question too)
{
    DWORD a = GetFileAttributes(s_saTo);
    s_conf = CF_NONE;
    if (a == 0xFFFFFFFF)
        SaWrite();
    else if (a & FILE_ATTRIBUTE_DIRECTORY)
        Note(L"Там папка с таким именем");
    else
        s_conf = CF_REPLACE;
}

static void SaGo()
{
    int may = FSA_NO;
    if (!s_saDir[0])
        Note(L"Выберите диск и папку");
    else if (!FsJoin(s_saDir, SaName(), s_saTo))
        Note(L"Слишком длинный путь");
    else if ((may = FsMay(s_saTo, false)) == FSA_NO)
        Note(L"Сюда записывать нельзя");
    if (may == FSA_ASK)
        s_conf = CF_GUARD;   // the unit's memory: VestaFiles' red question
    else if (may == FSA_YES)
        SaReplaceAsk();
}

// ---- the page

static void SaRowText(int i, wchar_t* name, wchar_t* note)
{
    note[0] = 0;
    if (s_saDir[0]) {
        wcsncpy(name, FsName(&s_saList, i), kFsPath - 1);
        name[kFsPath - 1] = 0;
        return;
    }
    const wchar_t* p = s_vols[i].path;
    FsVolLabel(p + (p[0] == L'\\'), name, kFsPath);
    wcscpy(note, p);
}

static void DrawSaList(HDC dc)
{
    HRGN clip = CreateRectRgn(0, kSaListTop, kW, kH);
    SelectClipRgn(dc, clip);
    for (int i = s_saScroll / kSaRowH; i < SaRows(); i++) {
        int y = kSaListTop + i * kSaRowH - s_saScroll;
        if (y >= kH)
            break;
        wchar_t name[kFsPath], note[16];
        SaRowText(i, name, note);
        Round(dc, kPadX, y + 3, kW - kPadX, y + kSaRowH - 3, 12, s_t.panel);
        Round(dc, kPadX + 14, y + 17, kPadX + 34, y + kSaRowH - 17, 4, s_t.accent);   // (a folder's mark)
        Text(dc, kPadX + 48, y + 15, 560, name, s_fText, s_t.text);
        if (note[0])
            Text(dc, kW - 220, y + 18, 190, note, s_fSmall, s_t.muted);
    }
    if (!SaRows())
        TextMid(dc, 0, kSaListTop + 30, kW, s_saDir[0] ? L"Папок нет - можно сохранить сюда" : L"Дисков нет",
                s_fSmall, s_t.muted);
    SelectClipRgn(dc, NULL);
    DeleteObject(clip);
}

static void DrawSave(HDC dc)
{
    Fill(dc, 0, 0, kW, kTopH, s_t.panel);
    Text(dc, kPadX, 16, 400, L"Сохранить как", s_fBold, s_t.text);
    RECT r;
    BtnRect(B_KEYS, &r);
    Round(dc, r.left, r.top, r.right, r.bottom, 12, s_t.accent);
    TextMid(dc, r.left, r.top + 10, kBtnW, L"Сохранить", s_fSmall, s_t.ink);
    BtnRect(B_CLOSE, &r);
    Round(dc, r.left, r.top, r.right, r.bottom, 12, s_t.panel2);
    TextMid(dc, r.left, r.top + 10, kBtnW, L"Отмена", s_fSmall, s_t.text);
    Round(dc, kPadX, kSaNameY, kW - kPadX, kSaNameY + 54, 12, s_t.panel2);
    Text(dc, kPadX + 16, kSaNameY + 16, 90, L"Имя:", s_fSmall, s_t.muted);
    Text(dc, kPadX + 76, kSaNameY + 13, kW - 2 * kPadX - 92, SaName(), s_fText, s_t.text);
    wchar_t dir[kFsPath + 16];
    int n = (int)wcslen(s_saDir);   // (a long one: its end - the folder itself)
    _snwprintf(dir, kFsPath + 16, L"Папка: %s%s", n > 56 ? L"…" : L"", !n ? L"выберите диск" : s_saDir + (n > 56 ? n - 56 : 0));
    dir[kFsPath + 15] = 0;
    Text(dc, kPadX + 16, kSaDirY + 12, kW - 200, dir, s_fSmall, s_saDir[0] ? s_t.text : s_t.muted);
    Round(dc, kW - kPadX - kBtnW, kSaDirY, kW - kPadX, kSaDirY + 44, 12, s_saDir[0] ? s_t.panel2 : s_t.panel);
    TextMid(dc, kW - kPadX - kBtnW, kSaDirY + 12, kBtnW, L"Вверх", s_fSmall, s_saDir[0] ? s_t.text : s_t.off);
    DrawSaList(dc);
}

static void DrawConf(HDC dc)   // over the page: the unit's memory (red, VestaFiles') or replacing
{
    bool red = s_conf == CF_GUARD;
    Fill(dc, 0, 0, kW, kH, s_t.ink);
    Round(dc, 118, kConfY - 2, kW - 118, kConfY + kConfH + 2, 22, red ? s_t.stop : s_t.line);
    Round(dc, 120, kConfY, kW - 120, kConfY + kConfH, 20, s_t.panel);
    TextMid(dc, 120, kConfY + 24, kW - 240, red ? L"Изменение памяти ГУ" : L"Такой файл уже есть", s_fBold,
            red ? s_t.stop : s_t.text);
    TextMid(dc, 120, kConfY + 62, kW - 240, red ? L"Записать файл в системную память ГУ?" : L"Заменить его? Прежний останется как .bak",
            s_fSmall, s_t.text);
    static const wchar_t* kYes[2] = { L"Записать", L"Заменить" };
    Round(dc, 140, kConfY + 120, 390, kConfY + 180, 14, red ? s_t.stop : s_t.accent);
    TextMid(dc, 140, kConfY + 138, 250, kYes[!red], s_fSmall, s_t.ink);
    Round(dc, 410, kConfY + 120, 660, kConfY + 180, 14, s_t.panel2);
    TextMid(dc, 410, kConfY + 138, 250, L"Отмена", s_fSmall, s_t.text);
}

static void ConfTap(int x, int y)
{
    if (y < kConfY + 120 || y >= kConfY + 180 || x < 140 || x >= 660)
        return;
    bool yes = x < 400, red = s_conf == CF_GUARD;
    s_conf = CF_NONE;
    if (yes && red)
        SaReplaceAsk();
    else if (yes)
        SaWrite();
}

static void SaTap(int x, int y)
{
    RECT r;
    BtnRect(B_KEYS, &r);
    if (y < kTopH && x >= r.left && x < r.right) {
        SaGo();
    } else if (y < kTopH && x >= r.right) {
        s_page = P_TEXT;   // ("Отмена")
    } else if (y >= kSaNameY && y < kSaNameY + 54) {
        NameOpen();
    } else if (y >= kSaDirY && y < kSaDirY + 44 && x >= kW - kPadX - kBtnW && s_saDir[0]) {
        wchar_t up[kFsPath];
        NoteDirUp(s_saDir, up);
        SaLoad(up);
    } else if (y >= kSaListTop) {
        int i = (y - kSaListTop + s_saScroll) / kSaRowH;
        wchar_t to[kFsPath];
        if (i < SaRows() && (!s_saDir[0] || FsJoin(s_saDir, FsName(&s_saList, i), to)))
            SaLoad(s_saDir[0] ? to : s_vols[i].path);
    }
}
