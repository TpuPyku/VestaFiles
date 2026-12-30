// vf_ops.inc - part of files.cpp (included there): the operations on the screen (stage 2): the dialogs (a question,
// a name at the target, the progress, the properties), the operation's thread (fsops.h FsOpRun).

#define WM_OP_ASK  (WM_APP + 2)   // the operation's thread: a name already at the target - asked (it waits)
#define WM_OP_DONE (WM_APP + 3)   // the operation's thread ended
enum { TIMER_OP = 4, kOpMs = 250 };

enum { DLG_NONE, DLG_QUESTION, DLG_CONFLICT, DLG_PROGRESS, DLG_PROPS, DLG_KEYS };
static int s_dlg;

// ---------------------------------------------------------------- a box with buttons

enum { kDlgW = 600, kDlgBtnH = 60, kDlgMaxBtns = 4 };
struct DlgBtn { const wchar_t* text; COLORREF fill; int id; };
static DlgBtn s_btn[kDlgMaxBtns];
static int    s_nbtn;
static int    s_dlgTop, s_dlgH;   // the box drawn last (its buttons' row at its bottom)

static void Buttons(int n, ...)   // n of (text, fill, id)
{
    va_list a;
    va_start(a, n);
    s_nbtn = n;
    for (int i = 0; i < n; i++) {
        s_btn[i].text = va_arg(a, const wchar_t*);
        s_btn[i].fill = va_arg(a, COLORREF);
        s_btn[i].id = va_arg(a, int);
    }
    va_end(a);
}

static int DlgX()
{
    return (kW - kDlgW) / 2;
}

static void DrawBox(HDC dc, int h, const wchar_t* title, bool red)   // the box h px high, centred, its title
{
    s_dlgH = h;
    s_dlgTop = (kH - h) / 2;
    Fill(dc, 0, 0, kW, kH, RGB(0, 0, 0));   // (the panels dimmed away: the box alone)
    Round(dc, DlgX() - 2, s_dlgTop - 2, DlgX() + kDlgW + 2, s_dlgTop + h + 2, 24, red ? s_t.stop : s_t.line);
    Round(dc, DlgX(), s_dlgTop, DlgX() + kDlgW, s_dlgTop + h, 22, s_t.panel);
    if (red)
        Icon_(IC_WARN, DlgX() + 20, s_dlgTop + 18, 30, s_t.stop);
    Text(dc, DlgX() + (red ? 60 : 24), s_dlgTop + 22, kDlgW - 84, title, s_fBold, red ? s_t.stop : s_t.text);
}

static void DrawButtons(HDC dc)
{
    int y = s_dlgTop + s_dlgH - kDlgBtnH - 14, w = (kDlgW - 24) / s_nbtn;
    for (int i = 0; i < s_nbtn; i++) {
        int x = DlgX() + 12 + i * w;
        Round(dc, x + 4, y, x + w - 4, y + kDlgBtnH, 16, s_btn[i].fill);
        bool dark = s_btn[i].fill == s_t.accent || s_btn[i].fill == s_t.ok;
        TextMid(dc, x + 6, y + (kDlgBtnH - 19) / 2, w - 12, s_btn[i].text, s_fName, dark ? s_t.ink : s_t.text);
    }
}

static int ButtonAt(int x, int y)   // the id of the button under the finger; -1 none
{
    int top = s_dlgTop + s_dlgH - kDlgBtnH - 14, w = (kDlgW - 24) / (s_nbtn ? s_nbtn : 1);
    if (y < top || y >= top + kDlgBtnH || x < DlgX() + 12 || x >= DlgX() + 12 + w * s_nbtn)
        return -1;
    return s_btn[(x - DlgX() - 12) / w].id;
}

static void TextLines(HDC dc, int y, const wchar_t* text, COLORREF c)   // lines split at '\n'
{
    for (const wchar_t* s = text; *s; y += 26) {
        const wchar_t* e = wcschr(s, L'\n');
        int n = e ? (int)(e - s) : (int)wcslen(s);
        wchar_t line[kFsPath + 32];
        _snwprintf(line, kFsPath + 32, L"%.*s", n, s);
        line[kFsPath + 31] = 0;
        Text(dc, DlgX() + 24, y, kDlgW - 48, line, s_fName, c);
        s = e ? e + 1 : s + n;
    }
}

// ---------------------------------------------------------------- a question (yes / no)

typedef void (*Then)();
static wchar_t s_qTitle[96], s_qText[kFsPath * 2];
static bool    s_qRed;
static Then    s_qYes;

