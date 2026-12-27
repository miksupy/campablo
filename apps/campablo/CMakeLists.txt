# Cursed Lake, a camping roguelite. See docs/cursed-lake-design.md

# The rules, plus the parts of the engine they use
add_library(campablo_core
    core/bot.cpp core/bot.h
    core/defs.cpp core/defs.h
    core/game.cpp core/game.h
    core/jobs.cpp
    core/map.cpp core/map.h
    ../freeablo/falevelgen/mst.cpp ../freeablo/falevelgen/mst.h
    ../freeablo/faworld/findpath.cpp ../freeablo/faworld/findpath.h)
target_link_libraries(campablo_core PUBLIC Random Serial Misc)
target_include_directories(campablo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../freeablo)
set_target_properties(campablo_core PROPERTIES COMPILE_FLAGS "${FA_COMPILER_FLAGS}")

add_executable(campablo_tests test/rules.cpp)
target_link_libraries(campablo_tests gtest_main campablo_core)
set_target_properties(campablo_tests PROPERTIES COMPILE_FLAGS "${FA_COMPILER_FLAGS}")

add_library(campablo_client
    client/art.cpp client/art.h
    client/canvas.cpp client/canvas.h
    client/client.cpp client/client.h
    client/sound.cpp client/sound.h
    client/world.cpp)
target_link_libraries(campablo_client PUBLIC campablo_core)
set_target_properties(campablo_client PROPERTIES COMPILE_FLAGS "${FA_COMPILER_FLAGS}")

add_executable(cursed_lake client/platform_sdl.cpp)
target_link_libraries(cursed_lake campablo_client SDL2)
set_target_properties(cursed_lake PROPERTIES COMPILE_FLAGS "${FA_COMPILER_FLAGS}")
install(TARGETS cursed_lake DESTINATION bin)
