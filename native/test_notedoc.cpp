// test_notedoc.cpp - VestaNote's text (notedoc.cpp) on the PC (test_notedoc.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "notedoc.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Saved(const NoteDoc* d, const char* want, int wantN)
{
    char* out = NULL;
    int n = NoteSave(d, &out);
    bool ok = n == wantN && out && !memcmp(out, want, n);
    free(out);
    return ok;
}

static void TestLoadSave()
{
    NoteDoc d;
    const char crlf[] = "a=1\r\nb=2\r\n";
    Check(NoteLoad(&d, crlf, 10) && !wcscmp(d.t, L"a=1\nb=2\n") && d.crlf && d.enc == ND_UTF8 && !d.ro && !d.dirty,
          "CRLF, UTF-8: the CRs dropped, kept as CRLF");
    Check(Saved(&d, crlf, 10), "written back byte for byte");
    NoteFree(&d);
    const char bom[] = "\xEF\xBB\xBF\xD0\x9F\xD1\x80\xD0\xB8\nx";   // "При\nx"
    Check(NoteLoad(&d, bom, 12) && !wcscmp(d.t, L"При\nx") && d.enc == ND_UTF8BOM && !d.crlf, "UTF-8 with its BOM, LF");
    Check(Saved(&d, bom, 12), "its BOM and LF back");
    NoteFree(&d);
    const char ansi[] = "\xCF\xF0\xE8\r\n";   // "При" in 1251: not UTF-8
    Check(NoteLoad(&d, ansi, 5) && !wcscmp(d.t, L"При\n") && d.enc == ND_ANSI, "not UTF-8: the 1251 page");
    Check(Saved(&d, ansi, 5), "1251 back");
    NoteFree(&d);
    Check(NoteLoad(&d, "", 0) && d.n == 0 && d.t && d.t[0] == 0 && d.crlf, "empty: CRLF for the new lines (CE's)");
    Check(Saved(&d, "", 0), "empty back");
    NoteFree(&d);
    Check(NoteLoad(&d, "x\ny", 3) && !d.crlf && d.cur == 0, "LF; the cursor at the start");
    NoteFree(&d);
}

static void TestEdit()
{
    NoteDoc d;
    NoteLoad(&d, "ac\r\n", 4);
    d.cur = 1;
    Check(NoteType(&d, L"b", 1) && !wcscmp(d.t, L"abc\n") && d.cur == 2 && d.dirty, "typed at the cursor, it moves");
    NoteBack(&d);
    Check(!wcscmp(d.t, L"ac\n") && d.cur == 1, "backspace: the one before the cursor");
    d.cur = 0;
    NoteBack(&d);
    Check(!wcscmp(d.t, L"ac\n") && d.cur == 0, "backspace at the start: nothing");
    d.cur = 3;
    NoteType(&d, L"\nnew", 4);
    Check(!wcscmp(d.t, L"ac\n\nnew") && Saved(&d, "ac\r\n\r\nnew", 9), "a new line: CRLF as the file's");
    wchar_t big[3000];
    for (int i = 0; i < 2999; i++)
        big[i] = L'x';
    big[2999] = 0;
    for (int k = 0; k < 10; k++)
        NoteType(&d, big, 2999);
    Check(d.n == 7 + 29990 && d.t[d.n] == 0 && d.cur == d.n, "the buffer grows");
    NoteFree(&d);
    NoteLoad(&d, "q", 1);
    d.ro = true;
    Check(!NoteType(&d, L"z", 1) && !wcscmp(d.t, L"q"), "read only: not typed");
    d.cur = 1;
    NoteBack(&d);
    Check(!wcscmp(d.t, L"q"), "read only: no backspace");
    NoteFree(&d);
}

static void TestBig()
{
    int len = ND_MAX + 10;
    char* b = (char*)malloc(len);
    memset(b, 'a', len);
    NoteDoc d;
    Check(NoteLoad(&d, b, len) && d.n == ND_MAX && d.ro, "longer than ND_MAX: its start, read only");
    char* out = NULL;
    Check(NoteSave(&d, &out) == -1 && !out, "read only: not written");
    NoteFree(&d);
    free(b);
}

