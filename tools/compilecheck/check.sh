#!/bin/sh
# Syntax-check the plugin sources against the stand-in headers (see README.md).
set -e
cd "$(dirname "$0")/../.."
status=0
# Dynamic Book Framework (sibling repo): its API header and its core text library
dbf="${DBF_FOLDER:-../NewMod}"
# lower-case <windows.h> alias for SKSEMenuFramework.h (case-sensitive file systems only)
alias=$(mktemp -d)
trap 'rm -rf "$alias"' EXIT
printf '#include "%s/tools/compilecheck/stubs/Windows.h"\n' "$(pwd)" > "$alias/windows.h"
for f in src/*.cpp src/engine/*.cpp src/core/*.cpp; do
    if ! g++ -std=c++23 -fsyntax-only -fshort-wchar -Wall -Wextra -Wno-unused-parameter -Wno-multichar -Wno-deprecated-declarations \
        "-D__declspec(...)=" "-D__uuidof(x)=(*(REX::W32::GUID*)nullptr)" -D__stdcall= -isystem tools/compilecheck/stubs -Itools/compilecheck/stubs -I"$alias" -Iinclude -Isrc -I"$dbf/include" -I"$dbf/src" -include include/PCH.h "$f"; then
        echo "FAILED: $f"
        status=1
    fi
done
[ $status -eq 0 ] && echo "compile check: all plugin sources OK"
exit $status
