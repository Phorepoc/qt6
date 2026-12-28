# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# mouse.ps1 X Y [BUTTONS [WHEEL]] -- (on the PC) the mouse of the port's VM through the VirtualBox COM API: move to the screen's pixel, press and
# release BUTTONS (1 left, 2 right, 4 middle), turn the wheel (> 0 = towards the user; negative numbers only as -Wheel -2). With -ToX and -ToY: hold the button and move there in 200 ms
param([int]$X, [int]$Y, [int]$Buttons = 0, [int]$Wheel = 0, [string]$Vm = "Phorepoc-qt6", [int]$ToX = -1, [int]$ToY = -1)
$vb = New-Object -ComObject VirtualBox.VirtualBox
$s = New-Object -ComObject VirtualBox.Session
$vb.FindMachine($Vm).LockMachine($s, 1)
try {
    $m = $s.Console.Mouse
    $m.PutMouseEventAbsolute($X + 1, $Y + 1, 0, 0, 0)
    Start-Sleep -Milliseconds 300
    if ($Buttons) {
        $m.PutMouseEventAbsolute($X + 1, $Y + 1, 0, 0, $Buttons)
        Start-Sleep -Milliseconds 60
        $m.PutMouseEventAbsolute($X + 1, $Y + 1, 0, 0, $Buttons)
        if ($ToX -ge 0) {
            for ($i = 1; $i -le 10; $i++) {
                $m.PutMouseEventAbsolute($X + 1 + ($ToX - $X) * $i / 10, $Y + 1 + ($ToY - $Y) * $i / 10, 0, 0, $Buttons)
                Start-Sleep -Milliseconds 20
            }
            $X = $ToX; $Y = $ToY
        } else { Start-Sleep -Milliseconds 140 }
        $m.PutMouseEventAbsolute($X + 1, $Y + 1, 0, 0, 0)
    }
    if ($Wheel) { $m.PutMouseEventAbsolute($X + 1, $Y + 1, $Wheel, 0, 0) }
} finally { $s.UnlockMachine() }
