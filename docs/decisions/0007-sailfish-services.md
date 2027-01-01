# 0007 — Use what Sailfish already has

Date: 2027-01-01 · Status: accepted

**Decision.** Before writing something ourselves, look whether Sailfish has it and whether the Jolla
Store allows it. What is allowed is in the validator, not in old forum posts:
`/usr/share/sdk-harbour-rpmvalidator/allowed_*.conf` in the SDK image.

| For | Cloudy uses | Looked at and not used |
|---|---|---|
| Passwords | Sailfish Secrets, a collection only Cloudy can read | An own encrypted file |
| Login | Nextcloud's login flow in the browser | `Amber.Web.Authorization`: OAuth only. `Sailfish.WebView`: the same engine as the browser, so no help where the login page stays empty |
| The phone's Nextcloud account | Nothing; Cloudy has its own login | `Sailfish.Accounts`: allowed, but the permission covers creating, changing and deleting all accounts. An app password of its own can be revoked alone |
| New photos | Qt's folder watcher on the camera's folders | Tracker and `QtDocGallery`: not allowed |
| Upload in the background | Nothing (0005) | Buteo: its plugins can't be in a Store package. [sailfish-account-nextcloud](https://github.com/huggymann/sailfish-account-nextcloud) does it for the phone's own Nextcloud account |
| Choosing files and folders | `Sailfish.Pickers` (uses the phone's index, hence `MediaIndexing`) | An own file browser |
| Files from other apps' share menu | `ShareProvider` of `Sailfish.Share`, started over D-Bus (`ExecDBus`) | A plugin for the transfer engine: not allowed |
| Sending files to other apps | `Sailfish.Share`, `Qt.openUrlExternally` | |
| Notifications | `Nemo.Notifications` | |
| Staying awake during a transfer | `Nemo.KeepAlive` | |
| Lock screen and headset buttons for music | `Amber.Mpris` | The older `org.nemomobile.mpris`: replaced by it |
| QR code for a link | Nayuki's `qrcodegen`, two files in `src/3rdparty` (MIT) | `Amber.QrFilter`: only reads codes. `libqrencode`: not allowed |
| Wi-Fi or mobile data | Qt's network configuration | `Nemo.Connectivity` and ConnMan: not allowed |
| Settings | `QSettings` in the app's own directory | `Nemo.Configuration`: nothing gained |
| App lock | An own PIN, stored as a salted hash | The phone's lock code: the `PinQuery` permission is not allowed |

**D-Bus.** Cloudy makes no calls of its own; the modules above use it for us.
