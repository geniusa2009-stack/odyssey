# ODYSSEY NOMAD G3 · Expedition

[Blender master](ODYSSEY_Nomad_G3_Master.blend) · [Compare generations](Evidence/Comparison.html) · [Side profile](Evidence/Side.png) · [Acceptance results](Checks/Validation.json)

G3 is the default NOMAD at the gate in `L_EarthCommand_Slice`. Use `-NomadGeneration=1` or `-NomadGeneration=2` for earlier configurations. Keep the shared Explorer and NOMAD assets installed. The three variants use the same vehicle class and input, HUD, camera, science and drone systems.

## Field controls

- Stand clear and press **E** at the port panel. Walk up the steps. Use **F** in the aisle to drive or aim at the right seat and press **E** for the mission station. Park and use **F** to stand. Reopen the door from inside.
- **I** toggles power, **P** toggles park, **W/S** control drive demand, **A/D** steer, **Space** brakes and **R** selects reverse at rest. **C** cycles six views. Aim and press **E** to operate switches.
- Below 2.5 m/s, **4WS** switches between front steering and rear countersteer. **T** selects crab. **V** selects crawl, raising the occupied, powered rover 30 mm when unparked. The existing suspension handles travel. **MAN** restores manual control. **STOP** latches brakes and hazards. Use park at rest to release.
- The mission seat has bay, latch check and light controls. Driving stays locked. At the rear, **E** extends the pallet and **E** again takes drone control. Return to the pad, release with **F** and stow with **E**. Change payloads while parked via `SetMissionPayload`.

## Integration

Blender uses metres, +Y forward. Unreal uses centimetres, +X forward. The [assembly](Checks/Assembly.json) maps 32 components, with movable parts separate. The HUD supplies live readouts. Instrument terrain artwork is fixed. [Unreal mesh counts](Checks/Unreal.json) describe the assembled geometry. Android hardware remains untested.

For regeneration only, run Blender 4.5.3 in background with `Source/build.py` then `Source/check.py`. The build verifies the G2 master and writes G3 outputs. `Source/review.py` produces the five Cycles views. In Unreal 5.8.4 run `Source/import_g3.py` with `NOMAD_REIMPORT` listing changed part names separated by commas. Run `Odyssey.Nomad.G3` and pass its report directory and Drive.csv to `Source/validate.py`. The Mac NullRHI run recorded six LogHttp warnings and zero errors.
