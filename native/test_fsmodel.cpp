// VestaFiles' panel model (fsmodel.h) on the PC: paths, what may be changed, the entries, their order, the choice.
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "fsmodel.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static bool Joined(const wchar_t* dir, const wchar_t* name, const wchar_t* want)
{
    wchar_t out[kFsPath];
    return FsJoin(dir, name, out) && !wcscmp(out, want);
}

static bool Up(const wchar_t* path, const wchar_t* dir, const wchar_t* child)
{
    wchar_t d[kFsPath], c[kFsPath];
    return FsUp(path, d, c) && !wcscmp(d, dir) && !wcscmp(c, child);
}

static void TestPaths()
{
    Check(Joined(L"\\", L"SDMemory", L"\\SDMemory"), "join: the root");
    Check(Joined(L"\\SDMemory", L"a.mp3", L"\\SDMemory\\a.mp3"), "join: a folder");
    Check(Joined(L"C:\\", L"a", L"C:\\a"), "join: a PC drive's root");
    wchar_t longName[kFsPath], out[kFsPath];
    for (int i = 0; i < kFsPath - 5; i++)
        longName[i] = L'x';
    longName[kFsPath - 5] = 0;
    Check(!FsJoin(L"\\SDMemory", longName, out), "join: too long");
    Check(FsJoin(L"\\", longName, out), "join: just fits");

    Check(Up(L"\\SDMemory\\a\\b", L"\\SDMemory\\a", L"b"), "up: a folder");
    Check(Up(L"\\SDMemory", L"\\", L"SDMemory"), "up: to the root");
    Check(Up(L"C:\\a", L"C:\\", L"a"), "up: to a PC drive's root");
    wchar_t d[kFsPath], c[kFsPath];
    Check(!FsUp(L"\\", d, c), "up: not past the root");
    Check(!FsUp(L"C:\\", d, c), "up: not past a drive's root");
    Check(FsIsRoot(L"\\") && FsIsRoot(L"C:\\") && !FsIsRoot(L"\\SDMemory"), "root");

    Check(FsExt(L"a.mp3") == 1, "ext: one dot");
    Check(FsExt(L"a.b.txt") == 3, "ext: the last dot");
    Check(FsExt(L"readme") == -1, "ext: none");
    Check(FsExt(L".profile") == -1, "ext: a leading dot is the name");
    Check(FsExt(L"a.") == -1, "ext: nothing after the dot");
}

static void TestGuard()
{
    Check(FsGuard(L"\\SDMemory\\a") == FSG_FREE, "guard: the card");
    Check(FsGuard(L"\\sdmemory\\a\\b") == FSG_FREE, "guard: any case");
    Check(FsGuard(L"\\SDMemory2\\a") == FSG_FREE, "guard: a second card");
    Check(FsGuard(L"\\USBDevice\\a") == FSG_FREE, "guard: the USB disk");
    Check(FsGuard(L"\\ResidentFlash\\VestaHome") == FSG_WARN, "guard: the partition");
    // the user's disks (the user 2026-11-28: "это пользовательские диски, зачем их блокировать"), the emulator's too
    Check(FsGuard(L"\\SDMMC\\VestaLaunch\\a") == FSG_FREE, "guard: the built-in card - the user's");
    Check(FsGuard(L"\\StorageFlash\\a") == FSG_FREE, "guard: the built-in memory - the user's");
    Check(FsGuard(L"\\StaticStore\\a") == FSG_FREE && FsGuard(L"\\staticstore\\a") == FSG_FREE,
          "guard: the emulator's store - the user's");
    Check(FsGuard(L"\\StaticStore") == FSG_FIXED, "guard: the emulator's store's own folder");
    Check(FsGuard(L"\\StaticStore2\\a") == FSG_WARN, "guard: the emulator's store takes no digits");
    Check(FsMay(L"\\SDMMC\\a", true) == FSA_YES && FsMay(L"\\StorageFlash\\a", true) == FSA_YES,
          "may: the user's disks while protected");
    Check(FsGuard(L"\\SDMemoryX\\a") == FSG_WARN, "guard: only a card's own name");
    Check(FsGuard(L"\\a.txt") == FSG_WARN, "guard: a file at the root");
    Check(FsGuard(L"\\Windows") == FSG_SYS, "guard: \\Windows");
    Check(FsGuard(L"\\WINDOWS\\x.dll") == FSG_SYS, "guard: in \\Windows");
    Check(FsGuard(L"\\Windowsy\\x") == FSG_WARN, "guard: \\Windows' name only");
    Check(FsGuard(L"\\") == FSG_FIXED, "guard: the root itself");
    Check(FsGuard(L"\\SDMemory") == FSG_FIXED, "guard: a card's own folder");
    Check(FsGuard(L"\\ResidentFlash") == FSG_FIXED, "guard: a volume's own folder");
    Check(FsGuard(L"C:\\a") == FSG_FREE, "guard: a PC folder");
    Check(FsGuard(L"C:\\") == FSG_FIXED, "guard: a PC drive's root");
    Check(FsGuard(L"C:\\Windows\\a") == FSG_SYS, "guard: the PC's Windows");

    // what may be done there: the protection on (the default) - the unit's memory and \Windows read only
    Check(FsMay(L"\\SDMemory\\a", true) == FSA_YES && FsMay(L"\\SDMemory\\a", false) == FSA_YES, "may: the card");
    Check(FsMay(L"\\ResidentFlash\\a", true) == FSA_NO, "may: protected - read only");
    Check(FsMay(L"\\ResidentFlash\\a", false) == FSA_ASK, "may: unprotected - asked first");
    Check(FsMay(L"\\Windows\\a", true) == FSA_NO && FsMay(L"\\Windows\\a", false) == FSA_ASK, "may: \\Windows");
    Check(FsMay(L"\\a.txt", true) == FSA_NO && FsMay(L"\\a.txt", false) == FSA_ASK, "may: the root's files");
    Check(FsMay(L"\\SDMemory", false) == FSA_NO && FsMay(L"\\", false) == FSA_NO, "may: never a volume or the root");
}

