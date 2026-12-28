<!-- Copyright The Phorepoc Authors -->
<!-- SPDX-License-Identifier: AGPL-3.0-only -->

# The port and upstream Qt

Qt's own code stays as it is wherever that is possible, so that a new version of Qt can take the place of the old one with little work.

## Versions

`VERSION` holds the version of Qt, and a release has the same number: tag and title `6.12.1`. When only the port changes, a packaging number follows: `6.12.1-1`, `6.12.1-2`. A new version of Qt starts without it again. The number of the port is only in the tag and the package; `VERSION`, `qVersion()` and the CMake packages say what Qt says.

## Where the port's code is

1. `port/include` and `port/compat`: corrections and additions to the C library, so that Qt's Unix code compiles and runs unchanged. This is the first choice.
2. New files in Qt's tree with `phorepoc` in their name, and the platform plug-in `src/plugins/platforms/phorepoc`. They never conflict with upstream.
3. Changes to existing files of Qt, behind `Q_OS_PHOREPOC` or `PHOREPOC`. The two tables below list them all.

## Changes to existing files: qtbase

"With the port" in the last column means: of use to Qt only if the Qt Project took the whole platform. "Yes" means that the change is right for other systems too and could be offered on its own.

| File | Lines (+, -) | Why it is needed | Upstream |
|---|---|---|---|
| `cmake/QtPluginHelpers.cmake` | +6, -0 | All libraries of a device are in one folder, so a plug-in's name gets its type in front | with the port |
| `src/corelib/CMakeLists.txt` | +13, -2 | The port's files in place of the Unix ones for library loading, standard paths, volumes | with the port |
| `src/corelib/global/qlibraryinfo.cpp` | +14, -0 | Plug-ins and QML modules are looked for on every drive, because packages can go to any | with the port |
| `src/corelib/global/qsysinfo.cpp` | +5, -0 | Name of the system. (Kernel type and version come from `uname()` in the compat layer) | with the port |
| `src/corelib/global/qsystemdetection.h` | +4, -1 | Defines `Q_OS_PHOREPOC`; the images are no ELF files | with the port |
| `src/corelib/global/qtenvironmentvariables.cpp` | +5, -0 | The C library's `unsetenv()` returns nothing | with the port |
| `src/corelib/io/qdir.cpp` | +11, -7 | Paths with drive letters: the rules of Windows without network paths | with the port |
| `src/corelib/io/qfilesystemengine_unix.cpp` | +20, -1 | Root, home and temporary folder; no hard links | with the port |
| `src/corelib/io/qfilesystementry.cpp` | +19, -7 | Paths with drive letters | with the port |
| `src/corelib/io/qfilesystementry_p.h` | +3, -1 | As above | with the port |
| `src/corelib/io/qfsfileengine_unix.cpp` | +11, -0 | The list of drives | with the port |
| `src/corelib/io/qlockfile_unix.cpp` | +23, -3 | No `flock()`, an open file cannot be deleted, processes are found by the kernel's calls | with the port |
| `src/corelib/io/qurl.cpp` | +2, -2 | Paths with drive letters in `file:` addresses | with the port |
| `src/corelib/kernel/qcoreapplication.cpp` | +11, -0 | Path of the program from the kernel; the C library names the wrong character set | with the port |
| `src/corelib/kernel/qeventdispatcher_unix.cpp` | +2, -2 | The port's event loop needs no pipe for waking | with the port |
| `src/corelib/kernel/qeventdispatcher_unix_p.h` | +1, -1 | One `final` less, so that the port's event loop can derive from the Unix one | with the port |
| `src/corelib/plugin/qfactoryloader.cpp` | +2, -0 | Plug-ins are found by their stub files | with the port |
| `src/corelib/plugin/qlibrary.cpp` | +3, -1 | The meta data is read from the stub; there is no mapping of files | with the port |
| `src/corelib/text/qlocale_unix.cpp` | +12, -0 | Language of the device when `LANG` is not set | with the port |
| `src/corelib/thread/qthread_unix.cpp` | +15, -1 | The port's event loop, thread names, number of processors, no `pthread_cancel()` | with the port |
| `src/gui/CMakeLists.txt` | +2, -0 | Name of the default platform plug-in | with the port |
| `src/network/CMakeLists.txt` | +8, -1 | The port's file for network interfaces in place of the Unix one | with the port |
| `src/network/socket/qnativesocketengine_unix.cpp` | +14, -2 | Three gaps of the C library: protocol 0 for UDP over IPv6, `SO_BROADCAST` is -1, no peeking at datagrams. And `TCP_KEEPIDLE` is used without asking whether it exists | `TCP_KEEPIDLE`: yes; the rest with the port |
| `src/plugins/platforms/CMakeLists.txt` | +5, -2 | Adds the platform plug-in and leaves out `minimal` and `offscreen` | with the port |
| `src/plugins/tls/openssl/CMakeLists.txt` | +11, -1 | The port's file for seed, locks and authorities; OpenSSL without its deprecated functions | with the port |
| `src/plugins/tls/openssl/qsslcontext_openssl.cpp` | +2, -1 | With such an OpenSSL each connection warned about Diffie-Hellman parameters nobody had set | yes |
| `src/plugins/tls/openssl/qsslsocket_openssl_symbols_p.h` | +16, -9 | The system's OpenSSL is built without threads, so each call takes a lock. | no |
| `src/plugins/tls/openssl/qtlsbackend_openssl.cpp` | +6, -0 | Seed at the start; the authorities the user allows in the system | with the port |

