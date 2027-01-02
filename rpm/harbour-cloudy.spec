# SPDX-License-Identifier: GPL-3.0-only
Name:       harbour-cloudy
Summary:    Unofficial client for Nextcloud
Version:    1.3.0
Release:    1
License:    GPLv3
URL:        https://github.com/huggymann/harbour-cloudy
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5
Requires:   sailfishsecretsdaemon
Requires:   sailfishsecretsdaemon-secretsplugins-default
Requires:   qt5-qtdeclarative-import-multimedia
Requires:   nemo-qml-plugin-notifications-qt5
Requires:   amber-qml-plugin-mpris
BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(sailfishsecrets)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(Qt5Sql)
BuildRequires:  desktop-file-utils

%description
Cloudy brings the files on your Nextcloud to Sailfish OS: browse, search,
upload, download and share. It follows the Nextcloud Android app, rebuilt
for Sailfish. Not affiliated with Nextcloud GmbH.

# Metadata for SailfishOS:Chum (github.com/sailfishos-chum/main, Metadata.md).
%if 0%{?_chum}
Title: Cloudy
Type: desktop-application
Categories:
 - Network
 - FileTransfer
 - Utility
Custom:
  Repo: https://github.com/huggymann/harbour-cloudy
PackageIcon: https://github.com/huggymann/harbour-cloudy/raw/main/icons/172x172/harbour-cloudy.png
Screenshots:
 - https://github.com/huggymann/harbour-cloudy/raw/main/docs/screenshots/dashboard.png
 - https://github.com/huggymann/harbour-cloudy/raw/main/docs/screenshots/files.png
 - https://github.com/huggymann/harbour-cloudy/raw/main/docs/screenshots/media.png
 - https://github.com/huggymann/harbour-cloudy/raw/main/docs/screenshots/details.png
AIRating: V
AINote: Written with Claude (Anthropic) under the maintainer's direction; tested on a phone
Links:
  Homepage: https://github.com/huggymann/harbour-cloudy
  Bugtracker: https://github.com/huggymann/harbour-cloudy/issues
%endif

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5
%make_build

%install
%qmake5_install
strip %{buildroot}%{_bindir}/%{name}
desktop-file-install --delete-original --dir %{buildroot}%{_datadir}/applications \
    %{buildroot}%{_datadir}/applications/*.desktop

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%changelog
* Sat Jan 02 2027 Cloudy contributors - 1.3.0-1
- Error log, search filters, folder for downloads, waiting files on the cover; fix for opening documents

* Sat Jan 02 2027 Cloudy contributors - 1.2.0-1
- Share options, file requests, QR code for a link, leaving a share; fix for automatic upload

* Fri Jan 01 2027 Cloudy contributors - 1.1.0-1
- Synchronised folders, automatic upload of any folder, own certificates, music player

* Fri Jan 01 2027 Cloudy contributors - 1.0.1-1
- Waiting transfers go on as soon as anything reaches the server

* Fri Jan 01 2027 Cloudy contributors - 1.0.0-1
- Transfers wait for the server; fixes for text files, lists, logout and the dashboard

* Fri Jan 01 2027 Cloudy contributors - 0.5.0-1
- Share from other apps to a folder on the Nextcloud

* Fri Jan 01 2027 Cloudy contributors - 0.4.0-1
- Edited files stay, broken downloads continue, search on the cover

* Thu Dec 24 2026 Cloudy contributors - 0.3.2-1
- Login: help when the page in the browser stays empty

* Thu Dec 24 2026 Cloudy contributors - 0.3.1-1
- Glowing dots at the edges show that there is another screen

* Thu Dec 24 2026 Cloudy contributors - 0.3.0-1
- Swipe between dashboard, files, media, albums and more; new dashboard

* Thu Dec 24 2026 Cloudy contributors - 0.2.0-1
- Dashboard, media by month, albums, team folders, personal files

* Wed Dec 23 2026 Cloudy contributors - 0.1.0-1
- First version
