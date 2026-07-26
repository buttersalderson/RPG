cmake_minimum_required(VERSION 3.16)

project(GauleyKoByatha VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)

add_executable(GauleyKoByatha
    src/main.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/GameWidget.h
    src/GameWidget.cpp
    src/CharacterAppearance.h
    src/CharacterAppearance.cpp
    src/GameState.h
    src/GameState.cpp
    src/BossCatalog.h
    src/BossCatalog.cpp
    src/BossHierarchy.h
    src/BossHierarchy.cpp
    src/DamageSystem.h
    src/DamageSystem.cpp
    src/TileMap.h
    src/TileMap.cpp
    src/OverworldScene.h
    src/OverworldScene.cpp
    src/ProceduralMap.h
    src/ProceduralMap.cpp
    src/Player.h
    src/Player.cpp
    src/NPC.h
    src/NPC.cpp
    src/AmbientAnimal.h
    src/AmbientAnimal.cpp
    src/DialogSystem.h
    src/DialogSystem.cpp
    src/Enemy.h
    src/Enemy.cpp
    src/BattleSystem.h
    src/BattleSystem.cpp
    src/InfiniteProgression.h
    src/InfiniteProgression.cpp
    src/AudioSystem.h
    src/AudioSystem.cpp
)

target_link_libraries(GauleyKoByatha PRIVATE Qt6::Widgets Qt6::Multimedia)

# Optional report/level-design utility. It renders complete region layouts
# with start and exit markers without affecting the playable build.
add_executable(GauleyMapOverview EXCLUDE_FROM_ALL
    tools/map_overview.cpp
    src/TileMap.h
    src/TileMap.cpp
    src/ProceduralMap.h
    src/ProceduralMap.cpp
    src/GameState.h
    src/GameState.cpp
    src/BossCatalog.h
    src/BossCatalog.cpp
)
target_include_directories(GauleyMapOverview PRIVATE src)
target_link_libraries(GauleyMapOverview PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(GauleyKoByatha PRIVATE /W4 /permissive-)
else()
    target_compile_options(GauleyKoByatha PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(GauleyKoByathaTests
        tests/MapProgressionTests.cpp
        src/GameState.h
        src/GameState.cpp
        src/BossCatalog.h
        src/BossCatalog.cpp
        src/BossHierarchy.h
        src/BossHierarchy.cpp
        src/DamageSystem.h
        src/DamageSystem.cpp
        src/TileMap.h
        src/TileMap.cpp
        src/OverworldScene.h
        src/OverworldScene.cpp
        src/ProceduralMap.h
        src/ProceduralMap.cpp
        src/Player.h
        src/Player.cpp
        src/NPC.h
        src/NPC.cpp
        src/AmbientAnimal.h
        src/AmbientAnimal.cpp
        src/CharacterAppearance.h
        src/CharacterAppearance.cpp
        src/Enemy.h
        src/Enemy.cpp
        src/BattleSystem.h
        src/BattleSystem.cpp
    )
    target_include_directories(GauleyKoByathaTests PRIVATE src)
    target_link_libraries(GauleyKoByathaTests PRIVATE Qt6::Widgets)
    if(MSVC)
        target_compile_options(GauleyKoByathaTests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(GauleyKoByathaTests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    target_compile_definitions(GauleyKoByathaTests PRIVATE
        TEST_ASSETS_ROOT="${CMAKE_SOURCE_DIR}/assets"
    )
    add_test(NAME map_progression_smoke COMMAND GauleyKoByathaTests)
    set_tests_properties(map_progression_smoke PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()

# Copy assets next to the executable after every build.
# Runtime path: <executable folder>/assets/...
add_custom_command(TARGET GauleyKoByatha POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:GauleyKoByatha>/assets"
)

# Portable Windows package layout. Qt runtime DLLs are added afterward by
# tools/package_windows.ps1 using Qt's official deployment utility.
install(TARGETS GauleyKoByatha RUNTIME DESTINATION .)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets" DESTINATION .)
install(FILES "${CMAKE_SOURCE_DIR}/README.md" DESTINATION .)
