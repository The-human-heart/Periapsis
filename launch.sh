#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ ! -x Periapsis ]; then
 cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
 cmake --build build --parallel 3
fi
exec ./Periapsis "$@"
