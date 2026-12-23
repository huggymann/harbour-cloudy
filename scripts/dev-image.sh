# SPDX-License-Identifier: GPL-3.0-only
# Sourced after sdk-image.sh by test.sh and sdk-build.sh. Outside CI: a thin local image on top of
# the SDK with QtTest and the build requirements installed, and a Docker volume that keeps build directories, so repeated
# builds only compile what changed. CLEAN=1 builds from nothing, as CI always does.
CACHE=
if [ -z "${CI:-}" ] && [ -z "${CLEAN:-}" ]; then
  DEV_IMAGE=harbour-cloudy-dev:$SFOS
  if ! docker image inspect "$DEV_IMAGE" >/dev/null 2>&1; then
    printf 'FROM %s\nRUN for a in i486 armv7hl aarch64; do sb2 -t SailfishOS-%s-$a -m sdk-install -R zypper --non-interactive -q in qt5-qttest-devel libsailfishsecrets-devel || exit 1; done && mkdir -p $HOME/cache && touch $HOME/cache/.keep\n' \
      "$IMAGE" "$SFOS" | docker build -q -t "$DEV_IMAGE" - >&2
  fi
  IMAGE=$DEV_IMAGE
  CACHE="-v harbour-cloudy-cache:/home/mersdk/cache"
fi
