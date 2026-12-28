# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# env.sh -- sourced inside the container. /q = the port's folder (scripts, port, patches), /qt = the work volume,
# /w = the 64-bit image's build tree (read only).
ARCH=${ARCH:-x64}
QTV=$(cat /q/VERSION)
T=${T:-/w}	# the tree of the image: core, pdk, build (in.sh gives it: TREE of local.sh)
export PHOREPOC_PDK=$T/pdk PHOREPOC_CORE=$T/core PHOREPOC_SYMBIAN=${SYMBIAN_SRC:-$T/core/symbian} PHOREPOC_BUILD=/qt/build$([ "$ARCH" = x64 ] || echo -$ARCH) PHOREPOC_ARCH=$ARCH
export PYTHONDONTWRITEBYTECODE=1
if [ "$ARCH" = arm64 ]; then CROSS=aarch64-linux-gnu-; LTRIP=aarch64-unknown-elf; else CROSS=; LTRIP=x86_64-unknown-elf; fi
V=${V:-}                              # a second build next to the first (V=-bare)
W=/qt/cxx-$ARCH$V                    # compiler wrappers, libstdc++ (headers in build/include), libphcompat
OUT=/qt/lib-$ARCH$V                  # archives the images link
IMG=/qt/img-$ARCH$V                  # the port's images (+ .elf, .lp64.def)
SYSIMG=/qt/sysimg-$ARCH      # the libraries of the system the images link against (a snapshot: tree.sh)
GCCV=13.3.0
GCC_SRC=$W/gcc-$GCCV
OVR=$PHOREPOC_PDK/tools/toolchain/openc_posix
JOBS=${JOBS:-4}
# What the system itself provides by now; the port's own version is left out then (rt.sh). Words: tls (thread_local and its destructors,
# __cxa_atexit), once (pthread_once), clock (clock_gettime), memalign (posix_memalign whose blocks free() takes), align16 (malloc gives
# 16-byte aligned blocks, on both the user's and the image's heap). After a change: rt.sh, then everything again.
SYSTEM=${SYSTEM:-}
export V SYSTEM
has() { case " $SYSTEM " in *" $1 "*) return 0 ;; esac; return 1; }
mkdir -p "$W" "$OUT" "$IMG"
export P64_ARCH=$ARCH P64_PDK=$PHOREPOC_PDK P64_RT=$W/rt P64_SYSIMG=$SYSIMG P64_IMG=$IMG P64_LIBS=$IMG:$OUT P64_DEFS=/q/port/defs/$ARCH$V
export PHE_TOOLS=$W/bin PHE_SYSROOT=/qt/inst-$ARCH$V
# Every build is watched: it ends when the disk of the containers has less than MINFREE MiB free or the work volume more than MAXVOL MiB
ninja() {
	command ninja "$@" & local p=$! free used
	while kill -0 $p 2>/dev/null; do
		free=$(df --output=avail -m /qt | tail -1); used=$(du -sm /qt 2>/dev/null | cut -f1)
		if [ "$free" -lt "${MINFREE:-4200}" ] || [ "${used:-0}" -gt "${MAXVOL:-4900}" ]; then
			kill -INT $p; wait $p; echo "error: stopped by the disk guard: $free MiB free, volume $used MiB"
			echo "DISK GUARD: $free MiB free, volume $used MiB" >&2; return 99
		fi
		sleep 5
	done
	wait $p
}
