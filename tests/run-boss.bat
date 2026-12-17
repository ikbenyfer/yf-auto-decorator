@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."
if not exist build-tests mkdir build-tests
"C:\Program Files\LLVM\bin\clang-cl.exe" /nologo /std:c++20 /O2 /EHsc /W3 /DYFAD_TESTS /Isrc tests\fights.cpp src\Boss.cpp src\StylePresets.cpp src\DecorationDatabase.cpp src\LevelBuilder.cpp src\FreeBuilder.cpp /Fobuild-tests\ /Febuild-tests\boss.exe || exit /b 1
build-tests\boss.exe %*
