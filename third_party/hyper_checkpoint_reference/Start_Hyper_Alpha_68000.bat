@echo off
setlocal
set "HYPER_CPU=68000"
call "%~dp0Start_Hyper_Alpha.bat"
exit /b %ERRORLEVEL%
