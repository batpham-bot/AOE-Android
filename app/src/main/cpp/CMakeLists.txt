cmake_minimum_required(VERSION 3.22.1)
project(aoe_android_native LANGUAGES C CXX)

# Build the pinned official SDL2 source as an Android shared library.
set(SDL_SHARED ON CACHE BOOL "Build SDL2 shared library" FORCE)
set(SDL_STATIC OFF CACHE BOOL "Do not build the duplicate static SDL2 library" FORCE)
set(SDL_TEST OFF CACHE BOOL "Do not build SDL2 test library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Do not build SDL2 test executables" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "Do not install SDL2 from this nested build" FORCE)

set(SDL_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/SDL")
if(NOT EXISTS "${SDL_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "SDL2 source missing. Check out the repository with submodules enabled.")
endif()

add_subdirectory("${SDL_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2")

add_library(main SHARED native-lib.cpp)
target_compile_features(main PRIVATE cxx_std_17)
target_link_libraries(main PRIVATE SDL2)
