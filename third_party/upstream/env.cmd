@echo off
where cl.exe >nul 2>&1
if errorlevel 1 echo Run from Visual Studio x64 Native Tools command prompt.
exit /b %errorlevel%
