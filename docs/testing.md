# Testing

## Without a phone

`scripts/test.sh` runs the unit tests: WebDAV answers recorded from Nextcloud 35, paths and
encoding, sorting, the rule that a server can't write outside Cloudy's folder, chunk sizes, the
PIN, and which photos are new.

It also runs `tests/tst_offline.h`: transfers, lists and accounts against a small fake server
(`tests/fake_server.h`), for what a real one does only by accident. Downloads that break off, files
edited on the phone, a revoked password, a file changed during its upload, a server that is away or
in maintenance, text files with Windows line endings, logging out. `tests/tst_sync.h` does the same for
synchronised folders, automatic upload by folder and date, and certificates; it runs at the same time
in a process of its own (`tst_cloudy sync [test]`). A bug found
in real use should get its test there.

`scripts/test-server.sh` also starts a Nextcloud in Docker and checks transfers against it by
checksum: small, empty and large files, an interrupted chunked upload, name conflicts that must
keep the server's file, replacing, and a continued download. GitHub runs it for every push.

## On a phone

Install with `scripts/deploy.sh <phone-ip>`. Cloudy logs to the journal:
`devel-su journalctl -f | grep harbour-cloudy`.

Two environment variables take Cloudy straight to a state; they do nothing unless set:

| Variable | Effect |
|---|---|
| `CLOUDY_LOGIN="<server> <user> <app password>"` | logs in; for a test server only |
| `CLOUDY_PAGE='<Page>.qml {"property":"value"}'` | opens that page; `{"stat":"/path"}` hands it that file |

```sh
export XDG_RUNTIME_DIR=/run/user/100000 WAYLAND_DISPLAY=../../display/wayland-0 QT_QPA_PLATFORM=wayland
CLOUDY_PAGE='DetailsPage.qml {"stat":"/Readme.md"}' sailjail -p harbour-cloudy.desktop /usr/bin/harbour-cloudy
```

### A server that goes away

A throwaway Nextcloud on the computer can be switched off while the phone uses it. Start the image
of `scripts/test-server.sh` with `-p <computer-ip>:8099:80` and the computer's address in
`NEXTCLOUD_TRUSTED_DOMAINS`, make an app password with `occ user:add-app-password`, and log in with
`CLOUDY_LOGIN`. Then, each time comparing checksums:

- `docker stop` in the middle of a large upload and download, `docker start` after more than two
  minutes: both go on where they stopped
- `occ maintenance:mode --on` and `--off`: the same
- start Cloudy while the server is off, then switch it on: menu and dashboard fill by themselves
- log out during a download: its `.part` file goes, finished downloads stay

Logging out the current account makes the first one in the list current, and its waiting uploads
start: switch to another test account before.

## Before a release, by hand

- [ ] Download a text file, edit it in another app, open it again from Cloudy: the edit is there
- [ ] Log in through the browser, with two-factor login if there is one; log out
- [ ] Cover: the search action, also with the PIN lock on
- [ ] New folder, new text file, rename, move, copy, delete, restore from the bin; several files at once
- [ ] Share from the gallery to Cloudy: closed, open, and locked with the PIN
- [ ] Upload with each picker; choose "Replace" and "Keep both" in Transfers
- [ ] Download, open in another app, send; the file is under "On this phone" in flight mode
- [ ] Swipe and zoom pictures; seek in a video; change a text file
- [ ] Swipe through all main screens and back, also in landscape; tap a name at the top
- [ ] Dashboard: open a file and a link; Media: only photos, only one folder, scroll to old photos
- [ ] New album, add selected photos, take one out, rename, delete; the photos are still in Files
- [ ] Hold a file in the list: the menu moves the files below down
- [ ] Link with password and expiry date opens in a private browser window
- [ ] File request: a visitor can upload, but not see the folder; a link's QR code opens it on another phone
- [ ] Options of a share with a person: each switch is as set after opening the page again
- [ ] Leave a received share: it's gone from Files, and its owner still has the files
- [ ] Take a photo with automatic upload on, also with a memory card as the camera's storage
- [ ] Upload in flight mode: it waits; switch flight mode off: it goes on
- [ ] Automatic upload of a folder with files of several months, by year and month, older files too
- [ ] Synchronise a folder both ways: change one file on both sides, delete one on each side, decide once
      for "Delete" and once for "Bring them back"
- [ ] Log in to a server with a certificate of its own: the fingerprint is the right one
- [ ] Music: next song by itself, buttons on the lock screen and the cover; starting a video pauses it
- [ ] Search with each filter, with and without a name; more than 100 hits load at the end of the list
- [ ] Cover while files wait for the server, and for Wi-Fi with "Transfer on Wi-Fi only"
- [ ] Downloads into another folder, and onto a memory card; take the card out and download again
- [ ] Error log: switch the server off, open a folder; the log has an entry without names; send it
- [ ] PIN lock, both languages, light and dark ambience, landscape