## Changes to existing files: qtdeclarative

| File | Lines (+, -) | Why it is needed | Upstream |
|---|---|---|---|
| `src/3rdparty/masm/wtf/Platform.h` | +7, -1 | Names the system; it has no `mmap()` of pages without memory | with the port |
| `src/qml/CMakeLists.txt` | +6, -1 | The port's file for reserving memory | with the port |
| `src/qml/Qt6QmlMacros.cmake` | +10, -0 | Library names of QML plug-ins from the URI, because all libraries are in one folder | with the port |
| `src/qml/jsruntime/qv4compilationunitmapper_unix.cpp` | +14, -0 | Cache files are read, not mapped | with the port |
| `src/qml/memory/qv4mm.cpp` | +1, -1 | New pages are zero | with the port |
| `src/qml/memory/qv4stacklimits.cpp` | +14, -0 | Borders of the stack from the kernel | with the port |
| `src/qml/qml/ftw/qqmlthread_impl.cpp` | +4, -0 | 1 MB is the largest stack the kernel gives | with the port |
| `src/qml/qml/qqmlplatform.cpp` | +2, -0 | `Qt.platform.os` | with the port |
| `src/qml/qml/qqmlpluginimporter.cpp` | +4, -0 | Plug-ins are found by their stub files | with the port |
| `src/qml/qml/qqmltypeloader.cpp` | +29, -2 | Paths with drive letters; short file names in capitals | with the port |
| `src/quick/scenegraph/qsgthreadedrenderloop.cpp` | +1, -1 | A larger stack for the render thread, as on QNX. Not used yet: the software renderer has no such thread | with the port |
| `tools/CMakeLists.txt` | +3, -3 | Leaves out `qmlscene`, `qmltime`, `qmleasing` and `svgtoqml`: Qt wants each of them built for the PC too, which would need Quick there | with the port |

qtsvg has no changes.

## A new version of Qt

```sh
bash scripts/update.sh check v6.12.2        # changes nothing: hunks that do not apply, files a merge leaves with conflicts
bash scripts/update.sh apply v6.12.2        # merges, sets VERSION, writes patches/ again
```

`apply` changes nothing when a module has conflicts, and names the files. They are merged by hand in `src/MODULE` (`git merge` does not work there, because the sources are fetched without history): take the new file from the tag, put the change from the table back in, commit it as branch `phorepoc` on the tag, and write the patch with `git diff vNEW phorepoc > ../../patches/MODULE.patch`. When all modules are done, VERSION is changed by hand too.

Then:

1. `for m in qtbase qtsvg qtdeclarative; do bash scripts/presync.sh $m; done`. The work volume keeps the old sources, and only changed files of the port are copied, so the first run for a new version needs `FULL=1`: `ENVS="-e FULL=1" bash scripts/in.sh 900 q sync.sh MODULE` for each module, after `src/MODULE` in the volume has been emptied.
2. The tools for the PC have to be of the same version: `host.sh qtbase`, `host.sh qtshadertools`, `host.sh qtdeclarative`.
3. `qtbase.sh configure`, `qtbase.sh`, then `module.sh` for the others, as in the README. Compare `logs/qtbase-x64.summary` with the old one: a new feature may be on that the system cannot do.
4. The export lists. The link step puts the frozen list first and appends new names; a name that is gone keeps its number and is marked with `-`. `freeze.sh IMAGE...` refuses a list whose frozen part differs and says how many names are missing. A missing public function means that programs built before do not run: Qt promises that this does not happen within Qt 6, except for its private interfaces.
5. The test programs, all of them. In a later 6.x also the third-party versions and licences: `git diff --stat vOLD vNEW -- '**/qt_attribution.json'`, and NOTICE.
