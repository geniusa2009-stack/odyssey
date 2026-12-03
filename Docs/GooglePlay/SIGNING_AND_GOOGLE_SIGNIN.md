# Upload key, Play App Signing and Google Sign-In

**Status (2026-12-03):**
- **Upload key:** created by you. It lives at `~/odyssey-signing/odyssey-upload.jks` with alias `odyssey-upload`.
  - Its password is not stored anywhere in the project.
  - Fingerprints are in the table at the end.
  - The keystore is currently readable by every user on this Mac. Restrict it with `chmod 400 ~/odyssey-signing/odyssey-upload.jks`.
  - Keep it, and `odyssey-upload-old.jks` if you still need that one, in an encrypted offline backup.
- **Google Sign-In:** not started. It needs the Play Console app and the key's SHA-1.

Dev AABs (`aab_dev.sh`) are debuggable and signed with the local debug key. They are for device testing only, and Play rejects them.

## 1. Upload key
Already created; see Status. To read the fingerprints again (keytool asks for the password; only public data is printed):

```bash
keytool -list -v -keystore ~/odyssey-signing/odyssey-upload.jks -alias odyssey-upload | grep -E "SHA1|SHA256"
```

`.gitignore` blocks `*.jks`, `*.keystore`, `*signing*.properties` and `Build/Android/`.

## 2. Build a Play candidate, then sign a copy
UE's own distribution signing would need `KeyStorePassword` in an ini file, and it writes the password into the generated Gradle files. So UE never signs ODYSSEY release bundles:
- `Source/OdysseyCore/OdysseyPlaySigning_UPL.xml` removes the release signing config. It also disables the release universal-APK step, which would need the password.
- `Config/Android/AndroidEngine.ini` carries only the keystore file name, the alias and a placeholder. UE checks that they are set; the placeholder is not a password.

The scripts are in `ODYSSEY_PRODUCTION_RELEASE/build-scripts/`.

1. **Bump the version.** Raise `StoreVersion` and `VersionDisplayName` in `Config/Android/AndroidEngine.ini`. Every upload needs a higher versionCode.
2. **Build the candidate:**
   ```bash
   aab_play.sh <version>
   ```
   - It builds Shipping with `-distribution`, so the bundle is not debuggable.
   - It outputs `Android/<version>/ODYSSEY-Production-<version>-unsigned.aab`, read-only, with its SHA-256.
   - It needs no password. While it runs, it links the keystore at `Build/Android/odyssey-upload.jks` and removes the link when it exits.
   - **Not yet run:** this path is untested. It needs at least 10 GB free; 9.5 GB is free now.
3. **Sign a copy (you, in Terminal):**
   ```bash
   sign_upload.sh <version>
   ```
   - jarsigner asks for the keystore password.
   - The script copies the bundle to `...-upload.aab`, signs it and verifies it.
   - It refuses the result unless the signer certificate's SHA-256 matches the upload key below.
   - Then it writes the SHA-256 and makes the file read-only.
4. **Upload** `...-upload.aab` to the Play internal testing track.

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

## Fingerprints (public values)
These are the values you supplied. Without the password they can't be read back from the keystore. `sign_upload.sh` checks the SHA-256 against every bundle it signs.
| Key | SHA-1 | SHA-256 |
|---|---|---|
| Upload (`odyssey-upload`) | `05:AF:45:08:7B:17:A0:7D:96:74:02:73:B2:36:95:23:67:44:1A:77` | `CF:4B:9F:04:5C:E8:4C:42:D3:B3:98:83:60:A5:CA:FB:09:9A:9F:60:69:54:C7:BD:C7:20:76:9A:10:BD:6E:14` |
| App signing (Play) | _pending (after Play Console setup)_ | _pending_ |
