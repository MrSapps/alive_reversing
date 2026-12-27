cmake_minimum_required(VERSION 3.15 FATAL_ERROR)

# MSVC C runtime (CRT). The engine (relive, relive_lib and the 3rdParty libs it links) uses the
# static CRT so it runs without the VC++ redistributable. Qt is built against the dynamic CRT, so
# the editor and everything linked into it must use the dynamic CRT too - Source/Tools/editor
# switches its whole directory to RELIVE_DYNAMIC_CRT. MSVC can't mix CRTs in one binary, so code
# both sides need is compiled twice: the dynamic CRT copies have a "_dynamic_crt" suffix.
# CMAKE_POLICY_DEFAULT_CMP0091 makes vendored subprojects that ask for an older CMake honour
# CMAKE_MSVC_RUNTIME_LIBRARY too.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(RELIVE_DYNAMIC_CRT "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

project(relive VERSION 0.1 LANGUAGES C CXX)

# The game tests (relive_*, automation_*, EditorRoundTrip*, EditorDisplayPlacementDump) run the engine with a game data
# directory as its working directory, and an engine whose data versions differ from the directory's converts it IN PLACE.
# So RELIVE_AE_DATA_DIR, RELIVE_AO_DATA_DIR and RELIVE_EDITOR_ORIGINAL_DATA (also read from the environment) must name
# copies made for the tests, never a directory somebody plays or edits with. Say so with -DRELIVE_TEST_DATA_IS_DISPOSABLE=ON;
# without it the three are cleared, and the tests that need them pass without running anything.
set(RELIVE_TEST_DATA_IS_DISPOSABLE OFF CACHE BOOL "The data directories given for the game tests are copies that may be converted in place")
if (NOT RELIVE_TEST_DATA_IS_DISPOSABLE)
    foreach (var RELIVE_AE_DATA_DIR RELIVE_AO_DATA_DIR RELIVE_EDITOR_ORIGINAL_DATA)
        if (${var} OR (DEFINED ENV{${var}} AND NOT "$ENV{${var}}" STREQUAL ""))
            message(WARNING "${var} is set but RELIVE_TEST_DATA_IS_DISPOSABLE is OFF: the game tests would convert that directory in place if its data versions differ. Ignored. Pass -DRELIVE_TEST_DATA_IS_DISPOSABLE=ON if it is a copy made for the tests.")
            set(${var} "" CACHE PATH "" FORCE)
            set(ENV{${var}} "")
        endif ()
    endforeach ()
endif ()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set (CMAKE_MODULE_PATH "${CMAKE_MODULE_PATH}" "${CMAKE_CURRENT_LIST_DIR}/cmake")

find_program(CMAKE cmake)
if(NOT CMAKE)
    message(FATAL_ERROR "CMake binary not found!")
endif()

if (NOT CI_PROVIDER)
    set(CI_PROVIDER "private (local build)")
endif()

# From: https://medium.com/@alasher/colored-c-compiler-output-with-ninja-clang-gcc-10bfe7f2b949
option (FORCE_COLORED_OUTPUT "Always produce ANSI-colored output (GNU/Clang only)." FALSE)
option ( "Build the Qt editor, override to false to avoid installing Qt etc if you only want to build the engine" TRUE)

if (MSVC)
    #set(SANITIZER_FLAGS "/fsanitize=address")
    #add_compile_options(${SANITIZER_FLAGS})
elseif (UNIX)
    #add_compile_options(-ftime-trace)

    # Debug only: in Release (-O3) they make compiles several times slower, and packaged
    # builds (AppImage/flatpak) shouldn't ship with them.
    #
    # The vptr, alignment, null and pointer-overflow UBSan checks are off by default: they made
    # Debug compiles ~3.5x slower and the binary several times bigger (see CLAUDE.md, Build time).
    # ASan already reports null derefs and most bad-vptr cases (as use-after-free).
    option(RELIVE_FULL_UBSAN "Enable every UBSan check in Debug builds (much slower to build)" OFF)
    set(SANITIZER_FLAGS "$<$<CONFIG:Debug>:-fsanitize=undefined,address>")
    if (NOT RELIVE_FULL_UBSAN)
        list(APPEND SANITIZER_FLAGS "$<$<CONFIG:Debug>:-fno-sanitize=vptr,alignment,null,pointer-overflow>")
    endif()
    add_compile_options(${SANITIZER_FLAGS})
    add_link_options(${SANITIZER_FLAGS})
endif()

if (${FORCE_COLORED_OUTPUT})
    if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
       add_compile_options (-fdiagnostics-color=always)
    elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
       add_compile_options (-fcolor-diagnostics)
    endif ()
