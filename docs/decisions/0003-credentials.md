# 0003 — Credentials: app passwords in Sailfish Secrets

Date: 2026-12-23 · Status: accepted

**Decision.** Login uses Nextcloud's login flow v2 in the phone's browser. Cloudy receives an app
password, never the user's own one. App passwords are kept in a Sailfish Secrets collection that
only Cloudy may read. The settings file holds server address, user name and display name only.
Removing an account also revokes its app password on the server.

**Why.** Two-factor login and single sign-on work without any code for them, and a lost phone is
locked out by revoking one app password. Sailfish Secrets is allowed in Harbour.

**HTTP and certificates.** Without `https://` in the address Cloudy tries HTTPS only. Plain HTTP
works when typed explicitly and after a warning. Certificate errors stop the connection; own
authorities belong in the phone's certificate store. There is no "ignore" button.
