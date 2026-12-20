@echo off
rem Builds the game for this PC from your copy of its installer: a double
rem click will do. build.ps1 says what it does and what it can be told.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
set result=%errorlevel%
rem Keeps the window of a double click open, so that it can be read.
set "line=%cmdcmdline:"=%"
echo "%line%" | find /i "%~nx0" >nul && pause
exit /b %result%
