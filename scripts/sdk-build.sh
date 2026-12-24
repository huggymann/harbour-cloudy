#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build installable RPMs with Docker only (no Sailfish SDK installer): mb2 in Jolla's platform
# SDK (coderus image, pinned by digest) on a private copy of the tree. RPMs land in ./RPMS.
#
# Usage: scripts/sdk-build.sh [aarch64|armv7hl|i486 ...]   (default: aarch64, the Xperia 10 III)
# CLEAN=1 builds from nothing, as CI does.
set -eu
. "$(dirname "$0")/sdk-image.sh"
. "$(dirname "$0")/dev-image.sh"
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ARCHES=${*:-aarch64}
OUT=$ROOT/RPMS

mkdir -p "$OUT"
for ARCH in $ARCHES; do
  # As the SDK user (its sb2 targets belong to it); RPMs come back as a tar on stdout so nothing
  # in the source tree is written with the container's uid.
  docker run --rm -i -e ARCH="$ARCH" -e SFOS="$SFOS" $CACHE -v "$ROOT:/src:ro" "$IMAGE" sh -euc '
      B=$HOME/cache/$ARCH/harbour-cloudy
      mkdir -p $B && rm -rf $B/RPMS
      rsync -rtp --delete --exclude=/RPMS --exclude=/.git --exclude=/tests --exclude="*.o" \
            --exclude="moc_*" --exclude=Makefile --exclude=.qmake.stash --exclude="*.qm" /src/ $B/
      touch $B/src/main.cpp # has the version from the .pro file, which make does not notice
      cd $B && mb2 -t SailfishOS-$SFOS-$ARCH build </dev/null >&2
      tar cf - -C $B/RPMS .' | tar xf - -C "$OUT"
done
ls -1 "$OUT"/*.rpm
