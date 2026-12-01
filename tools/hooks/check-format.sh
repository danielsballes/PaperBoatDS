#!/usr/bin/env bash
# pre-commit: checks (never rewrites) the formatting of the staged C/C++ files
# that run-clang-format.sh owns: src/port sources (not its headers, as upstream)
# and everything under tests/. The decomp sources are left alone, as upstream
# does. Kotlin is checked by `./gradlew ktlintCheck` and CI.
set -euo pipefail

REQUIRED_VERSION="21.1.8"
CLANG_FORMAT="${CLANG_FORMAT:-clang-format}"

mapfile -t files < <(
    git diff --cached --name-only --diff-filter=ACMR -- 'src/port/*' 'tests/*' \
        | grep -E '\.(c|cpp|h|hpp)$' \
        | grep -vE '^src/port/(build\.c|.*\.h(pp)?)$' || true
)
[ "${#files[@]}" -eq 0 ] && exit 0

if ! command -v "$CLANG_FORMAT" > /dev/null 2>&1; then
    echo "pre-commit: clang-format not found; skipping the format check (CI still runs it)." >&2
    echo "  pipx install clang-format==$REQUIRED_VERSION" >&2
    exit 0
fi

found="$("$CLANG_FORMAT" --version | grep -oE '[0-9]+\.[0-9]+\.[0-9]+' | head -n1)"
if [ "$found" != "$REQUIRED_VERSION" ]; then
    echo "pre-commit: clang-format $found differs from CI's $REQUIRED_VERSION; skipping the format check." >&2
    exit 0
fi

# Check the staged blob, not the working tree, so a partially staged file is
# judged by what will actually be committed.
bad=()
for file in "${files[@]}"; do
    if ! git show ":$file" | "$CLANG_FORMAT" --assume-filename="$file" --dry-run --Werror > /dev/null 2>&1; then
        bad+=("$file")
    fi
done

if [ "${#bad[@]}" -gt 0 ]; then
    echo "pre-commit: these files are not clang-formatted:" >&2
    printf '  %s\n' "${bad[@]}" >&2
    echo "Run ./run-clang-format.sh (or clang-format -i <file>), stage the result and commit again." >&2
    exit 1
fi
