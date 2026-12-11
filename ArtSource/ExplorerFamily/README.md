# ODYSSEY Explorer G1–G4

The four ships fly in the Earth Command map. The default is the original Explorer. In the Unreal console, enter the following command to board G4. Change the final digit to select another generation.

~~~text
open /Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice?ExplorerGeneration=4
~~~

The map option takes precedence over the command-line option `-ExplorerGeneration=4` and the `ExplorerGeneration` gameplay setting. A placed Explorer actor exposes Generation in its Details panel. [Four-view comparison](Comparison/Explorer_Family.jpg) · [Pilot-eye comparison](Comparison/Pilot.jpg)

## Editable models

| Generation | Master | Airframe and flight deck |
| --- | --- | --- |
| G1 · 12.28 m | [Blender master](G1/ODYSSEY_Explorer_G1_Master.blend) | First operational model, with segmented outer panels, exposed landing links and separate switch banks. The named G1 master is byte-identical to the shipped Explorer. Its exports, 188 FBXs and original native import record are in [Explorer](../Explorer/). |
| G2 · 12.58 m | [Blender master](G2/ODYSSEY_Explorer_G2_Master.blend) | Formed outer panels wrap the pressure liner. Replaceable side heat exchangers sit below a taller canopy. A shorter instrument beam, larger glass faces and accessible systems cassettes clear the suited pilot’s sight and reach. |
| G3 · 13.08 m | [Blender master](G3/ODYSSEY_Explorer_G3_Master.blend) | Three keel bays carry the engines. Longitudinal heat exchangers follow the lower shell and load-bearing members continue into the leg trunnions. The cockpit gains a common instrument brow and seven low-profile keys. Power, ignition and emergency cutoff retain mechanical controls. |
| G4 · 13.76 m | [Blender master](G4/ODYSSEY_Explorer_G4_Master.blend) | A wider shoulder carries the wraparound glazing. Paired upper and lower RCS banks are staggered around the heat loop. Scalloped gimbal shields stay open around the engine bells. Fixed upper gear fairings meet separate moving blades at the trunnions. The cockpit has a swept instrument carrier, removable display cartridges and a guarded cutoff. Continuous light guides lead from the airlock to the flight deck. |

The G1 freeze lists the SHA-256 hashes of the original master, exports, interchange and native assets. G2 and G3 each passed the geometry and Unreal gameplay checks before modeling began on the next generation. Pilot-eye review of G4 exposed a dashboard rail in front of the flight screen. The final carrier sits behind the three displays. All 27 instrument sight probes pass from the fixed eye in each master. [G1 asset freeze](G1/Checks/Baseline.json) · [Final G4 optical measurements](G4/Checks/MasterProfile.json)

## Boarding, controls and integration

From the Earth Command pad, board the lift, ride to the outer hatch and enter the airlock. Close the outer hatch, open the inner pressure door and follow the systems gallery to the pilot seat. Sit down, switch on power, select the flight mode and ignite. The existing input router handles rotational and translational controls, throttle, gyro and touch. After touchdown, stand beside the seat and return through the airlock to the lift. The seated camera allows free look. The camera control switches between cockpit and external views.

