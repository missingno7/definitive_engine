include_guard(GLOBAL)
option(DEF_WINDOWS_PLAYER "Build a self-contained Windows player" OFF)

if(DEF_WINDOWS_PLAYER)
    if(NOT WIN32 OR ANDROID OR CMAKE_VERSION VERSION_LESS 3.24)
        message(FATAL_ERROR "The Windows player build needs Windows and CMake 3.24 or newer")
    endif()
    include(FetchContent)
    set(DEF_SDL_ARCHIVE "" CACHE FILEPATH "SDL3 3.4.16 source archive")
    set(DEF_TTF_ARCHIVE "" CACHE FILEPATH "SDL3_ttf 3.2.2 source archive")
    set(DEF_FREETYPE_ARCHIVE "" CACHE FILEPATH "FreeType VER-2-13-2-SDL source archive")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "Windows CRT" FORCE)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(SDL3 URL "${DEF_SDL_ARCHIVE}"
        URL_HASH SHA256=7322236cd12090c3eb40b9728be4d49c76f66ad17d04369584d4ecad5cf77c68
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        OVERRIDE_FIND_PACKAGE)
    FetchContent_MakeAvailable(SDL3)
endif()

function(def_windows_player_ttf)
    if(NOT DEF_WINDOWS_PLAYER OR TARGET SDL3_ttf::SDL3_ttf)
        return()
    endif()
    # Fetch the two archives separately so the contents of the vendored
    # FreeType subdirectory also have their own digest.
    FetchContent_Declare(SDL3_ttf URL "${DEF_TTF_ARCHIVE}"
        URL_HASH SHA256=63547d58d0185c833213885b635a2c0548201cc8f301e6587c0be1a67e1e045d
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        OVERRIDE_FIND_PACKAGE)
    FetchContent_Declare(def_player_freetype URL "${DEF_FREETYPE_ARCHIVE}"
        URL_HASH SHA256=35dda4b5bae9c62840cfeb57bc26697dd6f1e7d02da7ef36876ed13f4003a311
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_GetProperties(SDL3_ttf)
    if(NOT sdl3_ttf_POPULATED)
        FetchContent_Populate(SDL3_ttf)
        FetchContent_Populate(def_player_freetype)
        file(COPY "${def_player_freetype_SOURCE_DIR}/"
            DESTINATION "${sdl3_ttf_SOURCE_DIR}/external/freetype")
    endif()
    set(BUILD_SHARED_LIBS OFF)
    set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
    set(SDLTTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
    set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
    set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory("${sdl3_ttf_SOURCE_DIR}" "${sdl3_ttf_BINARY_DIR}" EXCLUDE_FROM_ALL)
endfunction()

function(def_player_executable target name)
    if(ANDROID)
        return()
    endif()
    set_target_properties(${target} PROPERTIES OUTPUT_NAME "${name}_definitive")
    if(NOT DEF_WINDOWS_PLAYER)
        return()
    endif()
    set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE ON)
    if(MINGW)
        target_link_options(${target} PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    set(resources "109 RCDATA \"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../assets/fonts/BarlowCondensed-SemiBold.ttf\"\n")
    if("OPL3" IN_LIST ARGN)
        string(APPEND resources "110 RCDATA \"$<TARGET_FILE:definitive_nuked_opl3>\"\n")
        add_dependencies(${target} definitive_nuked_opl3)
    endif()
    set(script "${CMAKE_CURRENT_BINARY_DIR}/${target}-player-$<CONFIG>.rc")
    file(GENERATE OUTPUT "${script}" CONTENT "${resources}")
    target_sources(${target} PRIVATE "${script}")
endfunction()
