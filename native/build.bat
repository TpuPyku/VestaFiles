@echo off
rem Builds VestaFiles.exe (Windows CE, ARMv4) and VestaFilesPC.exe (desktop x86, for testing), then VestaNote.exe /
rem VestaNotePC.exe (the text editor, a second exe beside it: note.cpp)
rem with Visual Studio 2005 (Smart Device support + Pocket PC 2003 SDK).
setlocal

if "%VS8%"=="" set VS8=C:\Program Files (x86)\Microsoft Visual Studio 8
set VC=%VS8%\VC
set SDK=%VS8%\SmartDevices\SDK\PocketPC2003
set PATH=%VS8%\Common7\IDE;%VC%\bin;%PATH%
set SRC=files.cpp fsmodel.cpp fsread.cpp fslayout.cpp fsops.cpp fsthumb.cpp vfgdi.cpp vfkeys.cpp
set NSRC=note.cpp notedoc.cpp notename.cpp fsops.cpp fsmodel.cpp fsread.cpp vfgdi.cpp vfkeys.cpp
set OUT=..\VestaFiles
rem TJpgDec (the previews' JPEGs, VestaCore vpic): C, compiled on its own (/TC)
set JPG=..\third_party\tjpgd\tjpgd.c
set JPGINC=/I"." /I"..\third_party\tjpgd"

cd /d "%~dp0"

rem VestaCore (shared with VestaHome, OSMapsCE): a working copy of the VestaCore repo next to this repo if there
rem is one (development: its latest code), otherwise the submodule core\ (a clone from GitHub)
set CORE=%~dp0..\..\VestaCore
if not exist "%CORE%\vtheme.cpp" set CORE=%~dp0..\core
if not exist "%CORE%\vtheme.cpp" goto nocore
echo === VestaCore: %CORE%
set SRC=%SRC% "%CORE%\vtheme.cpp" "%CORE%\vfont.cpp" "%CORE%\vtouch.cpp" "%CORE%\vkeys.cpp" "%CORE%\vkbd.cpp" "%CORE%\vhap.cpp" "%CORE%\vpic.cpp"
set NSRC=%NSRC% "%CORE%\vtheme.cpp" "%CORE%\vfont.cpp" "%CORE%\vtouch.cpp" "%CORE%\vkeys.cpp" "%CORE%\vkbd.cpp" "%CORE%\vclip.cpp"

if not exist obj\arm mkdir obj\arm
if not exist obj\pc  mkdir obj\pc
if not exist obj\armn mkdir obj\armn
if not exist obj\pcn  mkdir obj\pcn
if not exist "%OUT%" mkdir "%OUT%"

echo === icons (files.rc, note.rc: the same .res for the ARM and PC builds)
rc /fo obj\files.res files.rc
if errorlevel 1 goto fail
rc /fo obj\note.res note.rc
if errorlevel 1 goto fail

echo === ARM (Windows CE)
"%VC%\ce\bin\x86_arm\cl.exe" /nologo /O2 /W3 /GS- /TP /c %SRC% /Foobj\arm\ ^
  /DUNICODE /D_UNICODE /DUNDER_CE=0x420 /D_WIN32_WCE=0x420 /DWINCE /DARM /D_ARM_ /DARMV4 /DNDEBUG ^
  /I"%SDK%\Include" /I"%VC%\ce\include" /I"%CORE%" %JPGINC%
if errorlevel 1 goto fail
"%VC%\ce\bin\x86_arm\cl.exe" /nologo /O2 /W3 /GS- /TC /c %JPG% /Foobj\arm\ ^
  /DUNDER_CE=0x420 /D_WIN32_WCE=0x420 /DWINCE /DARM /D_ARM_ /DARMV4 /DNDEBUG /I"%SDK%\Include" /I"%VC%\ce\include"
if errorlevel 1 goto fail
"%VC%\ce\bin\x86_arm\link.exe" /nologo /SUBSYSTEM:WINDOWSCE,4.20 /MACHINE:ARM /OUT:"%OUT%\VestaFiles.exe" ^
  obj\arm\*.obj obj\files.res /LIBPATH:"%SDK%\Lib\armv4" /LIBPATH:"%VC%\ce\lib\armv4" ^
  coredll.lib corelibc.lib /NODEFAULTLIB:oldnames.lib
if errorlevel 1 goto fail

echo === x86 (desktop test build)
"%VC%\bin\cl.exe" /nologo /O2 /W3 /MT /TP /c %SRC% /Foobj\pc\ ^
  /DUNICODE /D_UNICODE /DWIN32 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS ^
  /I"%VC%\include" /I"%VC%\PlatformSDK\Include" /I"%CORE%" %JPGINC%
if errorlevel 1 goto fail
"%VC%\bin\cl.exe" /nologo /O2 /W3 /MT /TC /c %JPG% /Foobj\pc\ /DWIN32 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS ^
  /I"%VC%\include" /I"%VC%\PlatformSDK\Include"
if errorlevel 1 goto fail
"%VC%\bin\link.exe" /nologo /SUBSYSTEM:WINDOWS /OUT:"%OUT%\VestaFilesPC.exe" obj\pc\*.obj obj\files.res ^
  /LIBPATH:"%VC%\lib" /LIBPATH:"%VC%\PlatformSDK\Lib" user32.lib gdi32.lib kernel32.lib
if errorlevel 1 goto fail

echo === VestaNote: ARM
"%VC%\ce\bin\x86_arm\cl.exe" /nologo /O2 /W3 /GS- /TP /c %NSRC% /Foobj\armn\ ^
  /DUNICODE /D_UNICODE /DUNDER_CE=0x420 /D_WIN32_WCE=0x420 /DWINCE /DARM /D_ARM_ /DARMV4 /DNDEBUG ^
  /I"%SDK%\Include" /I"%VC%\ce\include" /I"%CORE%"
if errorlevel 1 goto fail
"%VC%\ce\bin\x86_arm\link.exe" /nologo /SUBSYSTEM:WINDOWSCE,4.20 /MACHINE:ARM /OUT:"%OUT%\VestaNote.exe" ^
  obj\armn\*.obj obj\note.res /LIBPATH:"%SDK%\Lib\armv4" /LIBPATH:"%VC%\ce\lib\armv4" ^
  coredll.lib corelibc.lib /NODEFAULTLIB:oldnames.lib
if errorlevel 1 goto fail
echo === VestaNote: x86
"%VC%\bin\cl.exe" /nologo /O2 /W3 /MT /TP /c %NSRC% /Foobj\pcn\ ^
  /DUNICODE /D_UNICODE /DWIN32 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS ^
  /I"%VC%\include" /I"%VC%\PlatformSDK\Include" /I"%CORE%"
if errorlevel 1 goto fail
"%VC%\bin\link.exe" /nologo /SUBSYSTEM:WINDOWS /OUT:"%OUT%\VestaNotePC.exe" obj\pcn\*.obj obj\note.res ^
  /LIBPATH:"%VC%\lib" /LIBPATH:"%VC%\PlatformSDK\Lib" user32.lib gdi32.lib kernel32.lib
if errorlevel 1 goto fail

echo === OK
exit /b 0
:nocore
echo === VestaCore not found: git submodule update --init (core\) or the sibling repo ..\..\VestaCore
:fail
echo === BUILD FAILED
exit /b 1
