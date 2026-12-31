#!/bin/sh
# Cross-compiles with MinGW-w64, from this folder.
mkdir -p ../build
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mcx16 -fpermissive -include mingw_compat.h -I. -shared -static -s \
  no_catchup.cpp inline_detour.cpp build_identity.cpp -o ../build/no_catchup.asi
