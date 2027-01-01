#!/usr/bin/env sh
# run.sh — build Pulka in the devkitPro Docker image, and optionally
# push it to a Switch running hbmenu's netloader (in hbmenu, press Y first).
#
# Usage:
#   ./run.sh                  build only -> ./pulka.nro
#   ./run.sh <switch-ip>      build, then nxlink to that IP and stream stdout back
#   ./run.sh -a <switch-ip>   same
#   ./run.sh clean            run `make clean` in the container
#   ./run.sh dist             build the SD-card zip (pulka.zip)
#
# Needs Docker. Aurore's GCC 16 devkitPro image is pulled automatically on first use,
# at the digest CI builds the releases with: read from the `image:` line of
# .github/workflows/build.yml, the one place it is written.
# (Build artifacts stay owned by the current user; nothing is written to /opt.)

set -e

DIR=$(cd "$(dirname "$0")" && pwd)
IMG=$(sed -n 's/^ *image: \(ghcr\.io\/boreale-labs\/aurore-devkita64-r30@sha256:[0-9a-f]*\)$/\1/p' "$DIR/.github/workflows/build.yml")
[ -n "$IMG" ] || { echo "run.sh: no aurore-devkita64 digest in .github/workflows/build.yml" >&2; exit 1; }

dkp() {
    docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$DIR":/project -w /project "$@"
}

if [ "$1" = "clean" ]; then
    dkp "$IMG" make clean
    exit 0
fi

if [ "$1" = "dist" ]; then
    dkp "$IMG" make dist
    exit 0
fi

echo ">> building (devkitA64, GCC 16)..."
dkp "$IMG" make

ip=$1
[ "$ip" = "-a" ] && ip=$2

if [ -z "$ip" ]; then
    echo ">> built ./pulka.nro  (no Switch IP given — skipping nxlink)"
    echo "   to push:  ./run.sh <switch-ip>     (open hbmenu and press Y first)"
    exit 0
fi

echo ">> nxlink -> $ip   (press Y in hbmenu if you haven't; Ctrl-C to stop the log)"
# --network host lets the container (OrbStack's VM) reach the Switch on the LAN
# and receive the stdout/stderr stream back.
dkp --network host "$IMG" nxlink -s -a "$ip" pulka.nro
