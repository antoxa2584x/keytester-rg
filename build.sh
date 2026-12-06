#!/usr/bin/env bash
# Builds keytester.nds (DS/DSi) and 3ds/keytester.3dsx (3DS/New 3DS) with
# devkitPro. On Windows run it through WSL:
#   wsl -d Ubuntu --cd <repo> -- bash build.sh [nds|3ds|clean]
set -e
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITPRO/tools/bin:$PATH"
cd "$(dirname "$0")"

case "${1:-all}" in
	nds) make ;;
	3ds) make -C 3ds ;;
	clean) make clean && make -C 3ds clean ;;
	all) make && make -C 3ds ;;
	*) echo "usage: $0 [nds|3ds|clean]" >&2; exit 1 ;;
esac
