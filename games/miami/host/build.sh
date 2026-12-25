#!/bin/sh
# Build the desktop harness and render screenshots into host/out (PNG).
cd "$(dirname "$0")"
/Library/Developer/CommandLineTools/usr/bin/clang++ -isysroot /Library/Developer/CommandLineTools/SDKs/MacOSX.sdk -DMIAMI_HOST -std=c++17 -O2 -Wall -Wno-unused-function -o sim sim.cpp || exit 1
mkdir -p out && rm -f out/*.ppm out/*.png
./sim out "$@" || exit 1
for f in out/*.ppm; do sips -s format png -z 384 384 "$f" --out "${f%.ppm}.png" >/dev/null 2>&1 && rm "$f"; done
