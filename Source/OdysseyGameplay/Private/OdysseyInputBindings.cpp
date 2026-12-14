#include "OdysseyInputBindings.h"

namespace
{
	using C = EOdysseyControlContext;
	using X = EOdysseyVehicleAxis;

	void Act(TArray<FOdysseyActionKey>& Out, C Ctx, EOdysseyControlAction Action, const FKey& Key)
	{
		FOdysseyActionKey B;
		B.Context = Ctx;
		B.Action = Action;
		B.Key = Key;
		Out.Add(B);
	}

	void Ax(TArray<FOdysseyAxisKey>& Out, C Ctx, X Axis, const FKey& Key, float Scale)
	{
		FOdysseyAxisKey B;
		B.Context = Ctx;
		B.Axis = Axis;
		B.Key = Key;
		B.Scale = Scale;
		Out.Add(B);
	}
}

void UOdysseyInputBindings::DefaultBindings(TArray<FOdysseyActionKey>& Acts, TArray<FOdysseyAxisKey>& Axes)
{
	using A = EOdysseyControlAction;
	Acts.Reset();
	Axes.Reset();

	// --- every context ---------------------------------------------------------------------------
	Act(Acts, C::None, A::CycleCamera, EKeys::C);
	Act(Acts, C::None, A::EnterExit, EKeys::F);
	Act(Acts, C::None, A::RecenterMotion, EKeys::Home);
	Act(Acts, C::None, A::DebugOverlay, EKeys::F3);
	Act(Acts, C::None, A::CycleCamera, EKeys::Gamepad_RightThumbstick);
	Act(Acts, C::None, A::EnterExit, EKeys::Gamepad_FaceButton_Top);

	// --- character: WASD, mouse, Shift run, E interact, Space jump --------------------------------
	Ax(Axes, C::Character, X::Forward, EKeys::W, 1.f);
	Ax(Axes, C::Character, X::Forward, EKeys::S, -1.f);
	Ax(Axes, C::Character, X::Strafe, EKeys::D, 1.f);
	Ax(Axes, C::Character, X::Strafe, EKeys::A, -1.f);
	Act(Acts, C::Character, A::Interact, EKeys::E);
	Act(Acts, C::Character, A::Jump, EKeys::SpaceBar);
	Act(Acts, C::Character, A::Back, EKeys::BackSpace);
	Act(Acts, C::Character, A::Back, EKeys::Q);
	Act(Acts, C::Character, A::Interact, EKeys::Gamepad_FaceButton_Left);
	Act(Acts, C::Character, A::Jump, EKeys::Gamepad_FaceButton_Bottom);
	Act(Acts, C::Character, A::Back, EKeys::Gamepad_FaceButton_Right);

	// --- rover: W/S drive, A/D steer, Space brake ------------------------------------------------
	Ax(Axes, C::Rover, X::Forward, EKeys::W, 1.f);
	Ax(Axes, C::Rover, X::Forward, EKeys::S, -1.f);
	Ax(Axes, C::Rover, X::Steer, EKeys::D, 1.f);
	Ax(Axes, C::Rover, X::Steer, EKeys::A, -1.f);
	Ax(Axes, C::Rover, X::Brake, EKeys::SpaceBar, 1.f);
	Ax(Axes, C::Rover, X::Lift, EKeys::LeftShift, 1.f);
	Ax(Axes, C::Rover, X::Lift, EKeys::LeftControl, -1.f);
	Ax(Axes, C::Rover, X::Forward, EKeys::Gamepad_RightTriggerAxis, 1.f);
	Ax(Axes, C::Rover, X::Brake, EKeys::Gamepad_LeftTriggerAxis, 1.f);
	Act(Acts, C::Rover, A::EngineToggle, EKeys::I);
	Act(Acts, C::Rover, A::LightsToggle, EKeys::L);
	Act(Acts, C::Rover, A::ParkingBrakeToggle, EKeys::P);
	Act(Acts, C::Rover, A::ReverseToggle, EKeys::R);
	Act(Acts, C::Rover, A::AutopilotToggle, EKeys::Y);
	Act(Acts, C::Rover, A::Interact, EKeys::E);
	Act(Acts, C::Rover, A::SystemsToggle, EKeys::H);
	Act(Acts, C::Rover, A::StabilizeToggle, EKeys::T);
	Act(Acts, C::Rover, A::ReturnToOrigin, EKeys::B);
	Act(Acts, C::Rover, A::ModeCycle, EKeys::V);
	Act(Acts, C::Rover, A::Interact, EKeys::Gamepad_FaceButton_Right);
	Act(Acts, C::Rover, A::SystemsToggle, EKeys::Gamepad_DPad_Up);
	Act(Acts, C::Rover, A::StabilizeToggle, EKeys::Gamepad_DPad_Right);
	Act(Acts, C::Rover, A::EngineToggle, EKeys::Gamepad_DPad_Down);
	Act(Acts, C::Rover, A::LightsToggle, EKeys::Gamepad_DPad_Left);
	Act(Acts, C::Rover, A::ParkingBrakeToggle, EKeys::Gamepad_FaceButton_Bottom);
	Act(Acts, C::Rover, A::ReverseToggle, EKeys::Gamepad_FaceButton_Left);

	// --- aircraft: W/S pitch, A/D roll, Q/E yaw, Shift/Ctrl throttle, Space brake ------------------
	Ax(Axes, C::Aircraft, X::Pitch, EKeys::W, -1.f);   // stick forward: nose down
	Ax(Axes, C::Aircraft, X::Pitch, EKeys::S, 1.f);
	Ax(Axes, C::Aircraft, X::Roll, EKeys::D, 1.f);
	Ax(Axes, C::Aircraft, X::Roll, EKeys::A, -1.f);
	Ax(Axes, C::Aircraft, X::Yaw, EKeys::E, 1.f);
	Ax(Axes, C::Aircraft, X::Yaw, EKeys::Q, -1.f);
	Ax(Axes, C::Aircraft, X::Throttle, EKeys::LeftShift, 1.f);
	Ax(Axes, C::Aircraft, X::Throttle, EKeys::LeftControl, -1.f);
	Ax(Axes, C::Aircraft, X::Brake, EKeys::SpaceBar, 1.f);
	Ax(Axes, C::Aircraft, X::Throttle, EKeys::Gamepad_RightTriggerAxis, 1.f);
	Ax(Axes, C::Aircraft, X::Throttle, EKeys::Gamepad_LeftTriggerAxis, -1.f);
	Ax(Axes, C::Aircraft, X::Yaw, EKeys::Gamepad_RightShoulder, 1.f);
	Ax(Axes, C::Aircraft, X::Yaw, EKeys::Gamepad_LeftShoulder, -1.f);
	Ax(Axes, C::Aircraft, X::Brake, EKeys::Gamepad_FaceButton_Bottom, 1.f);
	Act(Acts, C::Aircraft, A::EngineToggle, EKeys::I);
	Act(Acts, C::Aircraft, A::GearToggle, EKeys::G);
	Act(Acts, C::Aircraft, A::FlapsDown, EKeys::X);
	Act(Acts, C::Aircraft, A::FlapsUp, EKeys::Z);
	Act(Acts, C::Aircraft, A::LightsToggle, EKeys::L);
	Act(Acts, C::Aircraft, A::ParkingBrakeToggle, EKeys::P);
	Act(Acts, C::Aircraft, A::StabilizeToggle, EKeys::T);
	Act(Acts, C::Aircraft, A::AutopilotToggle, EKeys::R);
	Act(Acts, C::Aircraft, A::ThrottleCut, EKeys::BackSpace);
	Act(Acts, C::Aircraft, A::EngineToggle, EKeys::Gamepad_DPad_Down);
	Act(Acts, C::Aircraft, A::GearToggle, EKeys::Gamepad_DPad_Up);
	Act(Acts, C::Aircraft, A::FlapsDown, EKeys::Gamepad_DPad_Right);
	Act(Acts, C::Aircraft, A::FlapsUp, EKeys::Gamepad_DPad_Left);
	Act(Acts, C::Aircraft, A::AutopilotToggle, EKeys::Gamepad_FaceButton_Left);

	// --- rocket: mouse pitch/yaw, Q/E roll, W/S throttle, A/D lateral, Shift/Ctrl vertical,
	//     R stabilise / autopilot, F exit only when safe ---------------------------------------------
	Ax(Axes, C::Rocket, X::Roll, EKeys::E, 1.f);
	Ax(Axes, C::Rocket, X::Roll, EKeys::Q, -1.f);
	Ax(Axes, C::Rocket, X::Throttle, EKeys::W, 1.f);
	Ax(Axes, C::Rocket, X::Throttle, EKeys::S, -1.f);
	Ax(Axes, C::Rocket, X::Strafe, EKeys::D, 1.f);
	Ax(Axes, C::Rocket, X::Strafe, EKeys::A, -1.f);
	Ax(Axes, C::Rocket, X::Lift, EKeys::LeftShift, 1.f);
	Ax(Axes, C::Rocket, X::Lift, EKeys::LeftControl, -1.f);
	Ax(Axes, C::Rocket, X::Pitch, EKeys::Up, 1.f);
	Ax(Axes, C::Rocket, X::Pitch, EKeys::Down, -1.f);
	Ax(Axes, C::Rocket, X::Yaw, EKeys::Right, 1.f);
	Ax(Axes, C::Rocket, X::Yaw, EKeys::Left, -1.f);
	Ax(Axes, C::Rocket, X::Throttle, EKeys::Gamepad_RightTriggerAxis, 1.f);
	Ax(Axes, C::Rocket, X::Throttle, EKeys::Gamepad_LeftTriggerAxis, -1.f);
	Ax(Axes, C::Rocket, X::Roll, EKeys::Gamepad_RightShoulder, 1.f);
	Ax(Axes, C::Rocket, X::Roll, EKeys::Gamepad_LeftShoulder, -1.f);
	Act(Acts, C::Rocket, A::AutopilotToggle, EKeys::R);
	Act(Acts, C::Rocket, A::StabilizeToggle, EKeys::T);
	Act(Acts, C::Rocket, A::SystemsToggle, EKeys::O);
	Act(Acts, C::Rocket, A::Interact, EKeys::LeftMouseButton);
	Act(Acts, C::Rocket, A::Interact, EKeys::Gamepad_FaceButton_Bottom);
	Act(Acts, C::Rocket, A::EngineToggle, EKeys::I);
	Act(Acts, C::Rocket, A::GearToggle, EKeys::G);
	Act(Acts, C::Rocket, A::LandingAssist, EKeys::L);
	Act(Acts, C::Rocket, A::ModeCycle, EKeys::M);
	Act(Acts, C::Rocket, A::RCSToggle, EKeys::K);
	Act(Acts, C::Rocket, A::ThrottleCut, EKeys::X);
	Act(Acts, C::Rocket, A::AutopilotToggle, EKeys::Gamepad_FaceButton_Left);
	Act(Acts, C::Rocket, A::EngineToggle, EKeys::Gamepad_DPad_Down);
	Act(Acts, C::Rocket, A::SystemsToggle, EKeys::Gamepad_DPad_Up);
	Act(Acts, C::Rocket, A::LandingAssist, EKeys::Gamepad_DPad_Right);
	Act(Acts, C::Rocket, A::GearToggle, EKeys::Gamepad_DPad_Left);
	Act(Acts, C::Rocket, A::ThrottleCut, EKeys::Gamepad_FaceButton_Right);

	// --- drone: W/S forward, A/D strafe, Space/Ctrl climb, Q/E yaw, H return home -----------------
	Ax(Axes, C::Drone, X::Forward, EKeys::W, 1.f);
	Ax(Axes, C::Drone, X::Forward, EKeys::S, -1.f);
	Ax(Axes, C::Drone, X::Strafe, EKeys::D, 1.f);
	Ax(Axes, C::Drone, X::Strafe, EKeys::A, -1.f);
	Ax(Axes, C::Drone, X::Lift, EKeys::SpaceBar, 1.f);
	Ax(Axes, C::Drone, X::Lift, EKeys::LeftControl, -1.f);
	Ax(Axes, C::Drone, X::Yaw, EKeys::E, 1.f);
	Ax(Axes, C::Drone, X::Yaw, EKeys::Q, -1.f);
	Ax(Axes, C::Drone, X::Lift, EKeys::Gamepad_RightTriggerAxis, 1.f);
	Ax(Axes, C::Drone, X::Lift, EKeys::Gamepad_LeftTriggerAxis, -1.f);
	Act(Acts, C::Drone, A::EngineToggle, EKeys::I);
	Act(Acts, C::Drone, A::ReturnToOrigin, EKeys::H);
	Act(Acts, C::Drone, A::StabilizeToggle, EKeys::T);
	Act(Acts, C::Drone, A::EngineToggle, EKeys::Gamepad_DPad_Down);
	Act(Acts, C::Drone, A::ReturnToOrigin, EKeys::Gamepad_FaceButton_Left);
}

