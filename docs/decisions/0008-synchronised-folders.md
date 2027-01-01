# 0008 — Synchronised folders

Date: 2027-01-01 · Status: accepted

**Decision.** A folder of the server can be kept on the phone, from the server only or both ways.
Cloudy compares three states: the server, the phone, and what both had after the last time
(`SyncPlan::make`, a pure function with a table of test cases). Transfers does the copying.

| Since the last time | What happens |
|---|---|
| New or changed on one side | It is copied to the other. From the server only: never to the server |
| Changed on both sides | The server's version keeps the name, the phone's becomes `name (phone).ext`; both are then on both sides |
| Deleted on one side | Cloudy asks. It never deletes by itself. From the server only, a file deleted on the phone stays away until it changes on the server |
| The same size and time on both sides | Taken as the same file, nothing is copied |

**Why ask about deletions.** A wrong guess is the one mistake that can't be undone on the phone. A
memory card that was taken out, a folder that was renamed or a server with an empty disk all look
like "everything was deleted". An incomplete list never leads to a question either.

**Details.**

- Uploads carry `If-Match` or `If-None-Match`, downloads replace a file only if it is still the one
  that was compared. What changes in between is looked at again in the next round.
- Nextcloud changes a folder's ETag whenever something below it changes. Folders with a known ETag
  are not listed again; their files come from the database. That only holds while the database has
  all of them: `FolderSync::forget` therefore drops the remembered ETags.
- Files written in the last seconds wait, as another app may not be done with them.
- Hidden files, empty folders, encrypted folders and everything below a symbolic link are left out.
- It runs at the start, when Cloudy comes to the front, every ten minutes and after a change in the
  app, only while Cloudy is open (0005).

**Looked at and not used.** Buteo: not possible in a Store package (0007). The Nextcloud desktop
client's library: needs a newer Qt.
