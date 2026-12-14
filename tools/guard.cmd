@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
if not defined PYTHON (
 set PYTHON=python
 if exist "%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe" set PYTHON=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe
)
"%PYTHON%" -B -X utf8 tools\guard.py %*
exit /b %errorlevel%
