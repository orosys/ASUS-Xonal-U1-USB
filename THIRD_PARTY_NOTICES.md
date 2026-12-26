# Third-party notices

## Xonar U1 controls

This project's source code is distributed under **GPL-3.0-or-later**. See `LICENSE`.

The device configuration, Gray-code dial decoding and LED protocol are based on
[asus-xonar-u1-utils / xonard](https://github.com/giuse/asus-xonar-u1-utils).
Copyright 2012–2013 Alessandro Pignotti; edits in 2015 by Giuseppe Cuccu.
The macOS and Windows ports and modifications are dated 2026-10-18.
Original notices are retained in the relevant source files.

## Core Audio tap design reference

The macOS U1 attenuation implementation in `Sources/HeadphoneGain.h` uses the
single-clock device-scoped tap/aggregate architecture described by
[CoreAudioTapKit](https://github.com/CJStanfield/CoreAudioTapKit), copyright
2026 Cole Stanfield (MIT). Its license is included in
`third_party/licenses/CoreAudioTapKit-LICENSE.txt`. The Swift library is not bundled.

## Virtual microphone design reference

The optional microphone uses an independently implemented Core Audio
AudioServerPlugIn. The separate hidden audio endpoint design was informed by
[BlackHole's mirror device documentation](https://github.com/ExistentialAudio/BlackHole#mirror-device).
No BlackHole source, binaries or artwork are bundled.

## Windows runtime components

The distributed Windows executables were built using
[llvm-mingw 20261006](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261006),
Clang 23.1.3, UCRT, with statically linked C++ and MinGW runtime components.
The compiler toolchain itself is not included in the installation packages.

The following license and copyright texts accompany both source and binary
packages in `third_party/licenses/`. They retain their upstream terms and do not
become GPL-licensed merely by being included here.

| Component | Included notices |
| --- | --- |
| LLVM, compiler-rt | `LLVM-LICENSE.txt`, `compiler-rt-LICENSE.txt` |
| libc++, libc++abi, libunwind | `libcxx-LICENSE.txt`, `libcxxabi-LICENSE.txt`, `libunwind-LICENSE.txt` |
| MinGW-w64 headers and CRT/runtime | `MinGW-COPYING.txt`, `MinGW-COPYING.MinGW-w64.txt`, `MinGW-COPYING.MinGW-w64-runtime.txt` |
| MinGW-w64 winpthreads | `MinGW-COPYING.winpthreads.txt` |
| MinGW Windows Store compatibility notices | `MinGW-COPYING.winstorecompat.txt` |

MinGW notice files and the main LLVM license were copied unchanged from the exact
toolchain used for these binaries. The component-specific LLVM license files
were obtained from the upstream `llvmorg-23.1.3` tag:
https://github.com/llvm/llvm-project/tree/llvmorg-23.1.3

Some files collect notices for optional runtime components. Including a notice
does not assert that every optional component is linked into every executable.

## Operating-system frameworks and branding

macOS uses Apple-provided system frameworks. Windows uses Microsoft-provided
system DLLs and the UCRT available with Windows 11. These operating-system
components are not bundled in this repository or its installation packages.

ASUS, Xonar, Apple, macOS, Microsoft and Windows identify the compatible products
and their respective owners. This community project is not affiliated with,
endorsed by or an official driver release from ASUS, Apple or Microsoft.
