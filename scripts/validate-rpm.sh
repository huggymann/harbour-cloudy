#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run Jolla's Harbour validator (rpmvalidation, the Jolla Store's own check) on built RPMs,
# inside the SDK image. Fails if a validation fails.
# Usage: scripts/validate-rpm.sh RPMS/harbour-cloudy-<version>-1.<arch>.rpm ...
set -eu
. "$(dirname "$0")/sdk-image.sh"
[ $# -gt 0 ] || { echo "usage: $0 <rpm>..." >&2; exit 2; }
for RPM in "$@"; do
  ABS=$(cd "$(dirname "$RPM")" && pwd)/$(basename "$RPM")
  NAME=$(basename "$ABS")
  case "$NAME" in
    *.i486.rpm)    ARCH=i486 ;;
    *.armv7hl.rpm) ARCH=armv7hl ;;
    *.aarch64.rpm) ARCH=aarch64 ;;
    *) echo "cannot tell the architecture from $NAME" >&2; exit 2 ;;
  esac
  # The validator reads the file from the SDK user's home (the sb2 target cannot see a bind mount).
  docker run --rm -i -e NAME="$NAME" -e SFOS="$SFOS" -e ARCH="$ARCH" \
    -v "$ABS:/in/$NAME:ro" "$IMAGE" sh -euc '
      cp "/in/$NAME" "$HOME/" && cd "$HOME" &&
      rpmvalidation -t "SailfishOS-$SFOS-$ARCH" "$NAME"'
done
