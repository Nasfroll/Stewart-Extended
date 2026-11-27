@echo off
setlocal
cd /d "%~dp0"
where cmake >nul 2>nul || (echo Install CMake and Visual Studio 2022 C++ Build Tools. & exit /b 1)
if not exist "deps\glfw\CMakeLists.txt" goto deps
if not exist "deps\glm\CMakeLists.txt" goto deps
if not exist "deps\imgui\imgui.cpp" goto deps
if not exist "deps\stb\stb_image_write.h" goto deps
if not exist "deps\pfd\portable-file-dialogs.h" goto deps
goto configure
:deps
where git >nul 2>nul || (echo Install Git and initialize submodules. & exit /b 1)
git submodule update --init --recursive
if errorlevel 1 goto fail
:configure
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto fail
cmake --build build --config Release --parallel 4
if errorlevel 1 goto fail
if not exist "build\Release\Stewart.exe" goto fail
echo Build complete: build\Release\Stewart.exe
exit /b 0
:fail
echo Build failed. Review the CMake or compiler error above.
exit /b 1
