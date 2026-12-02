# Play Asset Delivery: ODYSSEY production plan

**Status: prepared, not enabled.** The first production AAB (1.0.0-dev) downloads about 188 MB on an ARM64 phone, under Play's 200 MB limit for the base module plus install-time content. Character and mission content will push it over, so this is the delivery design to switch on before that content lands.

**No legacy OBB:** with the UE 5.8 GooglePAD plugin, the main game data ships *inside the AAB* as an install-time asset pack (`obbassets`). It's never a separate OBB download.

## Split
| Pack | Delivery | Content | Why |
|---|---|---|---|
| Base module | install-time | Engine, game code, startup, logo, Welcome/login, settings, account UI, the touch controls | Always present |
| `obbassets`: chunk 0 | install-time | Main menu, Solar Transit with Earth, Moon and Mars, the core character, shared materials | The first playable experience never waits for a download |
| `earthcommand`: chunk 1 | **fast-follow** | Earth Command station map and its unique assets | Downloads automatically right after install, usually before the player gets there |
| `mission_*`: chunk 2+ | **on-demand** | Future mission packs and environments | Fetched when the player picks that mission |

Shared assets go to the lowest chunk that uses them, so a later pack never depends on a missing earlier one.

## Engine configuration (switch on together)
1. **`Config/Android/AndroidEngine.ini`:**
   ```ini
   [/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]
   bPackageDataInsideApk=False        ; data goes to the install-time asset pack, not into the APK
   [/Script/GooglePADEditor.GooglePADRuntimeSettings]
   bEnablePlugin=True
   ```
   Also add `{ "Name": "GooglePAD", "Enabled": true, "PlatformAllowList": [ "Android" ] }` to `Odyssey.uproject`.
2. **`Config/DefaultGame.ini` (chunking):**
   ```ini
   [/Script/UnrealEd.ProjectPackagingSettings]
   bGenerateChunks=True
   [/Script/Engine.AssetManagerSettings]
   +PrimaryAssetRules=(PrimaryAssetId="Map:/Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice",Rules=(Priority=10,ChunkId=1,bApplyRecursively=True))
   ```
3. **Packaging step:** after `-package`, copy `pakchunk1-Android_ASTC.{pak,utoc,ucas}` into `Intermediate/Android/gradle/assetpacks/fast-follow/earthcommand/src/main/assets/`, next to a `build.gradle` containing `deliveryType = "fast-follow"`. The GooglePAD `settings.gradle` additions then include it in the bundle. On-demand packs work the same way under `assetpacks/on-demand/`.

## Runtime (before opening Earth Command)
1. `UGooglePADFunctionLibrary::GetAssetPackLocation("earthcommand")`. If it's available, mount the pak (`FCoreDelegates::MountPak`) and open the map.
2. If it isn't available yet:
   - Show the ODYSSEY download state: "Preparing Earth Command… 42%", with a Cancel button and "Continue in orbit".
   - Call `RequestDownload`, poll `GetDownloadState` and `GetDownloadProgress`, then mount and open.
   - If the download needs cellular confirmation, show `ShowCellularDataConfirmation`.
3. The player never arrives at a level with missing assets. While a pack is missing, the station entry stays on the download state.

## Validation before enabling
- `bundletool build-apks --local-testing` then `install-apks` to simulate fast-follow delivery on a phone.
- Play Console internal testing track for real delivery.
- Check the per-device download size with `bundletool get-size total` after every content milestone.
