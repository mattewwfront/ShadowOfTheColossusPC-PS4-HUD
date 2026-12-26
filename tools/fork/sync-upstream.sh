#!/usr/bin/env bash
# Merge GenissonEmilio/ShadowOfTheColossusPC into our fork's main locally.
# It never pushes and never touches the upstream repository.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cd "$root"

if [ -n "$(git status --porcelain)" ]; then
    echo "error: working tree is not clean; commit or stash your changes first" >&2
    exit 1
fi

git fetch upstream
git switch main
git merge --no-edit upstream/main
echo "Upstream merged into local main. Review, then push only to the fork: git push origin main"
