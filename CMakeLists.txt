cmake_minimum_required(VERSION 3.20)
project(definitive_engine VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_EXTENSIONS OFF)
include(cmake/WindowsPlayer.cmake)

add_library(definitive_hash STATIC src/sha256.cpp)
add_library(def::hash ALIAS definitive_hash)
set_target_properties(definitive_hash PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(definitive_hash PRIVATE cxx_std_20)
target_include_directories(definitive_hash PUBLIC include)

add_library(definitive STATIC src/media.cpp src/overlay.cpp src/touch_layout.cpp src/planar.cpp src/indexed.cpp src/pulse.cpp src/catalog.cpp
    src/scaler.cpp src/diagnostics.cpp src/settings_file.cpp src/player_files.cpp src/settings_json.cpp src/ui_canvas.cpp src/settings_menu.cpp src/touch_editor.cpp src/font8.cpp
    src/audio_queue.cpp src/sound_stream.cpp
    src/music_stream.cpp third_party/stb/decoder.c
    src/sample_sinc.cpp src/sample_voices.cpp src/png.cpp src/pack.cpp src/pack_catalog.cpp
    src/pack_terrain.cpp src/light.cpp src/color_shift.cpp src/cpu_time.cpp)
add_library(def::engine ALIAS definitive)
set_source_files_properties(third_party/stb/decoder.c PROPERTIES COMPILE_OPTIONS
    "$<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>")
target_compile_features(definitive PUBLIC cxx_std_20)
target_include_directories(definitive PUBLIC include)
target_link_libraries(definitive PUBLIC def::hash)

add_library(definitive_catalog_audit STATIC EXCLUDE_FROM_ALL src/catalog_audit.cpp)
add_library(def::catalog_audit ALIAS definitive_catalog_audit)
target_link_libraries(definitive_catalog_audit PUBLIC def::engine)

option(DEF_BUILD_OPL3 "Build the optional Nuked-OPL3 synthesizer" OFF)
if(DEF_BUILD_OPL3)
    enable_language(C)
    add_subdirectory(third_party/nuked-opl3)
    add_library(definitive_opl3 STATIC src/opl3.cpp)
    add_library(def::opl3 ALIAS definitive_opl3)
    set_target_properties(definitive_opl3 PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_features(definitive_opl3 PUBLIC cxx_std_20)
    target_include_directories(definitive_opl3 PUBLIC include)
    if(DEF_WINDOWS_PLAYER)
        target_compile_definitions(definitive_opl3 PRIVATE DEF_PLAYER_EMBED_OPL3)
        target_include_directories(definitive_opl3 PRIVATE third_party/nuked-opl3)
    else()
        target_link_libraries(definitive_opl3 PRIVATE definitive_nuked_opl3)
    endif()
endif()

# SDL is resolved in the consuming directory (including Android prefab).
function(def_audio target)
    target_sources(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/sdl_audio_output.cpp")
    target_link_libraries(${target} PRIVATE def::engine SDL3::SDL3)
endfunction()

function(def_run_log target)
    target_sources(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/src/sdl_run_log.cpp")
    target_link_libraries(${target} PRIVATE def::engine SDL3::SDL3)
endfunction()

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    if(MSVC)
        target_compile_options(definitive PRIVATE /w14456 /w14457 /w14458)
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/w14456> $<$<COMPILE_LANGUAGE:CXX>:/w14457>
                            $<$<COMPILE_LANGUAGE:CXX>:/w14458>)
    endif()
    include(CTest)
    option(DEF_BUILD_SDL "Build the SDL3 examples and tests" OFF)
    add_subdirectory(examples/asset_demo)
    add_subdirectory(examples/vlak_scr)
    if(DEF_BUILD_SDL)
        add_subdirectory(examples/menu_game)
    endif()
    if(BUILD_TESTING)
        add_subdirectory(tests)
        if(DEF_BUILD_OPL3)
            add_subdirectory(third_party/nuked-opl3/test)
        endif()
    endif()
endif()
