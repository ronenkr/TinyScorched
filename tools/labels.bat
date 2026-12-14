@echo off
rem labels.bat "<cl flags>"  -> per-function compressed sizes (Crinkler FAST)
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul 2>nul
cd /d %~dp0..
cl /nologo /c /GS- /Gy /GR- /W3 %~1 /Fobuild\probe.obj tinyturbo.c >build\probe_cl.txt || (type build\probe_cl.txt & exit /b 1)
tools\crinkler.exe /OUT:build\probe.exe /SUBSYSTEM:WINDOWS /COMPMODE:FAST /UNSAFEIMPORT /TRANSFORM:CALLS /PRINT:LABELS kernel32.lib user32.lib gdi32.lib winmm.lib build\probe.obj > build\labels.txt
findstr /R /C:"^    _[a-zA-Z]" /C:"Final file size" /C:"^  \.[a-z]*data" build\labels.txt
