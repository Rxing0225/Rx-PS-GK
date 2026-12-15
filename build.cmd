@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>&1 || goto tools
where rc.exe >nul 2>&1 || goto tools
if defined VSCMD_ARG_TGT_ARCH if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" goto tools
if not exist build mkdir build
set "target=Editor"
set "flags="
if "%~1"=="" goto compile
if /i "%~1"=="commercial" (
    set "target=CommercialTest"
    set "flags=/DMZ_GUI_TEST /DMZ_COMMERCIAL_TEST"
    goto compile
)
if /i "%~1"=="test" (
    set "target=CoreTest"
    set "flags=/DMZ_TEST"
    goto compile
)
if /i "%~1"=="ui" (
    set "target=UiTest"
    set "flags=/DMZ_GUI_TEST"
    goto compile
)
if /i "%~1"=="studio" (
    set "target=StudioTest"
    set "flags=/DMZ_GUI_TEST /DMZ_STUDIO"
    goto compile
)
if /i "%~1"=="perf" (
    set "target=PerfTest"
    set "flags=/DMZ_GUI_TEST /DMZ_PERF"
    goto compile
)
if /i "%~1"=="review" (
    set "target=Review"
    set "flags=/DMZ_GUI_TEST /DMZ_REVIEW"
    goto compile
)
if /i "%~1"=="guide" (
    set "target=Guide"
    set "flags=/DMZ_GUI_TEST /DMZ_GUIDE"
    goto compile
)
echo Usage: build.cmd [test^|ui^|studio^|guide^|perf^|review^|commercial]
exit /b 2

:compile
rc.exe /nologo /fo build\%target%.res src\app.rc
if errorlevel 1 exit /b 1
cl.exe /nologo /Ithird_party /W3 /utf-8 /std:c++17 /EHsc /O2 /MT /DNDEBUG %flags% ^
  /Fo:build\%target%.obj /Fe:build\%target%.exe src\main.cpp build\%target%.res ^
  /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /OPT:REF /OPT:ICF ^
  user32.lib gdi32.lib comdlg32.lib kernel32.lib ole32.lib oleaut32.lib ^
  shell32.lib windowscodecs.lib psapi.lib gdiplus.lib uuid.lib ws2_32.lib third_party\lcms2.lib third_party\libraw_static.lib third_party\tiff.lib third_party\zs.lib
exit /b %errorlevel%

:tools
echo Please run in an x64 Native Tools Command Prompt for VS with the Windows SDK installed.
exit /b 1
