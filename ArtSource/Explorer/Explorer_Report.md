# ODYSSEY Explorer

Explorer is the reusable crew spacecraft at the Earth Command launch pad in the authoritative ODYSSEY-GAME checkout. The automated game test completed the route from the pad to the pilot seat, flew the ship, landed and returned the same character to the pad. Android hardware acceptance remains open.

## MODELED

The editable asset is [ODYSSEY_Explorer_Master.blend](ODYSSEY_Explorer_Master.blend). The ship is 12.28 m tall with its legs deployed. A powered boarding lift connects the pad to the single 6.40 m crew deck. The outer hatch opens into the airlock, two pressure-door leaves open onto the systems gallery, and the gallery leads directly to the flight deck. Locating these spaces on one deck lets the existing game character walk the entire route. The tanks, engine frame and landing bearings occupy the volume below it.

| Blender source inspected | Source triangles | Contribution to Explorer |
| --- | ---: | --- |
| First Odyssey Spacecraft | 571,008 | Tapered reusable silhouette, lower service zones, landing-leg and engine arrangement |
| Odyssey Airlock Corridor | 362,612 | Framed entry passage, pressure-door language and arrangement of crew equipment |
| Stellar Command Bridge | 790,640 | Two-seat cockpit, instrument grouping and forward glazing |

Each source GLB contained one opaque mesh with one material and three 2048 × 2048 images. Inspection after welding the analysis copies found closed surfaces. The hatch, windows, moving controls and traversable passage required new topology. The new vehicle uses zero source triangles or source textures. The pressure shell, both doorways and their connecting frames, cabin, equipment lockers, two seats, restraints, flight desk, controls, lift, landing gear, three engine bells, RCS manifolds, windows and lights were all built in Blender. The originals are identified by SHA-256 in the [source audit](Checks/Source_Audit.json).

