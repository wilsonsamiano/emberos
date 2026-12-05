cmake_minimum_required(VERSION 3.22.1)
project(ember)

set(TOP ${CMAKE_CURRENT_SOURCE_DIR}/../../../../..)
set(LAUNCHER ${TOP}/launcher)

# SDL2 dependencies
find_package(SDL2 REQUIRED)
find_package(SDL2_ttf REQUIRED)
find_package(SDL2_image REQUIRED)

include_directories(
    ${LAUNCHER}/src
    ${SDL2_INCLUDE_DIRS}
    ${SDL2_TTF_INCLUDE_DIRS}
    ${SDL2_IMAGE_INCLUDE_DIRS}
)

add_definitions(
    -D_GNU_SOURCE
    -DEMBER_DESKTOP
    -DEMBER_ANDROID
    -DEMBER_VERSION="1.0-android"
)

add_library(main SHARED
    ${LAUNCHER}/src/main.c
)

target_link_libraries(main
    ${SDL2_LIBRARIES}
    ${SDL2_TTF_LIBRARIES}
    ${SDL2_IMAGE_LIBRARIES}
    android
    log
    m
    GLESv2
    EGL
)