void UOdysseyInputBindings::PostInitProperties()
{
	Super::PostInitProperties();
	DefaultBindings(DefaultActions, DefaultAxes);
}

const TArray<FOdysseyActionKey>& UOdysseyInputBindings::GetActionKeys() const
{
	return ActionKeys.Num() > 0 ? ActionKeys : DefaultActions;
}

const TArray<FOdysseyAxisKey>& UOdysseyInputBindings::GetAxisKeys() const
{
	return AxisKeys.Num() > 0 ? AxisKeys : DefaultAxes;
}

void UOdysseyInputBindings::EnsureMaterialised()
{
	// The first remap copies the defaults into the editable lists.
	if (ActionKeys.Num() == 0) ActionKeys = DefaultActions;
	if (AxisKeys.Num() == 0) AxisKeys = DefaultAxes;
}

bool UOdysseyInputBindings::RebindAction(EOdysseyControlContext Context, EOdysseyControlAction Action, const FKey& NewKey)
{
	if (!NewKey.IsValid())
	{
		return false;
	}
	EnsureMaterialised();
	const bool bPad = NewKey.IsGamepadKey();
	bool bReplaced = false;
	for (FOdysseyActionKey& B : ActionKeys)
	{
		if (B.Context == Context && B.Action == Action && B.Key.IsGamepadKey() == bPad)
		{
			B.Key = NewKey;
			bReplaced = true;
			break;
		}
	}
	if (!bReplaced)
	{
		Act(ActionKeys, Context, Action, NewKey);
	}
	SaveConfig();  // user's Saved/Config/<Platform>/Input.ini (the shipped DefaultInput.ini is never rewritten)
	UE_LOG(LogOdysseyGameplay, Log, TEXT("rebound %s / %d -> %s"), *OdysseyGameplay::ContextName(Context), (int32)Action, *NewKey.ToString());
	return true;
}