static void Fill(FsList* l)
{
    FsListClear(l);
    FsListAdd(l, L"b.txt", FILE_ATTRIBUTE_NORMAL, 300, 20);
    FsListAdd(l, L"Zeta", FILE_ATTRIBUTE_DIRECTORY, 0, 10);
    FsListAdd(l, L"a.mp3", FILE_ATTRIBUTE_NORMAL, 5000, 30);
    FsListAdd(l, L"alpha", FILE_ATTRIBUTE_DIRECTORY, 0, 40);
    FsListAdd(l, L"C.TXT", FILE_ATTRIBUTE_NORMAL, 10, 5);
}

static bool Order(const FsList* l, const wchar_t* a, const wchar_t* b, const wchar_t* c, const wchar_t* d,
                  const wchar_t* e)
{
    const wchar_t* want[5] = { a, b, c, d, e };
    if (l->n != 5)
        return false;
    for (int i = 0; i < 5; i++)
        if (wcscmp(FsName(l, i), want[i]))
            return false;
    return true;
}

static void TestList()
{
    FsList l;
    FsListInit(&l);
    Fill(&l);
    Check(l.n == 5 && FsIsDir(&l, 1) && !FsIsDir(&l, 0), "list: added");
    FsListSort(&l, FSS_NAME, false);
    Check(Order(&l, L"alpha", L"Zeta", L"a.mp3", L"b.txt", L"C.TXT"), "sort: name, folders first, any case");
    FsListSort(&l, FSS_NAME, true);
    Check(Order(&l, L"Zeta", L"alpha", L"C.TXT", L"b.txt", L"a.mp3"), "sort: name back, folders still first");
    FsListSort(&l, FSS_EXT, false);
    Check(Order(&l, L"alpha", L"Zeta", L"a.mp3", L"b.txt", L"C.TXT"), "sort: type, then name");
    FsListSort(&l, FSS_SIZE, false);
    Check(Order(&l, L"alpha", L"Zeta", L"C.TXT", L"b.txt", L"a.mp3"), "sort: size");
    FsListSort(&l, FSS_SIZE, true);
    Check(Order(&l, L"alpha", L"Zeta", L"a.mp3", L"b.txt", L"C.TXT"), "sort: size back (folders by name)");
    FsListSort(&l, FSS_TIME, false);
    Check(Order(&l, L"Zeta", L"alpha", L"C.TXT", L"b.txt", L"a.mp3"), "sort: time, folders by time too");
    FsListSort(&l, FSS_TIME, true);
    Check(Order(&l, L"alpha", L"Zeta", L"a.mp3", L"b.txt", L"C.TXT"), "sort: newest first");

    for (int i = 0; i < 3000; i++) {   // the pool and the entries grow
        wchar_t name[32];
        swprintf(name, 32, L"file%04d.dat", i);
        if (!FsListAdd(&l, name, 0, i, i))
            break;
    }
    Check(l.n == 3005 && !wcscmp(FsName(&l, 3004), L"file2999.dat") && !wcscmp(FsName(&l, 0), L"alpha"),
          "list: grows, names kept");
    FsListClear(&l);
    Check(l.n == 0 && l.used == 0, "list: cleared");
    bool full = true;
    for (int i = 0; i < kFsMaxEntries + 1; i++)
        full = FsListAdd(&l, L"x", 0, 0, 0);
    Check(!full && l.n == kFsMaxEntries, "list: no more than kFsMaxEntries");
    FsListFree(&l);
    Check(l.n == 0 && !l.e && !l.pool, "list: freed");
}

