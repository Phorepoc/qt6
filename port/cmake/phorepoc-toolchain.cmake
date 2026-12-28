# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# CMake toolchain file: 64-bit Phorepoc OS. The environment names the pieces (scripts/env.sh): PHE_TOOLS = the folder with the compiler
# wrappers pp-gcc, pp-g++, P64_* = what p64ld.py needs.
set(CMAKE_SYSTEM_NAME Phorepoc)
set(CMAKE_SYSTEM_VERSION 10)
if("$ENV{P64_ARCH}" STREQUAL "arm64")
    set(CMAKE_SYSTEM_PROCESSOR aarch64)
    set(_phe_cross aarch64-linux-gnu-)
else()
    set(CMAKE_SYSTEM_PROCESSOR x86_64)
    set(_phe_cross "")
endif()
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}")
set(PHE_P64LD "${CMAKE_CURRENT_LIST_DIR}/../toolchain/p64ld.py")
set(CMAKE_C_COMPILER "$ENV{PHE_TOOLS}/pp-gcc")
set(CMAKE_CXX_COMPILER "$ENV{PHE_TOOLS}/pp-g++")
set(CMAKE_AR "/usr/bin/${_phe_cross}ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "/usr/bin/${_phe_cross}ranlib" CACHE FILEPATH "")
set(CMAKE_NM "/usr/bin/${_phe_cross}nm" CACHE FILEPATH "")
set(CMAKE_OBJDUMP "/usr/bin/${_phe_cross}objdump" CACHE FILEPATH "")
set(CMAKE_OBJCOPY "/usr/bin/${_phe_cross}objcopy" CACHE FILEPATH "")
set(CMAKE_STRIP "/bin/true" CACHE FILEPATH "")         # an image holds no symbols
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
if(NOT CMAKE_FIND_ROOT_PATH)
    set(CMAKE_FIND_ROOT_PATH "$ENV{PHE_SYSROOT}")
endif()
# OpenGL ES and EGL of the system, for a Qt that is built with them (tree.sh makes these files)
foreach(name EGL GLESv2)
    if(EXISTS "$ENV{P64_SYSIMG}/lib${name}.dll")
        set(${name}_LIBRARY "$ENV{P64_SYSIMG}/lib${name}.dll" CACHE FILEPATH "")
        set(${name}_INCLUDE_DIR "$ENV{P64_SYSIMG}/gl" CACHE PATH "")
    endif()
endforeach()
# a configure check links a real program: p64ld refuses a name no library has, so a function check tells the truth
set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
# native C++ for the application framework (the plug-in of the platform): its own headers, 2-byte wchar_t
set(QT_PHOREPOC_NATIVE_CXX bash "${CMAKE_CURRENT_LIST_DIR}/../../scripts/native.sh")
