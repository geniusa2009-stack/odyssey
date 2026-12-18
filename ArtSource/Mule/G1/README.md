# ODYSSEY Surface Operations

[Blender master](ODYSSEY_Mule_G1_Master.blend) · [UE meshes](../../../Content/Vehicles/Mule/G1) · [Run report](Checks/Surface.json) · [Evidence](Evidence)

## Play the expedition

Open the existing Earth Command map with the option `?SurfaceOps=1`. For a standalone game.

```sh
UnrealEditor Odyssey.uproject /Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice -game -SurfaceOps -NomadGeneration=4
```

On the local Mac source build, use `python3 ArtSource/Mule/G1/Source/run_surface_mac.py` from the existing project. If a project dependency has an outdated plugin manifest, the launcher links the precompiled objects into the project's Saved folder and makes the plugin available for that session only. No shared engine files are replaced. A normal matching UE installation can use the regular launch command above. For local acceptance runs, append `--test surface`, `--test nomad`, `--test mantis` or `--test spider` to the Python command. Each requires a fresh instance.

The flag selects the field apron on Earth Command. Launch without it or the URL option to keep the original sortie. The dispatch table is inside the southern shelter. The map is oriented with vehicle forward (+X) to the right. Grid lines are 10 m apart. An open diamond is infrastructure, a circle is a person, and the chevrons are rovers. Amber rings mark the echo. The active waypoint line starts at the selected vehicle.

| Input | Operation |
|---|---|
| Tab or OPS | Toggle the command map |
| Left / Right | Change section |
| Up / Down and Enter | Choose an action |
| Mouse or touch | Select sections, place waypoints and issue commands |
| E near the table or service bay | Context actions |
| F | Board or leave via the existing vehicle interaction, or release remote control |
| W S A D, Space, P, C, L | Existing drive, brake, park, camera and lighting bindings |

### Operation Deep Signal

1. Take **Deep Signal** and assign the expedition. The engineer walks to the port steps and boards the NOMAD mission seat. Use **Load next rail** once per lift. Wait for both latches and the closed door.
2. Launch the convoy. NOMAD leads, MULE holds a 12 m interval and SPIDER moves out ahead. Select **Watch operation** on foot to follow the active vehicle. Return to the map with Tab or OPS. Pause and regroup from Mission. Use the Fleet section for custom routes.
3. At the forward shelter, place the power unit and uplink in succession. Adjust the two previews if needed. Keep the lane between them open for SPIDER. Both deployments must finish before the crew can use the service bay.
4. Send SPIDER to the cave. Release the repeater at the radio shadow. The wheels probe the shelf in crawl. Scan at the echo, then send the engineer to the failed sensor. Wait for the field bypass. An overhaul later restores full condition.
5. Recover the core. The scientist takes it to the crane handoff, and MULE locks the return load. Bring the team home. Completing the expedition credits 450 surface XP.

### Outside the expedition

Select a vehicle, clear the default route, then tap the plot to append up to eight waypoints. Pick **Drive plotted route** for automatic drive. Select a follower and leader to make a convoy. Line, offset, and multi-vehicle formations share stop and regroup. For direct operation, release the convoy order and take the MULE remote from the Fleet section.

Cargo is lifted at the depot. Battery packs supply power units, radios supply uplinks, and construction packs supply arrays, hangars or pads. Science, stores and habitat kits deploy the matching unit. Choose port, starboard or a waypoint within crane reach. Rotation uses quarter turns. The preview checks foundation samples, clearance, other vehicles, people and nearby structures. Connectors link commissioned units within 20.8 m. Local power and a link are required for hangar operations.

Park in a powered shelter or on a powered pad. Select Service and the corresponding vehicle. An engineer uses supplies and time to remove one damage grade per field pass. Garage service restores the components. Swap the geology cassette for the field kit for maintenance. Refit the science cassette before a scan.

## Project integration

- The field coordinator is owned by the Earth Command world and registered with the existing sortie subsystem. The input router, camera manager, Slate HUD, possession manager, crew animation and fixed-step force model remain the shared control path.
- Mission definitions, event transitions and cave initialization are in [SurfaceJobs.inl](../../../Source/OdysseyGameplay/Private/SurfaceJobs.inl). [SurfaceFleet.inl](../../../Source/OdysseyGameplay/Private/SurfaceFleet.inl) handles safety, damage, autonomy and service. The other Surface files contain construction, assignments, persistence, input and plotting.
- The active owner slot stores a versioned mission checkpoint via `UOdysseySaveSubsystem`. Stable parked states checkpoint between operations. An interrupted crane lift, boarding, drive or repair resumes from the last stable checkpoint. QA uses an in-memory JSON round trip.
- [Deep Signal automation](../../../Source/OdysseyPlayer/Private/Tests/OdysseySurfaceOperationsTest.cpp) uses the actual game world. With the command above, add `-OpsQA -benchmark -fps=60 -nullrhi -ExecCmds="Automation RunTests Odyssey.Surface.DeepSignal" -TestExit="Automation Test Queue Empty"`. For images, use Metal with `-OpsShots -OpsOutput=/absolute/output` and omit `-nullrhi`. Rendering between camera windows can be skipped during capture. The vehicle simulation continues each frame.
- MULE reuses the family’s material library and wheel tools. The master contains the carrier with the freight, infrastructure and lower LOD collections hidden. Show them separately. Model units are metres, Unreal coordinates are centimetres. Export sources are under [Source](Source), including the 4-LOD FBX pipeline and the project import script. The importer preserves existing modules unless explicitly selected for reimport. See [assembly](Checks/Assembly.json) and [import](Checks/Unreal.json) for per-level counts.
- Android uses the existing touch provider and per-platform minimum LOD 2. The import budget reports mesh counts. Device timing requires a hardware run.
