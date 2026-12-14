@echo off
setlocal
call "%~dp0guard.cmd" test %*
exit /b %errorlevel%
