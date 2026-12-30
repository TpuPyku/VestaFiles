// notedoc.h - VestaNote (the text editor, PLAN stage 4): the text as one buffer - read from the file's bytes (UTF-8
// with or without its BOM, else the unit's ANSI page 1251; CRLF or LF) and written back the same way; the cursor,
// typing, backspace, search; the rows the text makes at a width (long lines wrapped at a space). Pure.
#ifndef NOTEDOC_H
#define NOTEDOC_H

#include <wchar.h>

enum { ND_UTF8, ND_UTF8BOM, ND_ANSI };
enum { ND_MAX = 1 << 20 };   // characters kept (2 MB): a longer file is shown in part, read only

struct NoteDoc {
    wchar_t* t;      // the text, lines ended by '\n' (a CR before it dropped), 0 at t[n]
    int      n, cap;
    int      enc;    // ND_*
    bool     crlf;   // its lines ended by CRLF (the first line end says)
    bool     ro;     // shown in part: never written back
    bool     dirty;  // changed since read / saved
    int      cur;    // the cursor: before t[cur]
};

bool NoteLoad(NoteDoc* d, const char* bytes, int len);   // false: no memory (d empty)
void NoteFree(NoteDoc* d);
int  NoteSave(const NoteDoc* d, char** out);              // its bytes as read (malloc'd, the caller frees); -1: none
bool NoteType(NoteDoc* d, const wchar_t* s, int n);       // at the cursor, the cursor after it; false: read only
void NoteBack(NoteDoc* d);                                // the character before the cursor
int  NoteFind(const NoteDoc* d, const wchar_t* what, int from);   // case aside, on from, round; -1: none

// The part of a found piece (len characters from hit; hit -1: none) in a row s..e: *a..*b; false: none of it there
bool NoteHitIn(int hit, int len, int s, int e, int* a, int* b);

// The clipboard's (the long press): s pasted at the cursor - CRLF and a lone CR a line end, tabs kept, other controls
// out, up to ND_MAX; the characters put (0: none, read only or full). The line holding at (0..n), without its '\n'. The
// text from..to (0..n) with CRLF line ends into out (0-ended; NULL: only counted); its length.
int  NotePaste(NoteDoc* d, const wchar_t* s);
void NoteLineAt(const NoteDoc* d, int at, int* from, int* to);
int  NoteCopy(const NoteDoc* d, int from, int to, wchar_t* out);

// The width of n characters in pixels (the program's font).
typedef int (*NoteWidthFn)(const wchar_t* s, int n, void* ctx);
// The rows at a width: each row's start into starts (cap at most); the count. A row ends at '\n' or where the next
// word would not fit (a word wider than the row - cut where it fills it).
int  NoteRows(const NoteDoc* d, int width, NoteWidthFn w, void* ctx, int* starts, int cap);
int  NoteRowOf(const int* starts, int rows, int at);      // the row holding offset at
int  NoteAtX(const NoteDoc* d, const int* starts, int rows, int row, int x, NoteWidthFn w, void* ctx);  // tap -> offset

#endif
