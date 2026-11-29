// vf_keys.inc - part of files.cpp (included there, after vf_ops.inc): the keyboard for a name - "Имя" (rename) and
// "Папка" (a new folder). VestaCore vkeys holds the text and the cursor, VestaCore vkbd the keys (one keyboard for
// every program, the user 2026-11-28: its long press - the key's others); here the field, "Отмена" and the name
// checked (fsops.h FsNameOk).

enum { KEYS_RENAME, KEYS_NEWDIR };
enum { kKeyTop = 150, kKeyH = 66, kKeyW = 61, kFieldX = 20, kFieldY = 78, kFieldW = 760, kFieldH = 60 };
enum { KB_CANCEL = -7, KB_FIELD = -8 };

static VKbd    s_kb;      // (its text: s_kb.k)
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
    RECT area = { 0, kKeyTop, kW, kKeyTop + 5 * kKeyH };
    VKbdInit(&s_kb, area, L"Готово");
    VKeysOpen(&s_kb.k, what == KEYS_RENAME ? s_keysOld : L"", VKEYS_MAX - 1);
    s_dlg = DLG_KEYS;
}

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
    int cx = VKeysLayout(&s_kb.k, dc, kFieldW - 32);
    wchar_t shown[VKEYS_MAX];
    _snwprintf(shown, VKEYS_MAX, L"%.*s", s_kb.k.visN, s_kb.k.text + s_kb.k.view);
    shown[VKEYS_MAX - 1] = 0;
    Text(dc, kFieldX + 16, kFieldY + 19, kFieldW - 24, shown, s_fName, s_t.text);
    Fill(dc, kFieldX + 16 + cx, kFieldY + 14, kFieldX + 18 + cx, kFieldY + kFieldH - 14, s_t.accent);
    s_kb.okLit = FsNameOk(s_kb.k.text);
    VKbdLook l = { s_t.panel, s_t.panel2, s_t.accent, s_t.ink, s_t.text, s_t.muted, s_t.line, s_fName, s_fSmall,
                   s_fName };
    VKbdDraw(dc, &s_kb, &l);
}

static void KeysApply();

static void KeysTap(int x, int y)   // above the keys: "Отмена", the field's cursor (the keys: KeysDown / KeysUp)
{
    if (y < kFieldY - 10) {
        if (x >= kW - 170)
            s_dlg = DLG_NONE;
    } else if (y < kKeyTop) {
        VKeysCursorAt(&s_kb.k, x - kFieldX - 16, kFieldW - 32);
    }
}

static bool KeysDown(int x, int y)   // true: a key of the keyboard pressed (its long press: KeysHold)
{
    if (s_dlg != DLG_KEYS || !VKbdDown(&s_kb, x, y))
        return false;
    if (VKbdHoldable(&s_kb))
        SetTimer(s_wnd, TIMER_LONG, kLongMs, NULL);
    return true;
}

static void KeysUp(int x, int y)
{
    if (VKbdUp(&s_kb, x, y) == VKB_OK)
        KeysApply();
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
    if (!FsNameOk(s_kb.k.text)) {
        Note(L"Такое имя нельзя: пусто, точка в конце или знаки \\ / : * ? \" < > |");
        return;
    }
    if (s_keysFor == KEYS_RENAME && !wcscmp(s_kb.k.text, s_keysOld)) {
        s_dlg = DLG_NONE;
        return;
    }
    bool sameName = s_keysFor == KEYS_RENAME && !_wcsicmp(s_kb.k.text, s_keysOld);   // (only its letters' case)
    if (!FsJoin(p->dir, s_kb.k.text, s_keysTo) || (!sameName && GetFileAttributes(s_keysTo) != 0xFFFFFFFF)) {
        Note(L"Такое имя уже есть");
        return;
    }
    if (FsMay(s_keysTo, s_locked) == FSA_ASK)
        Ask(L"Изменение памяти ГУ", s_keysFor == KEYS_RENAME ? L"Переименовать в памяти ГУ?" : L"Создать папку в памяти ГУ?",
            true, KeysMade);
    else
        KeysMade();
}
