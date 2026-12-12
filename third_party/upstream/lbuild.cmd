@echo off
cd /d "%~dp0"
call env.cmd
if not exist l mkdir l
cd l
cl /nologo /W0 /MP4 /c /MT /O2 /I..\Little-CMS-lcms2.20\include ..\Little-CMS-lcms2.20\src\*.c
if errorlevel 1 exit /b 1
lib /nologo /out:lcms2.lib *.obj
