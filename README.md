# VestaFiles

The file manager of the Lada Vesta head unit (Windows CE 6, 800 × 480): two panels side by side, big buttons for
a finger, VestaHome's look and theme. Closed source; the program itself is free.

- The bar on top: copy, move to the other panel, delete, rename, new folder, properties, all, view, close.
- A long press ticks a file and starts choosing; then a tap ticks or unticks more.
- The volumes (SD card, USB disk, the unit's memory) with their free space; up, back.
- The view: a list, a table or previews; the order by name, type, size or date; hidden files; extensions.
- The unit's own memory (`\ResidentFlash`, `\SDMMC`, `\StorageFlash`) changed only after a red confirmation,
  `\Windows` only read.

Work in progress (stage 1 of 4): browsing and choosing; the operations come next. VestaNote, the text editor, will
be the second program here.

Build: `native\build.bat` (Visual Studio 2005: ARM for the unit, x86 for the PC) -> `VestaFiles\VestaFiles.exe`
and `VestaFilesPC.exe`; tests: `native\test_*.bat`. Icons: `python tools\make_icons.py`.

Licence: see `LICENSE` (all rights reserved; the compiled program free to use and pass on). VestaCore (`core/`, by
the same author) is used here by the author's permission.

## Support the project

VestaFiles is free. If you like it:

- give the repository a ⭐ star (the **Star** button at the top of the page) — it helps others find it;
- support the development on [Boosty](https://boosty.to/vesta_home) — voluntary, everything stays free.
