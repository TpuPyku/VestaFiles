// VestaFiles' operations (fsops.h) on the PC: made folders under obj\ops, copied, moved, deleted, measured.
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "fsops.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Put(const wchar_t* path, const char* text)
{
    HANDLE f = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD put;
    WriteFile(f, text, (DWORD)strlen(text), &put, NULL);
    CloseHandle(f);
}

static bool Has(const wchar_t* path, const char* text)   // the file there with this text
{
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    char buf[256];
    DWORD got = 0;
    ReadFile(f, buf, sizeof(buf) - 1, &got, NULL);
    CloseHandle(f);
    buf[got] = 0;
    return !strcmp(buf, text);
}

static bool Gone(const wchar_t* path)
{
    return GetFileAttributes(path) == 0xFFFFFFFF;
}

static void Wipe(const wchar_t* path)   // (the test's own folder, by the operation under test's neighbour: plain)
{
    FsOp op;
    wchar_t srcs[kFsPath + 2];
    wcscpy(srcs, path);
    srcs[wcslen(path) + 1] = 0;
    FsOpInit(&op, FSO_DELETE, srcs, L"");
    FsOpRun(&op);
}

static int s_asked, s_answer;
static bool s_all, s_cancelOnAsk;

static int Answer(FsOp* op, const wchar_t*, bool* all)
{
    s_asked++;
    *all = s_all;
    if (s_cancelOnAsk)
        op->cancel = true;
    return s_answer;
}

static int Run(int kind, const wchar_t* a, const wchar_t* b, const wchar_t* dest, FsOp* op)   // one or two sources
{
    static wchar_t srcs[3 * kFsPath];
    int n = 0;
    wcscpy(srcs, a);
    n += (int)wcslen(a) + 1;
    if (b) {
        wcscpy(srcs + n, b);
        n += (int)wcslen(b) + 1;
    }
    srcs[n] = 0;
    FsOpInit(op, kind, srcs, dest);
    op->ask = Answer;
    s_asked = 0;
    return FsOpRun(op);
}

static void TestNames()
{
    Check(FsNameOk(L"a.txt") && FsNameOk(L"Музыка 2026") && FsNameOk(L".profile"), "name: fine ones");
    Check(!FsNameOk(L"") && !FsNameOk(L".") && !FsNameOk(L".."), "name: empty, dots");
    Check(!FsNameOk(L"a/b") && !FsNameOk(L"a\\b") && !FsNameOk(L"a:b") && !FsNameOk(L"a*") && !FsNameOk(L"a?") &&
          !FsNameOk(L"a\"b") && !FsNameOk(L"<a") && !FsNameOk(L"a>") && !FsNameOk(L"a|b"), "name: forbidden signs");
    Check(!FsNameOk(L"a.") && !FsNameOk(L"a ") && !FsNameOk(L" "), "name: an ending dot or space");
    wchar_t lng[kFsPath + 1];
    for (int i = 0; i < kFsPath; i++)
        lng[i] = L'x';
    lng[kFsPath] = 0;
    Check(!FsNameOk(lng), "name: too long");
    lng[kFsPath - 1] = 0;
    Check(FsNameOk(lng), "name: the longest");

    CreateDirectory(L"obj\\ops", NULL);
    CreateDirectory(L"obj\\ops\\n", NULL);
    Put(L"obj\\ops\\n\\a.txt", "1");
    Put(L"obj\\ops\\n\\a (2).txt", "2");
    Put(L"obj\\ops\\n\\noext", "3");
    wchar_t out[kFsPath];
    Check(FsFreeName(L"obj\\ops\\n", L"a.txt", out) && !wcscmp(out, L"a (3).txt"), "free name: the next number");
    Check(FsFreeName(L"obj\\ops\\n", L"noext", out) && !wcscmp(out, L"noext (2)"), "free name: no extension");
    Check(FsFreeName(L"obj\\ops\\n", L"b.txt", out) && !wcscmp(out, L"b (2).txt"), "free name: always numbered");
    Check(!FsFreeName(L"obj\\ops\\n", lng, out), "free name: too long");

    Check(FsInside(L"\\SDMemory\\A\\b", L"\\sdmemory\\a") && FsInside(L"\\SDMemory\\a", L"\\SDMemory\\a"), "inside");
    Check(!FsInside(L"\\SDMemory\\ab", L"\\SDMemory\\a") && !FsInside(L"\\SDMemory", L"\\SDMemory\\a"),
          "inside: only below");
}

