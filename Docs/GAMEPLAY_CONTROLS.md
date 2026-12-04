# Gameplay layer: possession, input, cameras and vehicles

Module: `Source/OdysseyGameplay`. It is used by `AOdysseyPlayerController`, `AOdysseyPlayerCharacter` and `AOdysseyGameMode` in `Source/OdysseyPlayer`.

```
PlayerController ──► UOdysseyPossessionManager ──► UOdysseyInputRouter ──► IOdysseyControllable
   (owns both)           who is controlled            providers → one             character / rover /
                         (character or vehicle)       FOdysseyControlFrame        aircraft / rocket / drone
                                                       per frame
        └────────────► AOdysseyPlayerCameraManager (profiles published by the controlled pawn; C cycles)
```

## Pieces

| Class | Role |
|---|---|
| `IOdysseyControllable` | What the player drives: `HandleControlFrame`, `HandleAction`, `GetControlContext`, `GetCameraProfiles`, `GetHUDData`, `CanRelease`. Implemented by the character and every vehicle. |
| `IOdysseyInteractable` (OdysseyCore) | One reusable interaction contract: prompt, range, availability with a reason, `BeginInteract`. Used by sliding doors, vehicles (board), control consoles (drone station, launch control, surface ops) and the backend `UOdysseyInteractableComponent` path. |
| `UOdysseyPossessionManager` | `RequestPossess(Pawn, Reason)`, `ExitToCharacter(Reason, bForce)`. Refuses null, disabled or already occupied targets and gives a reason. Seats the character, hides it, and places it at a free exit point on release. If the vehicle is destroyed, control returns to the character. |
| `UOdysseyInputRouter` | Merges providers (keyboard/mouse, gamepad, touch, gyro, camera motion) into one `FOdysseyControlFrame` for the current context. Applies the dead zone, sensitivity and inversion. Resolves the input mode, falls back with an on-screen notice, and exposes `TestInput()` for automation. |
| `UOdysseyInputBindings` (`Config=Input`) | Data-driven key and axis bindings per context. Rebind with `Odyssey.Input.Rebind`; saved to the user Input config. |
| `AOdysseyPlayerCameraManager` | Camera profiles (third / first / orbit / chase / cockpit / external / motion / free / cinematic), smoothing, reduced motion. It never shows an invalid view: it holds the last good view and has a fallback chase camera. |
| `UOdysseyMotionAuthorityComponent` | Exactly one writer of a vehicle's motion: `Manual`, `Assisted`, `Autopilot` or `Cinematic`. A cinematic sequence takes authority, and player input is ignored until it is released. |
| `AOdysseyVehicleBase` | Shared vehicle physics step: forces → integrate → sweep → ground contact. Also handles power, engine, fuel, damage, contact state (Parked / Grounded / Landed / Airborne), seats, camera profiles and HUD data. |
| `AOdysseyRover`, `AOdysseyAircraft`, `AOdysseyRocket` (Lander LV-2), `AOdysseyDrone` | The four vehicle types (below). |
| `AOdysseySurfaceComplex` | Spawns the surface area beside Earth Command: gate, rover, runway with the Skylark aircraft, launch pad with the lander, drone with its station, consoles. |
| `UOdysseySortieSubsystem` | The surface sortie objective chain (rover → aircraft → lander to space and back). |
| `UOdysseyGameplayHUD` | Vehicle and character HUD: title, authority, speed, altitude, lines, warnings, prompts, router notices. |

## Default controls (desktop / gamepad)

Every context: **C** next camera (gamepad R3), **F** enter / exit (gamepad Y), **Home** recentre gyro / camera motion, **F3** debug overlay.

| Context | Keyboard + mouse | Gamepad |
|---|---|---|
| Character | WASD move, mouse look, **Shift** run, **Space** jump, **E** interact, **Q / Backspace** back out of a panel, right mouse free look | left stick, right stick, L3 run, A jump, X interact, B back |
| Rover | W/S drive, A/D steer, Space brake, **I** power, **L** lights, **P** parking brake, **R** reverse, **Y** autopilot | RT drive, LT brake, D-pad ↓ power, D-pad ← lights, A parking brake, X reverse |
| Aircraft | W/S pitch, A/D roll, Q/E yaw, Shift/Ctrl throttle, Space wheel brake, **I** engine, **G** gear, **X/Z** flaps down/up, **L** lights, **P** parking brake, **T** flight assist, **R** autopilot, **Backspace** throttle cut | RT/LT throttle, bumpers yaw, A brake, D-pad ↓ engine, ↑ gear, →/← flaps, X autopilot |
| Rocket (lander) | Arrows pitch/yaw, Q/E roll, W/S throttle, A/D RCS lateral, Shift/Ctrl RCS vertical, **O** systems, **I** main engine, **R** autopilot (AUTO ↔ ASSISTED), **M** mode cycle (MANUAL / ASSISTED / AUTOPILOT), **T** stabilise, **K** RCS, **G** legs, **L** landing assist, **X** throttle cut | RT/LT throttle, bumpers roll, X autopilot, D-pad ↓ engine, ↑ systems, → landing, ← legs, B cut |
| Drone | W/S forward, A/D strafe, Space/Ctrl climb, Q/E yaw, **I** power, **H** return to origin, **T** stabilise | RT/LT climb, D-pad ↓ power, X return |

