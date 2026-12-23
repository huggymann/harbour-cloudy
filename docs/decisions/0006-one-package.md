# 0006 — One package for the Jolla Store and Chum

Date: 2026-12-23 · Status: accepted

Everything Cloudy uses is on Jolla's allowed lists, so one spec serves both. Chum's metadata sits
in the spec under `%if 0%{?_chum}`. CI runs Jolla's `rpmvalidation` on every RPM.

Sailjail permissions: `Internet`, `Secrets`, `UserDirs`, `RemovableMedia`, `Audio`,
`MediaIndexing` — uploads can come from any of the user's folders or the memory card.
