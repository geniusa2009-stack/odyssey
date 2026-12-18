# ODYSSEY • First Horizon

[Qualification](Qualification.json) · [Gameplay captures](Evidence) · [Region map](../../Content/Region01/L_Horizon.umap) · [Source register](../../Docs/ExternalAssetsManifest.md) · [Surface controls](../Mule/G1/README.md)

## Play

Build OdysseyEditor for your platform with UE 5.8.4. Launch the game from the project directory.

```sh
UnrealEditor Odyssey.uproject /Game/Region01/L_Horizon?ExplorerGeneration=1?NomadGeneration=4 -game -NomadGeneration=4 -ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True
```

On the Mac source installation, the existing launcher also handles project-local plugin linking. Its temporary overlay goes away when the application closes.

```sh
python3 ArtSource/Mule/G1/Source/run_surface_mac.py --horizon
```

Launching the normal Earth Command map retains its previous sortie. Region 01 uses the existing owner’s mission slot. Wait for a parked checkpoint before quitting. The opening approach waits for the pilot’s decision. On a returning save the pilot resumes aboard the landed ship.

## Flight plan

Use Tab or OPS to open the command map. Navigate with arrows and Enter or touch an action. Use **Regional map** for the wide survey and **Sector map** for the basin. Plot routes by tapping the map. The current vehicle’s link appears next to its marker. Follow a vehicle from **Track operation** and use Tab to return. The player can command the expedition from Explorer, or leave the seat after landing and use the same field interactions.

1. Choose the north or south landing ellipse. Commit the approach. Wait for the landing computer to confirm touchdown, then accept First Horizon.
2. Assign the team. Load both rails separately and allow the hatch and crane to finish moving. Launch the convoy. Launch MANTIS for the aerial survey during the drive.
3. At the advance shelter, place the battery and radio, confirming each preview. The service lane needs both power and a live uplink.
4. Send SPIDER through the basalt entrance. Wait for the vehicle to park in the radio shadow. Drop the repeater and sample the cold trap. Dispatch the engineer to bypass the sensor fault.
5. Recover the core and let the science team bring it to MULE. Charge NOMAD at the shelter, then return to the basin. The convoy holds to clear the shelf.
6. Order analysis in the powered lab. After the team regroups at the landing zone, reconnect from the pilot seat. The assay opens the Delta transect.

## Region and authoring

The flight apron sits at the origin. +X is east. The main mission travels east to a shelter at 378 m, the fissure at 388.5 m and the cold trap at 419.4 m. There are two portals. The local clock advances one hour every 66 seconds on a fictional cold, dusty plateau. This is a curated survey area with local metre coordinates.

The level uses 64 terrain tiles of 256 m each, built from a single elevation field. They have three mesh LODs with shared borders, no Nanite dependency, and complex terrain collision. Unreal World Partition and the level’s HLOD layers own streaming. Each rover supplies a streaming source. Ground scatter is limited to a moving neighbourhood and uses UE PCG surface sampling on the actual loaded terrain. Runtime layers add commissioned stock, storm route instruments and the unlocked survey site. On Android the scatter radius and point density, dynamic shadow range, cascades and skylight cost are reduced. The dust state still drives fog, energy and radio attenuation. There are no volumetric clouds.

[Import records](Sources.json) include hashes of the acquired files. Use the checked-in Unreal assets for normal development. Reauthor only in a clean working copy using the same source versions. The offline scripts expect a cache directory in `REGION_WORK`, with the reviewed files named as in the register. First run `heightfield.py <cache>` and `prepare_audio.py <engine> <cache>` with Python, NumPy and Pillow. The audio step uses the Mac engine Vorbis library. Run `relief.py <cache>` to bake the matching contour atlas. Run `import.py`, `chart.py`, `usage.py`, `terrain.py` and `layers.py` in order in the Unreal Python editor in a clean session. The shader step enables the instanced mesh and morph target permutations used by the existing vehicle and crew materials. The final two must share the open Horizon map. The landscape bake keeps existing tiles and targets the first build of a region.

## Focused test

```sh
python3 ArtSource/Mule/G1/Source/run_surface_mac.py --test horizon
python3 ArtSource/Mule/G1/Source/run_surface_mac.py --test horizon --capture
```

The game automation filter is `Odyssey.Planet.FirstHorizon`. The integration test issues command centre actions and follows actual actors. It serializes the existing mission checkpoint, writes an isolated save with a random identifier, reopens the level and verifies the pilot seat, crew, freight, outpost, damage and survey. It removes its temporary slot on successful travel. The pilot commands the surface team from Explorer in this test. The finish condition is reconnection after a six-person rally at the ship. The flight program, MULE crane, service actions, repair, AI travel and assay run in the game. Both approaches use the same landing computer. The test exercises the south ellipse. It advances local time to inspect sunrise and night. The render pass uses the same simulation with camera captures. Frames between photos can skip rendering. The runs do not measure device frame rate. The render run uses 1280 × 720 offscreen Metal, reduced reflection and GI costs and no sound. The lighting, atmosphere, map and gameplay systems remain active.

## Handoff checks

```sh
python3 ArtSource/Region01/Source/verify.py
```

This checks the recorded tests, screenshot hashes and resolved terrain packages after a Git LFS checkout. Pass `--cache <cache>` to also verify individual external inputs when reauthoring. Qualification counts the First Horizon checks once across both render modes. The compatibility gate covers Deep Signal, NOMAD G4, MANTIS G1 and SPIDER G1. The local backend can be offline during these runs. The account code can log readiness retries, and changing maps tears down the possessed vehicle before restoring the pilot. Android hardware, a packaged build, online sync, live audio and performance remain outside this Mac editor run.
