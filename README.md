<img src="icons/172x172/harbour-cloudy.png" width="96" alt="Cloudy's icon: a white cloud with a blue sail on a blue square">

# Cloudy

**Your Nextcloud on Sailfish OS.** Browse, upload, download and share your files with a native
app.

Cloudy brings the files, photos and albums on your own Nextcloud server to your Sailfish phone. It
starts with a dashboard of your latest photos, recommended files and activity; from there you swipe
to your files, media and albums. It is built with Sailfish's own controls and connects only to your
server: no ads and no tracking.

<table>
<tr>
<td><a href="https://github.com/huggymann/harbour-cloudy/releases/latest"><img src="docs/assets/qr-download.svg" width="180" alt="QR code to add Cloudy to Harpoon"></a></td>
<td><b>Get Cloudy</b><br>Scan the code with <a href="https://github.com/JuhaniLehtimaeki/Harpoon">Harpoon</a>, which installs
Cloudy and keeps it up to date. More apps for it are in the
<a href="https://harpoon-store.manisak.com/">Harpoon Store</a>.<br>
Without Harpoon, open the
<a href="https://github.com/huggymann/harbour-cloudy/releases/latest">latest release</a>.
Take the <code>aarch64</code> file for the Xperia 10 II and newer, <code>armv7hl</code> for older phones.<br>
<a href="#install">How to install it</a></td>
</tr>
</table>

