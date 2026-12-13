# ODYSSEY playable crew

Use `UOdysseyAvatarComponent::SelectCrew(1…6)` from the player or set the saved avatar’s `facePreset` to `ODYSSEY_CREW_01` through `ODYSSEY_CREW_06`. Selection streams asynchronously. `GetCrewNumber()` identifies the active fit once `HasCrewBody()` is true. Existing `face_01` through `face_06` values also work.

| ID | Role | Hair | Flight LOD2 triangles |
| --- | --- | --- | ---: |
| 01 | Commander | short02 | 5,383 |
| 02 | Flight engineer | short04 | 4,983 |
| 03 | Planetary scientist | bob02 | 5,180 |
| 04 | Systems engineer | afro01 | 5,409 |
| 05 | Medical and life support | short03 | 5,242 |
| 06 | Mission specialist | short04 | 5,097 |

All six use `Master01` for the flight skeleton, animation blueprint, uniforms and helmet. Use `Wear` on the same avatar after selection. Per-person materials and geometry live under `Crew`. The flight deck and boarding route are unchanged.

[Art source](../../ArtSource/Characters/Crew/Source) · [Checks](../../ArtSource/Characters/Crew/Checks/Crew.json) · [Visual evidence](../../ArtSource/Characters/Crew/Evidence)

The evidence uses Blender Cycles. The pilot render applies the transforms captured in Unreal during the Crew 06 regression. The offline Mac tests used NullRHI. Physical Android performance remains unverified.

The derivatives use the same CC0 MakeHuman sources as the master. Additional fitting targets come from [MPFB2](https://github.com/makehumancommunity/mpfb2/tree/3dd4b202ab5c2f1ac47e391d89302e0258ca3803/src/mpfb/data) and the hair cards come from the [system assets pack](https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip). Original credits are retained in the source files.