Touch: a left stick plus context buttons. `UOdysseyInputRouter` builds the button set for the current context and `UOdysseyTouchControls` draws it (for example JUMP on foot, or POWER/GEAR in a vehicle). Size and opacity follow Settings.

## Vehicles

* **Rover:** power on, drive, brake, reverse gear, parking brake, lights, steering assist, autopilot (cruise). Exiting needs a near stop.
* **Aircraft (Skylark):** engine, taxi, take-off at Vr, retractable gear, flaps, stall at the critical angle of attack. Flight assist adds envelope protection and an auto-level wing leveller. Touchdown records the impact speed, and too hard a touchdown damages it. Exit only when stopped.
* **Rocket / lander (LV-2):** systems self-test, then main engine and RCS. Control modes:
  * **AUTO** (autopilot): ascent, hold, and landing guidance with deorbit, flip, descent, terminal and touchdown phases.
    Engaging AUTO picks *hold* (engine off, attitude hold) only inside the orbit band. On the pad or lower in flight it keeps flying the *ascent*, so cycling MODE through AUTOPILOT at low altitude never cuts the engine.
  * **ASSISTED:** rate command with an attitude hold.
  * **MANUAL:** RCS torques persist until countered.

  Gameplay space model (`AOdysseyRocket::GravityAtM`):
  * Gravity fades out between 60 % and 100 % of `SpaceAltitudeM` (12 km).
  * The **orbit band** runs from 12 to 18 km (`GetSpaceCeilingM`). Inside it there is no gravity and no drag.
  * Above the band, gravity returns, so a craft that coasts too fast falls back into the band instead of leaving the play space.
  * In ASSISTED or AUTO with the engine off, **station keeping** fires the RCS to cancel vertical drift in the band.
  * The HUD shows `COAST → SPACE AT n m/s` or `COAST APEX n m`. These are predicted with the same gravity and drag model as the flight physics.
  * The pilot can exit only after a safe landing.
* **Drone:** you fly it remotely from the drone station console, so the character stays at the station. It has hover hold, return to origin and a range limit.

Every vehicle reports its contact state and the last impact speed, including when its collision sweep has already stopped the body (`SweptImpactMs`). Hits harder than `CrashSpeedMs` damage the vehicle, and severe hits disable it. The landing assist uses RCS translation to trim sideways drift in every phase. Attitude steering keeps a stable rotation direction at an exact half turn (`RatesToward`).

## Input modes (Settings → CONTROLS → Control mode)

| Mode | Behaviour |
|---|---|
| AUTO | Keyboard, mouse and gamepad on desktop; touch on phones; gyro too if "Gyroscope control" is ON |
| TOUCH | On-screen controls only |
| GYROSCOPE / TOUCH + GYRO | Device tilt steers look and attitude, with filtering, recentre (Home / RECENTER) and a tremor dead zone. If no sensor answers, it falls back to touch with the notice *"Gyroscope unavailable — touch controls active"*. |
| CAMERA MOTION | Opt-in camera-based look (below). Falls back to touch if it is off, denied, unsupported or fails. |
| AUTO-ASSIST | Touch with every assist forced on |

Other settings:
* camera, vehicle and gyro sensitivity
* dead zone
* invert X / Y
* motion smoothing and camera smoothing
* stabilization, flight assist, auto-level and steering assist
* touch layout size and opacity
* vibration
* camera distance

All of them are saved locally and synced to the player profile, except the camera-motion opt-in.

## Gyroscope and camera-motion conventions

The gyro uses the "window" model: the phone is a window onto the world.
- Turning the phone right (around its screen normal at calibration) looks right.
- Tilting the top edge away from you looks down.

`UOdysseyMotionInputProvider` measures both against a neutral frame captured at calibration and on every recentre. That frame is the gravity "up" vector plus its right and away axes, so the mapping holds in landscape whichever side is down. Readings come from UE's unified motion space (`Android.UnifyMotionSpace=1`).

Tilt is a virtual stick:
- clockwise roll is stick right;
- top edge away is stick forward (aircraft nose down, like the stick).

Camera motion turns the image shift into look:
- The shift is first rotated by the camera frame's rotation relative to the display (`AndroidThunkJava_OdysseyCamMotionRotation`). That rotation comes from the sensor orientation, the lens facing and the display rotation.
- Panning the phone right looks right.

## Play area

