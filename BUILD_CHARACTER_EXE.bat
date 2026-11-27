@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>&1 || (echo Install Python 3.11 or newer from python.org & pause & exit /b 1)
if not exist ".venv\Scripts\python.exe" py -3 -m venv .venv
if errorlevel 1 goto fail
".venv\Scripts\python.exe" -m pip install -r character_tools\requirements.txt pyinstaller
if errorlevel 1 goto fail
".venv\Scripts\python.exe" -m PyInstaller --noconfirm --clean --onefile --windowed --name StewartCharacterExporter character_tools\character_gui.py
if errorlevel 1 goto fail
echo Done: dist\StewartCharacterExporter.exe
pause
exit /b 0
:fail
echo Build failed. Read the error above.
pause
exit /b 1