endif ()

if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
       add_compile_options (-Wall)
       add_compile_options (-Wextra)
       add_compile_options (-Wpedantic)
elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
       add_compile_options (-Wall)
       add_compile_options (-Wextra)
       add_compile_options (-Wpedantic)
endif ()

add_custom_target(
    UpdateConfigHeader
    COMMAND "${CMAKE_COMMAND}" -D BUILD_NUMBER=${BUILD_NUMBER} -D CI_PROVIDER="${CI_PROVIDER}" -P "${CMAKE_CURRENT_LIST_DIR}/options.cmake"
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
)

find_package(SDL3 REQUIRED CONFIG)
include_directories(${SDL2_INCLUDE_DIRS})

set(CompilerFlags
        CMAKE_CXX_FLAGS
        CMAKE_CXX_FLAGS_DEBUG
        CMAKE_CXX_FLAGS_RELEASE
        CMAKE_C_FLAGS
        CMAKE_C_FLAGS_DEBUG
        CMAKE_C_FLAGS_RELEASE
        )
foreach(CompilerFlag ${CompilerFlags})
  # Remove warning level 3 as we set level 4 later
  string(REPLACE "/W3" "" ${CompilerFlag} "${${CompilerFlag}}")
endforeach()

if(MSVC)
    add_compile_options(/bigobj)
    add_compile_options(/permissive)
    add_compile_options(/vmg)
    add_compile_options(/wd4121)
    add_compile_options(/permissive-)
endif()

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

enable_testing()

add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/3rdParty)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/Source/relive_lib)
#add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/Source/AliveLibAO)
#add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/Source/AliveLibAE)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/Source/relive)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/Source/Tools/render_test)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/Source/Tools/sound_gold)
#if (${BUILD_EDITOR})
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/Source/Tools/editor)
#endif()
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/assets)

# -----------------------------------------------------------------------------
# Setup unity builds
set_target_properties(googletest    PROPERTIES UNITY_BUILD ON)
# imgui isn't a unity build: its one combined file took ~28 s and was the last thing to finish.

# Disable for now because it breaks alivehook manager by setting unity_XX 
# to always be the "group"
#set_target_properties(AliveLibAE     PROPERTIES UNITY_BUILD OFF)
#set_target_properties(AliveLibAO     PROPERTIES UNITY_BUILD OFF)
set_target_properties(relive         PROPERTIES UNITY_BUILD OFF)

# -----------------------------------------------------------------------------

# -----------------------------------------------------------------------------
# Setup GCC and Clang warnings
add_library(project_warnings INTERFACE)
export(TARGETS project_warnings FILE project_warnings.cmake)

if(NOT MSVC)
    include(cmake/CompilerWarnings.cmake)
    set_project_warnings(project_warnings)
endif()
# -----------------------------------------------------------------------------


# -----------------------------------------------------------------------------
# Setup cross-platform PCH

# relive_lib's PCH roughly halves its compile time. relive has no PCH: it's a single file, so
# building one would cost more than it saves.
target_precompile_headers(
    relive_lib PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/relive_lib/pch_shared.h"
)

target_precompile_headers(relive_lib_tests REUSE_FROM relive_lib)

target_precompile_headers(
    relive-editor PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Tools/editor/Source/pch_editor.h"
)

# -----------------------------------------------------------------------------

add_dependencies(relive_lib UpdateConfigHeader)
add_dependencies(editor_glue_dynamic_crt UpdateConfigHeader)

#add_dependencies(AliveLibAO UpdateConfigHeader)
#add_dependencies(AliveLibAE UpdateConfigHeader)

if(WIN32)
    # On Windows generate ZIP packages
    SET(CPACK_GENERATOR "ZIP")
endif()

if(APPLE)
    SET(CPACK_GENERATOR "DragNDrop")
endif()

SET(CPACK_PACKAGE_CONTACT "nemin@oddwords.hu")
SET(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://aliveteam.github.io/")
SET(CPACK_DEBIAN_PACKAGE_DEPENDS "libsdl3-0, zenity")

# bash is required to run install hooks
set(CPACK_RPM_RELIVE_REQUIRES_PRE "bash")

# package name
set(CPACK_RPM_RELIVE_PACKAGE_NAME "relive")

set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
  /usr/share/applications
  /usr/share/pixmaps
  /usr/include/GL
)

set(CPACK_DMG_DISABLE_APPLICATIONS_SYMLINK ON)
set(CPACK_DMG_BACKGROUND_IMAGE ${CMAKE_CURRENT_SOURCE_DIR}/assets/relive.png)

INCLUDE(CPack)
