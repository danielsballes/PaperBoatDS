#!/usr/bin/env bash
# Writes a release version into the project() call of CMakeLists.txt, the single
# source of truth: CMake's build name and the Android versionName/versionCode
# are all derived from it. Called by semantic-release and by the release CI.
set -euo pipefail

version="${1:?usage: set-version.sh X.Y.Z}"
if ! [[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "error: '$version' is not a plain X.Y.Z version" >&2
    exit 1
fi

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cmake_file="$root/CMakeLists.txt"

# Only the indented `VERSION x.y.z` line inside project(...) matches; the
# cmake_minimum_required(VERSION ...) call keeps its keyword after the paren.
matches="$(grep -cE '^[[:space:]]+VERSION [0-9]+\.[0-9]+\.[0-9]+[[:space:]]*$' "$cmake_file" || true)"
if [ "$matches" != "1" ]; then
    echo "error: expected exactly one project VERSION line in CMakeLists.txt, found $matches" >&2
    exit 1
fi

sed -i -E "s/^([[:space:]]+VERSION )[0-9]+\.[0-9]+\.[0-9]+([[:space:]]*)$/\1${version}\2/" "$cmake_file"
echo "CMakeLists.txt project version set to $version"
