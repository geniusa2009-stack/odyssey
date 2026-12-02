# Play Console Data safety: ODYSSEY (com.odyssey.space)

These answers match the code on `feature/google-play-production`. Re-check them whenever a feature or SDK is added.

## Overview questions
| Question | Answer |
|---|---|
| Does the app collect or share any of the required user data types? | **Yes** (collects; does not share) |
| Is all collected data encrypted in transit? | **Yes** (HTTPS/TLS only) |
| Do you provide a way for users to request that their data is deleted? | **Yes**: in the app (Settings → Account → Delete Account) and on the web at `https://odyssey-identity.onrender.com/account/delete` |
| Account creation | **Username/e-mail and password** (Google Sign-In may be added later; update this answer then) |
| Delete-account URL | `https://odyssey-identity.onrender.com/account/delete` |
| Privacy policy URL | `https://odyssey-identity.onrender.com/privacy` |

## Data types collected
None of these are shared, and none are processed ephemerally.

| Play category | Data type | Required or optional | Purposes |
|---|---|---|---|
| Personal info | **Email address** | Required for an account; guests have none | Account management, App functionality |
| Personal info | **Name**: the display name/callsign, which may be a real name | Required for an account | Account management, App functionality |
| App activity | **Other user-generated content**: character configuration and cloud saves | Optional | App functionality |
| App activity | **Other actions**: game progress, missions, discoveries, unlocks | Optional | App functionality |
| App info and performance | **Other app performance data**: none collected by the app; see the note on server logs below | — | — |

**Not collected:**
- location (precise or approximate);
- contacts, messages, photos/videos, audio, files;
- calendar, health or fitness, financial info;
- web browsing, installed apps;
- device or other IDs (no advertising ID, Android ID or hardware IDs);
- crash logs and diagnostics. The game sends none; review this if a crash reporter is added later.

**Note on server request logs:** the hosting provider (Render) records request metadata, including the IP address and User-Agent, to operate and secure the service. It isn't used to derive location, isn't used for analytics or advertising, and is kept only for the provider's log retention.

**Note on session records:** the stored User-Agent string is used only to manage sign-in sessions. It isn't a device identifier.

## Permissions (Android manifest)
Only what the engine needs to run the game and reach the account service:

| Permission | Why |
|---|---|
| `INTERNET` | Account service |
| `ACCESS_NETWORK_STATE` | Detect offline mode |
| `WAKE_LOCK` | Engine default |
| `VIBRATE` | Haptics; keep only if the haptics setting ships |

No location, camera, microphone, contacts or storage permissions. Verify the final list with `aapt2 dump permissions` on the release build before submitting.

## Target audience and content
- No advertising. No in-app purchases.
- No user-to-user communication (no chat, no messaging, no public profiles).
- If the target audience includes children under 13, review the Families policy before selecting it. The current design (no ads, no social features, no third-party SDKs) is compatible with it, but the account flow would need age-appropriate handling.
