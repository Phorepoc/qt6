#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# cxx.sh -- libstdc++ (GCC 13.3, the container's compiler version) for the LP64 system: the pdk's own "Open C program" line,
# large code model, no PIC, emulated TLS. After Phorepoc/cxxrt recipes/build_libstdcxx.sh, which knows x32 and arm only.
. /q/scripts/env.sh
set -u
TAR=/q/dl/gcc-$GCCV.tar.xz
mkdir -p /q/dl $W/bin
if [ ! -d $GCC_SRC/libstdc++-v3 ]; then
	[ -f $TAR ] || curl -fsSL --retry 5 --retry-all-errors -o $TAR https://ftp.gnu.org/gnu/gcc/gcc-$GCCV/gcc-$GCCV.tar.xz || exit 1
	echo "0845e9621c9543a13f484e94584a49ffc0129970e9914624235fc1d061a0c083  $TAR" | sha256sum -c || exit 1
	tar -C $W -xf $TAR gcc-$GCCV/libstdc++-v3 gcc-$GCCV/libgcc gcc-$GCCV/include gcc-$GCCV/config gcc-$GCCV/gcc/DATESTAMP gcc-$GCCV/gcc/BASE-VER \
		gcc-$GCCV/gcc/DEV-PHASE gcc-$GCCV/config.guess gcc-$GCCV/config.sub gcc-$GCCV/install-sh gcc-$GCCV/ltmain.sh gcc-$GCCV/missing \
		gcc-$GCCV/libtool.m4 gcc-$GCCV/config-ml.in gcc-$GCCV/move-if-change gcc-$GCCV/mkinstalldirs gcc-$GCCV/depcomp gcc-$GCCV/config.rpath gcc-$GCCV/libiberty/cp-demangle.c gcc-$GCCV/libiberty/cp-demangle.h 2>&1 | head -3
	rm -rf $GCC_SRC/libstdc++-v3/testsuite $GCC_SRC/libstdc++-v3/doc; bash /q/scripts/cxxfix.sh > /dev/null
fi
S=$GCC_SRC; [ -f $W/emutls.so ] || bash /q/scripts/emutls.sh > /dev/null || exit 1
read -r CC64 MACH64 < <(cd $PHOREPOC_PDK/tools/emitter && python3 -c 'import sys; sys.argv[1:] = ["--arch", sys.argv[1]]
import build_mmp_x32 as B; print(B.CC, " ".join(B.A["machine"]))' $ARCH)
echo "compiler $CC64, machine $MACH64"
GINC=$(${CROSS}gcc -print-file-name=include)
mapfile -t FL < <(python3 $PHOREPOC_PDK/tools/openc_cflags.py --exe --arch $ARCH | grep -v -x -E -e '-x|c|-std=gnu11|-fno-exceptions|-fno-rtti|-fshort-wchar|-w|-ffreestanding|-fno-builtin|-masm=intel|-Dwchar_t=unsigned short|-D__SOFTFP=')
[ "${#FL[@]}" -gt 10 ] || { echo "openc_cflags.py failed"; exit 1; }
for t in gcc g++; do
	{ echo "#!/bin/sh"; echo -n "exec $CROSS$t $MACH64 -fplugin=$W/emutls.so "'"$@"'" -fno-pic "; printf "'%s' " "${FL[@]}" "-I$OVR" -include $OVR/ph_cxx_compat.h -idirafter $GINC; echo; } > $W/bin/ph-$t
	chmod +x $W/bin/ph-$t
done
[ -n "${WRAP_ONLY:-}" ] && exit 0
cp $S/libstdc++-v3/config/os/generic/* $S/libstdc++-v3/config/os/newlib/
cp $S/libgcc/gthr-posix.h $S/libgcc/gthr-default.h
B=$W/build; mkdir -p $B; cd $B
if [ ! -f Makefile ]; then
	sed -i 's/^\( *\)as_fn_error \$? "Link tests are not allowed.*/\1:/' $S/libstdc++-v3/configure
	sed -i 's/^\( *\)target_thread_file=`\$CXX -v 2>&1 .*/\1target_thread_file=posix/' $S/libstdc++-v3/configure
	CC=$W/bin/ph-gcc CXX=$W/bin/ph-g++ LDFLAGS="-nostdlib -nostartfiles -static" CFLAGS="-O2 -g0" CXXFLAGS="-O2 -g0 -fexceptions -frtti" \
		$S/libstdc++-v3/configure --host=$LTRIP --build=x86_64-linux-gnu --with-newlib --disable-shared --enable-static \
		--disable-multilib --disable-libstdcxx-pch --disable-nls --enable-libstdcxx-dual-abi --disable-libstdcxx-filesystem-ts \
		--enable-libstdcxx-threads --disable-libstdcxx-backtrace --with-default-libstdcxx-abi=new > /q/logs/cxx-configure-$ARCH.log 2>&1 || { tail -30 /q/logs/cxx-configure-$ARCH.log; exit 1; }
fi
# the link tests of configure cannot run for this target: what the C library (and phq_native.cpp) has is written down here
for d in CLOCK_MONOTONIC CLOCK_REALTIME NANOSLEEP SCHED_YIELD; do sed -i "s,^/\\* #undef _GLIBCXX_USE_$d \\*/,#define _GLIBCXX_USE_$d 1," config.h; done
# (the heap has no aligned blocks that free() takes: libstdc++ uses its own way for aligned new)
sed -i -E "s,^#define (HAVE_(_ALIGNED_MALLOC|POSIX_MEMALIGN|MEMALIGN|ALIGNED_ALLOC)) 1,/* #undef \1 */," config.h
make -C include > /q/logs/cxx-inc-$ARCH.log 2>&1 || tail -5 /q/logs/cxx-inc-$ARCH.log
make -k -j$JOBS > /q/logs/cxx-make-$ARCH.log 2>&1
echo "make exit $?"; grep -c "error:" /q/logs/cxx-make-$ARCH.log
grep "error:" /q/logs/cxx-make-$ARCH.log | cut -c1-220 | sort | uniq -c | sort -rn | head -40
rm -f $OUT/libstdc++.a; find $B/src $B/libsupc++ -name '*.o' ! -path '*/.libs/*.dll*' | sort > $OUT/objs.txt
${CROSS}ar rcs $OUT/libstdc++.a $(cat $OUT/objs.txt); ls -l $OUT/libstdc++.a; wc -l < $OUT/objs.txt
du -sh $W
