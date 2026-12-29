# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Copies the folders of NBlood that the build needs from NB_SRC to NB, and
# changes the copies (patches.cmake). For the badge from CMakeLists.txt, for a
# PC as a script:
#   cmake -DNB_SRC=<NBlood/source> -DNB=<folder> -P copy_sources.cmake

set(copied_dirs exhumed/src build/src build/include audiolib/src audiolib/include mact/src mact/include
    imgui/include)
set(NB_PATCHED "")

# nb_patch(<file> <old> <new> ...): each old text must be there exactly
# once. After a submodule update that moves it, the configure step stops
# here. "@SEMI@" stands for a semicolon.
function(nb_patch rel)
    file(READ ${NB_SRC}/${rel} text)
    # By number: a list of the arguments would lose the empty ones.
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
        string(REPLACE "@SEMI@" ";" old "${old}")
        string(REPLACE "@SEMI@" ";" new "${new}")
        string(FIND "${text}" "${old}" first)
        string(FIND "${text}" "${old}" last REVERSE)
        if(first EQUAL -1 OR NOT first EQUAL last)
            message(FATAL_ERROR "${rel}: the text to change is not there exactly once: ${old}")
        endif()
        string(REPLACE "${old}" "${new}" text "${text}")
    endwhile()
    string(PREPEND text "// Changed at build time for tanmatsu-powerslave: see components/exhumed/patches.cmake there.\n#line 1\n")
    # Only when it differs: an unchanged copy is not compiled again.
    set(out ${NB}/${rel})
    set(have "")
    if(EXISTS ${out})
        file(READ ${out} have)
    endif()
    if(NOT "${have}" STREQUAL "${text}")
        file(WRITE ${out} "${text}")
    endif()
    if(NOT CMAKE_SCRIPT_MODE_FILE)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${NB_SRC}/${rel})
    endif()
    list(APPEND NB_PATCHED ${rel})
    set(NB_PATCHED "${NB_PATCHED}" PARENT_SCOPE)
endfunction()

include(${CMAKE_CURRENT_LIST_DIR}/patches.cmake)

foreach(dir ${copied_dirs})
    file(GLOB names RELATIVE ${NB_SRC} ${NB_SRC}/${dir}/*.*)
    foreach(rel ${names})
        if(NOT rel IN_LIST NB_PATCHED AND NOT IS_DIRECTORY ${NB_SRC}/${rel})
            # Copies only when the contents differ.
            configure_file(${NB_SRC}/${rel} ${NB}/${rel} COPYONLY)
        endif()
    endforeach()
endforeach()
# Headers in folders of their own (glad/, KHR/).
foreach(dir glad/include voidwrap/include)
    file(COPY ${NB_SRC}/${dir}/ DESTINATION ${NB}/${dir})
endforeach()
