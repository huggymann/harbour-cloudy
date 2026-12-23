# SPDX-License-Identifier: GPL-3.0-only
# Sourced by the other scripts: sets IMAGE to the Sailfish platform SDK image.
# CI pulls the image pinned by digest (the one Docker Hub serves for the tag, checked
# 2026-12-23). Locally an older pull of the same tag is used when the pinned one is absent,
# instead of downloading 5 GB again.
SFOS=${SFOS_VERSION:-5.1.0.11}
PINNED=coderus/sailfishos-platform-sdk:$SFOS@sha256:31ba115546972af3630f4690acc204a4e09701358ae39be1883ca70e0eadda86
if [ -n "${SDK_IMAGE:-}" ]; then
  IMAGE=$SDK_IMAGE
elif [ -z "${CI:-}" ] && ! docker image inspect "$PINNED" >/dev/null 2>&1 &&
     docker image inspect "coderus/sailfishos-platform-sdk:$SFOS" >/dev/null 2>&1; then
  IMAGE=coderus/sailfishos-platform-sdk:$SFOS
else
  IMAGE=$PINNED
fi