static void TestFind()
{
    NoteDoc d;
    NoteLoad(&d, "One two ONE three", 17);
    Check(NoteFind(&d, L"one", 0) == 0, "from the start: the first, case aside");
    Check(NoteFind(&d, L"one", 1) == 8, "on from 1: the next");
    Check(NoteFind(&d, L"one", 9) == 0, "past the last: round to the first");
    Check(NoteFind(&d, L"four", 0) == -1, "none: -1");
    Check(NoteFind(&d, L"", 3) == -1, "nothing asked: -1");
    Check(NoteFind(&d, L"three", 13) == 12, "the last word from inside it: round to it");
    int a, b;
    Check(NoteHitIn(12, 5, 8, 20, &a, &b) && a == 12 && b == 17, "found, in its row: marked whole");
    Check(NoteHitIn(12, 5, 8, 14, &a, &b) && a == 12 && b == 14, "found, wrapped: its start in the first row");
    Check(NoteHitIn(12, 5, 14, 30, &a, &b) && a == 14 && b == 17, "found, wrapped: the rest in the next row");
    Check(!NoteHitIn(12, 5, 0, 12, &a, &b) && !NoteHitIn(12, 5, 17, 30, &a, &b), "found: not in the rows beside");
    Check(!NoteHitIn(-1, 5, 0, 30, &a, &b), "nothing found: no mark");
    NoteFree(&d);
    NoteLoad(&d, "\xD0\x9F\xD1\x80\xD0\xB8 \xD0\xBF\xD1\x80\xD0\xB8", 13);   // "При при"
    Check(NoteFind(&d, L"ПРИ", 1) == 4, "Cyrillic, case aside");
    NoteFree(&d);
}

static int Mono(const wchar_t*, int n, void*)   // 10 px a character
{
    return n * 10;
}

static int Narrow(const wchar_t* s, int n, void*)   // 'i' 4 px, the rest 10
{
    int w = 0;
    for (int i = 0; i < n; i++)
        w += s[i] == L'i' ? 4 : 10;
    return w;
}

static void TestRows()
{
    NoteDoc d;
    NoteLoad(&d, "aaa bbb ccc\nd\n\nlongwordlongword", 31);
    int st[16];
    int n = NoteRows(&d, 65, Mono, NULL, st, 16);   // 6 characters a row
    // "aaa " "bbb " "ccc\n" "d\n" "\n" "longwo" "rdlong" "word"
    Check(n == 8, "rows: wrapped at spaces, line ends, a long word cut");
    Check(st[0] == 0 && st[1] == 4 && st[2] == 8 && st[3] == 12 && st[4] == 14 && st[5] == 15 && st[6] == 21 &&
          st[7] == 27, "the rows' starts");
    Check(NoteRows(&d, 75, Mono, NULL, st, 16) == 7 && st[1] == 8, "7 a row: \"aaa bbb \" fits (its space hangs)");
    Check(NoteRows(&d, 65, Mono, NULL, st, 3) == 3, "cap: no more than room");
    NoteRows(&d, 65, Mono, NULL, st, 16);
    Check(NoteRowOf(st, 8, 0) == 0 && NoteRowOf(st, 8, 5) == 1 && NoteRowOf(st, 8, 12) == 3 &&
          NoteRowOf(st, 8, d.n) == 7, "the row of an offset");
    Check(NoteAtX(&d, st, 8, 1, 0, Mono, NULL) == 4 && NoteAtX(&d, st, 8, 1, 14, Mono, NULL) == 5 &&
          NoteAtX(&d, st, 8, 1, 16, Mono, NULL) == 6, "a tap: the nearest gap between characters");
    Check(NoteAtX(&d, st, 8, 2, 500, Mono, NULL) == 11, "past a line's end: before its '\\n'");
    Check(NoteAtX(&d, st, 8, 7, 500, Mono, NULL) == d.n, "past the text's end: its end");
    Check(NoteAtX(&d, st, 8, 0, 500, Mono, NULL) == 3, "past a wrapped row's end: before its space");
    NoteFree(&d);
    NoteLoad(&d, "", 0);
    Check(NoteRows(&d, 75, Mono, NULL, st, 16) == 1 && st[0] == 0, "empty: one row");
    NoteFree(&d);
    NoteLoad(&d, "x\n", 2);
    Check(NoteRows(&d, 75, Mono, NULL, st, 16) == 2 && st[1] == 2, "a line end last: an empty row after it");
    NoteFree(&d);
}

static int Enc(const char* b, int n)
{
    NoteDoc d;
    NoteLoad(&d, b, n);
    int k = d.enc;
    NoteFree(&d);
    return k;
}

