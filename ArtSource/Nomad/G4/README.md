# ODYSSEY NOMAD G4 · Flagship

[Blender master](ODYSSEY_Nomad_G4_Master.blend) · [Four generations](Evidence/Comparison.html) · [Night](Evidence/Night.png) · [Geometry](Checks/Geometry.json) · [Unreal](Checks/Unreal.json) · [Results](Checks/Validation.json)

G4 is the default at the NOMAD gate in `L_EarthCommand_Slice`. To select another rover use `-NomadGeneration=1`, `2` or `3`, or the matching map option. Retain the shared Explorer seats and controls, G1 hatch glass, G3 stair carriers and existing material library.

## Flight deck

Enter at the port panel with **E** and climb the steps. **F** in the aisle selects the driver. Aim at the right seat and press **E** for the mission station. Park and use **F** to stand.

Use **I** for power, **P** for park, **W/S** for drive demand, **A/D** for steering and **Space** to brake. **R** selects reverse at rest. **V** toggles crawl, **T** toggles crab and **C** cycles views. Aim at a key and press **E**.

- **4WS** switches between front steering and countersteer below 2.5 m/s.
- **AID** enables Expedition Assist. Grade and wheel travel lower the speed limit from 6.6 to 3.2 m/s. The existing lift adds up to 30 mm and trims up to 0.42° of slope.
- **HOME** follows the existing base route. **NAV** resumes a survey target supplied by `NavigateTo`. **MAN** restores manual authority and disengages assist. **STOP** latches the brakes and hazards. Release with park at rest.
- Mission keys operate the bay, latch check and lights. At the parked rear station, use **E** to extend and again to take drone control. Land on the pad, release with **F** and stow with **E**.

## Handoff

The HUD carries live telemetry. The instrument map, dial markings and laboratory graphics are fixed. The [assembly](Checks/Assembly.json) preserves moving parts and groups fixed geometry by visibility. Android uses the shared LOD2 atlas.

Blender 4.5.3 background scripts run in order `Source/build.py`, `check.py`, then `review.py` for Cycles evidence. The build checks the G3 source digest. In Unreal 5.8.4 use `Source/import_g4.py` with `NOMAD_REIMPORT` listing changed parts. `NOMAD_SURFACE` selects CLEAN, USED or DUSTED on the same four material instances at import. CLEAN ships by default.

Run `Odyssey.Nomad.G4` and pass its report directory and [drive trace](Checks/Drive.csv) from the same run to `Source/validate.py`. Mac NullRHI recorded 25 passes, zero errors and eight HTTP warnings. Android device performance remains unverified.
