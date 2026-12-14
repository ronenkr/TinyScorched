@echo off
rem Build TINY TURBO 4K.
rem   build.bat            -> tinyturbo.exe (safe imports, SLIM feature set, Crinkler VERYSLOW, about 1 minute)
rem   build.bat tiny       -> tinyturbo_tiny.exe (/TINYIMPORT, full features: texture detail + spoken countdown and "finish")
rem   build.bat test N     -> build\test.exe (headless autopilot test on track N, writes BMP shots + log)
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d %~dp0
if not exist build mkdir build
set CFLAGS=/nologo /c /Os /Oi /GS- /Gy /GR- /fp:fast /arch:IA32 /W3 /FAs
set LIBS=kernel32.lib user32.lib gdi32.lib winmm.lib ole32.lib
if "%1"=="test" goto test
set OUT=tinyturbo.exe
set FEAT=/DSLIM
if "%1"=="tiny" set OUT=tinyturbo_tiny.exe
if "%1"=="tiny" set FEAT=
if "%1"=="tiny" set EXTRA=/TINYIMPORT
cl %CFLAGS% %FEAT% /Fabuild\tinyturbo.asm /Fobuild\tinyturbo.obj tinyturbo.c || exit /b 1
tools\crinkler.exe /OUT:%OUT% /SUBSYSTEM:WINDOWS /COMPMODE:VERYSLOW /UNALIGNCODE /HASHSIZE:200 /HASHTRIES:300 /ORDERTRIES:6000 /UNSAFEIMPORT /REPLACEDLL:ole32=combase /TRANSFORM:CALLS /REPORT:build\report.html %EXTRA% %LIBS% build\tinyturbo.obj || exit /b 1
goto :eof
:test
cl %CFLAGS% /DTEST /DTTRACK=%2 /Fabuild\test.asm /Fobuild\test.obj tinyturbo.c || exit /b 1
tools\crinkler.exe /OUT:build\test.exe /SUBSYSTEM:WINDOWS /COMPMODE:INSTANT /UNSAFEIMPORT %LIBS% build\test.obj || exit /b 1
