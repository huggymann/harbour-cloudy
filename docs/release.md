# Releases: GitHub, Jolla Store, SailfishOS:Chum

One package for all three channels (ADR 0006): the same spec and the same RPMs.

## GitHub release

Releases are built by GitHub Actions from the `release` branch; `main` is where work happens.

1. On `main`: set the version in `rpm/harbour-cloudy.spec` (`Version:`, and a `%changelog`
   entry `- <version>-1`) and `harbour-cloudy.pro` (`VERSION`), and add a section
   `## [<version>] - <date>` to `CHANGELOG.md` (it becomes the release notes).
   `scripts/release-version.sh --new-tag` checks all of it.
2. Push `main` to `release` (or open a pull request into it and merge).
3. `.github/workflows/release.yml` runs CI (tests, three builds, validator, package check),
   checks the version and that the tag doesn't exist, and creates the tag `v<version>` and the
   release with the three RPMs, `SHA256SUMS` and build attestations.

A failed run changes nothing (tag and release come last). A published version is never rebuilt:
a fix is a new version.

One-time setup: Settings → Actions → General → Workflow permissions → "Read and write
permissions". After the first push, check that the runners had room for the SDK image.

## Jolla Store (Harbour)

Cloudy only uses what Harbour allows; `scripts/validate-rpm.sh` runs Jolla's own validator
(CI does it for every architecture).

Checklist before uploading at <https://harbour.jolla.com>:

- [ ] `rpmvalidation` passes for aarch64 and armv7hl (and i486 if offered)
- [ ] Version raised, CHANGELOG and spec `%changelog` updated
- [ ] The list in docs/testing.md is done on a phone
- [ ] Description (English and German), from the spec's `%description` and the README
- [ ] Screenshots: `docs/screenshots/`
- [ ] Privacy, for the store's form: Cloudy connects only to the Nextcloud server the user enters.
      No analytics, no ads, nothing goes to the developer. The app password is in Sailfish
      Secrets; file lists and previews are cached on the phone; downloads go to
      `~/Downloads/Cloudy`.
- [ ] A test account on some Nextcloud for the store's reviewers
- [ ] The name: "unofficial client for Nextcloud" in the text, Nextcloud's logo nowhere

Upload the aarch64 and armv7hl RPMs from the GitHub release (the file names are already what
the store wants: `harbour-cloudy-<version>-1.<arch>.rpm`).

## SailfishOS:Chum

Chum builds from source on the Sailfish OBS (<https://build.sailfishos.org>), offline, for
aarch64, armv7hl and i486. Cloudy needs nothing beyond Qt and Sailfish packages, so the spec
builds there as it is. The metadata for the Chum GUI (title, categories, icon, screenshots,
links, `AIRating`) sits in the spec's `%description` under `%if 0%{?_chum}`. Sources: Chum's
[GettingStarted](https://github.com/sailfishos-chum/main/blob/main/GettingStarted.md) and
[Metadata](https://github.com/sailfishos-chum/main/blob/main/Metadata.md).

### Once: account and home project

1. Create an account at <https://build.sailfishos.org>.
2. Home project `home:<user>` → **Advanced** → **Meta**, add between `<project>` and
   `</project>`:

   ```xml
   <repository name="sailfish_latest_i486">
     <path project="sailfishos:latest" repository="latest_i486"/>
     <arch>i586</arch>
   </repository>
   <repository name="sailfish_latest_armv7hl">
     <path project="sailfishos:latest" repository="latest_armv7hl"/>
     <arch>armv8el</arch>
   </repository>
   <repository name="sailfish_latest_aarch64">
     <path project="sailfishos:latest" repository="latest_aarch64"/>
     <arch>aarch64</arch>
   </repository>
   ```

3. **Create package** `harbour-cloudy`.

### Each release

1. The GitHub release `vX.Y.Z` is out.
2. In the OBS package, the file `_service`, with the tag as revision (Chum wants a fixed tag,
   no webhooks):

   ```xml
   <services>
     <service name="tar_git">
       <param name="url">https://github.com/huggymann/harbour-cloudy.git</param>
       <param name="branch">main</param>
       <param name="revision">vX.Y.Z</param>
     </service>
   </services>
   ```

3. **Trigger services**; OBS fetches the tag and builds the three architectures (a few minutes).
4. When all three are green, test the aarch64 RPM from the build results on a phone.

### Into Chum

- First time: package page → **Submit Package** → target project `sailfishos:chum:testing`.
  Chum's maintainers accept it; afterwards you maintain the package there.
- Updates: edit `_service` (new tag) in `sailfishos:chum:testing/harbour-cloudy`.
- When it works from testing: **Submit Package** to `sailfishos:chum`.
- Questions: <https://github.com/sailfishos-chum/main/issues> or the Sailfish OS forum.

## Installing a release by hand

Developer mode or "Allow untrusted software" on. Download the RPM for the phone (`aarch64` for
the Xperia 10 II and newer, `armv7hl` for older phones) and open it from the browser's
downloads or the file manager, or in the terminal:
`devel-su pkcon install-local harbour-cloudy-<version>-1.aarch64.rpm`.
