# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# CMake platform module: Phorepoc OS (64-bit). A program is NAME.exe, a library NAME.dll; both are written by p64ld.py, which leaves
# NAME.dll.elf and NAME.dll.lp64.def beside the image for the libraries' users (there is no separate import library).
#
# Target properties: PHOREPOC_UID3, PHOREPOC_CAPS (a number: bit = TCapability), PHOREPOC_HEAP (MIN,MAX), PHOREPOC_STACK. They reach the link
# line through phe_phorepoc_image() below.
set(UNIX 1)
set(PHOREPOC 1)

set(CMAKE_SHARED_LIBRARY_PREFIX "")
set(CMAKE_SHARED_LIBRARY_SUFFIX ".dll")
set(CMAKE_SHARED_MODULE_PREFIX "")
set(CMAKE_SHARED_MODULE_SUFFIX ".dll")
set(CMAKE_STATIC_LIBRARY_PREFIX "lib")
set(CMAKE_STATIC_LIBRARY_SUFFIX ".a")
set(CMAKE_EXECUTABLE_SUFFIX ".exe")
set(CMAKE_PLATFORM_NO_VERSIONED_SONAME 1)      # NAME.dll, no links: the version is in the image
set(CMAKE_DL_LIBS "")
set(CMAKE_FIND_LIBRARY_PREFIXES "lib" "")
set(CMAKE_FIND_LIBRARY_SUFFIXES ".dll" ".a")
set(CMAKE_THREAD_LIBS_INIT "")
set(CMAKE_HAVE_LIBC_PTHREAD 1)
set(CMAKE_USE_PTHREADS_INIT 1)

foreach(l C CXX)
    set(CMAKE_SHARED_LIBRARY_${l}_FLAGS "")            # no position-independent code: the loader relocates 64-bit words
    set(CMAKE_SHARED_LIBRARY_CREATE_${l}_FLAGS "")
    set(CMAKE_SHARED_MODULE_CREATE_${l}_FLAGS "")
    set(CMAKE_SHARED_LIBRARY_LINK_${l}_FLAGS "")
    set(CMAKE_${l}_COMPILE_OPTIONS_PIC "")
    set(CMAKE_${l}_COMPILE_OPTIONS_PIE "")
    set(CMAKE_${l}_LINK_OPTIONS_PIE "")
    set(CMAKE_${l}_LINK_OPTIONS_NO_PIE "")
    set(CMAKE_SHARED_LIBRARY_RUNTIME_${l}_FLAG "")
    set(CMAKE_SHARED_LIBRARY_SONAME_${l}_FLAG "")
    set(CMAKE_EXECUTABLE_RUNTIME_${l}_FLAG "")
    set(CMAKE_${l}_CREATE_SHARED_LIBRARY "<CMAKE_COMMAND> -E env python3 ${PHE_P64LD} --dll -o <TARGET> <LINK_FLAGS> <OBJECTS> <LINK_LIBRARIES>")
    set(CMAKE_${l}_CREATE_SHARED_MODULE "${CMAKE_${l}_CREATE_SHARED_LIBRARY}")
    set(CMAKE_${l}_LINK_EXECUTABLE "<CMAKE_COMMAND> -E env python3 ${PHE_P64LD} --exe -o <TARGET> <LINK_FLAGS> <OBJECTS> <LINK_LIBRARIES>")
endforeach()
