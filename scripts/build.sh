#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ARCH="${1:-native}"

if [[ "$ARCH" != "native" ]]; then
  echo "cross toolchain files are not bundled; run this script natively on the target (arm64/aarch64)" >&2
  exit 2
fi

BUILD="$ROOT/sdk/build"
mkdir -p "$BUILD"
(cd "$BUILD" && cmake -DCMAKE_BUILD_TYPE=Release "$ROOT/sdk")
cmake --build "$BUILD" -- -j"$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"

echo "Built: $BUILD/bin"