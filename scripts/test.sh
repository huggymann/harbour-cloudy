#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build and run the C++ unit tests (tests/) in the SDK image, on the i486 target.
# CLEAN=1 builds from nothing, as CI does. With CLOUDY_TEST_SERVER, _USER and _PASSWORD set, also
# runs the tests against that server at the same time (docs/testing.md); DOCKER_NETWORK joins one.
set -eu
. "$(dirname "$0")/sdk-image.sh"
. "$(dirname "$0")/dev-image.sh"
ROOT=$(cd "$(dirname "$0")/.." && pwd)
docker run --rm -i -e SFOS="$SFOS" $CACHE ${DOCKER_NETWORK:+--network "$DOCKER_NETWORK"} \
  -e CLOUDY_TEST_SERVER -e CLOUDY_TEST_USER -e CLOUDY_TEST_PASSWORD -v "$ROOT:/src:ro" "$IMAGE" sh -euc '
    T=SailfishOS-$SFOS-i486
    n=1
    until sb2 -t $T rpm -q qt5-qttest-devel >/dev/null 2>&1 ||
          sb2 -t $T -m sdk-install -R zypper --non-interactive -q in qt5-qttest-devel >/dev/null; do
        [ $n -lt 4 ] || exit 1; n=$((n + 1)); sleep 10
    done
    B=$HOME/cache/tests && mkdir -p $B
    rsync -rt --delete --exclude="*.o" --exclude="moc_*" --exclude="*.moc" --exclude=Makefile \
          --exclude=.qmake.stash --exclude=tst_cloudy /src/src /src/tests $B/
    cd $B/tests
    sb2 -t $T qmake tests.pro >/dev/null
    sb2 -t $T make -j2 >/dev/null 2>build.log || { cat build.log; exit 1; }
    export QT_QPA_PLATFORM=offscreen
    if [ -n "${CLOUDY_TEST_SERVER:-}" ]; then
        # With a home of its own: both would use the same database and settings.
        H=$(mktemp -d) && mkdir $H/Downloads
        sb2 -t $T env HOME=$H ./tst_cloudy server > server.log 2>&1 & server=$!
    fi
    sb2 -t $T ./tst_cloudy
    if [ -n "${server:-}" ]; then
        wait $server && bad=0 || bad=$?
        cat server.log
        exit $bad
    fi'
