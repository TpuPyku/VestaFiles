// notedoc.cpp - VestaNote's text (notedoc.h).
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "notedoc.h"

enum { kAnsi = 1251 };   // the unit's page (a fixed one: the PC's own may be another)

static int SeqLen(unsigned char c)   // the bytes after a UTF-8 sequence's first, -1: not a first byte
{
    return c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
}

static bool Utf8Ok(const unsigned char* s, int n)   // well formed UTF-8 (a sequence cut at the end allowed)
{
    for (int i = 0; i < n;) {
        int k = SeqLen(s[i]);
        if (k < 0)
            return false;
        for (int j = 1; j <= k && i + j < n; j++)
            if ((s[i + j] & 0xC0) != 0x80)
                return false;
        i += k + 1;
    }
    return true;
}

static bool Room(NoteDoc* d, int need)   // room for need characters and the 0
{
    if (need + 1 <= d->cap)
        return true;
    int cap = (need + 1) * 3 / 2 + 64;
    wchar_t* t = (wchar_t*)realloc(d->t, cap * sizeof(wchar_t));
    if (!t)
        return false;
    d->t = t;
    d->cap = cap;
    return true;
}

static int DropCr(wchar_t* t, int n)   // CRs before '\n' out, in place: the new length
{
    int o = 0;
    for (int i = 0; i < n; i++)
        if (!(t[i] == L'\r' && i + 1 < n && t[i + 1] == L'\n'))
            t[o++] = t[i];
    return o;
}

static bool FirstEndCrlf(const char* b, int n)   // the first line end CRLF (none: CRLF, the CE's own)
{
    const char* lf = (const char*)memchr(b, '\n', n);
    return !lf || (lf > b && lf[-1] == '\r');
}

static bool Decode(NoteDoc* d, const char* b, int n)   // the bytes in its encoding into the text, CRs out
{
    UINT cp = d->enc == ND_ANSI ? kAnsi : CP_UTF8;
    int w = n ? MultiByteToWideChar(cp, 0, b, n, NULL, 0) : 0;
    if (!Room(d, w))
        return false;
    if (w)
        MultiByteToWideChar(cp, 0, b, n, d->t, w);
    d->n = DropCr(d->t, w);
    if (d->n > ND_MAX) {
        d->n = ND_MAX;
        d->ro = true;
    }
    d->t[d->n] = 0;
    return true;
}

bool NoteLoad(NoteDoc* d, const char* bytes, int len)
{
    memset(d, 0, sizeof(*d));
    bool bom = len >= 3 && !memcmp(bytes, "\xEF\xBB\xBF", 3);
    const char* b = bom ? bytes + 3 : bytes;
    int n = bom ? len - 3 : len;
    d->enc = bom ? ND_UTF8BOM : Utf8Ok((const unsigned char*)b, n) ? ND_UTF8 : ND_ANSI;
    d->crlf = FirstEndCrlf(b, n);
    int most = d->enc == ND_ANSI ? ND_MAX : ND_MAX * 3;   // the bytes ND_MAX characters take at most
    d->ro = n > most;
    return Decode(d, b, n < most ? n : most);
}

void NoteFree(NoteDoc* d)
{
    free(d->t);
    memset(d, 0, sizeof(*d));
}

static wchar_t* WithCr(const NoteDoc* d, int* k)   // the text with its line ends as the file's (malloc'd)
{
    int ends = 0;
    for (int i = 0; d->crlf && i < d->n; i++)
        ends += d->t[i] == L'\n';
    wchar_t* w = (wchar_t*)malloc((d->n + ends + 1) * sizeof(wchar_t));
    *k = 0;
    for (int i = 0; w && i < d->n; i++) {
        if (d->crlf && d->t[i] == L'\n')
            w[(*k)++] = L'\r';
        w[(*k)++] = d->t[i];
    }
    return w;
}

static int Encode(const NoteDoc* d, const wchar_t* w, int k, char** out)   // k characters into its bytes, its BOM
{
    UINT cp = d->enc == ND_ANSI ? kAnsi : CP_UTF8;
    int bom = d->enc == ND_UTF8BOM ? 3 : 0, n = k ? WideCharToMultiByte(cp, 0, w, k, NULL, 0, NULL, NULL) : 0;
    char* b = (char*)malloc(bom + n + 1);
    if (!b)
        return -1;
    memcpy(b, "\xEF\xBB\xBF", bom);
    if (n)
        WideCharToMultiByte(cp, 0, w, k, b + bom, n, NULL, NULL);
    *out = b;
    return bom + n;
}

int NoteSave(const NoteDoc* d, char** out)
{
    *out = NULL;
    int k = 0;
    wchar_t* w = d->ro ? NULL : WithCr(d, &k);
    int n = w ? Encode(d, w, k, out) : -1;
    free(w);
    return n;
}

bool NoteType(NoteDoc* d, const wchar_t* s, int n)
{
    if (d->ro || !Room(d, d->n + n))
        return false;
    memmove(d->t + d->cur + n, d->t + d->cur, (d->n - d->cur + 1) * sizeof(wchar_t));
    memcpy(d->t + d->cur, s, n * sizeof(wchar_t));
    d->n += n;
    d->cur += n;
    d->dirty = true;
    return true;
}