static void TestCopy()
{
    Wipe(L"obj\\ops\\src");
    Wipe(L"obj\\ops\\dst");
    CreateDirectory(L"obj\\ops\\src", NULL);
    CreateDirectory(L"obj\\ops\\src\\d", NULL);
    CreateDirectory(L"obj\\ops\\src\\d\\e", NULL);
    CreateDirectory(L"obj\\ops\\dst", NULL);
    Put(L"obj\\ops\\src\\f.txt", "hello");
    Put(L"obj\\ops\\src\\d\\g.txt", "inner");
    Put(L"obj\\ops\\src\\d\\e\\h.txt", "deep!");
    FsOp op;
    Check(Run(FSO_COPY, L"obj\\ops\\src\\f.txt", L"obj\\ops\\src\\d", L"obj\\ops\\dst", &op) == FSR_DONE,
          "copy: done");
    Check(Has(L"obj\\ops\\dst\\f.txt", "hello") && Has(L"obj\\ops\\dst\\d\\g.txt", "inner") &&
          Has(L"obj\\ops\\dst\\d\\e\\h.txt", "deep!"), "copy: a file and a folder, nested");
    Check(Has(L"obj\\ops\\src\\f.txt", "hello") && Has(L"obj\\ops\\src\\d\\e\\h.txt", "deep!"), "copy: sources kept");
    Check(op.totalN == 3 && op.doneN == 3 && op.totalB == 15 && op.doneB == 15 && !op.errors, "copy: counted");
    WIN32_FILE_ATTRIBUTE_DATA a, b;
    GetFileAttributesEx(L"obj\\ops\\src\\f.txt", GetFileExInfoStandard, &a);
    GetFileAttributesEx(L"obj\\ops\\dst\\f.txt", GetFileExInfoStandard, &b);
    Check(!CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime), "copy: the time kept");

    Put(L"obj\\ops\\src\\f.txt", "new");
    s_answer = FSC_SKIP;
    s_all = false;
    Check(Run(FSO_COPY, L"obj\\ops\\src\\f.txt", NULL, L"obj\\ops\\dst", &op) == FSR_DONE && s_asked == 1 &&
          Has(L"obj\\ops\\dst\\f.txt", "hello"), "copy: the same name - skipped");
    s_answer = FSC_REPLACE;
    SetFileAttributes(L"obj\\ops\\dst\\f.txt", FILE_ATTRIBUTE_READONLY);
    Check(Run(FSO_COPY, L"obj\\ops\\src\\f.txt", NULL, L"obj\\ops\\dst", &op) == FSR_DONE &&
          Has(L"obj\\ops\\dst\\f.txt", "new"), "copy: replaced, a read-only one too");
    s_answer = FSC_BOTH;
    Check(Run(FSO_COPY, L"obj\\ops\\src\\f.txt", NULL, L"obj\\ops\\dst", &op) == FSR_DONE &&
          Has(L"obj\\ops\\dst\\f (2).txt", "new") && Has(L"obj\\ops\\dst\\f.txt", "new"), "copy: both kept");
    s_answer = FSC_SKIP;
    s_all = true;
    Put(L"obj\\ops\\src\\d\\g.txt", "inner2");
    Check(Run(FSO_COPY, L"obj\\ops\\src\\d", NULL, L"obj\\ops\\dst", &op) == FSR_DONE && s_asked == 1 &&
          Has(L"obj\\ops\\dst\\d\\g.txt", "inner"), "copy: \"for all\" asked once (a folder merged)");
    s_all = false;
    s_answer = FSC_CANCEL;
    Check(Run(FSO_COPY, L"obj\\ops\\src\\f.txt", NULL, L"obj\\ops\\dst", &op) == FSR_CANCELLED, "copy: cancelled");
    Check(Run(FSO_COPY, L"obj\\ops\\src\\f.txt", NULL, L"obj\\ops\\src", &op) == FSR_DONE && s_asked == 0 &&
          Has(L"obj\\ops\\src\\f (2).txt", "new"), "copy: into its own folder - a numbered copy, not asked");
    Check(Run(FSO_COPY, L"obj\\ops\\src\\d", NULL, L"obj\\ops\\src\\d\\e", &op) == FSR_ERRORS &&
          Gone(L"obj\\ops\\src\\d\\e\\d"), "copy: a folder into itself refused");
    Check(Run(FSO_COPY, L"obj\\ops\\nothere.txt", NULL, L"obj\\ops\\dst", &op) == FSR_ERRORS && op.errors == 1 &&
          wcsstr(op.err, L"nothere"), "copy: a missing source - an error, its path");
}

