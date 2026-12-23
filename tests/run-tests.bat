@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."
if not exist build-tests mkdir build-tests
"C:\Program Files\LLVM\bin\clang-cl.exe" /nologo /std:c++20 /O2 /EHsc /W3 /DYFAD_TESTS /Isrc tests\tests.cpp src\LevelAnalyzer.cpp src\DecorationDatabase.cpp src\DecorationGenerator.cpp src\StylePresets.cpp src\Scenes.cpp src\Particles.cpp src\Interiors.cpp src\LevelBuilder.cpp src\FreeBuilder.cpp src\Beat.cpp src\ThemeTools.cpp src\Effects.cpp /Fobuild-tests\ /Febuild-tests\tests.exe || exit /b 1
if not "%1"=="build" build-tests\tests.exe