[![CI](https://github.com/huggymann/harbour-cloudy/actions/workflows/ci.yml/badge.svg)](https://github.com/huggymann/harbour-cloudy/actions/workflows/ci.yml)
[![Sailfish OS 5.1+](https://img.shields.io/badge/Sailfish%20OS-5.1%2B-1b9ac2)](#install)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue)](LICENSE)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/ai-generated-white.svg">
  <img alt="AI generated" src="docs/assets/ai-generated-black.svg" height="40">
</picture>

- 📁 **All your files**, as a list or a grid with previews
- ⬆️ **Uploads and downloads** that continue after an interruption and never replace a file unasked
- 📤 **Share to your Nextcloud** from the gallery and other apps
- 🔄 **Synchronised folders**, from the server only or both ways, while Cloudy is open
- 🔗 **Sharing** by link, QR code or with people, with password and expiry date; **file requests**
- 🖼️ **Pictures, videos, music and text** open in the app
- 🔐 **Safe login** in your browser, also with two-factor login
- 🇩🇪🇬🇧 **German and English**

Cloudy follows the [Nextcloud Android app](https://github.com/nextcloud/android), rebuilt from
scratch for Sailfish OS.

> [!IMPORTANT]
> Cloudy is **unofficial and not affiliated with Nextcloud GmbH**, **made with AI**, and **comes
> with no warranty**. Keep a backup of files you can't lose.

## Screenshots

<table>
<tr>
<td><img src="docs/screenshots/dashboard.png" width="200" alt="The dashboard: latest photos, recommended files and activity"></td>
<td><img src="docs/screenshots/files.png" width="200" alt="The files: folders, documents and pictures with previews"></td>
<td><img src="docs/screenshots/media.png" width="200" alt="All pictures and videos as a grid"></td>
<td><img src="docs/screenshots/details.png" width="200" alt="A picture's page with everything you can do with it"></td>
<td><img src="docs/screenshots/settings.png" width="200" alt="The settings"></td>
</tr>
</table>

## Install

Cloudy needs Sailfish OS 5.1 or newer and a Nextcloud server.

Download the RPM for your phone from the
[latest release](https://github.com/huggymann/harbour-cloudy/releases/latest) (`aarch64` for the
Xperia 10 II and newer, `armv7hl` for older phones) and install it:
`devel-su pkcon install-local harbour-cloudy-<version>-1.aarch64.rpm`. The Jolla Store and
SailfishOS:Chum are planned; Cloudy is built to the rules of both.

## Log in

There are two ways. With both, Cloudy never sees your own password, and two-factor login works.

**In the browser** (the default): enter your server's address and tap "Log in". Your browser opens
the login page of your Nextcloud; log in there, grant access and go back to Cloudy.

**With an app password**, for example when the login page in the browser stays empty:

1. On your Nextcloud, best on a computer: Settings → Security → Devices & sessions. Enter a name
   such as "Cloudy" and create a new app password.
2. In Cloudy, pull down on the login page and choose "Use an app password".
3. Enter the server's address, your user name and the app password.

Either way the app password is kept in Sailfish Secrets. Logging out of Cloudy revokes it; you can
also revoke it on the server, in the same list. For another account: under "More", tap your name
at the top, pull down and choose "Add account".

## Features

**Files**: folders, favourites, recent files, shared files, all media. Search by name, type, age and folder. Create, rename,
move, copy, delete, select several. Deleted files can be restored. The last known lists also show
without a connection. Swipe sideways between dashboard, files, media, albums and more.

**Dashboard, media, albums**: Cloudy starts with your latest photos and the widgets of your
Nextcloud's dashboard; photos and videos by month; albums to create and fill. Team folders and
personal files have their own lists.

**Transfers**: photos, videos, music, documents or any file. Large files go in parts and continue
where they stopped; without a network they wait and go on by themselves. If a name is taken, you choose: replace or keep both. Wi-Fi only if you like.
Downloads are in `Downloads/Cloudy`, or in a folder you choose, for every app to use.

**Viewing**: pictures with swipe and zoom, video without downloading, text files with
editing. Music plays on while you do something else, with a list and the lock screen's buttons. Everything else opens in the app that Sailfish has for it.

**Sharing and teamwork**: public links with password, expiry date and download limit, also as a QR code;
people, groups and e-mail; read only, with editing or with single permissions, and a note if you like.
With a file request others upload into a folder without seeing what is in it. Leave what was shared with
you. Comments, earlier versions, file locks, activity and notifications.

**Synchronised folders**: keep a folder of the server on the phone, or have changes go both ways. If a
file was changed on both sides, both versions stay. Cloudy asks before it deletes anything.

**Automatic upload**: new camera photos, and new files of any folder you choose, each to its own folder
on the server, by year and month if you like. Files from before can be sent too. It works while Cloudy
is open and catches up when you open it.

**Phone**: PIN lock. The cover shows the progress and what is waiting. Several accounts. An error log to
report a problem with, without names of files, servers or people.

### Compared with the Android app

| Not in Cloudy | Why |
|---|---|
| Sync, uploads and notifications while the app is closed | The Jolla Store allows no background services. Cloudy keeps working while it is minimised |
| End-to-end encrypted folders | A mistake there destroys files; they stay closed in Cloudy |
| Contacts and calendar | Sailfish does it: Settings → Accounts → Nextcloud |
| Document scan, assistant | Not yet |

The full comparison is in the [plan](docs/PLAN.md).

## Questions

<details>
<summary><b>What does Cloudy know about me?</b></summary>

It connects to the server you enter and to nothing else. There is no tracking and no ads. Cloudy
never sees your password: it gets its own app password from the server and keeps it in Sailfish
Secrets. Logging out revokes it; you can also do that on the server under Settings → Security.

</details>

<details>
<summary><b>The login page in the browser stays empty.</b></summary>

Sailfish's browser is too old for the login page of some newer Nextcloud versions (seen with 34).
[Use an app password](#log-in) instead, or copy the link that Cloudy offers and open it in another
browser while Cloudy stays open.

</details>

<details>
<summary><b>My server has its own certificate.</b></summary>

Cloudy shows its fingerprint when you log in. Compare it with the one on your server
(`openssl x509 -noout -fingerprint -sha256 -in <certificate>`) and accept it only if they are the same.
Cloudy then trusts exactly this certificate for this server, and warns you if it changes.

</details>

<details>
<summary><b>I forgot the PIN.</b></summary>

Delete the section `[lock]` in `~/.config/org.cloudy/harbour-cloudy/settings.ini`. The PIN keeps
curious people out of the app; it does not encrypt anything.

</details>

## Build

Docker is all you need ([details](docs/build.md)):

```sh
git clone https://github.com/huggymann/harbour-cloudy
cd harbour-cloudy
scripts/test.sh                 # unit tests
scripts/test-server.sh          # the same and transfers against a throwaway Nextcloud
scripts/sdk-build.sh aarch64    # RPM in RPMS/
```

C++ on Qt 5.6 and Silica QML, without other dependencies to install. Cloudy uses what Sailfish already has:

- **Passwords** are in Sailfish Secrets, in a collection only Cloudy can read
- **Login** is Nextcloud's own, in the browser; Cloudy gets an app password you can revoke
- **New files** are noticed by watching the camera's and your chosen folders. Sailfish's media index (Tracker) is
  closed to Store apps
- **Choosing and sharing files, notifications, staying awake** during a transfer, **buttons for music** on
  the lock screen: Sailfish's own
  modules, which talk to the system over D-Bus
- **No background sync**: a plugin for Sailfish's sync (Buteo) can't be in a Store app. For camera uploads
  while Cloudy is closed there is
  [sailfish-account-nextcloud](https://github.com/huggymann/sailfish-account-nextcloud); use one of
  the two, or photos are uploaded twice

The [full list with reasons](docs/decisions/0007-sailfish-services.md). How and why it was built this way:
[plan](docs/PLAN.md), [decisions](docs/decisions), [testing](docs/testing.md),
[releases](docs/release.md), [CLAUDE.md](CLAUDE.md).

## Contributing

Pull requests are welcome, and so are bug reports and wishes, in English or German:
[open an issue](https://github.com/huggymann/harbour-cloudy/issues/new/choose). Please report problems with Cloudy
here, not to Nextcloud.

## Credits

- [Nextcloud](https://nextcloud.com) and its [Android app](https://github.com/nextcloud/android):
  the server, its open interfaces, and the model for the features. No code was copied. The
  pictures in the screenshots are the sample files of a new Nextcloud.
- [Jolla and Sailfish OS](https://sailfishos.org): Silica and the theme icons
- [QR Code generator](https://www.nayuki.io/page/qr-code-generator-library) by Project Nayuki (MIT licence),
  included in the source: Sailfish can read QR codes, but not draw them
- Written with [Claude Code](https://claude.com/claude-code) (Anthropic), directed by a human
  maintainer. The "AI generated" label is the European Commission's icon.

Nextcloud is a trademark of Nextcloud GmbH.

## License

[GPL-3.0-only](LICENSE)