static void TestUtf8()
{
    Check(Enc("a\xC3\xA9z", 4) == ND_UTF8, "2-byte sequence: UTF-8");
    Check(Enc("\xE2\x82\xAC!", 4) == ND_UTF8, "3-byte sequence (euro): UTF-8");
    Check(Enc("\xF0\x9F\x98\x80", 4) == ND_UTF8, "4-byte sequence: UTF-8");
    Check(Enc("ab\xE2\x82", 4) == ND_UTF8, "a sequence cut at the end: still UTF-8");
    Check(Enc("\xC3z", 2) == ND_ANSI, "a lead byte, no continuation: 1251");
    Check(Enc("\xE2\x82z", 3) == ND_ANSI, "3-byte, its third byte wrong: 1251");
    Check(Enc("\xF0\x9F\x98z", 4) == ND_ANSI, "4-byte, its fourth byte wrong: 1251");
    Check(Enc("\xF8\x80", 2) == ND_ANSI && Enc("\x80", 1) == ND_ANSI, "not a lead byte: 1251");
    Check(Enc("\x7F", 1) == ND_UTF8, "ASCII's last: UTF-8");
    Check(Enc("\xEF\xBB\xBF", 3) == ND_UTF8BOM && Enc("\xEF\xBB", 2) == ND_UTF8, "a BOM alone: BOM; two of its bytes: not one");
    NoteDoc d;
    NoteLoad(&d, "a\rb\r\nc\r", 7);
    Check(!wcscmp(d.t, L"a\rb\nc\r") && d.crlf, "a CR alone kept, before LF dropped");
    NoteFree(&d);
    NoteLoad(&d, "\nx\r\n", 4);
    Check(!d.crlf, "the first line end LF at the very start: LF");
    NoteFree(&d);
}

static void TestMore()
{
    NoteDoc d;
    NoteLoad(&d, "ab", 2);
    d.cur = 1;
    NoteBack(&d);
    Check(!wcscmp(d.t, L"b") && d.cur == 0 && d.dirty, "backspace at 1: the first gone, changed");
    NoteFree(&d);
    NoteLoad(&d, "AZaz\xD0\x90\xD0\xAF\xD0\x81", 10);   // "AZazАЯЁ"
    Check(NoteFind(&d, L"az", 0) == 0 && NoteFind(&d, L"za", 0) == 1, "Latin's A and Z folded");
    Check(NoteFind(&d, L"ая", 0) == 4 && NoteFind(&d, L"ё", 0) == 6, "Cyrillic's А, Я and Ё folded");
    Check(NoteFind(&d, L"[", 0) == -1 && NoteFind(&d, L"@", 0) == -1, "past Z and before A: not letters");
    Check(NoteFind(&d, L"AZazАЯЁx", 0) == -1, "longer than the text: -1");
    Check(NoteFind(&d, L"azazаяё", 3) == 0, "the whole text, from anywhere: 0");
    NoteFree(&d);
    int len = ND_MAX + 5;
    char* b = (char*)malloc(len);
    memset(b, 0xC0, len);   // 1251's "А": not UTF-8
    Check(NoteLoad(&d, b, len) && d.enc == ND_ANSI && d.n == ND_MAX && d.ro && d.t[0] == 0x410,
          "1251 longer than ND_MAX: its start, read only");
    NoteFree(&d);
    Check(NoteLoad(&d, b, ND_MAX) && d.n == ND_MAX && !d.ro, "1251 of exactly ND_MAX: all, writable");
    NoteFree(&d);
    free(b);
}

static void TestFit()
{
    NoteDoc d;
    NoteLoad(&d, "abcdef ghi", 10);
    int st[8];
    Check(NoteRows(&d, 60, Mono, NULL, st, 8) == 2 && st[1] == 7, "6 characters in 60 px: they fit, the row wraps after");
    Check(NoteRows(&d, 59, Mono, NULL, st, 8) == 2 && st[1] == 5, "59 px: the word cut at 5");
    NoteFree(&d);
    NoteLoad(&d, "abc", 3);
    Check(NoteRows(&d, 100, Mono, NULL, st, 8) == 1 && NoteRowOf(st, 1, 2) == 0, "one row: everything in it");
    Check(NoteRows(&d, 5, Mono, NULL, st, 8) == 3 && st[1] == 1 && st[2] == 2, "a character wider than the row: one a row");
    NoteFree(&d);
    NoteLoad(&d, "aiiiiii", 7);
    Check(NoteRows(&d, 34, Narrow, NULL, st, 8) == 1, "widths by the character: 'a' 10 and six 'i' of 4 fit 34");
    NoteFree(&d);
    int part[4] = { 0, 3, 1, 1 };   // two rows; past them other numbers
    Check(NoteRowOf(part, 2, 5) == 1, "row of: only the rows given looked at");
}

