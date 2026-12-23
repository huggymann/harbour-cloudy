#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Refresh translations/*.ts from the sources (qsTrId with //% English) with lupdate inside the
# SDK image. Existing translations are kept; new strings come in unfinished.
set -eu
. "$(dirname "$0")/sdk-image.sh"
ROOT=$(cd "$(dirname "$0")/.." && pwd)
docker run --rm -i -e SFOS="$SFOS" -v "$ROOT:/src:ro" "$IMAGE" sh -euc '
    B=$HOME/tr && mkdir -p $B && cd $B
    (cd /src && tar cf - qml src translations) | tar xf -
    for ts in translations/harbour-cloudy.ts translations/harbour-cloudy-de.ts; do
        sb2 -t SailfishOS-$SFOS-i486 lupdate -no-obsolete -locations none qml src -ts $ts >&2
    done
    tar cf - translations' | tar xf - -C "$ROOT"
grep -c "<message" "$ROOT"/translations/harbour-cloudy-de.ts
