# Building

Everything is built with Docker in Jolla's Sailfish platform SDK
([coderus/sailfishos-platform-sdk](https://hub.docker.com/r/coderus/sailfishos-platform-sdk),
Sailfish OS 5.1.0.11), pinned by digest in `scripts/sdk-image.sh`. The image is about 5 GB to
download.

| Command | What it does |
|---|---|
| `scripts/sdk-build.sh [aarch64 armv7hl i486]` | Builds the RPMs (default: aarch64) into `RPMS/` |
| `scripts/validate-rpm.sh RPMS/<rpm>…` | Runs `rpmvalidation`, the Jolla Store's own check |
| `scripts/check-package.sh RPMS/<rpm>…` | Every file is there, nothing outside the allowed paths, no dev address or token |
| `scripts/test.sh` | Unit tests |
| `scripts/test-server.sh` | Unit tests and tests against a throwaway Nextcloud in Docker |
| `scripts/update-translations.sh` | Refreshes `translations/*.ts` from the sources |
| `scripts/check-translations.py` | Every text has English and German |
| `scripts/deploy.sh <phone-ip>` | Copies the newest aarch64 RPM to a phone and installs it |
| `scripts/release-version.sh` | Spec, .pro file and CHANGELOG.md agree on the version |
| `python3 scripts/make-icons.py` | Draws the app icon in all sizes |

Outside CI, `scripts/dev-image.sh` adds the build requirements to a local image and keeps build
directories in the Docker volume `harbour-cloudy-cache`, so a repeated build compiles only what
changed. `CLEAN=1` builds from nothing, as CI does.

## Translations

Texts use `qsTrId("cloudy-…")` (QML) or `qtTrId` (C++) with the English text in a `//%` comment on
the line before. After changing a text, run `scripts/update-translations.sh` and put the German
into `translations/harbour-cloudy-de.ts`.
