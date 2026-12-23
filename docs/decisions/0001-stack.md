# 0001 — Stack: Qt/C++ and QML

Date: 2026-12-23 · Status: accepted

**Decision.** C++14 on Qt 5.6 for the logic, Silica QML for the interface, SQLite for the cache.
No Rust core, no Python, no Nextcloud library.

**Why.** Cloudy needs HTTPS, WebDAV XML, JSON, SQLite and file streaming. Qt has all of it, and
every library involved is on Harbour's allowed list. `harbour-zappy` uses the same stack; it
builds in about a minute per architecture and needs nothing vendored on Chum's build service.
Rust paid off in spotime and threesea because of librespot and libthreema; there is no such
library here. The Nextcloud desktop client's `libsync` needs a much newer Qt.

**Consequences.** WebDAV and OCS handling is our own code. The parsers are pure functions with
unit tests that use answers recorded from a real server.
