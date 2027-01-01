# 0009 — Certificates the user accepts

Date: 2027-01-01 · Status: accepted

**Decision.** If no authority vouches for a server's certificate, the login page shows its SHA-256
fingerprint, name, issuer and expiry date. Cloudy then accepts exactly this certificate, for exactly
this host and port.

**Why.** Many home servers have such a certificate, and installing an authority on a phone takes a
terminal. A switch "ignore errors" would accept anybody's certificate; a comparison of the
fingerprint does not.

**Details.**

- It is checked during the handshake. Nothing of a request, in particular no password, is sent before.
- It is only offered when logging in. Later, another certificate means errors; if one had been
  accepted for this server, Cloudy shows a warning with the new fingerprint.
- Sailfish's media player can't be told about it, so music and videos from such a server are
  downloaded first.
