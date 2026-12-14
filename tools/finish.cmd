@echo off
setlocal
if not "%~1"=="" exit /b 2
call "%~dp0guard.cmd" finish
exit /b %errorlevel%
