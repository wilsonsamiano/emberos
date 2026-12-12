# The launcher (launcher/src/main.c, built as for the computer app with
# -DEMBER_DESKTOP) and SDL2, SDL2_image and SDL2_ttf from their sources,
# which android/get-sdl.sh downloads into android/sdl.
cmake_minimum_required(VERSION 3.22.1)
project(ember C)

set(TOP ${CMAKE_CURRENT_SOURCE_DIR}/../../../../..)
set(LAUNCHER ${TOP}/launcher)
set(SDLSRC ${TOP}/android/sdl)

if(NOT EXISTS ${SDLSRC}/SDL2/CMakeLists.txt)
    message(FATAL_ERROR "SDL's sources are missing: run android/get-sdl.sh first")
endif()

# SDL and its two helpers as shared libraries (EmberActivity loads them by name)
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDLSRC}/SDL2 SDL2)

set(SDL2IMAGE_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)     # PNG and JPEG without libpng/libjpeg
foreach(fmt AVIF JXL TIF WEBP SVG XCF XPM XV LBM PCX PNM QOI TGA)
    set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDLSRC}/SDL2_image SDL2_image)

set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)          # its own copy of FreeType
set(SDL2TTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDLSRC}/SDL2_ttf SDL2_ttf)

add_library(main SHARED ${LAUNCHER}/src/main.c)
target_compile_options(main PRIVATE -std=gnu11 -Wall -Wextra -Wno-unknown-warning-option -Wno-format-truncation)
target_compile_definitions(main PRIVATE
    _GNU_SOURCE
    EMBER_DESKTOP
    EMBER_VERSION="${EMBER_VERSION}"
)
target_link_libraries(main PRIVATE SDL2::SDL2 SDL2_image::SDL2_image SDL2_ttf::SDL2_ttf android log z dl m)
