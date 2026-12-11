#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="0.8.0"
BUILD="$ROOT/sdk/build"
DIST="$ROOT/dist/otl-sdk-$VERSION"

rm -rf "$DIST"
mkdir -p "$BUILD"
(cd "$BUILD" && cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$DIST" "$ROOT/sdk")
cmake --build "$BUILD" -- -j"$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
cmake --build "$BUILD" --target install

# Package README describes the distribution layout (not the repo layout).
cp "$ROOT/scripts/package_readme.md" "$DIST/README.md"
cp "$ROOT/sdk/LICENSE.txt" "$DIST/LICENSE.txt"

sed -i "s#](../README.md)#](../../../README.md)#g" "$DIST"/share/otl-sdk/docs/*.md
sed -i "s#](../examples/#](../../../examples/#g" "$DIST"/share/otl-sdk/docs/*.md

mkdir -p "$DIST/examples"
cp -R "$ROOT/sdk/examples/c" "$DIST/examples/"
cp -R "$ROOT/sdk/examples/cpp" "$DIST/examples/"
cp -R "$ROOT/sdk/examples/python" "$DIST/examples/"
cp -R "$ROOT/sdk/examples/drone" "$DIST/examples/"
cp -R "$ROOT/sdk/examples/host" "$DIST/examples/"
sed -i "s#../../docs/#../../share/otl-sdk/docs/#g" "$DIST/examples/drone/README.md"
sed -i "s#../../docs/#../../share/otl-sdk/docs/#g" "$DIST/examples/host/README.md"

mkdir -p "$DIST/python/otl_sdk"
cp "$ROOT/sdk/python/otl_sdk/__init__.py" "$DIST/python/otl_sdk/"

COMMIT="$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo unknown)"
TAG="$(git -C "$ROOT" describe --tags --exact-match 2>/dev/null || echo -)"

cat > "$DIST/VERSION.txt" <<EOF
OTL SDK $VERSION
Protocol: OTL/1 v0.7
Built: $(date "+%Y-%m-%d %H:%M:%S")
Architecture: $(uname -m)
Commit: $COMMIT
Tag: $TAG
EOF

(cd "$DIST" && find . -type f ! -name SHA256SUMS.txt -print0 | sort -z | xargs -0 sha256sum) > "$DIST/SHA256SUMS.txt"

tar -C "$ROOT/dist" -czf "$ROOT/dist/otl-sdk-$VERSION.tar.gz" "otl-sdk-$VERSION"
sha256sum "$ROOT/dist/otl-sdk-$VERSION.tar.gz" > "$ROOT/dist/otl-sdk-$VERSION.tar.gz.sha256"
echo "Package: $DIST"
echo "Archive: $ROOT/dist/otl-sdk-$VERSION.tar.gz"
