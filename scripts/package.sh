#!/usr/bin/env bash
# Packages the built plugins into dist/PrismSpiral-<version>-<platform>.zip
# Usage: scripts/package.sh <platform-name>     (e.g. Linux, macOS, Windows)
# Expects a Release build in ./build (see README).
set -euo pipefail
cd "$(dirname "$0")/.."

PLATFORM="${1:?usage: scripts/package.sh <platform-name>}"
VERSION=$(sed -nE 's/^project\(PrismSpiral VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
ART="build/PrismSpiral_artefacts/Release"
PKG="PrismSpiral-${VERSION}-${PLATFORM}"

rm -rf "dist/${PKG}" "dist/${PKG}.zip"
mkdir -p "dist/${PKG}"

for fmt in VST3 AU LV2 Standalone; do
    if [ -d "${ART}/${fmt}" ]; then
        mkdir -p "dist/${PKG}/${fmt}"
        # skip build by-products (static libs, debug symbols)
        find "${ART}/${fmt}" -mindepth 1 -maxdepth 1 ! -name '*.a' ! -name '*.lib' ! -name '*.pdb' ! -name '*.exp' \
            -exec cp -R {} "dist/${PKG}/${fmt}/" \;
    fi
done

cp packaging/INSTALL.md "dist/${PKG}/INSTALL.md"
cp README.md CHANGELOG.md "dist/${PKG}/"
[ -f LICENSE ] && cp LICENSE "dist/${PKG}/"

cd dist
if command -v ditto >/dev/null 2>&1; then
    ditto -c -k --keepParent "${PKG}" "${PKG}.zip"      # macOS: keeps bundle metadata & signatures
else
    cmake -E tar cf "${PKG}.zip" --format=zip "${PKG}"
fi
echo "Packaged dist/${PKG}.zip"