The 6.40 m pressure deck, 1.40 m outer opening, 1.36 m inner opening and 2.075 m minimum door height are shared interfaces. The walk check uses a 1.80 m character with a 0.34 m capsule radius. The pilot’s eye is 1.25 m above the deck. Power and life-support modules stay beside the passage. The crew, equipment, displays and transparent window panels occupy the same physical shell seen from outside. Orion’s display grouping and controller reach informed the original crew station. [Human-scale and clearance record](G4/Checks/Geometry.json) · [NASA Orion crew systems](https://www.nasa.gov/reference/crew-systems/)

Each asset set contains 47 named rigid meshes, four authored LODs, 11 gameplay sockets, separate moving parts and convex collision. G1 lives at `/Game/Vehicles/Explorer`. G2–G4 live at `/Game/Vehicles/ExplorerFamily/G2`, `G3` and `G4`. The Earth Command spawner selects one set on the shared Explorer actor. The flight solver, possession manager, camera manager, HUD, landing program and interaction flow serve all four. [Selection and handling](../../Source/OdysseyGameplay/Private/OdysseyExplorer.cpp) · [Native import audit](G4/Checks/Unreal_Import.json)

| In-game setting or measured landing result | G1 | G2 | G3 | G4 |
| --- | ---: | ---: | ---: | ---: |
| Angular response setting | 2.50 | 2.72 | 2.95 | 3.22 |
| RCS force setting, kN | 45.0 | 46.2 | 47.5 | 48.9 |
| Terminal horizontal position gain | 0.15 | 0.16 | 0.18 | 0.20 |
| Target final sink speed, m/s | 1.00 | 0.98 | 0.94 | 0.91 |
| Distance from pad centre after the same drifting approach, m | 3.3 | 2.8 | 2.0 | 1.4 |

## Geometry and Android

| Generation | Blender LOD0 | LOD1 | LOD2 | LOD3 | Android cook¹ | Clear window rays² |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| G1 | 55,477 | 42,109 | 21,865 | 15,424 | 5.51 MiB | 507 |
| G2 | 57,811 | 45,419 | 23,406 | 15,408 | 6.11 MiB | 538 |
| G3 | 59,783 | 48,191 | 24,575 | 16,804 | 6.36 MiB | 587 |
| G4 | 66,211 | 53,747 | 22,107 | 15,846 | 6.51 MiB | 644 |

¹ Sum of loose cooked files belonging to that generation’s 65 asset packages on Android ASTC. All four cooks finished with zero errors and zero warnings. Each package name was checked against both the reference list and cooked asset registry. Shared map and engine dependencies are counted separately by Unreal. All Android minimum LODs are set to 2. LOD2 and LOD3 have 47 mesh sections in total, with an opaque finish atlas and a transparent glazing material. G4 removes the enclosed undersides of bonded panels, sections of internal tankage and sub-pixel nozzle rings at the mobile LODs. Unreal reports 22,104 triangles at G4 LOD2 after import. [G4 Android cook](G4/Checks/Android_Cook.json) · [G4 GLB measurements](G4/Checks/Exchange.json)

² Number of directions from the pilot’s eye that exit only through real window geometry. All generations used the same 1,281 directions, sampled every 3° across ±90° yaw and ±30° elevation. The forward unobstructed elevation samples run from −6° to +3° in G1, +21° in G2 and +24° in G3 and G4. The additional G4 coverage is off-axis. [G1 optical measurements](G1/Checks/MasterProfile.json) · [G4 optical measurements](G4/Checks/MasterProfile.json)

## Test evidence

Unreal Engine 5.8.4 completed the 37-step, on-foot-to-flight-and-back test for each generation. The same character crossed both door seals, possessed the correct vehicle, operated the modeled controls, flew manually, landed and walked back onto the pad. The three assisted landing starts also reached safe touchdown for every generation. The tests used the real game map with NullRHI. The local backend readiness probe reported connection warnings during the offline run. Both gameplay tests recorded zero errors. [G4 traversal](G4/Checks/ExplorerTraversal.json) · [G4 assisted landings](G4/Checks/LanderLanding.json)

The Apple M3 asset benchmark measures GPU time for the spacecraft alone at 854 × 480, using the shipped LOD2 and LOD3 GLBs, their three atlas textures and separate transparent window draw. It checks the exterior and the seated view, reads back pixel coverage and records p50 and p95 GPU times. Each view has 256 timed draws of the complete model across four rounds with rotating generation order. A separate offscreen Unreal run of the full Earth Command map stayed around one frame per second during warm-up and was stopped before traversal. Full-map rendered frame time, sustained phone FPS, thermal behaviour and on-device touch/gyro ergonomics remain unmeasured. [G1 GPU profile](G1/Checks/MacMetalAsset.json) · [G2](G2/Checks/MacMetalAsset.json) · [G3](G3/Checks/MacMetalAsset.json) · [G4](G4/Checks/MacMetalAsset.json)

## Rebuild or verify

Run from the root containing `Odyssey.uproject`. Point `BLENDER` at Blender 4.5.3 and `ENGINE` at the Mac Unreal 5.8.4 Engine directory. The bundled mannequin makes the generation build reproducible from this checkout. Change the generation argument to build G2, G3 or G4.

~~~sh
FAMILY=ArtSource/ExplorerFamily
python3 "$FAMILY/Source/verify_family.py"
python3 "$FAMILY/Source/run_generation.py" 4 --blender "$BLENDER" --mannequin "$FAMILY/SourceData/CesiumMan.glb"
python3 "$FAMILY/Source/verify_unreal.py" 4 import --engine "$ENGINE"
python3 "$FAMILY/Source/verify_unreal.py" 4 game --engine "$ENGINE" --reports Saved/ExplorerRetest/G4
python3 "$FAMILY/Source/verify_unreal.py" 4 android --engine "$ENGINE" --reports Saved/ExplorerRetest/G4
python3 "$FAMILY/Source/comparison_boards.py"
~~~

The Blender builder recreates the selected master's sources and exports in its generation folder. The import writes native assets. The `--reports` examples put fresh play and cook results under `Saved`. The assembly manifest lists per-part pivots, motion axes and socket coordinates. For the host GPU benchmark compile the supplied Swift source with Xcode's `swiftc -O` and pass the family directory as its only argument. [Assembly manifest](G4/Exports/Explorer_Assembly.json) · [Mannequin credit](SourceData/ATTRIBUTION.md)
