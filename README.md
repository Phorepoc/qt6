<!-- Copyright The Phorepoc Authors -->
<!-- SPDX-License-Identifier: AGPL-3.0-only -->

# Qt 6 for Phorepoc OS

This repository ports Qt 6.12.1 (an LTS release) to [Phorepoc OS](https://github.com/Phorepoc), 64-bit only. It holds the patches to Qt's own sources with the platform plug-in in them, the runtime and link tools the port needs, the build scripts, and the test programs. Qt's sources are not copied here: `scripts/fetch.sh` takes them from the Qt Project.

It runs on the 64-bit PC image. There is no release yet.

## What runs

| Part | State on x86-64 |
|---|---|
| Qt Core, Qt GUI, Qt Widgets | run: files, threads, timers, settings, windows, dialogs, touch, mouse and wheel, the system's text input, clipboard, theme colours and fonts, rotation |
| Qt Network | runs: TCP, UDP, HTTP, HTTPS with TLS 1.2 and 1.3; it uses the certificate authorities the user has allowed in the system. It needs release v0.25.1 of the PC image or later |
| Qt SVG | runs, also as picture format and icon engine |
| Qt QML, Qt Quick | run with the software renderer; JavaScript is interpreted |
| Qt Quick Layouts, Qt Quick Controls (Basic style) | run with the software renderer. Programs find them as modules in `\resource\qt6\qml`. Other styles are not built |

The same parts build for arm64 (`ARCH=arm64`).

## Not included

- `QProcess`, `QFile::map()`, named time zones and `QThread::terminate()` are not available.
- Shader effects and the threaded render loop. The packages draw Quick in software; OpenGL ES is a build switch, see below.
- Qt DBus, Qt SQL, Qt XML, Qt Print Support, Qt Multimedia, Qt WebEngine and everything not named above.

There is no 32-bit build, and nothing here runs on phones with an older system.

## Build

Needed: Docker with about 5 GB free, Git, Bash (on Windows Git Bash), and for the tests VirtualBox and a Windows PC (`scripts/mouse.ps1` moves the pointer through VirtualBox's COM interface).

1. The build image. It is `ghcr.io/phorepoc/arm`, which has GCC 13.3 for x86-64 and arm64, with CMake, Ninja and the header files for GCC plug-ins added:

   ```sh
   docker build -t qt6-build scripts/image
   ```

2. The system to build against: a finished build of the 64-bit PC image, a directory (or Docker volume) that holds `pdk/`, `core/` and `build/`. The [PDK](https://github.com/Phorepoc/pdk) makes it. The port reads headers, link files and OpenSSL's archives from there and writes nothing into it. A checkout of [cxxrt](https://github.com/Phorepoc/cxxrt) is needed as well.

3. Where these are goes into `scripts/local.env`, which Git ignores. `scripts/local.sh` lists every name that can be set:

   ```sh
   SYSTEM_TREE=/path/to/the/tree     # with pdk/, core/ and build/ in it
   CXXRT=/path/to/cxxrt
   ```

4. The sources, the tools that run on the PC, the C++ runtime, and Qt:

   ```sh
   bash scripts/fetch.sh qtbase qtsvg qtdeclarative
   for m in qtbase qtsvg qtdeclarative; do bash scripts/presync.sh $m; done
   bash scripts/in.sh 1800 q host.sh qtbase
   bash scripts/in.sh 300 q tree.sh
   bash scripts/in.sh 600 q cxx-rt.sh
   bash scripts/in.sh 1800 q qtbase.sh
   bash scripts/in.sh 900 q module.sh qtsvg
   ```

   `in.sh SECONDS NAME SCRIPT` runs one script of `scripts/` in the container with a time limit. Results are kept in the Docker volume `qt6-w`.

5. Qt Quick needs two more tools for the PC. Its libraries are built one by one, because everything together needs much more disk space:

   ```sh
   bash scripts/fetch.sh qtshadertools && bash scripts/presync.sh qtshadertools
   bash scripts/in.sh 1800 q host.sh qtshadertools
   bash scripts/in.sh 1800 q host.sh qtdeclarative
   bash scripts/in.sh 1800 q module.sh qtdeclarative Quick
   ```

   Qt Quick Layouts and Controls, with the plug-ins of the QML modules, are further targets of the same script:

   ```sh
   bash scripts/in.sh 1800 q module.sh qtdeclarative qtquick2plugin quickwindow QuickTemplates2 qtquicktemplates2plugin \
       QuickLayouts qquicklayoutsplugin QuickControls2 qtquickcontrols2plugin qtquickcontrols2implplugin \
       QuickControls2Basic qtquickcontrols2basicstyleplugin qtquickcontrols2basicstyleimplplugin
   ```

OpenGL ES 2 is a switch at the configuration of qtbase, `ENVS="-e OPENGL=1"` in front of `in.sh ... qtbase.sh configure`; configure qtdeclarative again after it. Quick then draws with OpenGL ES when `QT_QUICK_BACKEND=rhi` is set. With `ENVS="-e V=-gl -e OPENGL=1"` the build goes into folders of its own.

## Test

`vm/` needs two files: `phorepoc.iso`, the 64-bit PC image (`phorepoc-pc-x64.iso` of a [release](https://github.com/Phorepoc/adaptation-pc/releases)), and `base.vdi`, a small disk with a FAT file system that becomes drive C:.

```sh
bash scripts/in.sh 95 q test.sh cxxtest
bash scripts/in.sh 95 q qtest.sh qtcoretest
bash scripts/in.sh 95 q qtest.sh qtguitest "Qt test"
bash scripts/vm.sh start                      # makes the machine "Phorepoc-qt6", boots it, opens Terminal
bash scripts/vm.sh run qtcoretest 60
bash scripts/vm.sh run "phestart E7016A13"    # programs with windows start by their number, port/toolchain/uids.tsv
bash scripts/vm.sh shot window
bash scripts/vm.sh stop
```

arm64 runs in QEMU, with the test bench of [adaptation-arm64](https://github.com/Phorepoc/adaptation-arm64):

```sh
bash scripts/emu.sh build
bash scripts/emu.sh start
bash scripts/emu.sh terminal
bash scripts/emu.sh run qtcoretest 60
bash scripts/emu.sh stop
```

## Layout

| Folder | What is in it |
|---|---|
| `patches/` | the changes to Qt 6.12.1, one patch for each module; `fetch.sh` applies them |
| `port/compat`, `port/include`, `port/cxxrt` | what the C and C++ libraries of the system lack |
| `port/toolchain`, `port/cmake` | linker front end, compiler plug-in for `thread_local`, CMake platform files, the numbers of the images |
| `port/defs` | the frozen export numbers of the libraries. Programs import by number, so these lists only ever grow |
| `port/tests` | the test programs |
| `port/examples` | the two programs of the examples package |
| `scripts/` | build, test machine |
| `recipes/` | the packages, and the build from Qt's source archives that the release uses |
| `UPSTREAM.md` | every change to Qt's files, and how to go to a new version |

## Versions

Releases have the version of Qt, `6.12.1`; when only the port changes, a number follows: `6.12.1-1`. [UPSTREAM.md](UPSTREAM.md) lists every change to an existing file of Qt with its reason, and describes how the port moves to a new version of Qt.

## Packages

After a build, `recipes/local.sh` makes two packages for the installer in `out/sis`:

```sh
bash scripts/in.sh 170 q qtest.sh qt6widgets "Qt Widgets"
bash scripts/in.sh 170 q qtest.sh qt6quick "Qt Quick"
bash scripts/in.sh 170 q ../recipes/local.sh
```

| Package | UID | Contents |
|---|---|---|
| `qt6-<arch>.sis`, "Qt 6" | 0xE7016AF0 | the libraries, plug-ins and QML modules, once for all programs; the licences, the notices of the third parties and where the source is, in `\resource\qt6\licences` |
| `qt6-examples-<arch>.sis`, "Qt 6 examples" | 0xE7016AF1 | two small programs for the menu, one with Qt Widgets and one with Qt Quick (`port/examples`); needs the first |

A program with Qt in its own package names "Qt 6" as a dependency instead of carrying the libraries. No image of Phorepoc OS contains Qt.

`.github/workflows/release.yml` builds the packages with the PDK's package workflow (`package.conf`, `recipes/prebuild.sh`, `recipes/sis.sh`) for a tag `vVERSION` or by hand, and puts Qt's unchanged source archives, the patches and `SHA256SUMS` beside them.

## Replace the installed Qt with your own

Qt is one package with separate DLLs, and anybody may build a changed Qt and put it in the place of the installed one:

1. Build it as described above, with the lists in `port/defs` as they are. Programs find functions by their number, and the lists keep the numbers.
2. Make the package as above. It has the UID of the installed one and the same version, which the installer accepts. It can stay unsigned; `ENVS="-e SIGN=1"` in front of the command signs it with a key made for you.
3. Close the programs that use Qt, and install it over the installed one with the file manager. In its default setting the system accepts such packages and gives them the capabilities they ask for.

## Licences

Qt is copyright The Qt Company Ltd. and other contributors. The parts used here are available under LGPL-3.0-only (or GPL-2.0-only, GPL-3.0-only, or a commercial licence of The Qt Company); this port uses them under LGPL-3.0-only and links them as separate libraries. The patches and the new files inside them carry the same licences as the files around them. Modules that are GPL only are not used.

The port's own files are under AGPL-3.0-only when they are no part of a Qt library: scripts, tests, build tools, texts. What goes into Qt's libraries and into programs that use Qt (`port/compat`, `port/cxxrt`, `port/include`, `port/defs`, `dll_end.cpp` and `exe_end.cxx`) is under LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only, as Qt is. `p64ld.py` and `rt.py` have the Phorepoc Build Output Exception, so what they build is free of the AGPL; `emutls_plugin.cc`, a plug-in for GCC, is GPL-3.0-or-later. Every file says so in its first lines; for the few formats that cannot, [REUSE.toml](REUSE.toml) does. The texts are in [LICENSES](LICENSES), third-party parts are listed in [NOTICE](NOTICE).

Qt is a trademark of The Qt Company Ltd. This port is not made or endorsed by The Qt Company.
