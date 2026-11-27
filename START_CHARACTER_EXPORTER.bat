@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>&1 || (echo Install Python 3.11 or newer from python.org & pause & exit /b 1)
if not exist ".venv\Scripts\python.exe" py -3 -m venv .venv
if errorlevel 1 goto fail
".venv\Scripts\python.exe" -m pip install -r character_tools\requirements.txt
if errorlevel 1 goto fail
".venv\Scripts\python.exe" character_tools\character_gui.py
if errorlevel 1 goto fail
exit /b 0
:fail
echo Failed. Read the error above.
pause
exit /b 1
