#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
build_dir=$(mktemp -d)
trap 'rm -rf "$build_dir"' EXIT
"${CXX:-g++}" -std=c++11 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
  -Itests/host -Isrc tests/host/regression.cpp \
  src/XenoLanguage.cpp src/xeno/xeno_common.cpp src/xeno/main/*.cpp \
  src/xeno/libraries/*.cpp src/xeno/security/*.cpp src/xeno/debug/*.cpp -o "$build_dir/regression"
ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}" UBSAN_OPTIONS=halt_on_error=1 "$build_dir/regression"
