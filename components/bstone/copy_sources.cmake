# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Copies bstone's files from BS_SRC to BS and changes the copies
# (patches.cmake). For the badge from CMakeLists.txt, for a PC from
# tools/host/CMakeLists.txt.

set(BS_PATCHED "")

# bs_patch(<file> <old> <new> ...): each old text must be there exactly
# once. After a submodule update that moves it, the configure step stops
# here. "@SEMI@" stands for a semicolon, "@LB@" and "@RB@" for brackets.
function(bs_patch rel)
    if(rel IN_LIST BS_PATCHED)
        message(FATAL_ERROR "${rel}: a second bs_patch() would undo the first")
    endif()
    file(READ ${BS_SRC}/${rel} text)
    # A list of CMake splits at semicolons and joins inside brackets.
    math(EXPR odd "${ARGC} % 2")
    if(NOT odd)
        message(FATAL_ERROR "${rel}: an old text without a new one")
    endif()
    set(i 1)
    while(i LESS ARGC)
        set(old "${ARGV${i}}")
        math(EXPR i "${i} + 1")
        set(new "${ARGV${i}}")
        math(EXPR i "${i} + 1")
        foreach(v old new)
            string(REPLACE "@SEMI@" ";" ${v} "${${v}}")
            string(REPLACE "@LB@" "[" ${v} "${${v}}")
            string(REPLACE "@RB@" "]" ${v} "${${v}}")
        endforeach()
        string(FIND "${text}" "${old}" first)
        string(FIND "${text}" "${old}" last REVERSE)
        if(first EQUAL -1 OR NOT first EQUAL last)
            message(FATAL_ERROR "${rel}: the text to change is not there exactly once: ${old}")
        endif()
        string(REPLACE "${old}" "${new}" text "${text}")
    endwhile()
    string(PREPEND text "// Changed at build time for tanmatsu-blakestone: see components/bstone/patches.cmake there.\n#line 1\n")
    # Only when it differs: an unchanged copy is not compiled again.
    set(have "")
    if(EXISTS ${BS}/${rel})
        file(READ ${BS}/${rel} have)
    endif()
    if(NOT "${have}" STREQUAL "${text}")
        file(WRITE ${BS}/${rel} "${text}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${BS_SRC}/${rel})
    list(APPEND BS_PATCHED ${rel})
    set(BS_PATCHED "${BS_PATCHED}" PARENT_SCOPE)
endfunction()

include(${CMAKE_CURRENT_LIST_DIR}/patches.cmake)

# Whole files of ours in the place of bstone's.
file(GLOB BS_REPLACED RELATIVE ${CMAKE_CURRENT_LIST_DIR}/replace ${CMAKE_CURRENT_LIST_DIR}/replace/*)
foreach(rel ${BS_REPLACED})
    configure_file(${CMAKE_CURRENT_LIST_DIR}/replace/${rel} ${BS}/${rel} COPYONLY)
endforeach()

file(GLOB names RELATIVE ${BS_SRC} ${BS_SRC}/*.cpp ${BS_SRC}/*.h ${BS_SRC}/dosbox/*.cpp ${BS_SRC}/dosbox/*.h)
foreach(rel ${names})
    if(NOT rel IN_LIST BS_PATCHED AND NOT rel IN_LIST BS_REPLACED)
        configure_file(${BS_SRC}/${rel} ${BS}/${rel} COPYONLY)
    endif()
endforeach()
