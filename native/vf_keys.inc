// vf_keys.inc - part of files.cpp (included there, after vf_ops.inc): the keyboard for a name - "Имя" (rename) and
// "Папка" (a new folder). VestaCore vkeys holds the text and the cursor; here the keys are drawn (as VestaHome's: a
// PC's rows, then Shift, the language, the space, backspace) and the name checked (fsops.h FsNameOk).

enum { KEYS_RENAME, KEYS_NEWDIR };
enum { kKeyTop = 150, kKeyH = 66, kKeyW = 61, kFieldX = 20, kFieldY = 78, kFieldW = 760, kFieldH = 60 };
enum { KB_SHIFT = -2, KB_LANG = -3, KB_SPACE = -4, KB_BACK = -5, KB_OK = -6, KB_CANCEL = -7, KB_FIELD = -8 };

static VKeys   s_keys;
static int     s_keysFor;
static wchar_t s_keysOld[kFsPath];   // rename: the name before

static void OpenKeys(int what)
{
    const Panel* p = &s_p[s_act];
    s_keysFor = what;
    s_keysOld[0] = 0;
    for (int i = 0; what == KEYS_RENAME && i < p->l.n; i++)
        if (p->l.e[i].sel)
            wcsncpy(s_keysOld, FsName(&p->l, i), kFsPath - 1);
    VKeysOpen(&s_keys, what == KEYS_RENAME ? s_keysOld : L"", VKEYS_MAX - 1);
    s_dlg = DLG_KEYS;
}

static int KeyRowX(int row)   // the row's left (the rows centred)
{
    return (kW - VKeysRowLen(&s_keys, row) * kKeyW) / 2;
}

struct KbBtn { int id, x, w; const wchar_t* text; };   // the bottom row
static const KbBtn kBottom[] = { { KB_SHIFT, 0, 110, L"Shift" }, { KB_LANG, 110, 100, L"RU/EN" },
                                 { KB_SPACE, 210, 280, L"пробел" }, { KB_BACK, 490, 110, L"" },
                                 { KB_OK, 600, 200, L"Готово" } };

static void DrawKey(HDC dc, int x, int y, int w, const wchar_t* text, COLORREF fill, COLORREF ink)
{
    Round(dc, x + 3, y + 3, x + w - 3, y + kKeyH - 3, 12, fill);
    TextMid(dc, x + 3, y + (kKeyH - 19) / 2, w - 6, text, s_fName, ink);
}

static void DrawKeys(HDC dc)
{
    Fill(dc, 0, 0, kW, kH, s_t.ink);
    Text(dc, kFieldX, 22, 500, s_keysFor == KEYS_RENAME ? L"Новое имя" : L"Новая папка", s_fBold, s_t.text);
    DrawKey(dc, kW - 170, 6, 160, L"Отмена", s_t.panel2, s_t.text);   // (the field's row: 66 px down)
    Round(dc, kFieldX, kFieldY, kFieldX + kFieldW, kFieldY + kFieldH, 14, s_t.panel2);
    SelectObject(dc, s_fName);
    int cx = VKeysLayout(&s_keys, dc, kFieldW - 32);
    wchar_t shown[VKEYS_MAX];
    _snwprintf(shown, VKEYS_MAX, L"%.*s", s_keys.visN, s_keys.text + s_keys.view);
    shown[VKEYS_MAX - 1] = 0;
    Text(dc, kFieldX + 16, kFieldY + 19, kFieldW - 24, shown, s_fName, s_t.text);
    Fill(dc, kFieldX + 16 + cx, kFieldY + 14, kFieldX + 18 + cx, kFieldY + kFieldH - 14, s_t.accent);
    bool ok = FsNameOk(s_keys.text);
    for (int r = 0; r < VKEYS_ROWS; r++)
        for (int c = 0; c < VKeysRowLen(&s_keys, r); c++) {
            wchar_t ch[2] = { VKeysChar(&s_keys, r, c), 0 };
            DrawKey(dc, KeyRowX(r) + c * kKeyW, kKeyTop + r * kKeyH, kKeyW, ch, s_t.panel, s_t.text);
        }
    for (int b = 0; b < (int)(sizeof(kBottom) / sizeof(kBottom[0])); b++) {
        const KbBtn& k = kBottom[b];
        bool on = (k.id == KB_SHIFT && s_keys.shift) || (k.id == KB_OK && ok);
        DrawKey(dc, k.x, kKeyTop + 4 * kKeyH, k.w, k.id == KB_LANG ? (s_keys.en ? L"EN" : L"RU") : k.text,
                on ? s_t.accent : s_t.panel2, on ? s_t.ink : k.id == KB_OK ? s_t.off : s_t.text);
        if (k.id == KB_BACK)   // (the font has no "⌫")
            Icon_(IC_BACKSPACE, k.x + (k.w - 30) / 2, kKeyTop + 4 * kKeyH + 18, 30, s_t.text);
    }
}