The Blender scene includes a 1.80 m human reference in its own collection. It is a rescaled, bind-pose copy of *Cesium Man*, © 2017 Cesium, with an inspection material. It is excluded from the game exports. Orion informed the grouping of three displays, hand-controller placement, restraint layout and reach. [Cesium Man source](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/CesiumMan) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) · [NASA Orion crew systems](https://www.nasa.gov/reference/crew-systems/)

| Human-scale check | Measured result |
| --- | --- |
| Game capsule | 1.80 m high, 0.68 m diameter |
| Clear door widths | Outer 1.40 m, inner 1.36 m |
| Minimum clear door height | 2.075 m |
| Seat pan | 0.495 m wide, 0.558 m above the deck |
| Pilot eye | 1.25 m above the crew deck |
| Shoulder to rotation grip / throttle | 0.422 m / 0.288 m |
| Seated visibility | Clear rays through glass at 0°, 28° left, 30° right and 5° down |

The capsule clearance check sampled the open path every 4 cm. The thresholds, forward shell and glazing use the same coordinates as the cabin. Cockpit sight lines, passage coordinates and reach measurements are recorded in the [geometry checks](Checks/Geometry.json).

## OPTIMIZED

| Detail level | Exported and imported triangles | Material sections | Distinct finishes / shaders at this level |
| --- | ---: | ---: | ---: |
| LOD0, desktop close-up | 55,477 | 150 | 15 |
| LOD1, gameplay | 42,109 | 150 | 15 |
| LOD2, Android minimum | 21,865 | 47 | 2 |
| LOD3, distant | 15,424 | 47 | 2 |

All four levels retain 47 separate rigid meshes. The mobile levels share an opaque material and glass. Three 64 × 4 lookup textures supply color, roughness, metallic response and emission. Glass stays transparent. The section counts describe the whole visible mesh set. Actual per-frame draw calls depend on culling and render passes. All exchange files passed independent checks for indices, finite coordinates, normal lengths and triangles below 10⁻¹² m². [Exchange-file audit](Checks/Exchange.json)

## IMPORTED

Earth Command spawns the Explorer subclass of the existing flight-dynamics rocket. The project contains 47 native static meshes, 14 finish instances, one mobile material and three mobile textures under `/Game/Vehicles/Explorer`. The vehicle also references the project's existing hard-surface parent and translucent glass. Every imported part has all four LODs. Blender and Unreal bounds agree to the 0.001 cm precision recorded in the import audit. Unreal contains 207 authored convex hulls, plus 11 named sockets on the pressure vessel. The socket positions and moving-part pivots are defined by the [assembly manifest](Exports/Explorer_Assembly.json). [Unreal import audit](Checks/Unreal_Import.json)

The FBX files used by Unreal are in `Interchange/LOD0` through `Interchange/LOD3`, with each part in its own file. The four portable GLBs in `Exports` preserve the component hierarchy. The Blender sources, exporter, layout generator and geometry checker are in `Source`. The Unreal import entry point is `Tools/Editor/import_explorer.py` in the project.

## GAMEPLAY VERIFIED

| Test on the Earth Command map | Result |
| --- | --- |
| Boarding and egress | The character walked from the pad, rode the lift, used the outer hatch and inner door, crossed the systems gallery and reached the seat. After landing, the same character stood inside the cockpit, walked back through both doors, lowered the lift and stepped onto the pad. |
| Cockpit flight | Seat possession selected the authored eye point. The player input router operated the physical power, mode and ignition controls by gaze. The test applied manual throttle and yaw input, climbed at least 24 m, switched to the external camera, returned to the cockpit and engaged landing assist. |
| Guided landing regression | Three separate approaches landed safely at 1.07 m/s. Horizontal errors from the pad target were 0.0 m, 3.3 m and 0.0 m. |

Automation ran in the actual game world with its character capsule, character movement, interaction scan, possession manager and vehicle dynamics. The test positions its initial fixture beside the pad. All subsequent movement through the ship uses the normal game systems. The renderer for the passing automation was NullRHI. The warnings in both reports were failed local backend readiness polls during the offline run. Both tests recorded zero errors. [Traversal results](Checks/ExplorerTraversal.json) · [Landing results](Checks/LanderLanding.json)

On foot, use **E** to operate the focused panel and **F** at the pilot station to sit. When seated, hold the right mouse button to look at a switch and left-click to operate it. **C** cycles cameras. The boarding lift must be docked and both doors latched before ignition. After landing and engine shutdown, **F** returns the character to the cabin. The touch layout includes a **USE** button and a free-look drag area, and a gamepad uses left-stick click for free look and the lower face button to select a cockpit control.

## DEVICE VERIFIED / NOT VERIFIED

The isolated Android ASTC cook completed with **zero errors and zero warnings** using NDK r27c. The cooked asset registry and reference list include **all 65 Explorer packages**. Including dependencies, the cooker produced 330 packages and skipped seven by platform. All 47 meshes have an Android minimum of LOD2. [Android cook verification](Checks/Android_Cook.json)

**Device verification is open.** ADB reported no connected phone. No on-device frame-time, peak memory, thermal or touch-playthrough measurements are available. The rendered Metal gameplay capture also stopped under memory pressure. The six delivered images are Blender renders, and the Unreal automation reports record the in-game behavior.

## NEEDS ART POLISH

Six Blender views show the modeled asset. The overhead section cuts the presentation copy to expose the real arrangement of the rooms. The panel-edge wear, heat staining and close-up cockpit surface response still need art review against the supplied references. The cockpit instrumentation and markings also need a readability check on a physical phone.

[Exterior](Evidence/Exterior.jpg) · [Boarding](Evidence/Boarding.jpg) · [Airlock](Evidence/Airlock.jpg) · [Cockpit](Evidence/Bridge.jpg) · [Pilot eye](Evidence/Pilot.jpg) · [Cabin section](Evidence/CabinSection.jpg)

## Delivery

The local handoff is on `feature/google-play-production` in `النسخة الحالية/مصادر العمل المحلية/ODYSSEY-GAME`. The Explorer change starts from `51a5afa`. Its own revision can be retrieved with `git log -1 -- ArtSource/Explorer/Explorer_Report.md`. The handoff is local and has not been pushed. The Judge/release worktree was outside the scope of this change.