static void TestCancel()
{
    Put(L"obj\\ops\\src\\f.txt", "newer");
    s_answer = FSC_SKIP;
    s_all = false;
    s_cancelOnAsk = true;
    FsOp op;
    Check(Run(FSO_COPY, L"obj\\ops\\src\\f.txt", L"obj\\ops\\src\\d", L"obj\\ops\\dst", &op) == FSR_CANCELLED &&
          s_asked == 1, "cancel: stops at the next piece");
    s_cancelOnAsk = false;
    FsOpInit(&op, FSO_COPY, L"obj\\ops\\src\\f.txt\0", L"obj\\ops\\dst");
    op.cancel = true;
    Check(FsOpRun(&op) == FSR_CANCELLED && op.doneN == 0, "cancel: before the start");
}

static void TestMove()
{
    Wipe(L"obj\\ops\\mv");
    CreateDirectory(L"obj\\ops\\mv", NULL);
    CreateDirectory(L"obj\\ops\\mv\\to", NULL);
    CreateDirectory(L"obj\\ops\\mv\\dir", NULL);
    Put(L"obj\\ops\\mv\\a.txt", "move me");
    Put(L"obj\\ops\\mv\\dir\\b.txt", "and me");
    FsOp op;
    Check(Run(FSO_MOVE, L"obj\\ops\\mv\\a.txt", L"obj\\ops\\mv\\dir", L"obj\\ops\\mv\\to", &op) == FSR_DONE &&
          Has(L"obj\\ops\\mv\\to\\a.txt", "move me") && Has(L"obj\\ops\\mv\\to\\dir\\b.txt", "and me") &&
          Gone(L"obj\\ops\\mv\\a.txt") && Gone(L"obj\\ops\\mv\\dir"), "move: a file and a folder");
    Put(L"obj\\ops\\mv\\a.txt", "second");
    s_answer = FSC_SKIP;
    Check(Run(FSO_MOVE, L"obj\\ops\\mv\\a.txt", NULL, L"obj\\ops\\mv\\to", &op) == FSR_DONE &&
          Has(L"obj\\ops\\mv\\a.txt", "second") && Has(L"obj\\ops\\mv\\to\\a.txt", "move me"),
          "move: skipped - the source stays");
    s_answer = FSC_REPLACE;
    Check(Run(FSO_MOVE, L"obj\\ops\\mv\\a.txt", NULL, L"obj\\ops\\mv\\to", &op) == FSR_DONE &&
          Gone(L"obj\\ops\\mv\\a.txt") && Has(L"obj\\ops\\mv\\to\\a.txt", "second"), "move: replaced");
    Check(Run(FSO_MOVE, L"obj\\ops\\mv\\to", NULL, L"obj\\ops\\mv\\to\\dir", &op) == FSR_ERRORS &&
          Has(L"obj\\ops\\mv\\to\\a.txt", "second"), "move: a folder into itself refused");
}