static bool Shown(const wchar_t* name, bool dir, bool hide, const wchar_t* want)
{
    wchar_t out[64];
    FsShown(name, dir, hide, out, 64);
    return !wcscmp(out, want);
}

static bool Size(u64 size, const wchar_t* want)
{
    wchar_t out[32];
    FsSizeText(size, out, 32);
    return !wcscmp(out, want);
}

static void TestText()
{
    Check(Shown(L"song.mp3", false, true, L"song"), "shown: ext hidden");
    Check(Shown(L"song.mp3", false, false, L"song.mp3"), "shown: ext kept");
    Check(Shown(L"my.dir", true, true, L"my.dir"), "shown: a folder whole");
    Check(Shown(L".profile", false, true, L".profile"), "shown: a leading dot kept");
    wchar_t cut[5];
    FsShown(L"abcdefgh", false, false, cut, 5);
    Check(!wcscmp(cut, L"abcd"), "shown: cut to cap");

    Check(Size(0, L"0 \x0411"), "size: 0");
    Check(Size(1023, L"1023 \x0411"), "size: bytes");
    Check(Size(1536, L"1,5 \x041a\x0411"), "size: KB with a tenth");
    Check(Size(1024 * 1024 * 12, L"12 \x041c\x0411"), "size: MB whole past 10");
    Check(Size(10 * 1024 - 1, L"10 \x041a\x0411"), "size: rounds to 10");
    Check(Size((u64)1024 * 1024 * 1024 * 5 / 4, L"1,3 \x0413\x0411"), "size: GB");
    Check(Size((u64)1024 * 1024 * 1024 * 1024 * 3, L"3 \x0422\x0411"), "size: TB");
}

static bool Label(const wchar_t* name, const wchar_t* want)
{
    wchar_t out[32];
    FsVolLabel(name, out, 32);
    return !wcscmp(out, want);
}

static void TestVolumes()
{
    Check(FsVolKind(L"SDMemory") == FSV_SD && FsVolKind(L"sdmemory2") == FSV_SD, "vol: the card");
    Check(FsVolKind(L"USBDevice") == FSV_USB, "vol: USB");
    Check(FsVolKind(L"ResidentFlash") == FSV_FLASH && FsVolKind(L"SDMMC") == FSV_FLASH &&
          FsVolKind(L"C:") == FSV_FLASH, "vol: the memory");
    Check(Label(L"SDMemory", L"SD-\x043a\x0430\x0440\x0442\x0430"), "label: the card");
    Check(Label(L"SDMemory2", L"SD-\x043a\x0430\x0440\x0442\x0430 2"), "label: a second card");
    Check(Label(L"USBDevice", L"USB-\x0434\x0438\x0441\x043a"), "label: USB");
    Check(Label(L"SDMMC", L"\x0412\x0441\x0442\x0440\x043e\x0435\x043d\x043d\x0430\x044f \x043a\x0430\x0440\x0442\x0430"),
          "label: the built-in card");
    Check(Label(L"StorageFlash", L"\x041f\x0430\x043c\x044f\x0442\x044c"), "label: the built-in memory");
    Check(Label(L"ResidentFlash", L"ResidentFlash"), "label: as it is");
    wchar_t cut[4];
    FsVolLabel(L"USBDevice", cut, 4);
    Check(!wcscmp(cut, L"USB"), "label: cut");
}

