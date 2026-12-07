// vfkeys.h - VestaFiles and VestaNote: the page for typing a name (VestaFiles' "Новое имя" / "Новая папка", VestaNote's
// "Имя файла"): its title, "Отмена", the field and the shared keyboard (VestaCore vkbd) under it, the screen 800 x 480.
// The action key "Готово" is lit for a name (fsops.h FsNameOk).
#ifndef VFKEYS_H
#define VFKEYS_H

#include <windows.h>
#include "vkbd.h"
#include "vtheme.h"

enum { kVfKeyTop = 150 };   // the keys from here down

void VfKeysOpen(VKbd* kb, const wchar_t* text);
// bold: the title; font: the field and the bottom row's words; hint: the keys' others
void VfKeysDraw(HDC dc, VKbd* kb, const wchar_t* title, const VTheme* t, HFONT bold, HFONT font, HFONT hint);
bool VfKeysTap(VKbd* kb, int x, int y);   // above the keys: true - "Отмена"; on the field - its cursor there

#endif
