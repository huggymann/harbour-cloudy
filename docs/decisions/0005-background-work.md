# 0005 — Work only while the app runs

Date: 2026-12-23 · Status: accepted

**Decision.** Transfers, auto upload and notification checks run while Cloudy is open, also
minimised to its cover. There is no daemon, timer or Buteo plugin.

**Why.** The Jolla Store does not accept background services. A plugin for Sailfish's sync
framework would need a second package outside the Store.

**Consequences.** The queue is stored in SQLite and continues at the next start; interrupted
chunked uploads continue where they stopped. Auto upload catches up when Cloudy is opened, and
its page says so. It looks where the camera saves, `Pictures/Camera` and `Videos/Camera` in the home
folder and on memory cards, and in the folders the user adds. Synchronised folders (0008) work the same
way. While something is transferred, Cloudy keeps the phone from
suspending.
