#!/usr/bin/env bash
# commit.sh "message": commits the SDK clone, refreshes its patch, commits port/ and patches/ on this branch
cd "$(dirname "$0")/.." && set -e
[ "$(git branch --show-current)" = feature/xbe-sdk-switch ] || { echo "wrong branch"; exit 1; }
git -C port/sdk -c core.safecrlf=false add -A  # new files too
git -C port/sdk diff --cached --quiet || git -C port/sdk -c core.safecrlf=false commit -qm "$1"
git -C port/sdk diff --binary 5584a25 HEAD > patches/xboxxbe-recomp-uc2.patch
git add port patches tools docs README.md CLAUDE.md CONTRIBUTING.md Setup.cmd Play.cmd recomplauncher.json .github && git -c core.safecrlf=false commit -qm "$1" && git log --oneline -1
