# ODYSSEY player character pipeline

**Status:** the code side is in place and tested. The character asset is still pending: no VRoid `.vrm` has been supplied, so the game shows the placeholder astronaut.

## What's in code now
| Piece | Where | Role |
|---|---|---|
| `FOdysseyAvatarSpec` | `Source/OdysseyAccount/Public/OdysseyAvatarTypes.h` | The 12 Character Creator choices, key-for-key the identity service's `avatarSchema`. Values follow the server's id rule; colours are `#rrggbb`. |
| `UOdysseyCharacterSettings` | `Source/OdysseyPlayer/Public/OdysseyCharacterSettings.h` | Project Settings → Game → ODYSSEY Character: `PlayerMesh`, `PlayerAnimClass` (soft references), mesh offset, slot → colour map, colour parameter name, placeholder switch. |
| `UOdysseyAvatarComponent` | `Source/OdysseyPlayer/Public/OdysseyAvatarComponent.h` | Lives on `AOdysseyPlayerCharacter`. See the steps below. |
| `Odyssey.Character.AvatarSpec` | `Source/OdysseyPlayer/Private/Tests/OdysseyAvatarTest.cpp` | Checks schema parity, rejection of invalid values, safe colour parsing, the LOD policy, and that the placeholder assets resolve. |

How `UOdysseyAvatarComponent` works:
1. **Resolves the choices.** It uses the cloud profile when signed in, otherwise the active local save. Guests keep their look locally.
2. **Loads the body asynchronously.** It async-loads `PlayerMesh` through `FStreamableManager`, so the body can sit in a later Play Asset Delivery pack.
3. **Shows a placeholder while it waits.** Until the body arrives (or if it isn't configured), it shows an engine-shape astronaut tinted with the player's suit colours.
4. **Applies colours.** It tints the mesh's material slots through the colour parameter.
5. **Sets a LOD floor from the graphics preset.** It re-applies this when settings change:
   - Low: LOD2
   - Balanced: LOD1
   - High / Ultra: LOD0
   - Auto: LOD1 on phones, LOD0 on desktop

## Importing the VRoid character (once the `.vrm` arrives)
1. **Licence check.** Confirm the VRoid model's terms allow commercial use and modification by the ODYSSEY team, and record them in `Content/Characters/Player/LICENSE.md`.
2. **Convert outside Unreal (Blender 4.x + the "VRM Add-on for Blender").**
   - Import the `.vrm`. Apply the T-pose and keep the humanoid bone names.
   - Merge meshes by material role and name the slots `Suit`, `SuitAccent`, `Skin`, `Hair`, `Eyes` (plus `Visor` and others as needed). These names are what `SlotColorKeys` maps.
   - Make LODs. Budgets for one on-screen hero character on mobile:

     | LOD | Triangles | Use |
     |---|---|---|
     | LOD0 | ≤ 30k | High/Ultra, close-ups |
     | LOD1 | ≤ 15k | Phone default |
     | LOD2 | ≤ 6k | Low preset, distance |

   - Textures: 2048² authoring maximum. The Android cook caps them at 1024² through the `Textures` group. Keep to 3–4 material slots on mobile.
   - Export FBX: scale 1.0 at 100 cm per metre, forward −Y / up Z, with armature and skin weights.
3. **Import into UE 5.8.** Use Interchange or FBX into `/Game/Characters/Player/`:
   - `SK_OdysseyPlayer`
   - `SKEL_OdysseyPlayer`
   - `PA_OdysseyPlayer` (physics asset)
4. **Retarget.** Create an IK Rig for the new skeleton and an IK Retargeter from the UE5 Manny skeleton. Retarget the locomotion and interaction set (walk, run, stop, turn, panel interaction) into `ABP_OdysseyPlayer`, which reads `Speed` and `bInInteractionStance`.
5. **Materials.**
   - Build one master material, `M_OdysseyCharacter`: toon-ish lit, with a `Tint` vector parameter multiplied into base colour. This replaces VRM's MToon, which has no mobile-friendly UE equivalent.
   - Give each slot an instance of it.
   - Hair and eye alpha: use masked, not translucent, on mobile.
6. **Wire up.** In Project Settings → ODYSSEY Character, set `PlayerMesh = SK_OdysseyPlayer` and `PlayerAnimClass = ABP_OdysseyPlayer_C`. No code changes are needed. The placeholder disappears as soon as the mesh loads.
7. **Delivery.** Put `/Game/Characters/Player` in chunk 0 (install-time `obbassets`, see `PLAY_ASSET_DELIVERY.md`). The player must never wait for their own body.
8. **Verify.**
   - Run `Odyssey.Character` headless.
   - Build a dev AAB and check `bundletool get-size total` (base plus install-time must stay under 200 MB per device).
   - On a real phone, check the Low / Balanced / High presets.

## Character Creator (next)
The data model, storage and sync already exist:
- `FOdysseySaveData::Avatar` locally, and the profile `avatar` on the server.
- `UOdysseySaveSubsystem::SetAvatar` to write it.
- `UOdysseyAvatarComponent::Refresh` to show it.

What remains is the creator screen itself: preset pickers and colour swatches limited to the palette ids the server accepts. Write the choices through `SetAvatar`; signed in, they also go to the profile via `UpdateProfile({avatar})`.
