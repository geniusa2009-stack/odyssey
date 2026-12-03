// Shared value types of the universal gameplay layer. A controllable entity only ever sees an
// FOdysseyControlFrame (already dead-zoned, scaled and inverted per the player's settings) plus
// discrete EOdysseyControlActions — never a key, a touch or a sensor — so gameplay classes stay
// independent of the input device.
#pragma once

#include "CoreMinimal.h"

#include "OdysseyGameplayTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogOdysseyGameplay, Log, All);

// Which control scheme / input context applies (one per controllable kind).
UENUM(BlueprintType)
enum class EOdysseyControlContext : uint8
{
	None,
	Character,
	Rover,
	Aircraft,
	Rocket,
	Drone
};

// Discrete, device-independent commands.
UENUM(BlueprintType)
enum class EOdysseyControlAction : uint8
{
	Interact,
	EnterExit,
	CycleCamera,
	Jump,
	Back,
	EngineToggle,        // start / stop (rover, aircraft, drone); ignition / shutdown (rocket)
	SystemsToggle,       // rocket: vehicle systems power-up / power-down (self-test before ignition)
	GearToggle,          // landing gear / landing legs
	FlapsUp,
	FlapsDown,
	LightsToggle,
	ParkingBrakeToggle,
	ReverseToggle,
	StabilizeToggle,     // wing leveller / attitude hold / drone hover hold
	AutopilotToggle,     // manual <-> autopilot
	ModeCycle,           // manual -> assisted -> autopilot
	LandingAssist,
	RCSToggle,
	ThrottleCut,
	ReturnToOrigin,
	RecenterMotion,
	DebugOverlay,
	Count UMETA(Hidden)
};

// Continuous vehicle axes, -1..1 (Throttle/Brake: 0..1 when absolute).
UENUM(BlueprintType)
enum class EOdysseyVehicleAxis : uint8
{
	Forward,     // rover drive / drone forward
	Steer,       // rover steering
	Brake,       // 0..1
	Throttle,    // rate of change of the throttle lever (-1..1), or absolute when bThrottleAbsolute
	Pitch,       // nose up positive
	Roll,        // right wing down positive
	Yaw,         // nose right positive
	Strafe,      // RCS / drone lateral, right positive
	Lift,        // RCS / drone vertical, up positive
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EOdysseyInputSource : uint8
{
	None,
	KeyboardMouse,
	Gamepad,
	Touch,
	Gyro,
	CameraMotion,
	Test
};

// Player-selected input mode (Settings > Controls).
UENUM(BlueprintType)
enum class EOdysseyInputMode : uint8
{
	Auto,            // keyboard/mouse/gamepad on desktop, touch on phones
	Touch,
	Gyro,            // gyro for look/attitude + touch for everything else
	TouchGyro,
	CameraMotion,    // opt-in camera motion for look + touch
	AutoAssist       // touch with maximum assists (steering, flight, landing)
};

// Who owns a vehicle's motion. Exactly one writer at a time.
UENUM(BlueprintType)
enum class EOdysseyControlAuthority : uint8
{
	None,       // parked: nobody drives; physics (gravity, ground contact) still applies
	Manual,     // player input -> vehicle model
	Assisted,   // player input + stabilisation / limits
	Autopilot,  // gameplay autopilot produces the control frame -> same vehicle model
	Cinematic   // a scripted sequence writes the transform; manual input suspended
};

UENUM(BlueprintType)
enum class EOdysseyPowerState : uint8
{
	Off,
	Starting,
	Idle,
	Active,
	Damaged,
	Disabled
};

UENUM(BlueprintType)
enum class EOdysseyContactState : uint8
{
	Parked,     // on the ground, parking brake / chocks
	Grounded,   // on the ground, free to move
	Landed,     // touched down after flight, within limits
	Airborne
};

UENUM(BlueprintType)
enum class EOdysseyCameraKind : uint8
{
	CharacterThirdPerson,
	CharacterFirstPerson,
	CharacterOrbit,
	VehicleCockpit,
	VehicleChase,
	VehicleOrbit,
	RocketExternal,
	RocketCockpit,
	Free,
	Cinematic,
	MobileMotion
};

// One input sample for the possessed entity. Look is in degrees for this frame (already scaled).
USTRUCT(BlueprintType)
struct ODYSSEYGAMEPLAY_API FOdysseyControlFrame
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FVector2D Move = FVector2D::ZeroVector;   // x right, y forward, |v| <= 1
	UPROPERTY(BlueprintReadOnly) FVector2D Look = FVector2D::ZeroVector;   // x yaw right, y pitch up (degrees)
	UPROPERTY(BlueprintReadOnly) bool bRun = false;
	UPROPERTY(BlueprintReadOnly) bool bFreeLook = false;                   // look goes to the camera, not the vehicle
	UPROPERTY(BlueprintReadOnly) bool bThrottleAbsolute = false;           // Throttle axis is a lever position 0..1
	float Axes[(int32)EOdysseyVehicleAxis::Count] = {};
	EOdysseyInputSource Source = EOdysseyInputSource::None;

	float Axis(EOdysseyVehicleAxis A) const { return Axes[(int32)A]; }
	void SetAxis(EOdysseyVehicleAxis A, float V) { Axes[(int32)A] = V; }
	void AddAxis(EOdysseyVehicleAxis A, float V) { Axes[(int32)A] = FMath::Clamp(Axes[(int32)A] + V, -1.f, 1.f); }
	bool IsIdle() const;
	void Reset() { *this = FOdysseyControlFrame(); }
};

