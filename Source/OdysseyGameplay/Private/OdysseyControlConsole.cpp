#include "OdysseyControlConsole.h"

#include "Components/BoxComponent.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "OdysseyDrone.h"
#include "OdysseyGameplayTypes.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyRocket.h"
#include "OdysseyShapeKit.h"

#define LOCTEXT_NAMESPACE "OdysseyConsole"

namespace
{
	const FLinearColor CGraphite(0.05f, 0.06f, 0.07f);
	const FLinearColor CPanel(0.12f, 0.14f, 0.17f);
	const FLinearColor CIon(0.29f, 0.72f, 1.f);
	const FLinearColor CAmber(1.f, 0.55f, 0.08f);
	const FLinearColor CGreen(0.25f, 1.f, 0.45f);
	const FLinearColor CRed(1.f, 0.15f, 0.1f);
}

// ------------------------------------------------------------------------------------------------
// Console

AOdysseyControlConsole::AOdysseyControlConsole()
{
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetBoxExtent(FVector(35, 60, 60));
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);
	DisplayName = LOCTEXT("Console", "CONSOLE");
}

void AOdysseyControlConsole::BeginPlay()
{
	Super::BeginPlay();
	// pedestal + angled screen + status lamp (placeholder geometry; Body is the collision)
	OdysseyShapeKit::Add(this, Body, TEXT("Pedestal"), 0, FVector(0, 0, -10), FRotator::ZeroRotator, FVector(0.6f, 1.1f, 1.0f), CGraphite);
	Screen = OdysseyShapeKit::Add(this, Body, TEXT("Screen"), 0, FVector(-8, 0, 52), FRotator(-35, 0, 0), FVector(0.05f, 1.0f, 0.55f), CIon, false, 1.5f);
	Lamp = OdysseyShapeKit::Add(this, Body, TEXT("Lamp"), 2, FVector(0, 0, 85), FRotator::ZeroRotator, FVector(0.12f), CAmber, false, 3.f);
	Refresh();
}

void AOdysseyControlConsole::Refresh()
{
	const EOdysseyInteractionState S = GetInteractionState();
	OdysseyShapeKit::SetColor(Lamp, S == EOdysseyInteractionState::Locked || S == EOdysseyInteractionState::Unavailable ? CRed : (bOn ? CGreen : CAmber), 3.f);
	OdysseyShapeKit::SetColor(Screen, S == EOdysseyInteractionState::Unavailable ? CPanel : CIon, bOn ? 2.5f : 1.2f);
}

EOdysseyInteractionType AOdysseyControlConsole::GetInteractionType() const
{
	switch (Function)
	{
	case EOdysseyConsoleFunction::FloodLights: return EOdysseyInteractionType::Switch;
	case EOdysseyConsoleFunction::LaunchControl: return EOdysseyInteractionType::LaunchControl;
	default: return EOdysseyInteractionType::Console;
	}
}

FVector AOdysseyControlConsole::GetInteractionLocation() const
{
	return GetActorLocation() + GetActorForwardVector() * -40.f;  // the operator stands at the screen side (-X)
}

bool AOdysseyControlConsole::CanInteract(const AActor* Instigator, FText& OutReason) const
{
	if (bLocked)
	{
		OutReason = LockedReason.IsEmpty() ? FText::Format(LOCTEXT("Locked", "{0} locked"), DisplayName) : LockedReason;
		return false;
	}
	switch (Function)
	{
	case EOdysseyConsoleFunction::OpenGate:
		if (!Cast<AOdysseyHangarGate>(Target))
		{
			OutReason = LOCTEXT("NoGate", "No gate connected");
			return false;
		}
		break;
	case EOdysseyConsoleFunction::DroneStation:
	{
		const AOdysseyDrone* D = Cast<AOdysseyDrone>(Target);
		FText Why;
		if (!D || !D->CanPossess(nullptr, Why))
		{
			OutReason = D ? Why : LOCTEXT("NoDrone", "No drone linked");
			return false;
		}
		break;
	}
	case EOdysseyConsoleFunction::LaunchControl:
	{
		const AOdysseyRocket* R = Cast<AOdysseyRocket>(Target);
		if (!R || !R->IsControllable())
		{
			OutReason = LOCTEXT("NoRocket", "Launch vehicle unavailable");
			return false;
		}
		if (R->GetContact() == EOdysseyContactState::Airborne)
		{
			OutReason = LOCTEXT("InFlight", "Vehicle in flight");
			return false;
		}
		break;
	}
	default:
		break;
	}
	return true;
}

