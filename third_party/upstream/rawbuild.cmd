@echo off
cd /d "%~dp0LibRaw-0.22.3"
call ..\env.cmd
nmake /nologo /f Makefile.msvc "COPT=/EHsc /MT /I. /DWIN32 /O2 /W0 /nologo" lib\libraw_static.lib
exit /b %errorlevel%
