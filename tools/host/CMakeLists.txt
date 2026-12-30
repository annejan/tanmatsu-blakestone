# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The game and the port's shared files for a PC, with a script as the player
# and a clock that runs as fast as it can. See NOTES.md, "Tests on a PC".
#   cmake -S tools/host -B build-host -G Ninja [-DBS_REFERENCE=ON] [-DBS_SANITIZE=ON]
# BS_REFERENCE: bstone's own drawing loops with double, to compare pictures.
cmake_minimum_required(VERSION 3.16)
project(blakestone_host CXX)
option(BS_REFERENCE "bstone's own drawing, with double" OFF)
option(BS_SANITIZE "address and undefined behaviour sanitizers" OFF)
option(BS_32 "pointers of 32 bits, as on the badge" OFF)

set(component ${CMAKE_CURRENT_LIST_DIR}/../../components/bstone)
set(BS_SRC ${component}/bstone/src/bstone/src)
set(BS ${CMAKE_CURRENT_BINARY_DIR}/bstone)
include(${component}/sources.cmake)
include(${component}/copy_sources.cmake)

if(BS_REFERENCE)
    list(APPEND BS_ENGINE_SOURCES ${BS_REFERENCE_SOURCES})
else()
    list(APPEND BS_PORT_SOURCES ${BS_DRAW_SOURCES})
endif()
list(TRANSFORM BS_ENGINE_SOURCES PREPEND ${BS}/)
list(TRANSFORM BS_OPL_SOURCES PREPEND ${BS}/)
list(TRANSFORM BS_PORT_SOURCES PREPEND ${component}/)

add_executable(blakestone ${BS_ENGINE_SOURCES} ${BS_OPL_SOURCES} ${BS_PORT_SOURCES} host.cpp)
target_include_directories(blakestone PRIVATE ${BS} ${BS}/dosbox ${component}/port)
target_compile_features(blakestone PRIVATE cxx_std_17)
target_compile_options(blakestone PRIVATE -O2 -g -fwrapv -fno-strict-aliasing -fsigned-char -ffp-contract=off)
set_property(SOURCE ${BS_ENGINE_SOURCES} ${BS_OPL_SOURCES} APPEND PROPERTY COMPILE_OPTIONS
    -w -include ${component}/shim/bs_prefix.h -include ${component}/shim/bs_engine.h)
set_property(SOURCE ${BS_PORT_SOURCES} host.cpp APPEND PROPERTY COMPILE_OPTIONS
    -Wall -Wextra -include ${component}/shim/bs_prefix.h)
if(NOT BS_REFERENCE)
    set_property(SOURCE ${BS_ENGINE_SOURCES} ${BS_PORT_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -fsingle-precision-constant)
    set_property(SOURCE ${BS_ENGINE_SOURCES} ${BS_PORT_SOURCES} host.cpp APPEND PROPERTY COMPILE_DEFINITIONS BS_FLOAT)
endif()
if(BS_32)
    target_compile_options(blakestone PRIVATE -m32 -msse2 -mfpmath=sse)
    target_link_options(blakestone PRIVATE -m32)
endif()
if(BS_SANITIZE)
    # jm_tp.cpp takes minutes with these at -O2.
    set_property(SOURCE ${BS}/jm_tp.cpp APPEND PROPERTY COMPILE_OPTIONS -O0)
    target_compile_options(blakestone PRIVATE -fsanitize=address,undefined,float-cast-overflow -fno-sanitize=alignment -fno-omit-frame-pointer)
    # It measures the places of members with a null pointer.
    set_property(SOURCE ${BS}/dosbox/dbopl.cpp APPEND PROPERTY COMPILE_OPTIONS -fno-sanitize=null)
    target_link_options(blakestone PRIVATE -fsanitize=address,undefined)
endif()
