@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
if not exist "%~dp0build" mkdir "%~dp0build"
cl /nologo /EHsc /std:c++14 "%~dp0test_math.cpp" /Fo:"%~dp0build\test_math.obj" /Fe:"%~dp0build\test_math.exe"
if errorlevel 1 exit /b 1
"%~dp0build\test_math.exe"
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++14 "%~dp0test_stack_watermark.cpp" /Fo:"%~dp0build\test_stack_watermark.obj" /Fe:"%~dp0build\test_stack_watermark.exe"
if errorlevel 1 exit /b 1
"%~dp0build\test_stack_watermark.exe"