static void TestDeleteSize()
{
    Wipe(L"obj\\ops\\del");
    CreateDirectory(L"obj\\ops\\del", NULL);
    CreateDirectory(L"obj\\ops\\del\\x", NULL);
    CreateDirectory(L"obj\\ops\\del\\x\\y", NULL);
    Put(L"obj\\ops\\del\\x\\1.txt", "12345");
    Put(L"obj\\ops\\del\\x\\y\\2.txt", "123");
    Put(L"obj\\ops\\del\\z.txt", "zz");
    SetFileAttributes(L"obj\\ops\\del\\x\\y\\2.txt", FILE_ATTRIBUTE_READONLY);
    FsOp op;
    Check(Run(FSO_SIZE, L"obj\\ops\\del\\x", L"obj\\ops\\del\\z.txt", L"", &op) == FSR_DONE && op.totalB == 10 &&
          op.totalN == 3 && op.dirs == 1, "size: bytes, files, the folders inside (not the chosen ones)");
    Check(Has(L"obj\\ops\\del\\z.txt", "zz"), "size: nothing changed");
    Check(Run(FSO_DELETE, L"obj\\ops\\del\\x", L"obj\\ops\\del\\z.txt", L"", &op) == FSR_DONE &&
          Gone(L"obj\\ops\\del\\x") && Gone(L"obj\\ops\\del\\z.txt") && op.doneN == 3, "delete: a folder, read-only too");
    Check(Run(FSO_DELETE, L"obj\\ops\\del\\none", NULL, L"", &op) == FSR_ERRORS, "delete: missing - an error");
}