static int KeyAt(int x, int y, wchar_t* ch)   // a character key (its character into ch): 0; KB_* the others
{
    if (y < kFieldY - 10)
        return x >= kW - 170 ? KB_CANCEL : 0;
    if (y < kKeyTop)
        return KB_FIELD;
    int r = (y - kKeyTop) / kKeyH;
    if (r >= VKEYS_ROWS) {
        for (int b = 0; b < (int)(sizeof(kBottom) / sizeof(kBottom[0])); b++)
            if (x >= kBottom[b].x && x < kBottom[b].x + kBottom[b].w)
                return kBottom[b].id;
        return 0;
    }
    int c = (x - KeyRowX(r)) / kKeyW;
    *ch = x >= KeyRowX(r) && c < VKeysRowLen(&s_keys, r) ? VKeysChar(&s_keys, r, c) : 0;
    return 0;
}

static void KeysApply();

static void KeysTap(int x, int y)
{
    wchar_t ch = 0;
    switch (KeyAt(x, y, &ch)) {
    case KB_CANCEL:
        s_dlg = DLG_NONE;
        return;
    case KB_FIELD:
        VKeysCursorAt(&s_keys, x - kFieldX - 16, kFieldW - 32);
        return;
    case KB_SHIFT:
        s_keys.shift = !s_keys.shift;
        return;
    case KB_LANG:
        s_keys.en = !s_keys.en;
        return;
    case KB_SPACE:
        VKeysType(&s_keys, L' ');
        return;
    case KB_BACK:
        VKeysBack(&s_keys);
        return;
    case KB_OK:
        KeysApply();
        return;
    }
    if (ch)
        VKeysType(&s_keys, ch);
}

static wchar_t s_keysTo[kFsPath];

static void KeysMade()   // (after the red question too)
{
    Panel* p = &s_p[s_act];
    wchar_t from[kFsPath];
    bool ok = s_keysFor == KEYS_RENAME ? FsJoin(p->dir, s_keysOld, from) && MoveFile(from, s_keysTo)
                                       : CreateDirectory(s_keysTo, NULL) != 0;
    s_dlg = DLG_NONE;
    Load(p);
    Load(&s_p[!s_act]);
    const wchar_t* name = wcsrchr(s_keysTo, L'\\') + 1;
    ScrollTo(p, name);
    Note(ok ? (s_keysFor == KEYS_RENAME ? L"Переименовано" : L"Папка создана") : L"Не получилось");
}

static void KeysApply()
{
    Panel* p = &s_p[s_act];
    if (!FsNameOk(s_keys.text)) {
        Note(L"Такое имя нельзя: пусто, точка в конце или знаки \\ / : * ? \" < > |");
        return;
    }
    if (s_keysFor == KEYS_RENAME && !wcscmp(s_keys.text, s_keysOld)) {
        s_dlg = DLG_NONE;
        return;
    }
    bool sameName = s_keysFor == KEYS_RENAME && !_wcsicmp(s_keys.text, s_keysOld);   // (only its letters' case)
    if (!FsJoin(p->dir, s_keys.text, s_keysTo) || (!sameName && GetFileAttributes(s_keysTo) != 0xFFFFFFFF)) {
        Note(L"Такое имя уже есть");
        return;
    }
    if (FsMay(s_keysTo, s_locked) == FSA_ASK)
        Ask(L"Изменение памяти ГУ", s_keysFor == KEYS_RENAME ? L"Переименовать в памяти ГУ?" : L"Создать папку в памяти ГУ?",
            true, KeysMade);
    else
        KeysMade();
}
