@echo off
setlocal
call "%~dp0guard.cmd" build %*
exit /b %errorlevel%
