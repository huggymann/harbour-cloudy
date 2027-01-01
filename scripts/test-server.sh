#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# A throwaway Nextcloud in Docker for tests: starts it, creates an app password, runs
# scripts/test.sh with the server tests, and removes it again. KEEP=1 leaves it running.
# The image is pinned by digest (35.0.4, checked 2027-01-01); NEXTCLOUD_IMAGE takes another one.
set -eu
SERVER=${NEXTCLOUD_IMAGE:-nextcloud@sha256:5595ae2387a168ecb18f68deb26bd6d18da38e10da689a1b229cc74a231a40cc}
NAME=cloudy-test-server
PASSWORD=$(head -c 18 /dev/urandom | base64 | tr -d '+/=')
[ -n "${KEEP:-}" ] || trap 'docker rm -f -v $NAME >/dev/null' EXIT
docker run -d --name $NAME -e SQLITE_DATABASE=nc -e NEXTCLOUD_ADMIN_USER=admin \
  -e NEXTCLOUD_ADMIN_PASSWORD="$PASSWORD" -e NEXTCLOUD_TRUSTED_DOMAINS=localhost "$SERVER" >/dev/null
n=0
until docker exec $NAME curl -s http://localhost/status.php | grep -q '"installed":true'; do
  n=$((n + 1)); [ $n -lt 60 ] || { docker logs --tail 20 $NAME; exit 1; }
  sleep 2
done
# Somebody else, to share with.
OTHER=$(head -c 18 /dev/urandom | base64 | tr -d '+/=')
docker exec -u www-data -e OC_PASS="$OTHER" $NAME php occ user:add --password-from-env other >/dev/null
# The first login copies the example files. Until that is done, the server answers other requests with 503.
docker exec -e OTHER="$OTHER" $NAME sh -c 'curl -sf -o /dev/null -u "other:$OTHER" -X PROPFIND -H "Depth: 0" \
  http://localhost/remote.php/dav/files/other/'
CLOUDY_TEST_OTHER_PASSWORD=$OTHER DOCKER_NETWORK=container:$NAME CLOUDY_TEST_SERVER=http://localhost CLOUDY_TEST_USER=admin \
  CLOUDY_TEST_PASSWORD=$PASSWORD "$(dirname "$0")/test.sh"