bool UOdysseyInputBindings::RebindAxis(EOdysseyControlContext Context, EOdysseyVehicleAxis Axis, float Scale, const FKey& NewKey)
{
	if (!NewKey.IsValid())
	{
		return false;
	}
	EnsureMaterialised();
	const bool bPad = NewKey.IsGamepadKey();
	bool bReplaced = false;
	for (FOdysseyAxisKey& B : AxisKeys)
	{
		if (B.Context == Context && B.Axis == Axis && FMath::Sign(B.Scale) == FMath::Sign(Scale) && B.Key.IsGamepadKey() == bPad)
		{
			B.Key = NewKey;
			B.Scale = Scale;
			bReplaced = true;
			break;
		}
	}
	if (!bReplaced)
	{
		Ax(AxisKeys, Context, Axis, NewKey, Scale);
	}
	SaveConfig();
	return true;
}

void UOdysseyInputBindings::ResetToDefaults()
{
	ActionKeys.Reset();
	AxisKeys.Reset();
	SaveConfig();
}

TArray<FKey> UOdysseyInputBindings::KeysFor(EOdysseyControlContext Context, EOdysseyControlAction Action) const
{
	TArray<FKey> Out;
	for (const FOdysseyActionKey& B : GetActionKeys())
	{
		if (B.Action == Action && (B.Context == Context || B.Context == EOdysseyControlContext::None))
		{
			Out.Add(B.Key);
		}
	}
	return Out;
}
