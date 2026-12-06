#!/usr/bin/env bash
# Builds keytester.nds with devkitPro. On Windows run it through WSL:
#   wsl -d Ubuntu --cd <repo> -- bash build.sh [make args]
set -e
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITPRO/tools/bin:$PATH"
make "$@"
