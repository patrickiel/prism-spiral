#!/usr/bin/env bash
# Prepares a release locally: bump version, finalise CHANGELOG, build + test, commit, tag.
# It does NOT push. After it succeeds:   git push origin main --follow-tags
# Pushing the tag makes GitHub Actions build all platforms and publish the release.
#
# Usage: scripts/release.sh <X.Y.Z>
set -euo pipefail
cd "$(dirname "$0")/.."

die() { echo "error: $*" >&2; exit 1; }

NEW="${1:-}"
[[ "$NEW" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "usage: scripts/release.sh X.Y.Z"

CUR=$(sed -nE 's/^project\(PrismSpiral VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
[ -n "$CUR" ] || die "couldn't read the current version from CMakeLists.txt"
TAG="v$NEW"

# ---- pre-flight --------------------------------------------------------------
[ "$(git rev-parse --abbrev-ref HEAD)" = "main" ] || die "releases are made from the main branch"
git diff --quiet && git diff --cached --quiet || die "working tree has uncommitted changes"
git rev-parse -q --verify "refs/tags/$TAG" >/dev/null && die "tag $TAG already exists"
# the new version must be higher, unless this is the very first release of the current version
if git rev-parse -q --verify "refs/tags/v$CUR" >/dev/null || [ "$NEW" != "$CUR" ]; then
    [ "$NEW" != "$CUR" ] || die "$NEW is already released"
    [ "$(printf '%s\n%s\n' "$CUR" "$NEW" | sort -V | tail -1)" = "$NEW" ] || die "$NEW is lower than current $CUR"
fi
grep -q '^## \[Unreleased\]' CHANGELOG.md || die "CHANGELOG.md has no '## [Unreleased]' section"
UNRELEASED=$(awk '/^## \[Unreleased\]/ { p = 1; next } /^## \[/ { p = 0 } p' CHANGELOG.md | grep -vE '^\s*$' || true)
[ -n "$UNRELEASED" ] || die "the [Unreleased] section of CHANGELOG.md is empty; describe the changes first"

# ---- bump (rolled back if anything below fails) -------------------------------
trap 'echo "release failed: restoring CMakeLists.txt and CHANGELOG.md" >&2; git checkout -- CMakeLists.txt CHANGELOG.md' ERR

sed -i.bak -E "s/^(project\(PrismSpiral VERSION )[0-9.]+/\1$NEW/" CMakeLists.txt && rm -f CMakeLists.txt.bak
awk -v v="$NEW" -v d="$(date +%Y-%m-%d)" \
    '{ print } /^## \[Unreleased\]/ { print ""; print "## [" v "] - " d }' CHANGELOG.md > CHANGELOG.md.tmp
mv CHANGELOG.md.tmp CHANGELOG.md

# ---- build + test --------------------------------------------------------------
GEN=(); command -v ninja >/dev/null && GEN=(-G Ninja)
cmake -S . -B build "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
RENDERS=$(mktemp -d)
./build/prism_render_test "$RENDERS"
HOST=./build/prism_host_test_artefacts/Release/prism_host_test
VST3="build/PrismSpiral_artefacts/Release/VST3/Prism Spiral.vst3"
if [ "$(uname)" = "Linux" ] && [ -z "${DISPLAY:-}" ] && command -v xvfb-run >/dev/null; then
    xvfb-run -a "$HOST" "$VST3"
else
    "$HOST" "$VST3"
fi

# ---- commit + tag ------------------------------------------------------------
git add CMakeLists.txt CHANGELOG.md
git commit -m "Release $TAG"
git tag -a "$TAG" -m "Prism Spiral $TAG"
trap - ERR

echo
echo "Release $TAG is committed and tagged locally."
echo "Publish it with:   git push origin main --follow-tags"