FText AOdysseyControlConsole::GetInteractionPrompt(const AActor* Instigator) const
{
	FText Reason;
	if (!CanInteract(Instigator, Reason))
	{
		return Reason;
	}
	switch (Function)
	{
	case EOdysseyConsoleFunction::OpenGate:
	{
		const AOdysseyHangarGate* G = Cast<AOdysseyHangarGate>(Target);
		return G && G->WantsOpen() ? LOCTEXT("CloseGate", "Close the hangar gate") : LOCTEXT("OpenGate", "Open the hangar gate");
	}
	case EOdysseyConsoleFunction::DroneStation: return LOCTEXT("FlyDrone", "Fly the inspection drone");
	case EOdysseyConsoleFunction::LaunchControl:
	{
		const AOdysseyRocket* R = Cast<AOdysseyRocket>(Target);
		return R && R->AreSystemsOnline() ? LOCTEXT("SysOff", "Launch control: power down vehicle systems") : LOCTEXT("SysOn", "Launch control: bring vehicle systems online");
	}
	default:
		return IOdysseyInteractable::GetInteractionPrompt(Instigator);
	}
}

EOdysseyInteractionState AOdysseyControlConsole::GetInteractionState() const
{
	if (bLocked) return EOdysseyInteractionState::Locked;
	if (Function == EOdysseyConsoleFunction::LaunchControl)
	{
		const AOdysseyRocket* R = Cast<AOdysseyRocket>(Target);
		if (!R) return EOdysseyInteractionState::Unavailable;
		if (R->GetPower() == EOdysseyPowerState::Starting) return EOdysseyInteractionState::Busy;
		return R->AreSystemsOnline() ? EOdysseyInteractionState::Active : EOdysseyInteractionState::Ready;
	}
	if (Function == EOdysseyConsoleFunction::OpenGate)
	{
		const AOdysseyHangarGate* G = Cast<AOdysseyHangarGate>(Target);
		if (!G) return EOdysseyInteractionState::Unavailable;
		if (!G->IsOpen() && !G->IsClosed()) return EOdysseyInteractionState::Busy;
		return G->IsOpen() ? EOdysseyInteractionState::Active : EOdysseyInteractionState::Ready;
	}
	return bOn ? EOdysseyInteractionState::Active : EOdysseyInteractionState::Ready;
}

bool AOdysseyControlConsole::BeginInteract(AActor* Instigator)
{
	FText Reason;
	if (!CanInteract(Instigator, Reason))
	{
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Warning, 0.5f);
		return false;
	}
	bool bOk = true;
	switch (Function)
	{
	case EOdysseyConsoleFunction::OpenGate:
		if (AOdysseyHangarGate* G = Cast<AOdysseyHangarGate>(Target))
		{
			G->Unlock();
			bOk = G->SetOpen(!G->WantsOpen());
			bOn = G->WantsOpen();
		}
		break;
	case EOdysseyConsoleFunction::FloodLights:
		bOn = !bOn;
		for (AActor* L : Lights)
		{
			if (!L) continue;
			TArray<ULightComponent*> Comps;
			L->GetComponents<ULightComponent>(Comps);
			for (ULightComponent* C : Comps) C->SetVisibility(bOn);
		}
		break;
	case EOdysseyConsoleFunction::DroneStation:
		if (UOdysseyPossessionManager* M = UOdysseyPossessionManager::FindFor(Instigator))
		{
			bOk = M->PossessRemote(Cast<APawn>(Target), Reason);
		}
		else
		{
			bOk = false;
		}
		break;
	case EOdysseyConsoleFunction::LaunchControl:
		if (AOdysseyRocket* R = Cast<AOdysseyRocket>(Target))
		{
			if (R->AreSystemsOnline() && !R->IsIgnited())
			{
				R->PowerDownSystems();
				bOn = false;
			}
			else
			{
				bOk = R->PowerUpSystems(Reason);
				bOn = bOk;
			}
		}
		break;
	default:
		bOn = !bOn;
		break;
	}
	if (bOk)
	{
		++UseCount;
		OnUsed.Broadcast(this, Instigator);
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Button, 1.f);
		UE_LOG(LogOdysseyGameplay, Log, TEXT("%s used by %s (%s)"), *DisplayName.ToString(), *GetNameSafe(Instigator), bOn ? TEXT("on") : TEXT("off"));
	}
	Refresh();
	return bOk;
}

// ------------------------------------------------------------------------------------------------
// Hangar gate

