# SPDX-License-Identifier: GPL-3.0-or-later
#
# Compiler settings shared by every target.
#
# Floating point: the engine must give the same results as the Qt 5 qmake
# build it was ported from, bit for bit on Linux x86-64 with GCC
# (docs/PLAN.md §1.6). So the release flags are qmake's, not CMake's:
#   * -O2, not CMake's -O3;
#   * no -DNDEBUG with GCC and Clang: qmake's release build keeps assert()
#     there (it defines only QT_NO_DEBUG, which Qt6::Core adds for
#     non-debug configurations); with MSVC, qmake does define NDEBUG;
#   * WIN64 on 64-bit MSVC, as qmake defines it (see below);
#   * C++17 with GNU extensions (qmake's c++1z means -std=gnu++1z);
#   * -fno-fast-math on Linux, as OpenSoundMeter.pro has it;
#   * no FMA: the baseline x86-64 target has none. Contraction changes
#     results; tools/offline-runner/README.md shows by how much.
# On Linux the offline runner's comparison checks the result bit for bit.

set(CMAKE_CXX_EXTENSIONS ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_CXX_FLAGS_RELEASE "-O2")
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O2 -g")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        string(APPEND CMAKE_CXX_FLAGS_RELEASE " -fno-fast-math")
        string(APPEND CMAKE_CXX_FLAGS_RELWITHDEBINFO " -fno-fast-math")
    endif()
elseif(MSVC)
    # qmake's MSVC mkspec (common/msvc-desktop.conf): -O2, and NDEBUG in
    # release builds, unlike its GCC and Clang mkspecs.
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /DNDEBUG")
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "/O2 /Zi /DNDEBUG")
endif()

# qmake's MSVC mkspec also defines WIN64 for x64 targets, and the engine
# compiles different code under it (the NaN checks of averaging.cpp,
# deconvolution.cpp and measurement.cpp, issue #138; tst_averaging fails if
# an MSVC x64 build lacks it). Define it exactly where qmake did.
if(MSVC AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    add_compile_definitions(WIN64)
endif()

# Defines every target shares with OpenSoundMeter.pro.
add_compile_definitions(QT_DEPRECATED_WARNINGS QT_MESSAGELOGCONTEXT)
if(WIN32)
    add_compile_definitions(_USE_MATH_DEFINES)
    # Not from OpenSoundMeter.pro: <windows.h> otherwise defines min and max
    # as macros, which breaks std::min in files that include it
    # (app/benchmark). Qt's own qt_windows.h defines it for the same reason.
    add_compile_definitions(NOMINMAX)
endif()
if(MSVC)
    # Sources contain UTF-8 symbols (−, ±) in comments.
    add_compile_options(/utf-8)
endif()

# Warning flags for every target. No -Werror: new code includes inherited
# headers whose warnings would fail it. cmake/check_warnings.py holds each
# file to cmake/warnings-baseline.txt instead, and a file not listed there
# (all new code) to none (docs/DESIGN.md D29).
function(app_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

# Sanitizers (GCC/Clang). UBSan is fatal, so a report fails the test.
# float-divide-by-zero is left out on purpose: IEEE 754 defines it, and the
# code relies on it in places listed in tests/README.md.
if(APP_SANITIZE)
    if(MSVC)
        message(FATAL_ERROR "APP_SANITIZE is for GCC and Clang")
    endif()
    string(REPLACE ";" "," _app_sanitizers "${APP_SANITIZE}")
    add_compile_options(-fsanitize=${_app_sanitizers} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${_app_sanitizers})
    if("undefined" IN_LIST APP_SANITIZE)
        add_compile_options(-fno-sanitize-recover=undefined)
        add_link_options(-fno-sanitize-recover=undefined)
    endif()
endif()
