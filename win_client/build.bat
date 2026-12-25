@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1

if not exist build mkdir build
if not exist build\obj mkdir build\obj
set OUTEXE=build\MiniDash.exe
if not "%~1"=="" set OUTEXE=build\%~1

rc /nologo /fo build\obj\minidash.res res\minidash.rc
if errorlevel 1 exit /b 1

cl /nologo /MT /EHsc /O2 /GL /Gy /Gw /fp:precise /MP /std:c++17 /W4 /utf-8 /D_CRT_SECURE_NO_WARNINGS ^
  /Isrc ^
  src\main.cpp ^
  src\tests\RegressionTests.cpp ^
  src\platform\win_platform.cpp ^
  src\engine\SpriteAtlas.cpp ^
  src\engine\HgeFont.cpp ^
  src\engine\LevelData.cpp ^
  src\engine\AudioSystem.cpp ^
  src\engine\SaveSystem.cpp ^
  src\engine\InputConfig.cpp ^
  src\game\GameRect.cpp ^
  src\game\ClassicHybridBuilder.cpp ^
  src\game\InkEngineRenderer.cpp ^
  src\game\InkRendererEntities.cpp ^
  src\game\InkRendererBosses.cpp ^
  src\game\InkStageBuilder.cpp ^
  src\game\InkStagesParkourEx.cpp ^
  src\game\InkStagesPuzzleEx.cpp ^
  src\game\InkEdition.cpp ^
  src\game\WaterSurfaceSim.cpp ^
  src\game\InkRenderLabPanel.cpp ^
  src\game\ControlsModal.cpp ^
  src\game\World.cpp ^
  src\game\WorldInkBoss.cpp ^
  src\game\WorldMechanics.cpp ^
  src\game\WorldHeroPhysics.cpp ^
  src\game\WorldRender.cpp ^
  src\game\LevelEditor.cpp ^
  src\game\InkLevelEditor.cpp ^
  src\game\GameApp.cpp ^
  build\obj\minidash.res ^
  /Fe:%OUTEXE% ^
  /Fo:build\obj\ ^
  user32.lib gdi32.lib d3d11.lib dxgi.lib d3dcompiler.lib gdiplus.lib winmm.lib ole32.lib comdlg32.lib ^
  /link /LTCG /OPT:REF /OPT:ICF

if errorlevel 1 exit /b 1
echo Build succeeded: %OUTEXE%
