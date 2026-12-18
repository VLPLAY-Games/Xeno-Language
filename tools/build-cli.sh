#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
"${CXX:-g++}" -std=c++17 -O2 -pthread -DXENO_HOST_REAL_CLOCK \
  -Itools/platform -Itests/host -Isrc tools/xeno.cpp \
  src/XenoLanguage.cpp src/XenoRepl.cpp src/xeno/xeno_common.cpp src/xeno/main/*.cpp \
  src/xeno/runtime/*.cpp src/xeno/libraries/*.cpp src/xeno/security/*.cpp src/xeno/debug/*.cpp \
  -o build/xeno
