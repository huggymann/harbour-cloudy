# harbour-cloudy — plan

Cloudy is a native Sailfish OS client for [Nextcloud](https://nextcloud.com). It follows the
feature set and the feel of the [Nextcloud Android app](https://github.com/nextcloud/android),
rebuilt from scratch with Silica. It is unofficial and not affiliated with Nextcloud GmbH.

Target: Sailfish OS 5.1+ (Qt 5.6), Xperia 10 III (aarch64) as the test phone; packages for
aarch64, armv7hl and i486. Distribution: Jolla Store (Harbour) **and** SailfishOS:Chum from one
spec. All builds run in Docker.

References: `harbour-zappy`, `harbor-spotime` and `harbour-threesea`, the maintainer's other
Sailfish apps, for build, CI, release, Chum and Silica conventions.

## 1. What the Android app does → what Cloudy does

Inventory from the Android source (`FileAction.kt`, `partial_drawer_entries.xml`,
`preferences.xml`, the manifest; December 2026).

| Android app | Server interface | Cloudy | Stage |
|---|---|---|---|
| Login in the browser (2FA works) | Login flow v2 | Same, in the phone's browser; or by app password | 1 |
| Several accounts | — | Account page, switch and remove | 1 |
| All files: list, grid, sort, thumbnails, hidden files, folders first | WebDAV, `core/preview` | Same | 1 |
| Offline folder listings | Room DB | The last answer for each folder is kept and shown first | 1 |
| Favourites, recent, shared, media, search | WebDAV REPORT/SEARCH, OCS | Views from the main menu | 2 |
| Dashboard widget on the home screen | OCS `dashboard` | A dashboard page with all widgets; Sailfish has no home screen widgets for apps | 8 |
| Media: by month, photos or videos only, one folder | WebDAV SEARCH | Same | 8 |
| Albums: create, rename, delete, add, remove | WebDAV `photos` | Same; sharing an album is done on the web | 8 |
| Personal files, team folders | WebDAV, `groupfolders` | Same | 8 |
| New folder, new text file, rename, delete, move, copy, favourite, details, multi-select | WebDAV | Same | 2 |
| Upload files, photos, videos | WebDAV, chunked upload v2 | Sailfish pickers; upload queue with progress, retry, conflict choice | 3 |
| Download, open with, send, export | WebDAV | Download queue; opens in Sailfish apps; Sailfish share sheet | 3 |
| Keep a folder or file in sync / on device | WebDAV | Downloads stay on the phone; "On this phone" view. Folders are kept in step, from the server only or both ways, while Cloudy is open; see ADR 0008 | 3, 13 |
| Image, video, audio, text preview; text editing | WebDAV | Image viewer with zoom and swipe, media player, text view and editor. Music plays on with a list and the lock screen's buttons | 4, 13 |
| Sharing: link, password, expiry, users, groups, e-mail, permissions | OCS `files_sharing` | Same | 5, 14 |
| Comments, versions, lock | WebDAV, OCS | Comments and versions on the details page; lock where the server supports it | 5 |
| Trash bin: restore, delete, empty | WebDAV trashbin | Same | 5 |
| Activity, notifications | OCS | Pages for both; checked while the app runs | 5 |
| Auto upload of any folder, target, subfolders by date, existing files | WorkManager | Same, while Cloudy is open; see ADR 0005. Subfolders by year or month | 6, 13 |
| Accept a server's own certificate | — | Same, by its fingerprint; see ADR 0009 | 13 |
| Settings, app lock, Wi-Fi only, about | — | Settings page; app lock by PIN | 6 |

Not planned for 1.0, and why:

| Android app | Why not |
|---|---|
| End-to-end encryption | A mistake destroys the user's files; it needs its own project and audit. Encrypted folders are shown as such and stay closed |
| Background sync, push | Harbour allows no background service, and push goes through Google |
| Home screen widgets, home screen shortcuts, documents provider, wallpaper | No equivalent for Harbour apps |
| Calendar and contacts | Sailfish does this itself: Settings → Accounts → Nextcloud |
| Document scan, assistant, the administrator's links in the menu, office editor | Candidates after 1.0; the web interface opens for office files |

## 2. Architecture

```
QML (Silica pages, cover)                qml/
   │  context properties, models
C++14 on Qt 5.6                          src/
   ├─ Accounts        accounts; login flow v2, app password check
   ├─ SecretStore     app passwords in Sailfish Secrets (ADR 0003)
   ├─ Client          authenticated WebDAV and OCS requests for one account
   ├─ DavParser       multistatus XML → file entries (pure, unit tested)
   ├─ FileModel       one list: folder, favourites, recent, media, search, trash; cached
   ├─ Transfers       queue in SQLite, chunks, conflicts, files on the phone
   ├─ AutoUpload      new files of the camera and of chosen folders
   ├─ FolderSync      folders kept in step (ADR 0008)
   └─ ImageNetwork    previews and avatars for QML's Image, with a disk cache
```

Decisions: [0001 stack](decisions/0001-stack.md) · [0002 look](decisions/0002-look.md) ·
[0003 credentials](decisions/0003-credentials.md) ·
[0004 server interfaces](decisions/0004-server-interfaces.md) ·
[0005 background work](decisions/0005-background-work.md) ·
[0006 one package](decisions/0006-one-package.md) ·
[0007 Sailfish's services](decisions/0007-sailfish-services.md) ·
[0008 synchronised folders](decisions/0008-synchronised-folders.md) ·
[0009 certificates](decisions/0009-certificates.md)

## 3. Stages

Every stage ends with unit tests, a validated aarch64 RPM on the Xperia 10 III, a check there
against a Nextcloud test server in Docker, and a commit.

| Stage | Content | Done when | Status |
|---|---|---|---|
| 0 | Plan, decisions, skeleton, icon, Docker build, validator | App starts on the phone | done |
| 1 | Login, accounts, browsing, sorting, grid, previews, offline listings | Log in and browse on the phone | done |
| 2 | File operations, multi-select, favourites, recent, shared, media, search | Each operation is visible on the server | done; see the note |
| 3 | Transfers: upload (chunked), download, conflicts, open, share, offline files | A file over 100 MB goes both ways intact | done; tested by checksum against Nextcloud 35 |
| 4 | Image viewer, player, text view and editor | Each type opens from the list | done |
| 5 | Sharing, comments, versions, trash, activity, notifications | A share made in Cloudy opens elsewhere | done; see the note |
| 6 | Auto upload, settings, app lock, cover, German and English | All settings take effect | done; see the note |
| 7 | README, screenshots, CI, release workflow, Store and Chum checklists | CI green for three architectures | done; first release 0.1.0 |
| 8 | Dashboard, media by month, albums, team folders, personal files | Tested against a server and seen on the phone | done; release 0.2.0 |
| 9 | Main screen to swipe through, new dashboard as the start | Every screen reachable by swiping on the phone | done; release 0.3.0 |
| 10 | Review: own files on the phone are safe, Sailfish's guidelines and services, speed | Each bug found has a test | done; release 0.4.0 |
| 11 | Share from other apps to Cloudy | A shared file is on the server | done; release 0.5.0 |
| 12 | Second review: waiting for the server, text files, logout, lists | Each bug found has a test or was seen fixed on the phone | done; release 1.0.0 |
| 13 | Own certificates, automatic upload of any folder, synchronised folders, music player | Each was used on the phone against a test server | done; release 1.1.0 |
| 14 | Share options and file requests, leaving a share, QR code for a link | Each was used on the phone against a test server | done; release 1.2.0 |
| 15 | Error log, search filters, cover with what is waiting, folder for downloads | Each was used on the phone against a test server | done; release 1.3.0 |

Note: the pages were opened on the phone and the requests tested against a server, but not every
button has been pressed on the phone. What is left is the list "Before a release" in
[testing.md](testing.md).

## 4. Rules (Store and Chum)

- Package, binary, desktop file, icons and `/usr/share/harbour-cloudy` use the name
  `harbour-cloudy`.
- Only libraries, QML imports and Sailjail permissions on Jolla's allowed lists; checked by
  `rpmvalidation` on every build.
- No background service. No root. Nothing written outside the Sailjail directories and the
  user's own folders.
- Texts with `qsTrId` and English source; complete German translation.
- The Nextcloud name only describes what Cloudy talks to; its logo is not used.
- Passwords, tokens and development addresses never enter the repository or a package;
  `scripts/check-package.sh` looks for them.