USTRUCT(BlueprintType)
struct ODYSSEYGAMEPLAY_API FOdysseyCameraProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EOdysseyCameraKind Kind = EOdysseyCameraKind::CharacterThirdPerson;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FOV = 72.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ArmLength = 340.f;                    // 0 = at the pivot (cockpit / first person)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector PivotOffset = FVector::ZeroVector;  // in the target's frame
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector SocketOffset = FVector::ZeroVector; // in the camera's frame (shoulder offset)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PositionLag = 9.f;                    // 0 = rigid
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RotationLag = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PitchMin = -70.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PitchMax = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float YawLimit = 180.f;                     // free-look yaw range around the follow direction
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Sensitivity = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bCollision = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bFollowTargetRotation = false;         // inherit vehicle pitch/roll (cockpit, chase)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bRecenter = false;                     // look offsets ease back to centre
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float BlendSeconds = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ShakeScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bRequiresMotionSensor = false;         // skipped when no gyro / camera motion

	static FOdysseyCameraProfile Make(FName Id, EOdysseyCameraKind Kind, float FOV, float Arm, const FVector& Pivot);
};

USTRUCT(BlueprintType)
struct ODYSSEYGAMEPLAY_API FOdysseyControlCapabilities
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) bool bMove = false;
	UPROPERTY(BlueprintReadOnly) bool bLookControlsAttitude = false;  // mouse / right stick fly the vehicle
	UPROPERTY(BlueprintReadOnly) bool bThrottle = false;
	UPROPERTY(BlueprintReadOnly) bool bAttitude = false;              // pitch / roll / yaw
	UPROPERTY(BlueprintReadOnly) bool bTranslation = false;           // RCS / drone strafe + lift
	UPROPERTY(BlueprintReadOnly) bool bGear = false;
	UPROPERTY(BlueprintReadOnly) bool bFlaps = false;
	UPROPERTY(BlueprintReadOnly) bool bLights = false;
	UPROPERTY(BlueprintReadOnly) bool bAutopilot = false;
	UPROPERTY(BlueprintReadOnly) bool bCanExit = true;
};

// Telemetry the HUD shows; every value is from the live simulation state.
USTRUCT(BlueprintType)
struct ODYSSEYGAMEPLAY_API FOdysseyHUDData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EOdysseyControlContext Context = EOdysseyControlContext::None;
	UPROPERTY(BlueprintReadOnly) FText Title;
	UPROPERTY(BlueprintReadOnly) double SpeedMs = 0.0;            // ground speed / airspeed / velocity magnitude
	UPROPERTY(BlueprintReadOnly) double VerticalSpeedMs = 0.0;
	UPROPERTY(BlueprintReadOnly) double HorizontalSpeedMs = 0.0;
	UPROPERTY(BlueprintReadOnly) double AltitudeM = 0.0;          // above the reference ground
	UPROPERTY(BlueprintReadOnly) float HeadingDeg = 0.f;
	UPROPERTY(BlueprintReadOnly) FRotator Attitude = FRotator::ZeroRotator;
	UPROPERTY(BlueprintReadOnly) float Throttle = 0.f;
	UPROPERTY(BlueprintReadOnly) float Fuel = 1.f;                // fuel / battery 0..1
	UPROPERTY(BlueprintReadOnly) EOdysseyPowerState Power = EOdysseyPowerState::Off;
	UPROPERTY(BlueprintReadOnly) EOdysseyContactState Contact = EOdysseyContactState::Grounded;
	UPROPERTY(BlueprintReadOnly) EOdysseyControlAuthority Authority = EOdysseyControlAuthority::None;
	UPROPERTY(BlueprintReadOnly) TArray<FString> Lines;           // vehicle-specific rows ("GEAR DOWN", "FLAPS 2"...)
	UPROPERTY(BlueprintReadOnly) TArray<FString> Warnings;
	UPROPERTY(BlueprintReadOnly) FString Objective;
	UPROPERTY(BlueprintReadOnly) FString Prompt;
};

// Feedback hooks (audio / VFX / haptics / UI). Fired by gameplay; presentation listens.
UENUM(BlueprintType)
enum class EOdysseyFeedback : uint8
{
	EngineStart,
	EngineStop,
	EngineLoop,        // continuous, Value = throttle
	Thruster,
	RCS,
	Gear,
	Button,
	Door,
	Warning,
	Vibration,
	CameraShake,
	UI,
	Impact,
	Touchdown
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOdysseyFeedbackEvent, AActor* /*Source*/, EOdysseyFeedback /*Kind*/, float /*Value*/);

struct ODYSSEYGAMEPLAY_API FOdysseyGameplayFeedback
{
	// Global feedback bus: audio, VFX, haptics and the HUD subscribe here.
	static FOdysseyFeedbackEvent& Bus();
	static void Fire(AActor* Source, EOdysseyFeedback Kind, float Value = 1.f);
};

namespace OdysseyGameplay
{
	ODYSSEYGAMEPLAY_API FString ContextName(EOdysseyControlContext C);
	ODYSSEYGAMEPLAY_API FString AuthorityName(EOdysseyControlAuthority A);
	ODYSSEYGAMEPLAY_API FString PowerName(EOdysseyPowerState P);
	ODYSSEYGAMEPLAY_API FString ContactName(EOdysseyContactState C);
	ODYSSEYGAMEPLAY_API FString SourceName(EOdysseyInputSource S);
	ODYSSEYGAMEPLAY_API float ApplyDeadZone(float V, float DeadZone);
	ODYSSEYGAMEPLAY_API FVector2D ApplyDeadZone(const FVector2D& V, float DeadZone);
}