AOdysseyHangarGate::AOdysseyHangarGate()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void AOdysseyHangarGate::BeginPlay()
{
	Super::BeginPlay();
	const float HalfW = OpeningWidth * 0.5f;
	const float WallLen = FMath::Max(0.f, WallHalfSpan - HalfW);
	const FLinearColor Wall(0.32f, 0.34f, 0.37f), Door(0.55f, 0.57f, 0.6f), Stripe(0.95f, 0.65f, 0.1f);
	// side walls, posts and lintel (block the pawn; only the opening passes)
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		if (WallLen > 1.f)
		{
			OdysseyShapeKit::Add(this, Root, *FString::Printf(TEXT("Wall%d"), Side + 1), 0, FVector(0, Side * (HalfW + WallLen * 0.5f), Height * 0.5f), FRotator::ZeroRotator,
				FVector(0.5f, WallLen / 100.f, Height / 100.f), Wall, true);
		}
		OdysseyShapeKit::Add(this, Root, *FString::Printf(TEXT("Post%d"), Side + 1), 0, FVector(0, Side * (HalfW + 30.f), Height * 0.5f), FRotator::ZeroRotator,
			FVector(0.8f, 0.6f, Height / 100.f), Stripe, true);
	}
	OdysseyShapeKit::Add(this, Root, TEXT("Lintel"), 0, FVector(0, 0, Height + 40.f), FRotator::ZeroRotator, FVector(0.8f, (OpeningWidth + 120.f) / 100.f, 0.8f), Wall, true);
	PanelL = OdysseyShapeKit::Add(this, Root, TEXT("PanelL"), 0, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.3f, HalfW / 100.f, Height / 100.f), Door, true);
	PanelR = OdysseyShapeKit::Add(this, Root, TEXT("PanelR"), 0, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.3f, HalfW / 100.f, Height / 100.f), Door, true);
	Beacon = OdysseyShapeKit::Add(this, Root, TEXT("Beacon"), 2, FVector(-50.f, 0, Height + 110.f), FRotator::ZeroRotator, FVector(0.35f), FLinearColor(1.f, 0.1f, 0.05f), false, 4.f);
	ApplyPanels();
}

void AOdysseyHangarGate::ApplyPanels()
{
	const float HalfW = OpeningWidth * 0.5f;
	const float E = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);
	// each panel slides behind its wall (offset half a metre outward so they never intersect it)
	const float Slide = E * (HalfW + 20.f);
	if (PanelL) PanelL->SetRelativeLocation(FVector(E * 60.f, -HalfW * 0.5f - Slide, Height * 0.5f));
	if (PanelR) PanelR->SetRelativeLocation(FVector(E * 60.f, HalfW * 0.5f + Slide, Height * 0.5f));
	if (Beacon)
	{
		const FLinearColor C = bLocked ? FLinearColor(1.f, 0.1f, 0.05f) : (IsOpen() ? FLinearColor(0.2f, 1.f, 0.4f) : FLinearColor(1.f, 0.6f, 0.05f));
		OdysseyShapeKit::SetColor(Beacon, C, 4.f);
	}
}

bool AOdysseyHangarGate::SetOpen(bool bOpen)
{
	if (bLocked && bOpen)
	{
		return false;
	}
	if (bWantOpen != bOpen)
	{
		bWantOpen = bOpen;
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Door, bOpen ? 1.f : 0.f);
		UE_LOG(LogOdysseyGameplay, Log, TEXT("hangar gate %s"), bOpen ? TEXT("opening") : TEXT("closing"));
	}
	return true;
}

void AOdysseyHangarGate::Tick(float Dt)
{
	Super::Tick(Dt);
	const float Target = bWantOpen ? 1.f : 0.f;
	if (Alpha != Target)
	{
		float Next = FMath::FInterpConstantTo(Alpha, Target, Dt, 1.f / FMath::Max(0.1f, StrokeSeconds));
		if (!bWantOpen)
		{
			// never close onto someone standing in the opening
			const FVector C = GetActorLocation() + FVector(0, 0, Height * 0.4f);
			FCollisionQueryParams Q(SCENE_QUERY_STAT(OdysseyGateSafety), false, this);
			if (GetWorld()->OverlapBlockingTestByChannel(C, GetActorQuat(), ECC_Pawn,
				FCollisionShape::MakeBox(FVector(120.f, OpeningWidth * 0.5f * (1.f - Alpha) + 60.f, Height * 0.4f)), Q) && Alpha < 0.95f)
			{
				Next = Alpha;  // hold: the opening is occupied
			}
		}
		Alpha = Next;
		ApplyPanels();
	}
}

bool AOdysseyHangarGate::CanInteract(const AActor* Instigator, FText& OutReason) const
{
	if (bLocked)
	{
		OutReason = LOCTEXT("GateLocked", "Hangar gate locked — use the SURFACE OPS console");
		return false;
	}
	return true;
}

FText AOdysseyHangarGate::GetInteractionName() const
{
	return LOCTEXT("Gate", "hangar gate");
}

bool AOdysseyHangarGate::BeginInteract(AActor* Instigator)
{
	FText Reason;
	return CanInteract(Instigator, Reason) && SetOpen(!bWantOpen);
}

EOdysseyInteractionState AOdysseyHangarGate::GetInteractionState() const
{
	if (bLocked) return EOdysseyInteractionState::Locked;
	if (!IsOpen() && !IsClosed()) return EOdysseyInteractionState::Busy;
	return IsOpen() ? EOdysseyInteractionState::Active : EOdysseyInteractionState::Ready;
}

#undef LOCTEXT_NAMESPACE
