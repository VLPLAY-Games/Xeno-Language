#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
build_dir=$(mktemp -d)
trap 'rm -rf "$build_dir"' EXIT
"${CXX:-g++}" -std=c++11 -pthread -g -fsanitize=address,undefined -fno-omit-frame-pointer \
  -Itests/host -Isrc tests/host/regression.cpp tests/host/runtime_tests.cpp tests/host/data_tests.cpp \
  src/XenoLanguage.cpp src/XenoRepl.cpp src/xeno/xeno_common.cpp src/xeno/main/*.cpp \
  src/xeno/runtime/*.cpp src/xeno/libraries/*.cpp src/xeno/security/*.cpp src/xeno/debug/*.cpp -o "$build_dir/regression"
ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}" UBSAN_OPTIONS=halt_on_error=1 "$build_dir/regression"
