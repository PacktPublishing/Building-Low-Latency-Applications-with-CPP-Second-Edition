#!/bin/bash

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

if ! command -v cmake >/dev/null 2>&1; then
    echo "Error: cmake is required. Install it in your WSL distribution." >&2
    exit 1
fi

cmake -S . -B ./cmake-build-release -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build ./cmake-build-release --parallel

cmake -S . -B ./cmake-build-debug -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build ./cmake-build-debug --parallel
