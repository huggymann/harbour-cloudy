# 0004 — Server interfaces

Date: 2026-12-23 · Status: accepted

Only documented interfaces, the same ones the Android app uses. Features are switched by the
server's capabilities, not by its version number.

| For | Interface |
|---|---|
| Files | WebDAV `/remote.php/dav/files/<user>/` |
| Favourites | `REPORT` with `oc:filter-files` |
| Recent, media, search | `SEARCH` on `/remote.php/dav/` |
| Large uploads | Chunked upload v2, `/remote.php/dav/uploads/<user>/` |
| Trash, versions, comments | `/remote.php/dav/trashbin`, `/versions`, `/comments` |
| Shares, activity, notifications, user | OCS v2, JSON |
| Albums | WebDAV `/remote.php/dav/photos/<user>/albums` and `/sharedalbums` |
| Team folders | WebDAV `/remote.php/dav/groupfolders/<user>/`; shown if the capability says there are any |
| Dashboard | OCS `apps/dashboard`: widgets, items (v1 and v2), layout |
| Which apps the server has | OCS `core/navigation/apps`, for apps without a capability (dashboard, photos) |
| Previews | `/index.php/core/preview` by file id |

Changes send `If-Match` with the known ETag where overwriting could lose data, so a file changed
elsewhere becomes a visible conflict.
