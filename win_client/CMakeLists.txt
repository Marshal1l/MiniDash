cmake_minimum_required(VERSION 3.16)
project(MiniDashWin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(MiniDash WIN32
    src/main.cpp
    src/tests/RegressionTests.cpp
    src/platform/win_platform.cpp
    src/engine/SpriteAtlas.cpp
    src/engine/HgeFont.cpp
    src/engine/LevelData.cpp
    src/engine/AudioSystem.cpp
    src/engine/SaveSystem.cpp
    src/engine/InputConfig.cpp
    src/game/GameRect.cpp
    src/game/ClassicHybridBuilder.cpp
    src/game/InkEngineRenderer.cpp
    src/game/InkRendererEntities.cpp
    src/game/InkRendererBosses.cpp
    src/game/InkStageBuilder.cpp
    src/game/InkStagesParkourEx.cpp
    src/game/InkStagesPuzzleEx.cpp
    src/game/InkEdition.cpp
    src/game/WaterSurfaceSim.cpp
    src/game/InkRenderLabPanel.cpp
    src/game/ControlsModal.cpp
    src/game/World.cpp
    src/game/WorldInkBoss.cpp
    src/game/WorldMechanics.cpp
    src/game/WorldHeroPhysics.cpp
    src/game/WorldRender.cpp
    src/game/LevelEditor.cpp
    src/game/InkLevelEditor.cpp
    src/game/GameApp.cpp
)

target_include_directories(MiniDash PRIVATE src)
target_compile_definitions(MiniDash PRIVATE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(MiniDash PRIVATE
    user32 gdi32 d3d11 dxgi d3dcompiler gdiplus winmm ole32 comdlg32
)
