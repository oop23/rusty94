# Rusty '94 for Windows (MinGW-w64) and Linux:   cmake -S . -B build && cmake --build build -j
# Needs GCC or Clang, SDL2 and Python 3. The game's data come from a finished release: copy its assets folder next to this file (README.md).
# The consoles, Android and the browser have scripts of their own: tools/build_*.py.
cmake_minimum_required(VERSION 3.16)
project(Rusty94 LANGUAGES C CXX)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
if(MSVC)
    message(FATAL_ERROR "GCC or Clang, please. On Windows: MSYS2 with mingw-w64.")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# SDL2: the system's, or the development package unpacked in third_party
set(SDL2_HERE "${CMAKE_SOURCE_DIR}/third_party/SDL2-2.32.10/x86_64-w64-mingw32")
if(MINGW AND EXISTS "${SDL2_HERE}/include/SDL2/SDL.h")
    set(RUSTY_SDL_INC "${SDL2_HERE}/include/SDL2")
    set(RUSTY_SDL_LIB "${SDL2_HERE}/lib/libSDL2.dll.a")
else()
    find_package(SDL2 REQUIRED)
    if(TARGET SDL2::SDL2)
        set(RUSTY_SDL_LIB SDL2::SDL2)
        get_target_property(RUSTY_SDL_INC SDL2::SDL2 INTERFACE_INCLUDE_DIRECTORIES)
    else()
        set(RUSTY_SDL_LIB ${SDL2_LIBRARIES})
        set(RUSTY_SDL_INC ${SDL2_INCLUDE_DIRS})
    endif()
endif()

# The sound libraries and the flags of each of their files: tools/sound_libs.py, the same list for every platform
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/sound_libs.py" --cmake
    OUTPUT_FILE "${CMAKE_BINARY_DIR}/sound_libs.cmake" RESULT_VARIABLE RUSTY_SOUND_OK)
if(NOT RUSTY_SOUND_OK EQUAL 0)
    message(FATAL_ERROR "tools/sound_libs.py failed")
endif()
include("${CMAKE_BINARY_DIR}/sound_libs.cmake")

file(GLOB RUSTY_SRC CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")
add_executable(Rusty94 ${RUSTY_SRC} platforms/pc/pc.cpp ${SOUND_SRC})
target_compile_features(Rusty94 PRIVATE cxx_std_17)
set(RUSTY_OWN ${RUSTY_SRC} "${CMAKE_SOURCE_DIR}/platforms/pc/pc.cpp")
set_source_files_properties(${RUSTY_OWN} PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-DSDL_MAIN_HANDLED;${SOUND_GAME_FLAGS}")
target_include_directories(Rusty94 PRIVATE src ${RUSTY_SDL_INC})
target_link_libraries(Rusty94 PRIVATE ${RUSTY_SDL_LIB})
if(WIN32)
    enable_language(RC)
    target_sources(Rusty94 PRIVATE res/rusty.rc)          # icon and name of the program
    target_compile_definitions(Rusty94 PRIVATE _WIN32_WINNT=0x0601)
    target_link_options(Rusty94 PRIVATE -static-libgcc -static-libstdc++ -Wl,-Bstatic -lstdc++ -lwinpthread -Wl,-Bdynamic)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(Rusty94 PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)
endif()
# the computer of 1994 that starts the game (launcher/src). The installer and the launcher of 1998: tools/build_win98.sh
if(WIN32)
    add_executable(Rusty94_DOS WIN32 launcher/src/main.cpp launcher/src/run.cpp src/assets.cpp src/audio.cpp src/entity_registry.cpp
        src/snes_sfx.cpp src/ogg_vorbis.cpp platforms/pc/pc.cpp ${SOUND_SRC} res/rusty.rc)
    target_compile_features(Rusty94_DOS PRIVATE cxx_std_17)
    set_source_files_properties(launcher/src/main.cpp launcher/src/run.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-DSDL_MAIN_HANDLED;${SOUND_GAME_FLAGS}")
    target_include_directories(Rusty94_DOS PRIVATE src ${RUSTY_SDL_INC})
    target_compile_definitions(Rusty94_DOS PRIVATE _WIN32_WINNT=0x0601)
    target_link_libraries(Rusty94_DOS PRIVATE ${RUSTY_SDL_LIB})
    target_link_options(Rusty94_DOS PRIVATE -static-libgcc -static-libstdc++ -Wl,-Bstatic -lstdc++ -lwinpthread -Wl,-Bdynamic)
    set_target_properties(Rusty94_DOS PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}")
endif()
# the program looks for assets in its own folder
set_target_properties(Rusty94 PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}")