static void TestTypes()
{
    Check(FsTypeOf(L"a.MP3") == FST_MUSIC && FsTypeOf(L"b.flac") == FST_MUSIC && FsTypeOf(L"c.m4a") == FST_MUSIC,
          "type: music");
    Check(FsTypeOf(L"a.jpg") == FST_IMAGE && FsTypeOf(L"a.JPEG") == FST_IMAGE && FsTypeOf(L"a.png") == FST_IMAGE,
          "type: pictures");
    Check(FsTypeOf(L"a.mp4") == FST_VIDEO && FsTypeOf(L"a.avi") == FST_VIDEO && FsTypeOf(L"a.mkv") == FST_VIDEO,
          "type: video");
    Check(FsTypeOf(L"a.txt") == FST_TEXT && FsTypeOf(L"VestaHome.ini") == FST_TEXT && FsTypeOf(L"a.cfg") == FST_TEXT,
          "type: text");
    Check(FsTypeOf(L"a.zip") == FST_ARCHIVE && FsTypeOf(L"a.cab") == FST_ARCHIVE, "type: archives");
    Check(FsTypeOf(L"VestaHome.exe") == FST_EXE, "type: a program");
    Check(FsTypeOf(L"a.dll") == FST_FILE && FsTypeOf(L"readme") == FST_FILE && FsTypeOf(L"a.mp3x") == FST_FILE &&
          FsTypeOf(L".mp3") == FST_FILE, "type: the others");
}

static void TestPick()
{
    FsList l;
    FsListInit(&l);
    Fill(&l);
    FsPick p = { false, 0 };
    Check(FsPickTap(&l, &p, 2) == FSP_OPEN && !p.on && !l.e[2].sel, "pick: a tap opens");
    FsPickLong(&l, &p, 2);
    Check(p.on && p.n == 1 && l.e[2].sel, "pick: a long press ticks, choosing");
    Check(FsPickTap(&l, &p, 4) == FSP_TOGGLED && p.n == 2 && l.e[4].sel, "pick: then a tap ticks");
    FsPickLong(&l, &p, 4);
    Check(p.n == 2 && l.e[4].sel, "pick: a long press on a ticked one keeps it");
    Check(FsPickTap(&l, &p, 2) == FSP_TOGGLED && p.n == 1 && !l.e[2].sel && p.on, "pick: a tap unticks");
    Check(FsPickTap(&l, &p, 4) == FSP_TOGGLED && p.n == 0 && !p.on, "pick: the last untick ends choosing");
    Check(FsPickTap(&l, &p, 4) == FSP_OPEN && !l.e[4].sel, "pick: opens again");
    FsPickAll(&l, &p);
    Check(p.on && p.n == 5 && l.e[0].sel && l.e[4].sel, "pick: all");
    FsPickNone(&l, &p);
    Check(!p.on && p.n == 0 && !l.e[0].sel && !l.e[4].sel, "pick: none");
    FsListClear(&l);
    FsPickAll(&l, &p);
    Check(!p.on && p.n == 0, "pick: all of nothing");
    FsListFree(&l);
}

