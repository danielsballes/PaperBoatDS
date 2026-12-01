#!/usr/bin/env bash
# semantic-release's verifyRelease step. Publishes the computed version to the
# workflow (GITHUB_OUTPUT) and, when EXPECTED_VERSION is set, refuses to release
# anything other than the version the APK was built for: if main moved between
# the dry run and the real run, the build would carry a stale version.
set -euo pipefail

version="${1:?usage: verify-version.sh X.Y.Z}"

if [ -n "${GITHUB_OUTPUT:-}" ]; then
    echo "version=$version" >> "$GITHUB_OUTPUT"
fi

if [ -n "${EXPECTED_VERSION:-}" ] && [ "$version" != "$EXPECTED_VERSION" ]; then
    echo "error: about to release $version, but the APK was built as $EXPECTED_VERSION" >&2
    exit 1
fi