// red: a protected place (the user 2026-11-27: the unit's memory changed only after a red confirmation)
static void Ask(const wchar_t* title, const wchar_t* text, bool red, Then yes)
{
    wcsncpy(s_qTitle, title, 95);
    s_qTitle[95] = 0;
    wcsncpy(s_qText, text, kFsPath * 2 - 1);
    s_qText[kFsPath * 2 - 1] = 0;
    s_qRed = red;
    s_qYes = yes;
    s_dlg = DLG_QUESTION;
}

static void DrawQuestion(HDC dc)
{
    DrawBox(dc, 300, s_qTitle, s_qRed);
    TextLines(dc, s_dlgTop + 76, s_qText, s_t.muted);
    Buttons(2, L"Отмена", s_t.panel2, 0, s_qRed ? L"Да, изменить" : L"Да", s_qRed ? s_t.stop : s_t.accent, 1);
    DrawButtons(dc);
}

static void QuestionTap(int x, int y)
{
    int b = ButtonAt(x, y);
    if (b < 0)
        return;
    s_dlg = DLG_NONE;
    if (b == 1 && s_qYes)
        s_qYes();
}

// ---------------------------------------------------------------- the operation

static FsOp     s_op;
static wchar_t* s_opSrcs;           // the sources' paths, zero-separated
static HANDLE   s_opThread, s_askEvent;
static DWORD    s_opT0;
static int      s_opResult;
static int      s_askAnswer;
static bool     s_askAll;
static wchar_t  s_askName[kFsPath];
static int      s_opKind;           // the one asked about (FSO_*), started when confirmed

static const wchar_t* OpName(int kind)
{
    return kind == FSO_COPY ? L"Копирование" : kind == FSO_MOVE ? L"Перенос" : kind == FSO_DELETE ? L"Удаление"
                                                                                                 : L"Размер";
}

// The operation's thread asks (fsops.h FsAsk): the screen shows the question and answers by the event.
static int OpAsk(FsOp*, const wchar_t* target, bool* all)
{
    const wchar_t* s = wcsrchr(target, L'\\');
    wcsncpy(s_askName, s ? s + 1 : target, kFsPath - 1);
    PostMessage(s_wnd, WM_OP_ASK, 0, 0);
    WaitForSingleObject(s_askEvent, INFINITE);
    *all = s_askAll;
    return s_askAnswer;
}

static DWORD WINAPI OpThread(LPVOID)
{
    s_opResult = FsOpRun(&s_op);
    PostMessage(s_wnd, WM_OP_DONE, 0, 0);
    return 0;
}

static bool OpBusy()
{
    return s_opThread != NULL;
}

static void OpStart(int kind, const wchar_t* dest)   // the active panel's ticked ones
{
    if (OpBusy())
        return;
    free(s_opSrcs);   // (the last properties' left over)
    s_opSrcs = Ticked(&s_p[s_act], true);
    if (!s_opSrcs)
        return;
    if (!s_askEvent)
        s_askEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    FsOpInit(&s_op, kind, s_opSrcs, dest);
    s_op.ask = OpAsk;
    s_opT0 = GetTickCount();
    s_dlg = kind == FSO_SIZE ? DLG_PROPS : DLG_PROGRESS;
    s_opThread = CreateThread(NULL, 0, OpThread, NULL, 0, NULL);
    SetTimer(s_wnd, TIMER_OP, kOpMs, NULL);
}

static void OpEnded()   // WM_OP_DONE: the panels read again, what happened told
{
    WaitForSingleObject(s_opThread, INFINITE);
    CloseHandle(s_opThread);
    s_opThread = NULL;
    KillTimer(s_wnd, TIMER_OP);
    if (s_op.kind == FSO_SIZE)
        return;   // (the properties stay open with the size; the sources kept till they close)
    free(s_opSrcs);
    s_opSrcs = NULL;
    s_dlg = DLG_NONE;
    for (int k = 0; k < 2; k++)
        Load(&s_p[k]);
    wchar_t t[kFsPath + 64];
    if (s_opResult == FSR_ERRORS)
        _snwprintf(t, kFsPath + 64, L"Не получилось: %d (%s)", s_op.errors, s_op.err);
    else
        _snwprintf(t, kFsPath + 64, s_opResult == FSR_CANCELLED ? L"%s отменено" : L"%s: готово", OpName(s_op.kind));
    t[kFsPath + 63] = 0;
    Note(t);
}