void NoteBack(NoteDoc* d)
{
    if (d->ro || d->cur <= 0)
        return;
    memmove(d->t + d->cur - 1, d->t + d->cur, (d->n - d->cur + 1) * sizeof(wchar_t));
    d->n--;
    d->cur--;
    d->dirty = true;
}

static int Clean(const wchar_t* s, wchar_t* out, int room)   // the pasted text cleaned into out, room at most
{
    int o = 0;
    for (; *s && o < room; s++) {
        if (*s == L'\r' && s[1] == L'\n')
            continue;   // (its '\n' next)
        wchar_t c = *s == L'\r' ? L'\n' : *s;
        if (c >= L' ' || c == L'\n' || c == L'\t')
            out[o++] = c;
    }
    return o;
}

int NotePaste(NoteDoc* d, const wchar_t* s)
{
    int room = ND_MAX - d->n, len = (int)wcslen(s);
    int k = len < room ? len : room;   // (cleaned, it is never longer)
    wchar_t* c = k > 0 ? (wchar_t*)malloc(k * sizeof(wchar_t)) : NULL;
    int n = c ? Clean(s, c, k) : 0;
    bool ok = n && NoteType(d, c, n);   // (read only: not typed)
    free(c);
    return ok ? n : 0;
}

void NoteLineAt(const NoteDoc* d, int at, int* from, int* to)
{
    int s = at;
    while (s > 0 && d->t[s - 1] != L'\n')
        s--;
    int e = at;
    while (e < d->n && d->t[e] != L'\n')
        e++;
    *from = s;
    *to = e;
}

int NoteCopy(const NoteDoc* d, int from, int to, wchar_t* out)
{
    int o = 0;
    for (int i = from; i < to; i++) {
        if (d->t[i] == L'\n') {
            if (out)
                out[o] = L'\r';
            o++;
        }
        if (out)
            out[o] = d->t[i];
        o++;
    }
    if (out)
        out[o] = 0;
    return o;
}

static wchar_t Fold(wchar_t c)   // case aside: Latin and Cyrillic (the CE's CRT knows only ASCII's)
{
    if ((c >= L'A' && c <= L'Z') || (c >= 0x410 && c <= 0x42F))
        return (wchar_t)(c + 0x20);
    return c == 0x401 ? (wchar_t)0x451 : c;
}

static bool SameAt(const NoteDoc* d, int at, const wchar_t* what, int k)
{
    for (int j = 0; j < k; j++)
        if (Fold(d->t[at + j]) != Fold(what[j]))
            return false;
    return true;
}

bool NoteHitIn(int hit, int len, int s, int e, int* a, int* b)
{
    *a = hit > s ? hit : s;
    *b = hit + len < e ? hit + len : e;
    return hit >= 0 && *a < *b;
}

int NoteFind(const NoteDoc* d, const wchar_t* what, int from)
{
    int k = (int)wcslen(what), last = d->n - k;
    if (!k || last < 0)
        return -1;
    for (int i = 0; i <= last; i++) {   // from `from` on, then round from the start
        int at = (from + i) % (last + 1);
        if (SameAt(d, at, what, k))
            return at;
    }
    return -1;
}

// One row from s: where the next one starts (n: the text ends here)
static int RowEnd(const NoteDoc* d, int s, int width, NoteWidthFn w, void* ctx)
{
    int x = 0, brk = -1, i = s;
    for (; i < d->n && d->t[i] != L'\n'; i++) {
        int cw = w(d->t + i, 1, ctx);
        if (d->t[i] == L' ') {   // a space hangs past the edge: the row may end after it
            brk = i + 1;
        } else if (x + cw > width && i > s) {
            break;
        }
        x += cw;
    }
    if (i >= d->n)
        return d->n;
    return d->t[i] == L'\n' ? i + 1 : brk > s ? brk : i;
}

int NoteRows(const NoteDoc* d, int width, NoteWidthFn w, void* ctx, int* starts, int cap)
{
    int rows = 0, s = 0;
    while (rows < cap) {
        starts[rows++] = s;
        int next = RowEnd(d, s, width, w, ctx);
        if (next >= d->n && (next == s || d->t[next - 1] != L'\n'))
            break;
        s = next;
    }
    return rows;
}

int NoteRowOf(const int* starts, int rows, int at)
{
    int lo = 0, hi = rows - 1;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (starts[mid] <= at)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

int NoteAtX(const NoteDoc* d, const int* starts, int rows, int row, int x, NoteWidthFn w, void* ctx)
{
    int s = starts[row], e = row + 1 < rows ? starts[row + 1] : d->n;
    if (e > s && (d->t[e - 1] == L'\n' || (d->t[e - 1] == L' ' && row + 1 < rows)))
        e--;   // before the line's end or a wrapped row's space
    int px = 0;
    for (int i = s; i < e; i++) {
        int cw = w(d->t + i, 1, ctx);
        if (x < px + cw / 2)
            return i;
        px += cw;
    }
    return e;
}
