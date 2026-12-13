# ODYSSEY NOMAD G2

G2 is the default rover at the NOMAD gate in `L_EarthCommand_Slice`. Use `-NomadGeneration=1` or the travel option `?NomadGeneration=1` to run the preserved G1 configuration. The command line takes priority. Both configurations use the existing `AOdysseyNomad` class, one spawn point and the shared rover controls.

[Matched views](Evidence/Comparison.html) · [Front](Evidence/Front.png) · [Rear](Evidence/Rear.png) · [Side](Evidence/Side.png) · [Cockpit](Evidence/Cockpit.png) · [Interior](Evidence/Interior.png)

## Operating the rover

1. At the port door, aim at the panel ahead of the steps and press **E** while standing clear. Walk up the four treads to the aisle.
2. Press **F** in the aisle for the left driver seat. To use the right mission seat instead, look at its backrest and press **E**. The occupied view follows the selected seat. The mission seat permits observation and lighting while parked. **F** returns the operator to the aisle after parking. One player occupies a seat at a time.
3. From the driver seat, use **I** for power and **P** for the parking brake. Drive with **W/S**, steer with **A/D** and brake with **Space**. Use **R** at rest for reverse. **V** selects crawl, **T** selects crab at low speed and **B** requests the existing return route. Turn on terrain lights with **L** and hazards with **H**. **C** cycles the six camera profiles. The driver can look at each physical switch and press **E**.
4. Park, stand and use the inside panel to reopen the door. At the rear press **E** to extend the survey pallet, then again to control the drone. Return it to the pad and press **F** to release remote control. Press **E** to stow. The rail socket accepts `SetMissionPayload` while parked. Passing null restores the science module.

## Asset lineage and maintenance

The G1 source commit is `6f8c473e16b996302b0c803640f65b861e0c2a5e`. Its [permanent integration](../Checks/Integration.json) is locked at `e2defc2c1d825498f2f8febfb4df5a8745d4b84f`. Keep [the parent](../README.md) and Explorer assets installed. The G2 Blender file is self-contained. Runtime assembly shares legacy packages.

- Eleven G2 modules hold the new shell, sealed bow, skids, wheels, links, struts, door, cockpit, work area, dock and rear cover. Seven G1 meshes supply the door glass, four treads, pallet with two slide instances and science module. Six Explorer meshes supply seats, controls and three display instances. The assembled rover has 36 components.
- The common 4.20 m wheelbase, 3.46 m track, 0.79 m hub datum and deck collision remain unchanged. The inner tyre shoulder, sill returns and drawer depth provide steering clearance. The mesh is rigid. The shared suspension solver controls travel and roll. Grip targets, access sequencing, seat transitions and mission interlocks use existing gameplay systems.
- Blender uses metres and +Y forward. Unreal uses centimetres and +X forward. The active controls and live telemetry use the existing input and HUD systems. The route and elevation illustrations on the instrument faces are fixed graphics. The roof optics and charging contacts are modeled details.
- The four G2 material instances inherit the existing ODYSSEY finish library. LOD2 and LOD3 use the shared opaque atlas plus separate glass. Keep the movable modules separate.

| Unreal assembly | Triangles | Sections |
|---|---:|---:|
| LOD0 | 119,956 | 151 |
| LOD1 | 84,831 | 78 |
| LOD2 · Android minimum | 24,813 | 36 |
| LOD3 | 15,946 | 36 |

## Reproduction

The checked-in master is [ODYSSEY_Nomad_G2_Master.blend](ODYSSEY_Nomad_G2_Master.blend). Work from this directory with Git LFS files available.

- Run Blender 4.5 in background mode with `--python Source/check.py` to inspect the saved geometry. Use `--python Source/review.py` for the five Cycles views. Comparison uses the original G1 camera transforms and lenses.
- When intentionally regenerating G2, run Blender with `--python Source/build.py`. It checks and opens the locked G1 file, preserves the common meshes, saves a separate G2 master, writes 44 FBX files and updates `Source/OdysseyGameplay/Private/NomadG2Layout.inl` in the project. It replaces generated G2 outputs, including direct edits to that master. Keep authored changes in `Source/evolve.py` or back them up first.
- Run `Source/import_g2.py` via the Unreal Python plugin with OdysseyGameplay loaded. Use `NOMAD_REIMPORT=Wheel,Coachwork,Lab` for those changed parts or a comma-separated list of the modules being updated. Use `NOMAD_RELINK=1` to refresh other source references. Check [Unreal inventory](Checks/Unreal.json) against [Blender assembly](Checks/Assembly.json).
- For the game fixture run `Odyssey.Nomad.G2` on `/Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice?ExplorerGeneration=1` with `-game -nullrhi -benchmark -fps=60 -NomadGeneration=2 -NomadOutput=<output> -ReportExportPath=<report> -ExecCmds="Automation RunTests Odyssey.Nomad.G2" -TestExit="Automation Test Queue Empty"`. Then run `python3 Source/validate.py <report> <output>/Drive.csv`. Use separate temporary output paths. For the original G1 smoke test use `-NomadGeneration=1` with `Odyssey.Nomad.SourceG1`.

## Verification scope

[Validation](Checks/Validation.json) records the 16 acceptance checks and expedition in one Unreal automation run. [Drive telemetry](Checks/Drive.csv) contains the moving rover pose. Six offline HTTP warnings came from the local backend readiness probe. The fixture used NullRHI. The five stills were rendered in Blender. Android hardware and on-device performance remain unverified.

The final visual clearance adjustment kept the tested hardpoints, gameplay code, collision and handling intact. [Geometry](Checks/Geometry.json) records mesh intersections sampled at neutral and ±28° steering across three suspension positions, plus the forward, corner and lateral sightlines through the glass from both seats. These samples cover the listed fixed parts. They are discrete geometry checks, separate from the Unreal road test.
