#!/usr/bin/env bash

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

case "${1:-debug}" in
debug)
	BUILD_TYPE="Debug"
	BUILD_DIR="${ROOT_DIR}/build/debug"
	;;
release)
	BUILD_TYPE="Release"
	BUILD_DIR="${ROOT_DIR}/build/release"
	;;
*)
	echo "Usage: $0 [debug|release]"
	exit 1
	;;
esac

cmake -S "$ROOT_DIR" \
	-B "$BUILD_DIR" \
	-G Ninja \
	-DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
	-DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
	-DENABLE_CLANG_TIDY=ON

cmake --build "$BUILD_DIR" --parallel
