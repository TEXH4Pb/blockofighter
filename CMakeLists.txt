cmake_minimum_required(VERSION 3.15)

project(blockofighter CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

aux_source_directory(src SRC_LIST)
add_executable(${PROJECT_NAME} ${SRC_LIST})

# Legacy code guards features behind `#ifdef WIN32`. MSVC defines `_WIN32`
# automatically but not `WIN32`, so define it here on Windows builds.
# NOMINMAX prevents the Win32 min/max macros from breaking std::min/max.
if(WIN32)
  target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32 NOMINMAX)
endif()

# --- SDL2 / SDL2_image / SDL2_mixer ---------------------------------------
# Prefer CMake config packages (vcpkg on Windows, MSYS2, recent distros).
find_package(SDL2 CONFIG QUIET)
find_package(SDL2_image CONFIG QUIET)
find_package(SDL2_mixer CONFIG QUIET)

if(SDL2_FOUND AND SDL2_image_FOUND AND SDL2_mixer_FOUND)
  target_link_libraries(${PROJECT_NAME} PRIVATE
                        $<TARGET_NAME_IF_EXISTS:SDL2::SDL2main>
                        SDL2::SDL2
                        SDL2_image::SDL2_image
                        SDL2_mixer::SDL2_mixer)
else()
  # Fallback: pkg-config (typical on Linux / macOS Homebrew).
  include(FindPkgConfig)
  pkg_search_module(SDL2 REQUIRED sdl2)
  pkg_search_module(SDL2IMAGE REQUIRED SDL2_image>=2.0.0)
  pkg_search_module(SDL2MIXER REQUIRED SDL2_mixer>=2.0.0)
  target_include_directories(${PROJECT_NAME} PRIVATE
                             ${SDL2_INCLUDE_DIRS}
                             ${SDL2IMAGE_INCLUDE_DIRS}
                             ${SDL2MIXER_INCLUDE_DIRS})
  target_link_libraries(${PROJECT_NAME} PRIVATE
                        ${SDL2_LIBRARIES}
                        ${SDL2IMAGE_LIBRARIES}
                        ${SDL2MIXER_LIBRARIES})
endif()

# --- OpenGL (and GLU on Windows) ------------------------------------------
find_package(OpenGL REQUIRED)
if(TARGET OpenGL::GL)
  target_link_libraries(${PROJECT_NAME} PRIVATE OpenGL::GL)
else()
  target_include_directories(${PROJECT_NAME} PRIVATE ${OPENGL_INCLUDE_DIRS})
  target_link_libraries(${PROJECT_NAME} PRIVATE ${OPENGL_LIBRARIES})
endif()

# GLU (glu32) ships with the Windows SDK as a separate import library.
if(WIN32)
  target_link_libraries(${PROJECT_NAME} PRIVATE glu32)
endif()

# Copy the data folder next to the executable so the game finds its assets.
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                   COMMAND ${CMAKE_COMMAND} -E copy_directory
                           ${CMAKE_SOURCE_DIR}/data
                           $<TARGET_FILE_DIR:${PROJECT_NAME}>/data)