static void DrawProgress(HDC dc)
{
    DrawBox(dc, 300, OpName(s_op.kind), false);
    Text(dc, DlgX() + 24, s_dlgTop + 70, kDlgW - 48, s_op.cur, s_fName, s_t.text);
    u64 total = s_op.totalB ? s_op.totalB : 1, done = s_op.doneB < total ? s_op.doneB : total;
    int bx = DlgX() + 24, bw = kDlgW - 48, by = s_dlgTop + 112;
    Round(dc, bx, by, bx + bw, by + 16, 16, s_t.line);
    if (done)
        Round(dc, bx, by, bx + (int)(bw * done / total) , by + 16, 16, s_t.accent);
    wchar_t a[32], b[32], sp[32], line[128];
    FsSizeText(done, a, 32);
    FsSizeText(s_op.totalB, b, 32);
    DWORD ms = GetTickCount() - s_opT0;
    FsSizeText(ms > 500 ? s_op.doneB * 1000 / ms : 0, sp, 32);
    _snwprintf(line, 128, L"%s из %s · файлов %d из %d · %s/с", a, b, s_op.doneN, s_op.totalN, sp);
    line[127] = 0;
    Text(dc, bx, by + 30, bw, line, s_fSmall, s_t.muted);
    Buttons(1, s_op.cancel ? L"Останавливаю…" : L"Отмена", s_t.panel2, 0);
    DrawButtons(dc);
}

static void ProgressTap(int x, int y)
{
    if (ButtonAt(x, y) == 0)
        s_op.cancel = true;   // (the screen writes only this; the thread stops at its next piece)
}

// ---------------------------------------------------------------- a name already at the target

static void DrawConflict(HDC dc)
{
    DrawBox(dc, 340, L"Такое имя уже есть", false);
    wchar_t t[kFsPath + 64];
    _snwprintf(t, kFsPath + 64, L"«%s»\nуже есть в папке назначения.", s_askName);
    t[kFsPath + 63] = 0;
    TextLines(dc, s_dlgTop + 70, t, s_t.muted);
    int ty = s_dlgTop + 140;   // "for all"
    TickSquare(dc, DlgX() + 24, ty, 32, s_askAll);
    Text(dc, DlgX() + 70, ty + 5, 300, L"Для всех", s_fName, s_t.text);
    Buttons(4, L"Заменить", s_t.accent, FSC_REPLACE, L"Пропустить", s_t.panel2, FSC_SKIP, L"Оставить оба",
            s_t.panel2, FSC_BOTH, L"Отмена", s_t.panel2, FSC_CANCEL);
    DrawButtons(dc);
}

static void ConflictTap(int x, int y)
{
    int ty = s_dlgTop + 140;
    if (y >= ty - 10 && y < ty + 42 && x >= DlgX() + 16 && x < DlgX() + 300) {
        s_askAll = !s_askAll;
        return;
    }
    int b = ButtonAt(x, y);
    if (b < 0)
        return;
    s_askAnswer = b;
    s_dlg = DLG_PROGRESS;
    SetEvent(s_askEvent);
}

static void OpAsked()   // WM_OP_ASK
{
    s_askAll = false;
    s_dlg = DLG_CONFLICT;
}

// ---------------------------------------------------------------- starting one: what is asked first

static void StartCopy()
{
    OpStart(s_opKind, s_p[!s_act].dir);
}

static void StartDelete()
{
    OpStart(FSO_DELETE, L"");
}

static const wchar_t* PickedText(const Panel* p)   // the one ticked - its name, more - how many
{
    static wchar_t s[kFsPath];
    _snwprintf(s, kFsPath, L"%d шт.", p->pick.n);
    for (int i = 0; i < p->l.n && p->pick.n == 1; i++)
        if (p->l.e[i].sel)
            _snwprintf(s, kFsPath, L"\n%s", FsName(&p->l, i));
    s[kFsPath - 1] = 0;
    return s;
}

static void AskOp(int kind)   // copy / move / delete: the protected places' red question, the deletion's own
{
    const Panel* p = &s_p[s_act];
    bool red = (kind != FSO_COPY && PickedMay(p, s_locked) == FSA_ASK) ||
               (kind != FSO_DELETE && DirMay(s_p[!s_act].dir, s_locked) == FSA_ASK);
    wchar_t t[kFsPath + 96];
    s_opKind = kind;
    if (kind == FSO_DELETE)
        _snwprintf(t, kFsPath + 96, L"Удалить безвозвратно: %s\n%s", PickedText(p), red ? L"Без нужных файлов ГУ может не запуститься." : L"Корзины нет.");
    else
        _snwprintf(t, kFsPath + 96, L"%s: %d шт. в\n%s%s", kind == FSO_COPY ? L"Копировать" : L"Перенести",
                   p->pick.n, s_p[!s_act].dir, red ? L"\nЭто системная память ГУ." : L"");
    t[kFsPath + 95] = 0;
    if (kind == FSO_DELETE || red)
        Ask(red ? L"Изменение памяти ГУ" : L"Удаление", t, red, kind == FSO_DELETE ? StartDelete : StartCopy);
    else
        StartCopy();
}

// ---------------------------------------------------------------- properties