The surface plain in front of the station (`AOdysseySurfaceComplex`, slab `Ground`) is 40 km long and 40 km wide. It starts 100 m behind the gate. A rover, an aircraft on a long straight flight or a lander on a landing approach stays over ground. On a Galaxy A55 the earlier 4 × 4 km plain let an aircraft and a lander fall off its edge.

## Mobile lighting

The project uses fixed exposure. On the mobile renderer (ES3.1) the outdoor surface is otherwise almost black. So `AOdysseySurfaceComplex` adds two bounded post-process regions, at priority 20 so they win over the map's unbound volume (priority 10):
- the ground and sky in front of the gate;
- the sky above 30 m over and behind the station.

Each region is 80 km across and 20 km high.
- It sets the absolute `MobileOutdoorExposureBias`, default −2.5, tuned on a Galaxy A55.
- It does this only at feature level ES3.1 and below, and `bMobileOutdoorExposure` switches it off.
- Desktop rendering is unchanged.

## Camera motion control: privacy

* **Off by default.** It runs only when the player sets *Camera gesture control* to ON **and** picks the CAMERA MOTION mode.
* **Permission:** Android asks for the `CAMERA` runtime permission once, at that moment, and never silently. The manifest marks camera hardware as *not required* (`OdysseyGameplay_UPL.xml`), so devices without a camera still install the game.
* **On-device only:** each frame is reduced to a 160×120 greyscale image held in a single in-memory buffer that the next frame overwrites. The C++ side (`FOdysseyMotionEstimator`) estimates only global image shift (look motion).
* **What it never does:** nothing is recorded, saved or uploaded, and there is no face or identity recognition.
* **Stopping:** turning it off or leaving the mode closes the camera and clears the buffer.
* **Store listing:** the Play data-safety form must declare camera use. Suggested wording: *"used on-device for optional gesture control, not collected or shared"*.

## Console commands

| Command | Effect |
|---|---|
| `Odyssey.Possess <name>` | Board / remote-control a vehicle (same path as the player) |
| `Odyssey.Exit [force]` | Leave the vehicle |
| `Odyssey.Action <EOdysseyControlAction>` | Dispatch an action, e.g. `EngineToggle`, `AutopilotToggle`, `LandingAssist` |
| `Odyssey.Vehicle.Mode <Manual\|Assisted\|Autopilot>` | Set the control authority |
| `Odyssey.Camera [next\|<profile id>]` | Cycle or select a camera profile |
| `Odyssey.Input.Rebind <Context> <Action> <Key>` | Rebind and save |
| `Odyssey.Input.Recenter` | Recentre gyro / camera motion and the camera |
| `Odyssey.Gameplay.Status` | Log possession, context, position and view, requested and effective input mode, active source, live gyro sample and camera-motion frame |
| `Odyssey.Dev.Goto <actor>` | Development builds only: teleport the character on foot to a vehicle's entry point, or 2.5 m in front of another actor, facing it |

Development console variables (also settable on a device with `adb shell am broadcast -a android.intent.action.RUN -e cmd '<cmd>'`):

| Variable | Effect |
|---|---|
| `odyssey.gyro.debug 1` | Log gravity, rate and the stick / look output every 0.25 s |
| `odyssey.cammotion.debug 1` | Log each estimated shift, its confidence and variance, and the frame rotation |
| `odyssey.cammotion.rotation <deg>` | Override the camera frame rotation (−1 = automatic) |

## Tests

| Test | What it covers |
|---|---|
| `Odyssey.Gameplay.Unit` | Dead zone, control frame, gyro (timeout, calibration, tilt, inversion, recentre, tremor, disabled), camera motion with fake permission and camera (no start before opt-in, single request, denied, granted, disable stops the camera, unsupported), motion estimator, bindings for every context |
| `Odyssey.Gameplay.Robustness` | Invalid possession refused with a reason; gyro and camera fallbacks with notices; destroyed vehicle returns control; cinematic authority blocks input; drone via the station |
| `Odyssey.Gameplay.LanderLanding` | Landing assist from three starts: holding in the orbit band 63 m off the pad; mid-descent at 3 km, 80 m/s down, drifting away; straight overhead, which forces an exact half-turn flip. Each must touch down safely on the 50 m pad. |
| `Odyssey.Gameplay.Flow` | 33-step end-to-end run on `L_EarthCommand_Slice`, driven only through `UOdysseyInputRouter::TestInput()`: walk, run, jump, cameras, door, console, gate, rover, aircraft (take-off, circuit, landing), lander (autopilot launch, manual, cameras, coast into space, RCS, landing assist), exit, sortie complete |

Run headless (never open the editor UI on the dev Mac):

```
UnrealEditor-Cmd Odyssey.uproject /Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice -game -nullrhi -unattended \
  "-ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True" \
  -ExecCmds="Automation RunTests Odyssey.Gameplay.Flow; Quit"
```

These are automated simulation tests, not a check on a physical device. Touch, gyro and camera motion on a real Android phone still need manual testing.
