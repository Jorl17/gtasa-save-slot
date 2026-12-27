#!/bin/sh
# Build AppRecipes.SaveSlot.asi. Put the bin folder of llvm-mingw (i686) in PATH first.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -s -static save_slot.c -o AppRecipes.SaveSlot.asi
i686-w64-mingw32-clang -O1 -Wall -Wextra -static -Wl,--image-base,0x400000 -Wl,--disable-dynamicbase test_slot.c -o test_slot.exe
