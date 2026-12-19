cmake_minimum_required(VERSION 3.24)

project(fretforge VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(USE_DESKTOP ON CACHE BOOL "Build the desktop LVGL window target with SDL2")
set(APP_USE_DRM OFF CACHE BOOL "Enable LVGL Linux DRM/KMS backend (framebuffer is used instead)")
set(APP_NAME "fretforge" CACHE STRING "Application name")
set(APP_FRAMEBUFFER_DEVICE "/dev/fb0" CACHE STRING "Linux framebuffer device path for device builds")

if(USE_DESKTOP)
    add_compile_definitions(USE_DESKTOP=1 APP_USE_DRM=0)
else()
    add_compile_definitions(USE_DESKTOP=0 APP_USE_DRM=$<BOOL:${APP_USE_DRM}>)
endif()

add_compile_definitions(
    APP_NAME="${APP_NAME}"
    APP_SOURCE_ASSETS_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/assets"
    APP_FRAMEBUFFER_DEVICE="${APP_FRAMEBUFFER_DEVICE}"
)

include(FetchContent)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/config/lv_conf.h" CACHE PATH "" FORCE)

FetchContent_Declare(
    lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.5.0
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL TRUE
)
FetchContent_MakeAvailable(lvgl)
set(LVGL_SOURCE_DIR "${lvgl_SOURCE_DIR}")

target_include_directories(lvgl PUBLIC
    "${lvgl_SOURCE_DIR}"
)

find_package(Threads REQUIRED)

if(USE_DESKTOP)
    message(STATUS "Configuring FretForge DESKTOP target")
    find_package(PNG REQUIRED)
    find_package(ZLIB REQUIRED)
    find_package(Freetype REQUIRED)
    find_package(SDL2 CONFIG QUIET)
    find_package(PkgConfig REQUIRED)

    set(SDL_TARGET "")
    if(TARGET SDL2::SDL2)
        set(SDL_TARGET SDL2::SDL2)
    else()
        pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
        set(SDL_TARGET PkgConfig::SDL2)
    endif()

    pkg_check_modules(LIBUSB REQUIRED IMPORTED_TARGET libusb-1.0)

    target_link_libraries(lvgl PUBLIC
        PNG::PNG
        Freetype::Freetype
        ZLIB::ZLIB
    )
    set(FRETFORGE_PLATFORM_LIBS ${SDL_TARGET} PkgConfig::LIBUSB Threads::Threads m)
else()
    message(STATUS "Configuring FretForge DEVICE aarch64 target")
    find_package(PNG REQUIRED)
    find_package(ZLIB REQUIRED)
    find_package(Freetype REQUIRED)

    find_library(LIBUSB_LIBRARY
        NAMES libusb-1.0.so.0 usb-1.0 libusb-1.0
        PATH_SUFFIXES usr/lib/aarch64-linux-gnu usr/lib lib
    )
    if(NOT LIBUSB_LIBRARY)
        message(FATAL_ERROR "libusb-1.0 not found in the CM0 sysroot")
    endif()
    message(STATUS "Using libusb: ${LIBUSB_LIBRARY}")

    target_link_libraries(lvgl PUBLIC
        PNG::PNG
        Freetype::Freetype
        ZLIB::ZLIB
    )
    set(FRETFORGE_PLATFORM_LIBS ${LIBUSB_LIBRARY} Threads::Threads m)
    target_compile_options(lvgl PRIVATE -Wno-stringop-overflow)
endif()

# ----------------------------------------------------------------- sources
file(GLOB_RECURSE FRETFORGE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/app/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.cpp"
)

add_executable(${APP_NAME} ${FRETFORGE_SOURCES})

target_include_directories(${APP_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/config"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libusb"
    "${lvgl_SOURCE_DIR}"
)

target_link_libraries(${APP_NAME} PRIVATE
    lvgl
    ${FRETFORGE_PLATFORM_LIBS}
)

target_compile_options(${APP_NAME} PRIVATE -Wall -Wextra)

include(cmake/cm0-package.cmake)
