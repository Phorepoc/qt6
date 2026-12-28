#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# rt.sh -- the runtime of the port: compiler wrappers (pp-gcc/pp-g++ = C/C++ over the C library, sym-g++ = native Symbian C++), the objects
# every image links, libphcompat.a, emulated TLS, and libstdc++ as one DLL for the process (phestdcxx.dll).
. /q/scripts/env.sh
set -u
RT=$W/rt; mkdir -p $RT
[ -f $W/emutls.so ] || bash /q/scripts/emutls.sh > /dev/null || exit 1
python3 /q/port/toolchain/rt.py --arch $ARCH $RT || exit 1
# --- the wrappers: the pdk's own, with the plug-in, 8-byte new (RHeap cells are 8-byte aligned; larger types take the aligned operator)
ARCH=$ARCH W=$W bash $PHOREPOC_PDK/tools/toolchain/mk_pure_wrappers.sh || exit 1
PLUG=-fplugin=$W/emutls.so; has tls && PLUG=
SYSDEF=; for w in once clock memalign; do has $w && SYSDEF="$SYSDEF -DPHQ_SYSTEM_${w^^}"; done
NEW=-faligned-new=8; has align16 && NEW=-faligned-new=16
CXXINC="-I$W/build/include/$LTRIP -I$W/build/include -I$GCC_SRC/libstdc++-v3/libsupc++"
sed -i "s#^exec \(\S*\) #exec \1 $PLUG $SYSDEF -fno-strict-aliasing -fcf-protection=none -DPHOREPOC=1 -D__symbian__=1 -U__linux__ -U__linux -Ulinux -U__gnu_linux__ -D__unix__=1 -I/q/port/include #" $W/bin/pp-gcc $W/bin/pp-g++
sed -i "s#^exec \(\S*\) #exec \1 $NEW -fexceptions -frtti $CXXINC #" $W/bin/pp-g++
# destructors of static and thread_local objects: __cxa_atexit / __cxa_thread_atexit of phestdcxx.dll (with the system's -fno-use-cxa-atexit
# GCC registers none for thread_local objects)
has tls || sed -i "s#'-fno-use-cxa-atexit'#-fuse-cxa-atexit#" $W/bin/pp-g++
# The system's native code calls members of null objects, so its flags keep the checks. Qt does not, and with them GCC refuses "address of a
# function != 0" as a constant (the tables of the JavaScript engine)
sed -i "s#'-fno-delete-null-pointer-checks'##" $W/bin/pp-gcc $W/bin/pp-g++
# --- libphcompat: cxxrt's C files (POSIX and C99 names) and the port's. Without its posix_memalign / memalign: free() cannot take their blocks
RENAME="-Dposix_memalign=ph_not_freeable_posix_memalign -Dmemalign=ph_not_freeable_memalign"; has memalign && RENAME=
T=/tmp/phc; rm -rf $T; mkdir -p $T
for f in /cxxrt/os/src/cxxrt/compat/*.c; do $W/bin/pp-gcc -O2 -w -ffunction-sections $RENAME -c $f -o $T/$(basename $f .c).o || exit 1; done
for f in /q/port/compat/*.c; do [ -f $f ] || continue; $W/bin/pp-gcc -O2 -Wall -ffunction-sections -c $f -o $T/q_$(basename $f .c).o || exit 1; done
for f in /q/port/compat/*.cpp; do $W/bin/sym-g++ $SYSDEF -idirafter $PHOREPOC_SYMBIAN/symbian-2010/oss.API_REF.Public_API/epoc32/include -c $f -o $T/$(basename $f .cpp).o || exit 1; done
for f in /q/port/compat/*.cxx; do $W/bin/pp-g++ -std=gnu++20 -O2 -Wall -ffunction-sections -c $f -o $T/$(basename $f .cxx).o || exit 1; done
# --- the end of an image: its static objects (p64ld.py links these)
$W/bin/sym-g++ -c /q/port/toolchain/dll_end.cpp -o $RT/dll_end.o && $W/bin/pp-g++ -O2 -Wall -c /q/port/toolchain/exe_end.cxx -o $RT/exe_end.o || exit 1
rm -f $RT/libphcompat.a; ${CROSS}ar rcs $RT/libphcompat.a $T/*.o
# --- emulated TLS (port/cxxrt/emutls.cpp), in phestdcxx.dll only
E=$T/emutls.o; if has tls; then E=; else $W/bin/sym-g++ -c /q/port/cxxrt/emutls.cpp -o $E || exit 1; fi
python3 /q/port/toolchain/split_libstdcxx.py $OUT/libstdc++.a $SYSIMG/pheeh.dll.lp64.def $RT/libstdcxx_dll.a $CROSS || exit 1
[ -n "${NOSTD:-}" ] && exit 0
# --- phestdcxx.dll: all of libstdc++ but the ABI half that pheeh.dll has (one unwinder and one exception state for the process)
rm -f $IMG/phestdcxx.dll*
python3 /q/port/toolchain/p64ld.py --dll --uid3 0xE7016A00 -o $IMG/phestdcxx.dll -Wl,--whole-archive $RT/libstdcxx_dll.a $E -Wl,--no-whole-archive; r=$?
ls -la $IMG; exit $r
