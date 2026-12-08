#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

git pull --ff-only --recurse-submodules
git submodule update --init --recursive

echo "Workspace updated."
echo "Rebuild with: bash src/nav_launcher/scripts/build_nav_stack.sh"
