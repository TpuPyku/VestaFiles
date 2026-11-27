// fsops.h - VestaFiles: the operations on files (stage 2, PLAN.md): copy, move, delete, a whole folder's size; the
// names (a new one checked, a free one for "keep both"). No window: the screen runs FsOpRun in a thread of its own and
// reads the progress (test_fsops on a PC folder). One writer each: the operation writes the progress and its result,
// the screen only `cancel` (and answers `ask`).
#ifndef FSOPS_H
#define FSOPS_H

#include "fsmodel.h"

// ---- names
// A name for a new file or folder: not empty, not "." / "..", none of \ / : * ? " < > |, no ending dot or space
// (CE and FAT refuse them), shorter than kFsPath. false - not one.
bool FsNameOk(const wchar_t* name);
// "keep both": the first of "a (2).txt", "a (3).txt"... not in dir; false - none up to 999 (or too long).
bool FsFreeName(const wchar_t* dir, const wchar_t* name, wchar_t* out);
bool FsInside(const wchar_t* path, const wchar_t* dir);   // path is dir or below it (any case)

// ---- an operation
enum { FSO_COPY, FSO_MOVE, FSO_DELETE, FSO_SIZE };
enum { FSC_REPLACE, FSC_SKIP, FSC_BOTH, FSC_CANCEL };   // a name already at the target: what to do
enum { FSR_DONE, FSR_CANCELLED, FSR_ERRORS };

struct FsOp;
// Asked when the target has the name: FSC_*; *all - the same for the rest without asking.
typedef int (*FsAsk)(FsOp* op, const wchar_t* target, bool* all);

struct FsOp {
    int            kind;              // FSO_*
    const wchar_t* srcs;              // the sources' full paths, zero-separated, an empty one ends them
    wchar_t        dest[kFsPath];     // the target folder (copy, move)
    FsAsk          ask;
    void*          user;
    volatile bool  cancel;            // the screen's: stop at the next piece
    // the operation's
    volatile u64   doneB, totalB;     // bytes (the size: totalB the folder's)
    volatile int   doneN, totalN;     // files (the size: files and folders, dirs)
    volatile int   dirs;
    volatile int   errors;
    wchar_t        cur[kFsPath];      // the file in work (the screen shows it as it is: torn text is harmless)
    wchar_t        err[kFsPath];      // the first failed path
    int            policy;            // FSC_* for all after "for all"; -1 ask
};

void FsOpInit(FsOp* op, int kind, const wchar_t* srcs, const wchar_t* dest);
int  FsOpRun(FsOp* op);   // FSR_*; the moved / deleted sources gone, a cancelled copy's half file removed

#endif
