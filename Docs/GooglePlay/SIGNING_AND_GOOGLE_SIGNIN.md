# Upload key, Play App Signing and Google Sign-In

**Status (2026-12-03):**
- **Upload key:** not created. `~/ODYSSEY_SIGNING/` exists but is empty.
- **Google Sign-In:** not started. It needs the key's SHA-1 and a Play Console app.

Dev AABs are signed with the local Android debug key and can't be uploaded to Play.

## 1. Create the upload key (you, once, in Terminal)
The password is typed only into keytool. It's never stored in the repo, in ini files or in scripts.

```bash
keytool -genkeypair -v -keystore ~/ODYSSEY_SIGNING/odyssey-upload.jks -alias odyssey-upload -keyalg RSA -keysize 4096 -validity 10000 -dname "CN=ODYSSEY, O=ODYSSEY, C=EG"
```

Then:
- `chmod 400 ~/ODYSSEY_SIGNING/odyssey-upload.jks`
- Back the keystore and its password up somewhere offline, such as a password manager plus an encrypted backup.
- Read the fingerprints (only public data is printed):
  ```bash
  keytool -list -v -keystore ~/ODYSSEY_SIGNING/odyssey-upload.jks -alias odyssey-upload | grep -E "SHA1|SHA256"
  ```

`.gitignore` already blocks `*.jks`, `*.keystore` and `signing.properties`.

## 2. Sign a release AAB without storing the password
UE's own release signing wants `KeyStorePassword` in an ini file, so it isn't used. Instead:
1. Build the bundle as usual (`ODYSSEY_PRODUCTION_RELEASE/build-scripts/aab_dev.sh <version>`). Use a Shipping config for store builds.
2. Re-sign a **copy** of it with the upload key. jarsigner prompts for the password:
   ```bash
   jarsigner -verbose -sigalg SHA256withRSA -digestalg SHA-256 -keystore ~/ODYSSEY_SIGNING/odyssey-upload.jks ODYSSEY-<version>-upload.aab odyssey-upload
   ```
3. Check it with `jarsigner -verify -verbose -certs ODYSSEY-<version>-upload.aab`. Every `versionCode` uploaded must be higher than the last one (scheme in `Config/Android/AndroidEngine.ini`).

## 3. Play App Signing
- Enrol when creating the app (`com.odyssey.space`) in Play Console. Google keeps the **app signing key**; you keep only the upload key above.
- A lost upload key can be reset through Play support. The app signing key is never at risk.
- Play Console → Test and release → App integrity shows both certificates' SHA-1 and SHA-256.

## 4. Google Sign-In (after steps 1 and 3)
1. **Google Cloud project.** Create one (or use the Play Console's linked project), with an OAuth consent screen using:
   - the app name;
   - the privacy policy URL `https://odyssey-identity.onrender.com/privacy`;
   - scopes `openid email profile` only.
2. **OAuth clients:**

   | Type | Package / SHA-1 | Use |
   |---|---|---|
   | Android | `com.odyssey.space` + **app signing key** SHA-1 (from Play) | Play-installed builds |
   | Android | `com.odyssey.space` + **upload key** SHA-1 | Locally signed test builds |
   | Android (optional) | `com.odyssey.space` + debug key SHA-1 | Dev AABs from this Mac |
   | Web | — | Its client ID is the `serverClientId` the game requests the ID token for, and the audience the identity service verifies |

3. **Game side:**
   - Android Credential Manager ("Sign in with Google") via UPL Java, the same pattern as the Keystore bridge.
   - It returns a Google ID token, which is sent to the identity service. No Google SDK token is kept on the device.
4. **Identity service (to build):**
   - `POST /api/v1/auth/google`: verify the ID token signature, issuer, audience (Web client ID), expiry and `email_verified`.
   - Then link it to or create the ODYSSEY account, and issue the usual ODYSSEY session.
   - Store only the Google `sub`. Nothing changes in Data safety except listing "Sign in with Google".

## Fingerprints (fill in after step 1; public values)
| Key | SHA-1 | SHA-256 |
|---|---|---|
| Upload (`odyssey-upload`) | _pending_ | _pending_ |
| App signing (Play) | _pending (after Play Console setup)_ | _pending_ |
