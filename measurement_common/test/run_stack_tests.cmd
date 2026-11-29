@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
if not exist "%~dp0build" mkdir "%~dp0build"
rem This self-contained scanner test needs no CRT or Windows SDK libraries.
cl /nologo /LD /Od /GS- /Zl /DSTACK_TEST_DLL "%~dp0test_stack_watermark.cpp" /Fo:"%~dp0build\stack_tests.obj" /link /NOENTRY /NODEFAULTLIB /OUT:"%~dp0build\stack_tests.dll" /IMPLIB:"%~dp0build\stack_tests.lib"
if errorlevel 1 exit /b 1
python "%~dp0run_stack_tests.py" "%~dp0build\stack_tests.dll"
if errorlevel 1 exit /b 1
cl /nologo /LD /Od /GS- /Zl /DSTACK_TEST_DLL "%~dp0test_heap_observations.cpp" /Fo:"%~dp0build\heap_tests.obj" /link /NOENTRY /NODEFAULTLIB /OUT:"%~dp0build\heap_tests.dll" /IMPLIB:"%~dp0build\heap_tests.lib"
if errorlevel 1 exit /b 1
python "%~dp0run_stack_tests.py" "%~dp0build\heap_tests.dll" runHeapTests
