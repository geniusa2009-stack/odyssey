# ODYSSEY SPIDER G1

[Blender master](ODYSSEY_Spider_G1_Master.blend) · [Playable pawn](../../../Source/OdysseyGameplay/Private/OdysseySpider.cpp) · [Qualification report](Checks/Validation.json) · [In-game frame](Evidence/Gameplay.png)

## Drive it

Load Earth Command in the existing ODYSSEY project. The surface complex spawns `ODYSSEY_Spider_G1` on the apron 46.5 m forward and 38 m to port of its gate datum. Approach the port panel behind the hatch. Aim at the panel, press **E**, wait for the step and walk up to the sill. Press **F** beside the driver seat. The hatch closes and the seat transition takes about 2.4 seconds. **I** starts the drive. Press **P** to release the brake if it is set.

| Default input | Function |
| --- | --- |
| W S / A D | Drive and steer |
| Space / P | Service brake and parking brake |
| V | Drive → Active → Crawl → Step → Bridge |
| Y | Front steering → four-wheel steering → crab below 4 m/s |
| H / T | Cycle height and toggle auto-level |
| L / C | Lights and camera cycle |
| E | Use the key under the reticle or operate the hatch |
| F | Board or leave the pilot seat |

To leave, stop on four contacts and engage the parking brake. Look away from the keys, open the port with **E** and wait for the chassis to settle. Press **F** and walk down the step. Mobile uses the existing Rover inputs and motion camera plus USE, HEIGHT, LEVEL, MODE and STEER.

The front console has two seats. Crew selection controls the driver. The second station is a fixed observer seat. The rear sample cassette follows `MissionRails`. `SetMissionPayload` swaps a compatible compact mesh while safely parked. The four-point drone mounting flange reserves a future interface.

## Traverse

Drive is the 14 m/s transit profile. Active limits drive to 5 m/s, widens the stance and damps the cabin. Crawl uses a 1.51 m ride datum and 1.15 m/s cap. The ride datum is above the belly. Read CLEAR for measured underbody space. Auto-level retains some residual slope.

Approach a substantial ledge squarely in Step. Use Bridge before the near lip of a narrow gap. Hold forward through placement. The controller checks the landing, brakes, unloads one wheel, lifts, reaches, plants, then advances the chassis over the loaded tire. The remaining three wheels carry the load. The amber diagram corner denotes a moving limb. The bars indicate reach and percentages estimate load. The forward plot samples a 6 m strip at 5 Hz. Amber cells indicate rises, red indicates drops or missed returns, and the white line projects the steering path.

The gameplay model uses a swept tread envelope, two rigid links per corner, joint stops and a damped support plane. It estimates load from travel and slope. Step and Bridge assist forward approaches with a measured landing surface. Back off and realign if HOLD persists. Crossing capability depends on the geometry and available arm travel. Deep voids, loose soil, tire deformation and arbitrary boulder fields lie outside the verified course.

## Source and import

The project uses Blender metres with +Y forward and Unreal centimetres with +X forward. [Layout](../../../Source/OdysseyGameplay/Private/SpiderLayout.inl) contains local origins and access proxies. Keep the 14 SPIDER parts separate. Four shared Explorer seat and hand-control instances bring the assembled count to 36. The modular rig uses runtime transforms instead of crew skeleton edits.

[Builder](Source/build.py) and [geometry checks](Source/check.py) use Blender 4.5. Run the builder only for authored geometry changes. [Importer](Source/import_spider.py) runs under Unreal Editor Python with the gameplay module loaded. Use `SPIDER_REIMPORT` with comma-separated changed part names. The portable FBX links cover all four levels. [Assembly counts](Checks/Unreal.json) include repeated and shared parts.

| Unreal LOD | Triangles | Material sections |
| --- | ---: | ---: |
| 0 Hero | 125,424 | 188 |
| 1 Gameplay | 89,224 | 55 |
| 2 Android minimum | 16,184 | 36 |
| 3 Distance | 13,600 | 36 |

No physical Android device was available. The mobile numbers describe the imported assets. Frame time, touch handling and gyroscope behavior on hardware remain unverified.

## Reproduce qualification

Run the single [Odyssey.Spider.G1](../../../Source/OdysseyPlayer/Private/Tests/OdysseySpiderTest.cpp) game automation fixture on `/Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice?ExplorerGeneration=1` at 60 Hz. Supply `-SpiderOutput=<folder>` and `-ReportExportPath=<folder>/Run`. The fixture adds temporary collision solids to the existing world, exercises 19 checks, then reboards and drives the full obstacle sequence again. Only the starting character position is set explicitly. Run [validate.py](Source/validate.py) with the report directory to verify imports, source links, crew fit, mechanical limits, telemetry and the second run. The offline slice can log HTTP readiness warnings for the local backend.

[Geometry checks](Checks/Geometry.json) cover 76 tire configurations and eight cabin sightlines. An additional replay check compares 12 limb poses to the exported Unreal transforms, including both piston eyes and the tire clearance against each lower arm. The final run includes an offset 51 cm rock, 78 cm ledge, 65 cm trench and 10° bank. Peak cabin roll was 1.70°. Maximum measured tread contact residual was 1.71 cm. The mission covered 55.88 m with eight wheel placements, followed by parking and walking out.

[Review script](Source/review.py) produces six studio views and three Cycles replays using recorded [Crawl](Checks/Crawl.csv), [Step](Checks/Step.csv) and [Trench](Checks/Trench.csv) transforms. The replays retain the measured contact geometry under a studio finish. [Gameplay](Evidence/Gameplay.png) is a separate Metal viewport capture using `-SPShot` at 24 Hz with a 512 MB texture streaming pool and virtual shadow maps. The viewport omits renderer overflow notifications. This shortened camera pass is separate from the 19 checks.

The Earth Command Metal log recorded a virtual shadow light-count warning at startup, before the capture settings took effect. Unreal also reported a missing MorphTargets material usage flag on the shared crew 06 skin. The checks cover seating and camera fit. They do not certify the shared facial shader or performance under device load. This delivery leaves the shared crew assets unchanged.
