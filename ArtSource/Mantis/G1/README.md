# ODYSSEY MANTIS 01

A single-seat scout for Earth Command. Find the off-white gullwing cabin one bay beyond NOMAD to the left of the hangar exit. The spawn offset from the complex origin is 30 m forward and 66.5 m left. The master uses metres with +Y forward. Unreal uses centimetres with +X forward and the chassis origin 51 cm above flat ground.

## First drive

1. Face the illuminated access panel behind the left door, press **E** and wait for the tread. Walk onto the sill beside the seat and press **F**. The crew member moves into the seat and the canopy closes.
2. Press **I** for power and **P** to release the parking brake. Drive with **W S** and steer with **A D**. **Space** brakes, **R** selects reverse, **L** controls lamps and **T** enables crab steering at low speed.
3. Stop on four wheels in clear space. Press **V** for a 2.2 m hover. The ride height rises 4 cm before four duct carriages extend 1.195 m each. The rotors spool after deployment. Press **V** again for VTOL, initially targeting 8 m. Trim altitude with **Shift** and **Ctrl** between 2 and 20 m. **W S** commands translation and **A D** commands yaw. Releasing the controls brakes horizontal movement and stabilizes height.
4. **H** requests landing in either flight mode. **V** also lands from VTOL. Allow the fans to stop and the rails to retract. **E** while looking away from the keys opens the parked canopy, **F** returns to the sill. Walk down the step.

Look at any of the seven console keys and press **E** to use it. **C** cycles cockpit, wide, chase, orbit, cinematic and wheel views. Touch uses the rover layout with mode, land, crab, use and height controls. Device motion depends on the existing sensor provider.

## Boundaries and integration

- The scout uses the rover fixed-step motion model, shared rate controller, collision sweep, station interaction, seat transfer, crew IK, camera manager, HUD and feedback events. The grip targets move with the controls. The occupied cockpit updates three displays with the HUD terrain scan every 0.18 seconds. POWER shows battery, fan speed and rail extension. TRAVERSE shows mode, heading, speed, ground clearance and climb rate. SURVEY shows terrain range and grade, plus wheel contact and gear on the ground or remaining time and distance from launch in flight.
- Flight is velocity assisted. Hover and VTOL are capped at 5 and 13 m/s respectively. Assisted descent starts at 55 seconds, 180 m displacement from launch, low reserve or power loss. Allow stopping distance. The clearance probe checks the rails before launch. The pilot chooses a clear landing site.
- A sealed EVA crew member needs the port sill free. The checks measure clearance from animated joint positions against the cockpit envelope. They do not simulate cloth. The visual suspension follows independent wheel traces. The chassis uses the shared kinematic model.
- The [Blender master](ODYSSEY_Mantis_G1_Master.blend) reuses the Explorer seat, throttle, stick and surface library. [Assembly](Checks/Assembly.json) describes 35 instances. The runtime uses 14 new static mesh packages and four finish instances alongside the shared assets. Keep the source FBXs, generated MantisLayout.inl and /Game/Vehicles/Mantis/G1 together.

## Verification

| Assembly in Unreal | Triangles | Sections |
| --- | ---: | ---: |
| LOD0 hero | 71,741 | 112 |
| LOD1 gameplay | 60,237 | 50 |
| LOD2 Android minimum | 17,064 | 35 |
| LOD3 distance | 13,656 | 35 |

[Geometry](Checks/Geometry.json) covers six window sightlines, 80 wheel poses and 24 rotor translations. [Unreal import](Checks/Unreal.json) records module costs, material bindings and Android minimum LOD. Device performance remains unverified.

[Mac gameplay verification](Checks/Validation.json) covers 16 checks in one Unreal 5.8.4 automation test with six sealed EVA pilots. The first outing reached 9.37 m and landed at 0.54 m/s. After egress, a second boarding led to an 18.11 m drive, an 11.07 m hop, landing and walk-out. The offline backend readiness probe logged eight HTTP warnings. No errors were recorded. The [flight trace](Checks/Drive.csv) includes the vehicle, camera, 35 module poses and 55 crew joints.

[Front](Evidence/Front.png) · [Rear](Evidence/Rear.png) · [Side](Evidence/Side.png) · [Cockpit](Evidence/Cockpit.png) · [Hover](Evidence/Hover.png) · [VTOL](Evidence/VTOL.png) · [Gameplay](Evidence/Gameplay.png)

The first six views use the Blender master with static instrument artwork. In Unreal, three text components and three backing plates overlay the artwork while occupied. These are culled beyond 2.1 m and excluded from the assembly counts above. Gameplay.png is a direct 1280 × 720 Metal capture from the cinematic camera in the Earth Command map. The local capture used the non-Lumen renderer with the developer connection overlay off. The separate Metal pass ran slowly and reached its time limit after saving the frame. The 16 checks and additional route come from the completed NullRHI run, independent of that camera pass. The daylight exposure override is scoped to MANTIS desktop views on this map. The Android surface exposure regions are unchanged.

## Maintaining this generation

Use Blender 4.5.3 in background mode with the individual scripts in Source. Run build.py after a geometry change, check.py for envelopes, and review.py for the six Cycles views. Load import_mantis.py in the project editor with the Python plugin enabled. Set MANTIS_REIMPORT to a comma-separated list of changed module names. MANTIS_SURFACE accepts CLEAN, USED or DUSTED. The checked-in finish is CLEAN.

Run only Odyssey.Mantis.G1 on /Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice with -game -benchmark -fps=60 -MantisOutput=Output -ReportExportPath=Output/report. Use -nullrhi for automation without rendering. Run python3 Source/validate.py Output/report to check the report, FBX links and capture. A rendered run also requests Gameplay.png. The optional -MTShot switch is only for a shortened camera pass. It skips the first five pilots and the additional route, so it cannot produce a valid verification report.
