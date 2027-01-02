# Changelog

All notable changes to Cloudy. The format follows [Keep a Changelog](https://keepachangelog.com),
versions follow [Semantic Versioning](https://semver.org).

## [1.3.0] - 2027-01-02

- **Error log** in the settings, to copy, send or report a problem on GitHub with. It leaves out the names
  of files, servers and people, and nothing is sent unless you do it
- **Search filters**: by type, age and folder, also without a name
- **The cover** shows how many files are waiting, and whether for Wi-Fi or for the server
- **Folder for downloads**: choose one in the settings, on a memory card too. Without the card Cloudy says so
  and saves nothing elsewhere. Files from before stay; a newer version of one goes to the new folder
- Fixed: Sailfish's Documents app did not find files opened from Cloudy
- Fixed: the badges for shared and favourite sat beside the icon on a file's page and in the grid

## [1.2.0] - 2027-01-02

- **Sharing**: tap a share for its options. New are single permissions, a note to the recipient, hiding
  the download, a limit for the number of downloads and whether others may share or download
- **Request files**: a link with which others can upload into a folder without seeing what is in it
- **QR code** for a link, for somebody next to you
- **Leave a share** you received. Cloudy used to call this "Delete", although the owner keeps the files
- Fixed: a folder could not be removed from automatic upload, it was back after opening the page again

## [1.1.0] - 2027-01-01

- **Certificates**: a server with a certificate of its own can be used after comparing its fingerprint.
  Cloudy accepts exactly this one and warns when it changes
- **Automatic upload** of any folder, not only the camera's; each has its own folder on the server, with
  subfolders by year or by year and month if you like. Files from before can be uploaded too
- **Synchronised folders**: keep a folder of the server on the phone, or have changes go both ways. If
  a file was changed on both sides, both versions stay; before deleting anything Cloudy asks
- **Music** plays on while you use the app, with a list of the folder's or all songs, buttons on the
  cover and the lock screen; the next song starts by itself
- A folder can be created where you choose one

## [1.0.1] - 2027-01-01

- Waiting transfers go on as soon as anything else reaches the server, such as refreshing a folder

## [1.0.0] - 2027-01-01

- **Transfers wait** while the server can't be reached or is being updated, and go on by themselves.
  They used to fail for good after a minute without a network
- Fixed: editing a text file changed all its Windows line endings. They stay now. Files with other
  characters the editor would change, such as non-breaking spaces, open read only and say why
- Fixed: Media stopped after the first 500 pictures if a hidden file was among them
- Fixed: a file restored from the bin showed up in its folder only after a refresh
- Fixed: after logging out, unfinished transfers and the setting for automatic upload stayed on the
  phone
- Fixed: a folder opened for the second time was scrolled past its title
- Fixed: pictures of some Talk conversations on the dashboard were tiny
- Fixed: without a connection at the start, parts of the menu were missing until Cloudy was started
  again. They, the dashboard and the lists now come by themselves when the server answers
- Fixed: changing a share between reading and editing took away the right to share further
- Fixed: names with HTML in them are shown as they are
- Automatic upload also takes photos and videos the camera saves on a memory card
- "Transfer on Wi-Fi only" also waits on connections of an unknown kind, such as 5G
- Long error messages are notifications, so that they are no longer cut off
- Transfers lists the newest 100 finished ones

## [0.5.0] - 2027-01-01

- **Share to Cloudy**: "Share" in other apps, such as the gallery, uploads to a folder you choose
- Fixed: rows in the folder picker, the search and under "More" light up when you touch them
- Fixed: the messages that your own file was kept, or that a file is already on the server, were cut
  off; they are notifications now

## [0.4.0] - 2027-01-01

- Fixed: a downloaded file that you edited on the phone could be replaced by the server's version.
  Yours now stays, and the server's is saved beside it under a new name. The same goes for files in
  Downloads/Cloudy that are not from Cloudy
- Fixed: a download that breaks off goes on by itself
- Fixed: parts of two versions of a file could end up in one download
- Transfers wait for the next login when the server refuses the password, instead of trying each file
- Logging out revokes the app password of every account, not only the current one, and deletes the
  cached lists and previews
- Replacing a large file checks again, after the upload, that nobody changed it meanwhile
- Automatic upload notices a new photo after some seconds instead of up to two minutes
- The cover has a search action
- "New" in the menu of a folder makes a folder or a text file
- Removing a file from the phone can be undone for a few seconds
- Fixed: long Talk messages ran out of their card on the dashboard
- Faster: opening a photo out of a long list, queueing many files at once, reading long lists; many
  changes lead to one refresh

## [0.3.2] - 2026-12-24

- Login: Sailfish's browser shows an empty login page for some newer Nextcloud versions. While
  waiting, Cloudy now offers an app password or the link for another browser

## [0.3.1] - 2026-12-24

- Sailfish's glowing dots at the left and right edge show that another screen is there

## [0.3.0] - 2026-12-24

- Swipe between the dashboard, files, media, albums and everything else; the name of where you are
  is in the middle at the top. Cloudy starts with the dashboard
- The dashboard has a greeting, your storage, the latest photos, and a card for each widget

## [0.2.0] - 2026-12-24

- **Dashboard**: the widgets of the server's dashboard, such as recommended files and activity
- **Media**: photos and videos by month; only photos, only videos, or only one folder
- **Albums**: create, rename, delete; add photos and take them out; albums shared with you
- **Personal files** and **team folders** in the main menu
- Fixed: the menu of a file covered the files below it and was hard to read

## [0.1.0] - 2026-12-24

The first version.

- **Accounts**: login in the browser (two-factor login works) or with an app password; several
  accounts; app passwords in Sailfish Secrets
- **Files**: list and grid with previews, sorting, favourites, recent, shared, media, search;
  create, rename, move, copy, delete, select several; deleted files; last known lists offline
- **Transfers**: queue with progress, large files in chunks, continues after interruptions, asks
  before replacing, Wi-Fi only if you like
- **Viewing**: pictures with swipe and zoom, video and audio, text files with editing
- **Sharing**: links with password and expiry date, people and groups; comments, versions, locks,
  activity and notifications
- **Phone**: upload of new camera photos while Cloudy is open, PIN lock, cover with progress
- **Languages**: German and English
