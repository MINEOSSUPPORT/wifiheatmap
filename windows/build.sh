#!/usr/bin/env bash
# Build the standalone Windows .exe (needs mingw-w64-gcc on this Linux host).
set -euo pipefail
cd "$(dirname "$0")"
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -static -static-libgcc -static-libstdc++ \
    -o wifiheatmap.exe wifiheatmap_win.cpp -lgdi32 -luser32 -lcomdlg32 -lshell32 -lshlwapi
x86_64-w64-mingw32-strip wifiheatmap.exe
echo "Built: $(pwd)/wifiheatmap.exe"
