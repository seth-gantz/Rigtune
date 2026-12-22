# SPDX-License-Identifier: GPL-3.0-or-later
#
# THIRD-PARTY-NOTICES.txt (docs/DESIGN.md §16.1, D79): the template
# packaging/THIRD-PARTY-NOTICES.txt.in, with Lucide's licence and, in builds
# with ASIO, the ASIO SDK's licence and the notice of its host/ files, read
# from the unchanged files in third_party/. About shows it; every package
# includes it.

function(app_write_notices output with_asio)
    file(READ "${PROJECT_SOURCE_DIR}/third_party/lucide/LICENSE" LUCIDE_LICENSE)
    string(STRIP "${LUCIDE_LICENSE}" LUCIDE_LICENSE)
    set(ASIO_NOTICES "")
    if(with_asio)
        set(sdk "${PROJECT_SOURCE_DIR}/third_party/asiosdk")
        file(READ "${sdk}/LICENSE.txt" licence)
        string(REPLACE "\r" "" licence "${licence}")
        string(STRIP "${licence}" licence)
        # The BSD-style notice shared by the five host/ files: from the
        # "// LICENSE" line to the end of the disclaimer, without "// ".
        file(STRINGS "${sdk}/host/asiodrivers.cpp" lines)
        set(notice "")
        set(inside FALSE)
        foreach(line IN LISTS lines)
            string(REPLACE "\r" "" line "${line}")
            if(line MATCHES "^// LICENSE")
                set(inside TRUE)
            endif()
            if(inside AND NOT line MATCHES "^//-+$")
                string(REGEX REPLACE "^// ?" "" line "${line}")
                string(REGEX REPLACE "[ \t]+$" "" line "${line}")
                string(APPEND notice "${line}\n")
            endif()
            if(inside AND line MATCHES "POSSIBILITY OF SUCH DAMAGE")
                break()
            endif()
        endforeach()
        if(NOT notice MATCHES "POSSIBILITY OF SUCH DAMAGE")
            message(FATAL_ERROR "Notices: the ASIO host/ notice was not found in asiodrivers.cpp")
        endif()
        string(CONCAT ASIO_NOTICES
            "\n\nSteinberg ASIO SDK 2.3.5\n"
            "----------------------------------------------------------------\n\n"
            "ASIO is a registered trademark of Steinberg Media Technologies GmbH.\n\n"
            "The Windows build contains code from the ASIO SDK, unchanged, used under\n"
            "the GNU GPL version 3 option of its licence:\n\n"
            "${licence}\n\n"
            "Its host files (asiodrivers, ginclude, asiolist) carry this notice:\n\n"
            "${notice}")
    endif()
    configure_file("${PROJECT_SOURCE_DIR}/packaging/THIRD-PARTY-NOTICES.txt.in" "${output}" @ONLY)
endfunction()
