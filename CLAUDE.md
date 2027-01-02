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
  The folder for downloads is the user's choice: never inside a synchronised one, never created if it is missing.
- Credentials go only to the account's own server. Redirects are not followed with them.
- No phone address, password or token in the repository or a package.
- On a phone, stop the running copy before starting another.

## Design decisions

Reasons and what else was looked at: `docs/decisions/`, for Sailfish's services 0007.

- Use Sailfish's own parts first, if the validator's `allowed_*.conf` in the SDK image list them.
- Passwords: Sailfish Secrets only. Never in settings, logs or the database.
- Login: Nextcloud's login flow in the browser, or an app password. Not the phone's Nextcloud
  account: its permission covers all accounts.
- New files for automatic upload: `QFileSystemWatcher` on the camera's and the chosen folders. Tracker and QtDocGallery are not allowed.
- No Buteo plugin: it can't be in a Store package.
- Pickers, Share, Notifications, KeepAlive are Sailfish's modules; no D-Bus calls of our own.
- Synchronised folders: three-way comparison in `SyncPlan::make`; deletions are always asked about (0008).
- Certificates: only one whose fingerprint the user accepted, per host and port; never "ignore errors" (0009).
- Music: `Amber.Mpris`. Its `canControl` must be true from the start, clients read it once.
- A list goes to a page as a `FileModel`, never copied into a JavaScript array.
- Error log (`errorlog.h`): failed requests are logged in one place, `Http::manager()`; by their kind, never an address,
  a name or the server's message. `qWarning("cloudy: …")` lands in it: no paths or names there.
- A pulley menu has at most four entries.

## Facts that cost time to find

- Qt's network manager refuses requests when Sailfish has neither Wi-Fi nor mobile data, even if
  the server is reachable (USB, VPN): `Http::manager()` overrides that.
- QML's `Image` gets its credentials from `ImageNetworkFactory`; the media player gets a temporary
  link from `apps/dav/api/v1/direct` instead.
- Qt 5.6 with `FollowRedirectsAttribute` would send the Authorization header to other hosts.
- A `//%` comment between a brace-less `if` and its statement is not seen by `lupdate`.
- Sailfish's browser (Gecko 91) has no `structuredClone`: the login form of Nextcloud 34 stays blank.
- WebDAV reports maintenance (503) only in the body: `ServerMaintenanceMode`; OCS has a header.
- Qt's text editor turns CRLF into LF and non-breaking spaces into spaces.
- `~QNetworkAccessManager` deletes every reply below it: one reply must not own another.
- A cover that does not load only leaves an empty place on the home screen; the reason is in the journal (`CoverLoader.js`).
- Silica's `Label` interprets markup: text from the server needs `textFormat: Text.PlainText`.
- A `ContextMenu` in a `Component` is destroyed when it closes: a function for `remorseAction` written in it
  never runs. It belongs to the row.
- A list from the cache is there before the header has its height: see `FilesView`'s header.
- `FolderSync` doesn't list a folder with a known ETag: whatever removes rows from `sync_files` must drop `sync_dirs`.
- Qt has one global lock for TLS handshakes: a TLS server in a test needs its own thread.
- WebDAV `SEARCH` takes `mime/type` or `mime/%` and nothing in between: see `Documents` in `davparser.cpp`.
- WebDAV `DELETE` leaves a received share only on its root (`nc:is-mount-root`); inside, it deletes the owner's files.
- A share's `attributes` are replaced as a whole: send back those you don't change.
- `devel-su` takes the command as arguments, not as `-c "…"`.
- Sailjail: `OrganizationName=org.cloudy`, `ApplicationName=harbour-cloudy`, as in `main.cpp`.
