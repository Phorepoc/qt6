# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# pipe.py BENCH -- (build.sh) the bench's kernel gets the pipe driver, which the kernel of a device has: pipe() of the C library needs it.
# Changes a copy of the bench: the driver's file in board/board.env, its installation in front of the input devices in board/am_input.cpp.
import sys

b = sys.argv[1] + "/board/"
with open(b + "board.env", "a") as f:
    f.write('BOARD_RENFILES="$BOARD_RENFILES|$EKA/drivers/pipe/dpipe.cpp:$V_DRV -I$EKA/drivers/pipe '
            '-DCreateLogicalDevice=CreateLogicalDevice_pipe -DKernelModuleEntry=KernelModuleEntry_pipe"\n')
s = open(b + "am_input.cpp").read()
a = "void Arm64StartInput()\t\t// from am_media.cpp, after the drivers are installed\n\t{\n"
assert s.count(a) == 1, "am_input.cpp has changed"
s = s.replace(a, "DLogicalDevice* CreateLogicalDevice_pipe();\n" + a + '\tKern::Printf("[pipe] logical device -> %d", Kern::InstallLogicalDevice(CreateLogicalDevice_pipe()));\n')
open(b + "am_input.cpp", "w").write(s)
