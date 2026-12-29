# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# bstone as an ESP-IDF component: copies of its files with the changes of
# patches.cmake, the port's shared files (port/) and the badge's side
# (port/badge/). tools/host builds the same without the last for a PC.

set(BS_SRC ${CMAKE_CURRENT_LIST_DIR}/bstone/src/bstone/src)
if(NOT EXISTS ${BS_SRC}/3d_main.cpp)
    message(FATAL_ERROR "bstone is missing. Run: git submodule update --init")
endif()
include(${CMAKE_CURRENT_LIST_DIR}/sources.cmake)
idf_build_get_property(build_dir BUILD_DIR)
set(BS ${build_dir}/bstone-src)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include(${CMAKE_CURRENT_LIST_DIR}/copy_sources.cmake)
endif()

list(TRANSFORM BS_ENGINE_SOURCES PREPEND ${BS}/)
list(TRANSFORM BS_OPL_SOURCES PREPEND ${BS}/)
set(shared ${BS_PORT_SOURCES} ${BS_DRAW_SOURCES})
set(badge port/badge/bs_app.cpp port/badge/bs_input.cpp port/badge/bs_screen.cpp port/badge/bs_sound_out.cpp
    port/badge/bs_tanmatsu.cpp)

idf_component_register(
    SRCS ${BS_ENGINE_SOURCES} ${BS_OPL_SOURCES} ${shared} ${badge}
    INCLUDE_DIRS port/badge
    PRIV_INCLUDE_DIRS port ${BS} ${BS}/dosbox
    REQUIRES tpk_menu
    PRIV_REQUIRES esp_timer badge-bsp tpk_audio tpk_display tpk_sdlog tpk_crashlog tpk_heartbeat tpk_badge_hid tpk_profiler tpk_picolibc_fix
    LDFRAGMENTS linker.lf
)
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

# bstone takes int32_t for int, while it is long on this compiler
# (shim/int32_is_int.h). No file with C++ of the game may be left out.
set(common -include ${CMAKE_CURRENT_LIST_DIR}/shim/int32_is_int.h -include ${CMAKE_CURRENT_LIST_DIR}/shim/bs_prefix.h
    -std=gnu++17 -O2 -fwrapv -fno-strict-aliasing -fsigned-char -ffp-contract=off -fno-math-errno -ffunction-sections -fdata-sections)
set_property(SOURCE ${BS_ENGINE_SOURCES} ${BS_OPL_SOURCES} ${shared} APPEND PROPERTY COMPILE_OPTIONS ${common})
set_property(SOURCE ${BS_ENGINE_SOURCES} ${BS_OPL_SOURCES} APPEND PROPERTY COMPILE_OPTIONS
    -w -include ${CMAKE_CURRENT_LIST_DIR}/shim/bs_engine.h)
set_property(SOURCE ${BS_ENGINE_SOURCES} ${shared} APPEND PROPERTY COMPILE_OPTIONS -fsingle-precision-constant)
set_property(SOURCE ${BS_ENGINE_SOURCES} ${shared} APPEND PROPERTY COMPILE_DEFINITIONS BS_FLOAT)
set_property(SOURCE ${BS_ENGINE_SOURCES} ${BS_OPL_SOURCES} ${shared} APPEND PROPERTY COMPILE_DEFINITIONS NDEBUG)
# These see ESP-IDF's headers, which want the compiler's own int32_t; what
# they share with the rest (bs_port.h) must not have an int32_t in it.
set_property(SOURCE ${badge} APPEND PROPERTY COMPILE_OPTIONS -std=gnu++17 -O2)

if(BS_TEST)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LOG_LOCAL_LEVEL=ESP_LOG_INFO)
endif()
if(BS_RELEASE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BS_RELEASE=1)
endif()
