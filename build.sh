#!/bin/bash
# build.sh — Build flux editor
set -e
cd "$(dirname "$0")"

BUILD_TYPE="${1:-Debug}"
echo "Building flux (${BUILD_TYPE})..."

cmake -B build -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" -Wno-dev 2>&1
cmake --build build --parallel 2>&1

if [ $? -eq 0 ]; then
    echo ""
    echo "✓ Build successful: ./build/flux"
    echo ""
    echo "Usage:"
    echo "  ./build/flux           # new buffer"
    echo "  ./build/flux FILE      # open file"
fi