static void TestUtf8More()
{
    Check(Enc("\xF0\x9F\x98\x80z", 5) == ND_UTF8, "4-byte sequence, then a letter: UTF-8");
    int len = ND_MAX + 2;   // 2-byte characters: more bytes than ND_MAX, fewer characters
    char* b = (char*)malloc(len);
    for (int i = 0; i < len; i += 2) {
        b[i] = (char)0xD0;
        b[i + 1] = (char)0x90;
    }
    NoteDoc d;
    Check(NoteLoad(&d, b, len) && d.enc == ND_UTF8 && d.n == len / 2 && !d.ro, "UTF-8 over ND_MAX bytes, under ND_MAX characters: all");
    NoteFree(&d);
    free(b);
}

static void TestClip()   // the clipboard's: pasted cleaned, a line found, copied with CRLF
{
    NoteDoc d;
    NoteLoad(&d, "ab\ncd", 5);
    d.cur = 1;
    Check(NotePaste(&d, L"x \r\ny\rz\t\x01w") == 8 && !wcscmp(d.t, L"ax \ny\nz\twb\ncd") && d.cur == 9 && d.dirty,
          "pasted at the cursor: CRLF and a lone CR - a line end, a space and a tab kept, other controls out");
    Check(NotePaste(&d, L"q") == 1 && d.n == 14 && d.cur == 10, "one character");
    Check(NotePaste(&d, L"") == 0 && NotePaste(&d, L"\x02\x03") == 0 && d.n == 14, "nothing to paste: 0, unchanged");
    d.ro = true;
    Check(NotePaste(&d, L"q") == 0 && d.n == 14, "read only: not pasted");
    NoteFree(&d);
    NoteLoad(&d, "", 0);
    wchar_t* big = (wchar_t*)malloc((ND_MAX + 11) * sizeof(wchar_t));
    for (int i = 0; i < ND_MAX + 10; i++)
        big[i] = L'k';
    big[ND_MAX + 10] = 0;
    NoteType(&d, L"12345", 5);
    Check(NotePaste(&d, big) == ND_MAX - 5 && d.n == ND_MAX, "pasted up to ND_MAX: the rest left out");
    Check(NotePaste(&d, L"z") == 0 && d.n == ND_MAX, "full: nothing more");
    free(big);
    NoteFree(&d);

    NoteLoad(&d, "one\ntwo\n\nend", 12);
    int from = -1, to = -1;
    NoteLineAt(&d, 5, &from, &to);
    Check(from == 4 && to == 7, "the line holding the offset, without its '\\n'");
    NoteLineAt(&d, 3, &from, &to);
    Check(from == 0 && to == 3, "on the line's end: that line");
    NoteLineAt(&d, 0, &from, &to);
    Check(from == 0 && to == 3, "the first line");
    NoteLineAt(&d, 8, &from, &to);
    Check(from == 8 && to == 8, "an empty line: empty");
    NoteLineAt(&d, 12, &from, &to);
    Check(from == 9 && to == 12, "the last line, no '\\n' after it; at the text's end");

    wchar_t out[32];
    Check(NoteCopy(&d, 0, 12, NULL) == 15 && NoteCopy(&d, 0, 12, out) == 15 && !wcscmp(out, L"one\r\ntwo\r\n\r\nend"),
          "copied with CRLF (the clipboard's), its length without the 0");
    Check(NoteCopy(&d, 4, 7, out) == 3 && !wcscmp(out, L"two"), "a part");
    Check(NoteCopy(&d, 5, 5, out) == 0 && !out[0], "nothing: empty");
    Check(NoteCopy(&d, 9, 12, out) == 3 && !wcscmp(out, L"end"), "to the end");
    NoteFree(&d);
}

int main()
{
    TestClip();
    TestLoadSave();
    TestEdit();
    TestBig();
    TestFind();
    TestRows();
    TestUtf8();
    TestMore();
    TestFit();
    TestUtf8More();
    printf("test_notedoc: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
