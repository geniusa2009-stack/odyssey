# ODYSSEY privacy policy

*Effective: [DATE OF FIRST PUBLICATION]. Publisher: [PUBLISHER / DEVELOPER NAME]. Contact: [SUPPORT E-MAIL]*

ODYSSEY is a space-exploration game. This policy explains what the game and its account service collect, why, where the data is stored, and how to delete it. The hosted version of this text is at `https://odyssey-identity.onrender.com/privacy`.

## Playing as a guest
You can play without an account. Guest progress, settings and character choices are stored **only on your device** and are never sent to us. Uninstalling the game removes them.

## Data we collect with an account
| Data | Why | Required? |
|---|---|---|
| E-mail address | Signing in, telling accounts apart, deleting your account on the web | Required for an account |
| Display name (callsign) | Shown to you in the game | Required for an account. It can be any name; it doesn't have to be your real name. |
| Password | Signing in. We store only a one-way bcrypt hash, never the password itself. | Required for an account |
| Character and customization choices | Rebuilding your character on any device | Optional |
| Game settings | Restoring your settings on another device | Optional |
| Game progress: progression, mission progress, discoveries, unlocks | Restoring your progress | Optional |
| Cloud saves (up to 3), each with its save time, game version and a device label such as "Android" | Restoring your game on another device | Optional |
| Session records: a hashed sign-in token and your device's browser/app identification string (User-Agent), for each signed-in device | Keeping you signed in and detecting stolen sessions | Required while signed in |

**Technical logs:** our hosting provider records requests to the service, including your IP address, the User-Agent, the time, and the address requested (passwords, tokens and e-mail addresses are masked). These logs are used only to run and protect the service, and are kept only for the provider's log-retention period.

**What we don't collect:** precise or approximate location, contacts, photos, files, microphone, camera, advertising IDs, device hardware IDs, payment information, or browsing history.

**What the game doesn't contain:**
- advertising SDKs;
- third-party analytics or tracking SDKs;
- chat, friend lists or public profiles;
- in-app purchases.

## How the data is used
Your data is used only to provide the game: your account, sign-in, your character, settings, progress and saves, and to keep the service secure. It isn't sold, used for advertising, or used to build profiles.

## Where it's stored and who processes it
| Data | Stored with |
|---|---|
| Account data | MongoDB Atlas (database hosting) |
| The account service and its logs | Render (application hosting) |

Both act only as our service providers, and data is encrypted in transit (HTTPS/TLS). We don't share your data with anyone else, except where the law requires it.

## Retention
| Data | Kept until |
|---|---|
| Account data, character, settings, progress and saves | You delete your account |
| Each session record | It expires (30 days after last use) or you sign out |
| Technical logs | The hosting provider's log-retention period ends |

## Deleting your account
You can delete your account in two ways:
- **In the game:** Settings → Account → Delete Account.
- **Without the game:** at **https://odyssey-identity.onrender.com/account/delete**.

Deletion is permanent and immediate. It removes:
- your account (e-mail, display name, password hash);
- your character, settings, progress, discoveries and unlocks;
- every cloud save;
- all sessions on every device.

Nothing is kept after deletion. Saves stored only on your device are removed by uninstalling the game.

## Children and students
ODYSSEY may be played by students. It has no chat, no messaging between players, no public profiles and no advertising. If you believe a child has created an account without appropriate consent, contact us and we'll delete it.

## Security
Measures we take:
- passwords are stored as bcrypt hashes;
- access tokens are short-lived;
- sign-in tokens are rotated, and theft is detected;
- requests are rate-limited;
- data travels over HTTPS only.

## Changes
We'll update this page and its effective date if the policy changes. Material changes will be shown in the game.

## Contact
[SUPPORT E-MAIL]