static wchar_t s_propPath[kFsPath];
static DWORD   s_propAttr;
static WIN32_FIND_DATA s_propFd;

static void OpenProps()
{
    const Panel* p = &s_p[s_act];
    s_propPath[0] = 0;
    for (int i = 0; i < p->l.n; i++)
        if (p->l.e[i].sel && p->pick.n == 1)
            FsJoin(p->dir, FsName(&p->l, i), s_propPath);
    HANDLE h = s_propPath[0] ? FindFirstFile(s_propPath, &s_propFd) : INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE)
        FindClose(h);
    s_propAttr = s_propPath[0] ? GetFileAttributes(s_propPath) : 0;
    OpStart(FSO_SIZE, L"");   // (a file's too: one line of code for all; a folder's counted)
}

static void PropsClose()
{
    if (OpBusy())
        s_op.cancel = true;   // (its end frees the sources)
    else {
        free(s_opSrcs);
        s_opSrcs = NULL;
    }
    s_dlg = DLG_NONE;
}

static void PropLine(HDC dc, int y, const wchar_t* key, const wchar_t* val, bool tail = false)   // tail: a path's
{
    Text(dc, DlgX() + 24, y, 150, key, s_fSmall, s_t.dim);
    Text(dc, DlgX() + 180, y - 2, kDlgW - 204, val, s_fName, s_t.text, tail);
}

static int PropAttrY(int r)   // an attribute's row (its toggle's box: y + 16 .. y + 44)
{
    return s_dlgTop + 236 + r * 50;
}

static void DrawProps(HDC dc)
{
    bool one = s_propPath[0] != 0;
    const wchar_t* name = one ? wcsrchr(s_propPath, L'\\') + 1 : L"Выбранное";
    DrawBox(dc, one ? 420 : 300, name, false);
    wchar_t v[kFsPath], a[32];
    FsSizeText(s_op.totalB, a, 32);
    _snwprintf(v, kFsPath, OpBusy() ? L"%s… (считаю)" : L"%s", a);
    v[kFsPath - 1] = 0;
    int y = s_dlgTop + 70;
    PropLine(dc, y, L"Размер", v);
    _snwprintf(v, kFsPath, L"файлов %d, папок %d", s_op.totalN, s_op.dirs);
    PropLine(dc, y += 34, L"Внутри", v);
    if (one) {
        PropLine(dc, y += 34, L"Папка", s_p[s_act].dir, true);
        Ago(((u64)s_propFd.ftLastWriteTime.dwHighDateTime << 32) | s_propFd.ftLastWriteTime.dwLowDateTime, v, 24);
        PropLine(dc, y += 34, L"Изменён", v);
        Ago(((u64)s_propFd.ftCreationTime.dwHighDateTime << 32) | s_propFd.ftCreationTime.dwLowDateTime, v, 24);
        PropLine(dc, y += 34, L"Создан", v);
        bool may = FsMay(s_propPath, s_locked) != FSA_NO;
        static const DWORD bits[2] = { FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_HIDDEN };
        static const wchar_t* names[2] = { L"Только чтение", L"Скрытый" };
        for (int r = 0; r < 2; r++) {
            int ry = PropAttrY(r);
            Text(dc, DlgX() + 24, ry + 16, 300, names[r], s_fName, may ? s_t.text : s_t.off);
            Toggle(dc, DlgX() + kDlgW - 24, ry, (s_propAttr & bits[r]) != 0);
        }
    }
    Buttons(1, L"Закрыть", s_t.panel2, 0);
    DrawButtons(dc);
}

static DWORD s_propFlip;   // the attribute asked to flip (a protected place: after the red question)

static void PropFlip()
{
    DWORD a = (s_propAttr ^ s_propFlip) & ~FILE_ATTRIBUTE_DIRECTORY;
    if (SetFileAttributes(s_propPath, a ? a : FILE_ATTRIBUTE_NORMAL))
        s_propAttr = GetFileAttributes(s_propPath);
    else
        Note(L"Атрибут не изменился");
    s_dlg = DLG_PROPS;
}

static void PropsTap(int x, int y)
{
    if (ButtonAt(x, y) == 0) {
        PropsClose();
        return;
    }
    int r = (y - PropAttrY(0)) / 50;
    if (!s_propPath[0] || y < PropAttrY(0) || r > 1 || x < DlgX() || FsMay(s_propPath, s_locked) == FSA_NO)
        return;
    s_propFlip = r ? FILE_ATTRIBUTE_HIDDEN : FILE_ATTRIBUTE_READONLY;
    if (FsMay(s_propPath, s_locked) == FSA_ASK)
        Ask(L"Изменение памяти ГУ", L"Изменить атрибут файла в памяти ГУ?", true, PropFlip);
    else
        PropFlip();
}