static void TestEdges()   // (the mutator's survivors 27.11)
{
    Wipe(L"obj\\ops\\e");
    CreateDirectory(L"obj\\ops\\e", NULL);
    CreateDirectory(L"obj\\ops\\e\\src", NULL);
    CreateDirectory(L"obj\\ops\\e\\src\\d", NULL);
    CreateDirectory(L"obj\\ops\\e\\to", NULL);
    CreateDirectory(L"obj\\ops\\e\\to\\d", NULL);
    Put(L"obj\\ops\\e\\src\\d\\1.txt", "one");
    Put(L"obj\\ops\\e\\src\\d\\2.txt", "two");
    Put(L"obj\\ops\\e\\to\\d\\1.txt", "old");
    Put(L"obj\\ops\\e\\to\\d\\2.txt", "old");
    FsOp op;
    s_all = true;
    s_answer = FSC_REPLACE;
    Check(Run(FSO_COPY, L"obj\\ops\\e\\src\\d", NULL, L"obj\\ops\\e\\to", &op) == FSR_DONE && s_asked == 1 &&
          Has(L"obj\\ops\\e\\to\\d\\2.txt", "two") && !Gone(L"obj\\ops\\e\\src\\d"), "edges: \"replace all\" asked once");
    s_all = false;
    s_cancelOnAsk = true;
    s_answer = FSC_SKIP;
    Check(Run(FSO_COPY, L"obj\\ops\\e\\src\\d", NULL, L"obj\\ops\\e\\to", &op) == FSR_CANCELLED && s_asked == 1,
          "edges: cancelled inside a folder");
    s_cancelOnAsk = false;
    s_answer = FSC_SKIP;
    Put(L"obj\\ops\\e\\to\\d\\2.txt", "kept");
    Check(Run(FSO_COPY, L"obj\\ops\\e\\src\\d\\2.txt", NULL, L"obj\\ops\\e\\to\\d", &op) == FSR_DONE &&
          op.doneB == op.totalB && op.doneB == 3 && op.doneN == 1, "edges: a skipped one counted done");
    Wipe(L"obj\\ops\\e\\to\\d\\2.txt");
    s_answer = FSC_REPLACE;
    Check(Run(FSO_MOVE, L"obj\\ops\\e\\src\\d", NULL, L"obj\\ops\\e\\to", &op) == FSR_DONE &&
          Gone(L"obj\\ops\\e\\src\\d") && Has(L"obj\\ops\\e\\to\\d\\2.txt", "two") && Has(L"obj\\ops\\e\\to\\d\\1.txt", "one"),
          "edges: a folder moved into one of its name - merged, the source gone");
    CreateDirectory(L"obj\\ops\\e\\src\\m", NULL);
    Put(L"obj\\ops\\e\\src\\m\\a.txt", "aaaa");
    Put(L"obj\\ops\\e\\src\\m\\b.txt", "bb");
    Check(Run(FSO_MOVE, L"obj\\ops\\e\\src\\m", NULL, L"obj\\ops\\e\\to", &op) == FSR_DONE && op.doneN == 2 &&
          op.doneB == 6 && Has(L"obj\\ops\\e\\to\\m\\a.txt", "aaaa"), "edges: a whole folder moved - counted");
    CreateDirectory(L"obj\\ops\\e\\src\\m2", NULL);
    Put(L"obj\\ops\\e\\src\\next.txt", "next");
    Check(Run(FSO_MOVE, L"obj\\ops\\e\\src\\m2", L"obj\\ops\\e\\src\\next.txt", L"obj\\ops\\e\\to", &op) == FSR_DONE &&
          Has(L"obj\\ops\\e\\to\\next.txt", "next"), "edges: after a whole folder moved the next goes on");

    Put(L"obj\\ops\\e\\src\\x", "file");   // a folder there with the file's name: replaced fails
    CreateDirectory(L"obj\\ops\\e\\to\\x", NULL);
    s_answer = FSC_REPLACE;
    Check(Run(FSO_COPY, L"obj\\ops\\e\\src\\x", NULL, L"obj\\ops\\e\\to", &op) == FSR_ERRORS && op.errors == 1 &&
          op.doneB == op.totalB && op.doneN == 1, "edges: a failed write - an error, the bar goes on");
    CreateDirectory(L"obj\\ops\\e\\src\\y", NULL);   // a file there with the folder's name
    Put(L"obj\\ops\\e\\src\\y\\in.txt", "in");
    Put(L"obj\\ops\\e\\to\\y", "a file");
    Check(Run(FSO_COPY, L"obj\\ops\\e\\src\\y", L"obj\\ops\\e\\src\\x", L"obj\\ops\\e\\to", &op) == FSR_ERRORS &&
          Has(L"obj\\ops\\e\\to\\y", "a file") && s_asked == 1, "edges: a folder over a file - an error, the next goes on");

    Put(L"obj\\ops\\e\\src\\busy.txt", "busy");   // held by another program
    HANDLE h = CreateFile(L"obj\\ops\\e\\src\\busy.txt", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    Check(Run(FSO_MOVE, L"obj\\ops\\e\\src\\busy.txt", NULL, L"obj\\ops\\e\\to", &op) == FSR_ERRORS &&
          Has(L"obj\\ops\\e\\src\\busy.txt", "busy"), "edges: a held source not moved (kept)");
    CloseHandle(h);
    h = CreateFile(L"obj\\ops\\e\\src\\busy.txt", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    Wipe(L"obj\\ops\\e\\to\\busy.txt");
    Check(Run(FSO_COPY, L"obj\\ops\\e\\src\\busy.txt", NULL, L"obj\\ops\\e\\to", &op) == FSR_ERRORS &&
          Gone(L"obj\\ops\\e\\to\\busy.txt"), "edges: an unreadable source - nothing made");
    CloseHandle(h);
    Check(Run(FSO_COPY, L"obj\\ops\\e\\nothere", L"obj\\ops\\e\\src\\busy.txt", L"obj\\ops\\e\\to", &op) ==
          FSR_ERRORS && Has(L"obj\\ops\\e\\to\\busy.txt", "busy"), "edges: after a missing source the next goes on");
    Check(Run(FSO_DELETE, L"obj\\ops\\e\\nothere", L"obj\\ops\\e\\src\\busy.txt", L"", &op) == FSR_ERRORS &&
          Gone(L"obj\\ops\\e\\src\\busy.txt"), "edges: delete goes on after a missing one");
    CreateDirectory(L"obj\\ops\\e\\src\\in", NULL);
    Put(L"obj\\ops\\e\\src\\after.txt", "after");
    Check(Run(FSO_COPY, L"obj\\ops\\e\\src", L"obj\\ops\\e\\src\\after.txt", L"obj\\ops\\e\\src\\in", &op) ==
          FSR_ERRORS && Has(L"obj\\ops\\e\\src\\in\\after.txt", "after"), "edges: after a folder into itself - goes on");
}

int main()
{
    TestNames();
    TestCopy();
    TestCancel();
    TestMove();
    TestDeleteSize();
    TestEdges();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
