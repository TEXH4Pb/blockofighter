cmake_minimum_required(VERSION 3.15)

project(blockofighter CXX)

set(CMAKE_CXX_STANDARD 14)
# Emit compile_commands.json (Makefile/Ninja generators) for clangd/AI tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- SDL 1.2 dependencies (official VC dev packages) --------------------
# The original game targets SDL 1.2 (end-of-life, not in vcpkg), so the
# dev packages are bundled under deps/ (downloaded from libsdl.org):
#   SDL-devel-1.2.15-VC.zip          -> deps/SDL-1.2.15
#   SDL_image-devel-1.2.12-VC.zip    -> deps/SDL_image-1.2.12
set(SDL12_DIR  "${CMAKE_SOURCE_DIR}/deps/SDL-1.2.15")
set(SDLIMG_DIR "${CMAKE_SOURCE_DIR}/deps/SDL_image-1.2.12")
set(SDLMIX_DIR "${CMAKE_SOURCE_DIR}/deps/SDL_mixer-1.2.12")
set(SDL12_ARCH "x64")

if(NOT EXISTS "${SDL12_DIR}/include/SDL.h")
  message(FATAL_ERROR
    "SDL 1.2 dev package not found in ${SDL12_DIR}.\n"
    "Download SDL-devel-1.2.15-VC.zip from https://www.libsdl.org/release/ "
    "and extract it to deps/SDL-1.2.15")
endif()
if(NOT EXISTS "${SDLIMG_DIR}/include/SDL_image.h")
  message(FATAL_ERROR
    "SDL_image 1.2 dev package not found in ${SDLIMG_DIR}.\n"
    "Download SDL_image-devel-1.2.12-VC.zip from "
    "https://www.libsdl.org/projects/SDL_image/release/ "
    "and extract it to deps/SDL_image-1.2.12")
endif()
if(NOT EXISTS "${SDLMIX_DIR}/include/SDL_mixer.h")
  message(FATAL_ERROR
    "SDL_mixer 1.2 dev package not found in ${SDLMIX_DIR}.\n"
    "Download SDL_mixer-devel-1.2.12-VC.zip from "
    "https://www.libsdl.org/projects/SDL_mixer/release/ "
    "and extract it to deps/SDL_mixer-1.2.12")
endif()

aux_source_directory(src SRC_LIST)

# GUI subsystem without SDLmain: the prebuilt SDL 1.2.15 SDLmain.lib was
# built against an obsolete MSVC CRT and deadlocks under the modern runtime.
# win_compat.cpp provides our own WinMain (redirecting stdio to files, like
# the original release) which calls main(). main.cpp does #undef main so
# our main() is the real entry point.
add_executable(${PROJECT_NAME} WIN32 ${SRC_LIST})

target_include_directories(${PROJECT_NAME} PRIVATE
  "${SDL12_DIR}/include"
  "${SDLIMG_DIR}/include"
  "${SDLMIX_DIR}/include")

# Legacy code guards features behind `#ifdef WIN32`. NOMINMAX prevents the
# Win32 min/max macros from breaking std::min/max.
if(WIN32)
  target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32 NOMINMAX)
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
  "${SDL12_DIR}/lib/${SDL12_ARCH}/SDL.lib"
  "${SDLIMG_DIR}/lib/${SDL12_ARCH}/SDL_image.lib"
  "${SDLMIX_DIR}/lib/${SDL12_ARCH}/SDL_mixer.lib"
  opengl32
  glu32
  winmm)

# Copy the runtime DLLs and the data folder next to the executable.
set(SDL12_DLL_DIR  "${SDL12_DIR}/lib/${SDL12_ARCH}")
set(SDLIMG_DLL_DIR "${SDLIMG_DIR}/lib/${SDL12_ARCH}")
set(SDLMIX_DLL_DIR "${SDLMIX_DIR}/lib/${SDL12_ARCH}")
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${SDL12_DLL_DIR}/SDL.dll"      $<TARGET_FILE_DIR:${PROJECT_NAME}>
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${SDLIMG_DLL_DIR}/SDL_image.dll"  $<TARGET_FILE_DIR:${PROJECT_NAME}>
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${SDLIMG_DLL_DIR}/libjpeg-8.dll"  $<TARGET_FILE_DIR:${PROJECT_NAME}>
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${SDLIMG_DLL_DIR}/libpng15-15.dll" $<TARGET_FILE_DIR:${PROJECT_NAME}>
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${SDLIMG_DLL_DIR}/zlib1.dll"    $<TARGET_FILE_DIR:${PROJECT_NAME}>
  # SDL_mixer and its codec DLLs (smpeg=MP3, libvorbis/ogg=OGG, mikmod=mods)
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${SDLMIX_DLL_DIR}" $<TARGET_FILE_DIR:${PROJECT_NAME}>
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:${PROJECT_NAME}>/data)
