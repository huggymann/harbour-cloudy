# Cloudy (harbour-cloudy) — standing brief

Native, unofficial Sailfish OS client for Nextcloud, following the Nextcloud Android app, written
from scratch with Silica. Plan and feature map: `docs/PLAN.md`; decisions: `docs/decisions/`.

## Working rules

- Builds and tests only through Docker (docs/build.md). A change to transfers also runs
  `scripts/test-server.sh`.
- One package for the Jolla Store and Chum: only Harbour-allowed libraries, QML imports and
  permissions; `scripts/validate-rpm.sh` must pass. No background service.
- German and English: every text is `qsTrId("cloudy-…")` with `//%` English on the line before;
  `scripts/check-translations.py` must pass.
- Never replace or delete a user's file without being told to: uploads check the name first and
  send `If-None-Match`/`If-Match`; MOVE and COPY send `Overwrite: F`.
  On the phone: only a file that is unchanged since Cloudy saved it is replaced (`Transfers::freePath`).
- Credentials go only to the account's own server. Redirects are not followed with them.
- No phone address, password or token in the repository or a package.
- On a phone, stop the running copy before starting another.

## Facts that cost time to find

- Qt's network manager refuses requests when Sailfish has neither Wi-Fi nor mobile data, even if
  the server is reachable (USB, VPN): `Http::manager()` overrides that.
- QML's `Image` gets its credentials from `ImageNetworkFactory`; the media player gets a temporary
  link from `apps/dav/api/v1/direct` instead.
- Qt 5.6 with `FollowRedirectsAttribute` would send the Authorization header to other hosts.
- A `//%` comment between a brace-less `if` and its statement is not seen by `lupdate`.
- Sailfish's browser (Gecko 91) has no `structuredClone`: the login form of Nextcloud 34 stays blank.
- `devel-su` takes the command as arguments, not as `-c "…"`.
- Sailjail: `OrganizationName=org.cloudy`, `ApplicationName=harbour-cloudy`, as in `main.cpp`.
