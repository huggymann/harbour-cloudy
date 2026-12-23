#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# A throwaway Nextcloud in Docker for tests: starts it, creates an app password, runs
# scripts/test.sh with the server tests, and removes it again. KEEP=1 leaves it running.
set -eu
NAME=cloudy-test-server
PASSWORD=$(head -c 18 /dev/urandom | base64 | tr -d '+/=')
[ -n "${KEEP:-}" ] || trap 'docker rm -f -v $NAME >/dev/null' EXIT
docker run -d --name $NAME -e SQLITE_DATABASE=nc -e NEXTCLOUD_ADMIN_USER=admin \
  -e NEXTCLOUD_ADMIN_PASSWORD="$PASSWORD" -e NEXTCLOUD_TRUSTED_DOMAINS=localhost nextcloud:apache >/dev/null
n=0
until docker exec $NAME curl -s http://localhost/status.php | grep -q '"installed":true'; do
  n=$((n + 1)); [ $n -lt 60 ] || { docker logs --tail 20 $NAME; exit 1; }
  sleep 2
done
DOCKER_NETWORK=container:$NAME CLOUDY_TEST_SERVER=http://localhost CLOUDY_TEST_USER=admin \
  CLOUDY_TEST_PASSWORD=$PASSWORD "$(dirname "$0")/test.sh"
