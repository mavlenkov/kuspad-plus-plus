#!/usr/bin/env bash
# Single source of truth for the revision identity string used by run.sh,
# packaging and the tests. Prints one line on stdout:
#
#   v<upstream>-<count>-g<hash>[-dirty]   normal case
#   <short-hash>[-dirty]                  repository without the upstream tag
#   unknown                               not a git repository at all
#
# The describe is PINNED to the real upstream version tag read from
# PowerEditor/src/resource.h (v8.9.9.1 here): release tags of the port itself
# (v8.9.9.1-linux-preview.NNN) must never become the describe base — otherwise
# a user building a GitHub clone either gets a bare tag name (no build count,
# no hash) or a portable-looking suffix build-rpm.sh cannot parse, and
# --version stops telling the upstream base. Excluding the release-tag shape
# additionally protects the fallback when the upstream tag is absent.
set -euo pipefail
repo=${1:?usage: version-describe.sh <repo-dir> [commit]}
commitish=${2:-}
dirty_flag=--dirty
if [[ -n "$commitish" ]]; then
    # --dirty only applies to HEAD; describing another commit must not error.
    dirty_flag=
fi
upstream=$(sed -nE 's/^#define VERSION_PRODUCT_VALUE L"([0-9.]+).*/\1/p' "$repo/PowerEditor/src/resource.h" 2>/dev/null || true)
# Release tags of the port itself: both the pre-rename shape and the current
# kuspad-plus-plus one must stay excluded forever.
release_shape=('v*-linux-preview.*' 'v*-kuspad-plus-plus.*')
describe=""
if [[ -n "$upstream" ]] && git -C "$repo" rev-parse -q --verify "refs/tags/v$upstream" >/dev/null 2>&1; then
    describe=$(git -C "$repo" describe --tags --always ${dirty_flag:+$dirty_flag} --match "v$upstream" $commitish 2>/dev/null || true)
fi
if [[ -z "$describe" ]]; then
    # Fallback without the pinned tag (shallow/partial clone): still exclude the
    # release-tag shapes so the count/hash form survives wherever any base exists.
    excludes=()
    for shape in "${release_shape[@]}"; do excludes+=(--exclude "$shape"); done
    describe=$(git -C "$repo" describe --tags --always ${dirty_flag:+$dirty_flag} "${excludes[@]}" $commitish 2>/dev/null || echo unknown)
fi
# Test-only escape hatch for the upgrade acceptance: with no real earlier
# new-name revision in history yet, tests/upgrade.py builds the same honest
# tree once with NPP_TEST_DESCRIBE_OFFSET=-N so the artifact is strictly older
# by rpmvercmp. Never set in production builds: the offset shifts only the
# count component of the pinned form, nothing else.
if [[ -n "${NPP_TEST_DESCRIBE_OFFSET:-}" && "$describe" =~ ^(v[0-9.]+)-([0-9]+)(-g[0-9a-f]+.*)$ ]]; then
    shifted=$(( ${BASH_REMATCH[2]} + NPP_TEST_DESCRIBE_OFFSET ))
    if (( shifted < 0 )); then
        echo "NPP_TEST_DESCRIBE_OFFSET makes the count negative" >&2
        exit 1
    fi
    describe="${BASH_REMATCH[1]}-$shifted${BASH_REMATCH[3]}"
fi
printf '%s\n' "$describe"
