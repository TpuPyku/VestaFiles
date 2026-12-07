# VestaFiles

The file manager of the Lada Vesta head unit (Windows CE 6, 800 × 480): two panels side by side, big buttons for
a finger, VestaHome's look and theme. Closed source; the program itself is free.

- The bar on top: copy, move to the other panel, delete, rename, new folder, properties, all, view, close.
- A long press ticks a file and starts choosing; then a tap ticks or unticks more.
- The volumes (SD card, USB disk, the unit's memory) with their free space; up, back.
- The view: a list, a table or previews; the order by name, type, size or date; hidden files; extensions.
- A long list scrolls with the finger or by its wide scroll bar at the panel's edge: drag the thumb, or tap above
  or below it for a page.
- The unit's own memory (`\ResidentFlash`, `\SDMMC`, `\StorageFlash`) changed only after a red confirmation,
  `\Windows` only read.
- The colours follow the theme and the accent chosen in VestaHome («Настройки → Экран → Тема»), «Как в теме»
  included (VestaCore `vtheme`).

**VestaNote**, the text editor, is the second program here (`VestaNote.exe` beside `VestaFiles.exe`; VestaFiles
opens text files in it): the whole file with the finger scrolling it, long lines wrapped, a tap puts the cursor,
the shared keyboard (a long press: a key's other characters), search, saved as it was read (UTF-8 with or without
its BOM, or 1251; CRLF or LF) with the old file kept as `.bak`. A long press on the text puts the cursor there
and opens the clipboard's menu: paste at the cursor, copy the line, copy all. A new file is saved through "Сохранить как" (its name with the extension on the keyboard, the folder picked from the volumes; a tap on its title names it). A file over a million characters opens read only (its start).

Work in progress: browsing, choosing and the operations work; search and favourite folders come next.

Build: `native\build.bat` (Visual Studio 2005: ARM for the unit, x86 for the PC) -> `VestaFiles\VestaFiles.exe`,
`VestaNote.exe` and their `*PC.exe`; tests: `native\test_*.bat`. Icons: `python tools\make_icons.py`.

Licence: see `LICENSE` (all rights reserved; the compiled program free to use and pass on). VestaCore (`core/`, by
the same author) is used here by the author's permission.

## Support the project

VestaFiles is free. If you like it:

- give the repository a ⭐ star (the **Star** button at the top of the page) — it helps others find it;
- support the development on [Boosty](https://boosty.to/vesta_home) — voluntary, everything stays free.
