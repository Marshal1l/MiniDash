@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1

if not exist build mkdir build
if not exist build\obj mkdir build\obj
set OUTEXE=build\MiniDash.exe
if not "%~1"=="" set OUTEXE=build\%~1

cl /nologo /MT /EHsc /O2 /std:c++17 /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS ^
  /Isrc ^
  src\main.cpp ^
  src\platform\win_platform.cpp ^
  src\engine\SpriteAtlas.cpp ^
  src\engine\HgeFont.cpp ^
  src\engine\LevelData.cpp ^
  src\engine\AudioSystem.cpp ^
  src\engine\SaveSystem.cpp ^
  src\game\GameRect.cpp ^
  src\game\World.cpp ^
  src\game\LevelEditor.cpp ^
  src\game\GameApp.cpp ^
  /Fe:%OUTEXE% ^
  /Fo:build\obj\ ^
  user32.lib gdi32.lib opengl32.lib gdiplus.lib winmm.lib ole32.lib comdlg32.lib

if errorlevel 1 exit /b 1
echo Build succeeded: %OUTEXE%
