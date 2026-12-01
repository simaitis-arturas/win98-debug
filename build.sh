#!/bin/sh
# Build DEVSCAN.EXE (Device Manager scanner for Windows 98) and run the host tests.
#
#   ./build.sh [outdir]   ->  outdir/DEVSCAN.EXE (default build/)
#
# Needs: i686-w64-mingw32-gcc (brew install mingw-w64), clang, python3.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
dist=${1:-$here/build}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$dist"

# ---- host tests: classification and the text report
clang -O1 -Wall -Wextra -I"$here/src" -o "$work/test_devscan" \
      "$here/tests/test_devscan.c" "$here/src/devinfo.c" "$here/src/report.c"
"$work/test_devscan"

# ---- Win32 GUI program: no C runtime, Windows 4.0 subsystem, ANSI APIs only
CC=i686-w64-mingw32-gcc
CFLAGS="-Os -march=i586 -mno-sse -mno-mmx -fno-stack-protector -fno-asynchronous-unwind-tables
        -mno-stack-arg-probe -fno-builtin -Wall -Wextra -Wno-unused-parameter
        -DWINVER=0x0400 -D_WIN32_WINNT=0x0400 -D_WIN32_IE=0x0400 -DRT_GUI -I$here/src"
LDFLAGS="-nostdlib -mwindows -Wl,--subsystem,windows:4.0 -Wl,--major-os-version,4
         -Wl,--minor-os-version,0 -Wl,--disable-dynamicbase -Wl,--disable-nxcompat -Wl,--no-insert-timestamp -Wl,--strip-all
         -e _WinMainCRTStartup"
printf '1 ICON "%s"\n' "$here/devscan.ico" > "$work/devscan.rc"
i686-w64-mingw32-windres "$work/devscan.rc" -O coff -o "$work/devscan_res.o"
# shellcheck disable=SC2086
$CC $CFLAGS -o "$dist/DEVSCAN.EXE" "$here/src/ui.c" "$here/src/scan.c" "$here/src/devinfo.c" \
    "$here/src/report.c" "$here/src/rt.c" "$work/devscan_res.o" \
    $LDFLAGS -lcomctl32 -lavicap32 -lole32 -loleaut32 -ladvapi32 -lgdi32 -luser32 -lkernel32 -lgcc
ls -l "$dist/DEVSCAN.EXE"
