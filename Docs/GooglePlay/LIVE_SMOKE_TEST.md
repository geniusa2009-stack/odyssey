# Live production smoke test — odyssey-identity

- Service: https://odyssey-identity.onrender.com (Render free, MongoDB Atlas M0, database `odyssey`)
- Date: 2026-12-02 22:46 UTC
- Command: `node Services/identity/scripts/liveSmoke.js https://odyssey-identity.onrender.com`
- Throwaway @example.com accounts; both deleted through the real deletion flows (in-app and public web). No passwords or tokens are printed.
- Cold start before the run: ~35 s (Render free instance waking).

```
PASS  root/liveness  (HTTP 200)
PASS  root endpoint  (HTTP 200)
PASS  readiness/database  (db=connected)
PASS  registration  (HTTP 201)
PASS  duplicate registration rejected  (HTTP 409)
PASS  login  (HTTP 200)
PASS  invalid login rejected (no enumeration)  (HTTP 401/401)
PASS  access token accepted  (HTTP 200)
PASS  invalid access token rejected  (HTTP 401)
PASS  missing token rejected  (HTTP 401)
PASS  refresh rotation  (HTTP 200)
PASS  old refresh token reuse detected  (HTTP 401 AUTH_REFRESH_REUSE_DETECTED)
PASS  whole token family revoked after reuse  (HTTP 401)
PASS  logout revokes refresh token  (HTTP 204/401)
PASS  logout all devices  (HTTP 204 -> 401/401/401)
PASS  profile create/read  (HTTP 200)
PASS  profile update  (HTTP 200)
PASS  profile stale write rejected (409)  (HTTP 409)
PASS  cloud-save create  (HTTP 200)
PASS  cloud-save read  (HTTP 200)
PASS  cloud-save update  (HTTP 200)
PASS  newer save protected (409, unchanged)  (HTTP 409)
PASS  cloud-save list metadata  (HTTP 200)
PASS  account deletion (in-app)  (HTTP 401/200 -> 401/401)
PASS  public deletion page (HTTPS, CSP, HSTS)  (HTTP 200)
PASS  account deletion (public web flow)  (HTTP 200 -> login 401)

26/26 checks passed against https://odyssey-identity.onrender.com
```

Public account-deletion URL (Play Console): https://odyssey-identity.onrender.com/account/delete
