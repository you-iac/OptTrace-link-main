#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="0.8.0"
HOST_ARCH="$(uname -m)"
case "$HOST_ARCH" in
  x86_64|amd64) ARCH="amd64"; PLATFORM="x86_64 / amd64" ;;
  aarch64|arm64) ARCH="arm64"; PLATFORM="aarch64 / arm64" ;;
  *) echo "unsupported host architecture: $HOST_ARCH" >&2; exit 2 ;;
esac
BUILD="$ROOT/sdk/build"
NAME="otl-sdk-$VERSION-linux-$ARCH"
DIST="$ROOT/dist/$NAME"
COMMIT="${OTL_COMMIT:-$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo unknown)}"
TAG="${OTL_TAG:-$(git -C "$ROOT" describe --tags --exact-match 2>/dev/null || echo -)}"

bash "$ROOT/scripts/build.sh" native

rm -rf "$DIST"
mkdir -p "$DIST/bin" "$DIST/lib" "$DIST/include" "$DIST/python/otl_sdk" \
         "$DIST/share/otl-sdk/docs" "$DIST/examples"

cp "$BUILD/bin/otl_sdk.so" "$DIST/bin/otl_sdk.so"
cp "$BUILD/bin/otl_sdk.so" "$DIST/lib/libotl_sdk.so"
cp "$BUILD/bin/otl_sdk.so" "$DIST/lib/otl_sdk.so"
cp "$BUILD/libotl_sdk_static.a" "$DIST/lib/libotl_sdk_static.a"
cp -R "$ROOT/sdk/include/otl" "$DIST/include/"
cp "$ROOT/sdk/python/otl_sdk/__init__.py" "$DIST/python/otl_sdk/"

for doc in 用户指南 API速查 指令表 枚举与状态 上位机能力适配 扩展对象API 分发与链接 授权模型 原始帧抓包; do
  cp "$ROOT/sdk/docs/$doc.md" "$DIST/share/otl-sdk/docs/"
done
sed -i "s#](../README.md)#](../../../README.md)#g" "$DIST"/share/otl-sdk/docs/*.md
sed -i "s#](../examples/#](../../../examples/#g" "$DIST"/share/otl-sdk/docs/*.md

cp -R "$ROOT/sdk/examples/c" "$ROOT/sdk/examples/cpp" "$ROOT/sdk/examples/python" \
      "$ROOT/sdk/examples/drone" "$ROOT/sdk/examples/host" "$DIST/examples/"
sed -i "s#../../docs/#../../share/otl-sdk/docs/#g" "$DIST/examples/drone/README.md" "$DIST/examples/host/README.md"

sed "s/{{ARCH}}/$ARCH/g; s#{{PLATFORM}}#$PLATFORM#g" "$ROOT/scripts/package_readme_linux.md" > "$DIST/README.md"
cp "$ROOT/sdk/LICENSE.txt" "$DIST/LICENSE.txt"

cat > "$DIST/VERSION.txt" <<EOF
OTL SDK $VERSION
Protocol: OTL/1 v0.7
Platform: Linux $PLATFORM
Built: $(date "+%Y-%m-%d %H:%M:%S")
Commit: $COMMIT
Tag: $TAG
EOF

(cd "$DIST" && find . -type f ! -name SHA256SUMS.txt -print0 | sort -z | xargs -0 sha256sum | sed 's#  \./#  #') > "$DIST/SHA256SUMS.txt"

TAR="$ROOT/dist/$NAME.tar.gz"
tar -C "$ROOT/dist" -czf "$TAR" "$NAME"
sha256sum "$TAR" > "$TAR.sha256"
echo "Package: $DIST"
echo "Archive: $TAR"