static void TestEdges()   // (the mutator's survivors 27.11)
{
    wchar_t name[kFsPath], out[kFsPath], d[kFsPath], c[kFsPath];
    for (int i = 0; i < kFsPath; i++)
        name[i] = L'n';
    name[kFsPath - 11] = 0;   // "\SDMemory" (9) + "\" + 249 = 259: fits
    Check(FsJoin(L"\\SDMemory", name, out) && wcslen(out) == kFsPath - 1, "join: the last place");
    name[kFsPath - 11] = L'n';
    name[kFsPath - 10] = 0;
    Check(!FsJoin(L"\\SDMemory", name, out), "join: one over");
    name[kFsPath - 11] = 0;   // "\SDMemory\" (10) + 249: the slash not added again
    Check(FsJoin(L"\\SDMemory\\", name, out) && wcslen(out) == kFsPath - 1, "join: the dir's own slash");
    Check(!FsUp(L"abc", d, c), "up: no slash");
    Check(Up(L"\\a\\b", L"\\a", L"b"), "up: a short folder is not a drive");
    Check(FsExt(L"a.b") == 1, "ext: one letter");

    Check(FsGuard(L"\\SDMemory9\\a") == FSG_FREE && FsGuard(L"\\SDMemory0\\a") == FSG_FREE, "guard: card digits");
    Check(FsGuard(L"\\SDMemory:\\a") == FSG_WARN && FsGuard(L"\\SDMemory/\\a") == FSG_WARN, "guard: not digits");
    Check(FsGuard(L"\\USBDevice2\\a") == FSG_FREE && FsGuard(L"\\USBDevice2") == FSG_FIXED, "guard: a second USB");
    Check(FsGuard(L"\\SDMMC") == FSG_FIXED && FsGuard(L"\\StorageFlash") == FSG_FIXED && FsGuard(L"\\Other") == FSG_WARN,
          "guard: the volumes' own folders only");
    Check(FsGuard(L"\\Windows2\\x") == FSG_WARN, "guard: \\Windows takes no digits");
    Check(FsGuard(L"\\SDMMC2") == FSG_WARN && FsGuard(L"\\ResidentFlash1") == FSG_WARN &&
          FsGuard(L"\\StorageFlash1") == FSG_WARN, "guard: the built-in volumes take no digits");
    Check(FsVolKind(L"SDMemory0") == FSV_SD, "vol: digit 0");
    Check(FsTypeOf(L"a.mp3abcdefgh") == FST_FILE && FsTypeOf(L"a.flacflac") == FST_FILE, "type: a long extension");
    Check(FsVolKind(L"SDMemory9") == FSV_SD && FsVolKind(L"SDMemory:") == FSV_FLASH &&
          FsVolKind(L"SDMemoryX") == FSV_FLASH && FsVolKind(L"USBDevice/") == FSV_FLASH, "vol: digits only");
    Check(FsTypeOf(L"x.json") == FST_TEXT && FsTypeOf(L"x.mpeg") == FST_VIDEO, "type: four letters");

    FsList l;
    FsListInit(&l);
    FsListAdd(&l, L"b", 0, 7, 1);
    FsListAdd(&l, L"a", 0, 7, 1);
    FsListAdd(&l, L"c.zip", 0, 7, 1);
    FsListAdd(&l, L"d.mp3", 0, 7, 1);
    FsListSort(&l, FSS_SIZE, false);
    Check(!wcscmp(FsName(&l, 0), L"a") && !wcscmp(FsName(&l, 1), L"b"), "sort: a size tie by name");
    FsListSort(&l, FSS_TIME, true);
    Check(!wcscmp(FsName(&l, 0), L"a") && !wcscmp(FsName(&l, 3), L"d.mp3"), "sort: a time tie by name");
    FsListSort(&l, FSS_EXT, false);
    Check(!wcscmp(FsName(&l, 0), L"a") && !wcscmp(FsName(&l, 1), L"b") && !wcscmp(FsName(&l, 2), L"d.mp3") &&
          !wcscmp(FsName(&l, 3), L"c.zip"), "sort: type - none first, then mp3, zip");
    FsListSort(&l, FSS_NAME, false);
    Check(!wcscmp(FsName(&l, 2), L"c.zip") && !wcscmp(FsName(&l, 3), L"d.mp3"), "sort: name is not type");
    FsListClear(&l);
    FsListAdd(&l, L"one", 0, 0, 0);
    FsPick p = { false, 0 };
    FsPickAll(&l, &p);
    Check(p.on && p.n == 1, "pick: all of one");
    FsListFree(&l);

    wchar_t cut[5];
    FsShown(L"abcd", false, false, cut, 5);
    Check(!wcscmp(cut, L"abcd"), "shown: just fits");
    Check(Size(1024, L"1 \x041a\x0411"), "size: one KB");
    Check(Size(9728, L"9,5 \x041a\x0411"), "size: 9,5");
    Check(Size(10752, L"11 \x041a\x0411"), "size: rounds half up");
    Check(Size((u64)1024 * 1024 * 1024 * 1024 * 1024, L"1024 \x0422\x0411"), "size: TB the largest");
}

int main()
{
    TestPaths();
    TestGuard();
    TestList();
    TestText();
    TestVolumes();
    TestTypes();
    TestPick();
    TestEdges();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}
