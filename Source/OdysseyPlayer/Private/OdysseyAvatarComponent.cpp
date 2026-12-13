#include "OdysseyAvatarComponent.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OdysseyAccountSubsystem.h"
#include "OdysseyCharacterSettings.h"
#include "OdysseyCrewAnimInstance.h"
#include "OdysseyPlayerCharacter.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyVehicleBase.h"
#include "GameFramework/PlayerController.h"
#include "OdysseySaveSubsystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyAvatar, Log, All);

namespace
{
	FSoftObjectPath CrewPath(const TCHAR* Part)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Characters/Master01/Meshes/SK_M01_%s.SK_M01_%s"), Part, Part));
	}

	struct FCrewFit
	{
		const TCHAR* Hair;
		float LegOffset;
		float Width;
	};
	// Keep the reference pose, suit, capsule and seat anchors common to the fleet.
	constexpr FCrewFit Fits[] = {
		{TEXT("short02"),0.f,1.f}, {TEXT("short04"),4.6f,1.055f},
		{TEXT("bob02"),-5.5f,.923f}, {TEXT("afro01"),1.9f,.965f},
		{TEXT("short03"),-2.7f,.946f}, {TEXT("short04"),2.8f,1.02f}
	};

	int32 IdentityOf(const FString& Preset)
	{
		for (int32 I=2; I<=UE_ARRAY_COUNT(Fits); ++I)
		{
			if (Preset == FString::Printf(TEXT("face_%02d"), I) ||
				Preset == FString::Printf(TEXT("ODYSSEY_CREW_%02d"), I)) return I;
		}
		return 1;
	}

	FSoftObjectPath CrewAsset(const TCHAR* Folder, const FString& Name)
	{
		return FSoftObjectPath(FString::Printf(TEXT("/Game/Characters/Crew/%s/%s.%s"),Folder,*Name,*Name));
	}

	TArray<FSoftObjectPath> IdentityPaths(int32 Number)
	{
		if (Number==1) return {CrewPath(TEXT("Head")),CrewPath(TEXT("Hair"))};
		TArray<FSoftObjectPath> Paths {
			CrewAsset(TEXT("Meshes"),FString::Printf(TEXT("SK_C%02d_Head"),Number)),
			CrewAsset(TEXT("Meshes"),FString::Printf(TEXT("SK_Hair_%s"),Fits[Number-1].Hair)),
			CrewAsset(TEXT("Materials"),FString::Printf(TEXT("MI_C%02d_Hair"),Number))
		};
#if PLATFORM_ANDROID || PLATFORM_IOS
		Paths.Add(CrewAsset(TEXT("Materials"),FString::Printf(TEXT("MI_C%02d_SkinLite"),Number)));
#endif
		return Paths;
	}

	const TCHAR* OutfitName(EOdysseyOutfit Outfit)
	{
		switch (Outfit)
		{
		case EOdysseyOutfit::EVA: return TEXT("EVA");
		case EOdysseyOutfit::Field: return TEXT("Field");
		case EOdysseyOutfit::Base: return TEXT("Base");
		default: return TEXT("Flight");
		}
	}

	// Engine basic-shape material colour parameter.
	const FName ShapeColorParam(TEXT("Color"));

	struct FPart { const TCHAR* Name; int32 Shape; FVector Location; FVector Scale; const TCHAR* ColorKey; };
	// Shape: 0 cylinder, 1 sphere, 2 cube. Capsule half-height 90 cm: feet at z = -90.
	const FPart GParts[] = {
		{ TEXT("Avatar_LegL"),     0, FVector(0.f, -11.f, -55.f), FVector(0.17f, 0.17f, 0.70f), TEXT("suitColor") },
		{ TEXT("Avatar_LegR"),     0, FVector(0.f,  11.f, -55.f), FVector(0.17f, 0.17f, 0.70f), TEXT("suitColor") },
		{ TEXT("Avatar_BootL"),    2, FVector(4.f, -11.f, -86.f), FVector(0.26f, 0.15f, 0.08f), TEXT("suitAccentColor") },
		{ TEXT("Avatar_BootR"),    2, FVector(4.f,  11.f, -86.f), FVector(0.26f, 0.15f, 0.08f), TEXT("suitAccentColor") },
		{ TEXT("Avatar_Torso"),    0, FVector(0.f, 0.f, 15.f),    FVector(0.50f, 0.40f, 0.72f), TEXT("suitColor") },
		{ TEXT("Avatar_Stripe"),   0, FVector(0.f, 0.f, 30.f),    FVector(0.52f, 0.42f, 0.06f), TEXT("suitAccentColor") },
		{ TEXT("Avatar_Backpack"), 2, FVector(-27.f, 0.f, 22.f),  FVector(0.16f, 0.40f, 0.50f), TEXT("suitAccentColor") },
		{ TEXT("Avatar_Helmet"),   1, FVector(0.f, 0.f, 70.f),    FVector(0.36f, 0.36f, 0.36f), TEXT("suitColor") },
		{ TEXT("Avatar_Visor"),    1, FVector(9.f, 0.f, 71.f),    FVector(0.22f, 0.28f, 0.20f), TEXT("visor") },
	};
	const FLinearColor VisorTint(0.02f, 0.05f, 0.09f);
}

UOdysseyAvatarComponent::UOdysseyAvatarComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	// Hard references from the CDO so the placeholder shapes are always cooked.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CylinderMesh = Cylinder.Object;
	SphereMesh = Sphere.Object;
	CubeMesh = Cube.Object;
	ShapeMaterial = Material.Object;
}

int32 UOdysseyAvatarComponent::MinLodForPreset(EOdysseyQualityPreset Preset, bool bMobile)
{
	switch (Preset)
	{
	case EOdysseyQualityPreset::Low: return 2;
	case EOdysseyQualityPreset::Balanced: return 1;
	case EOdysseyQualityPreset::High:
	case EOdysseyQualityPreset::Ultra: return 0;
	case EOdysseyQualityPreset::Auto:
	default: return bMobile ? 1 : 0;
	}
}

void UOdysseyAvatarComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UOdysseySettingsSubsystem* Settings = UOdysseySettingsSubsystem::Get(this))
	{
		Settings->OnChanged.AddUniqueDynamic(this, &UOdysseyAvatarComponent::HandleSettingsChanged);
	}
	Refresh();
}

void UOdysseyAvatarComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HiddenFor.IsValid())
	{
		for (auto* Part : {Head.Get(), Hair.Get(), HelmetShell.Get(), Visor.Get()})
			HiddenFor->HiddenPrimitiveComponents.Remove(Part);
	}
	HiddenFor.Reset();
	bLocalHeadHidden = false;
	if (WardrobeHandle.IsValid()) WardrobeHandle->CancelHandle();
	if (IdentityHandle.IsValid()) IdentityHandle->CancelHandle();
	if (LoadHandle.IsValid())
	{
		LoadHandle->CancelHandle();
		LoadHandle.Reset();
	}
	if (UOdysseySettingsSubsystem* Settings = UOdysseySettingsSubsystem::Get(this))
	{
		Settings->OnChanged.RemoveDynamic(this, &UOdysseyAvatarComponent::HandleSettingsChanged);
	}
	Super::EndPlay(Reason);
}

FOdysseyAvatarSpec UOdysseyAvatarComponent::ResolveSpec() const
{
	if (const UOdysseyAccountSubsystem* Account = UOdysseyAccountSubsystem::Get(this))
	{
		if (Account->IsSignedIn() && Account->GetCachedProfile().IsValid())
		{
			const TSharedPtr<FJsonObject>* Avatar = nullptr;
			if (Account->GetCachedProfile()->TryGetObjectField(TEXT("avatar"), Avatar)) return FOdysseyAvatarSpec::FromJson(*Avatar);
		}
	}
	if (const UOdysseySaveSubsystem* Saves = UOdysseySaveSubsystem::Get(this))
	{
		return FOdysseyAvatarSpec::FromMap(Saves->GetData().Avatar);
	}
	return FOdysseyAvatarSpec();
}

void UOdysseyAvatarComponent::Refresh()
{
	ApplySpec(ResolveSpec());
}

void UOdysseyAvatarComponent::ApplySpec(const FOdysseyAvatarSpec& NewSpec)
{
	Spec = NewSpec;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (Body && Body->GetSkeletalMeshAsset())
	{
		ClearPlaceholder();
		if (Head) RequestIdentity();
		ApplyColors();
		ApplyLod();
		return;
	}
	RequestMesh();
}

bool UOdysseyAvatarComponent::SelectCrew(int32 Number)
{
	if (Number<1 || Number>UE_ARRAY_COUNT(Fits)) return false;
	FOdysseyAvatarSpec Next = Spec;
	Next.FacePreset = FString::Printf(TEXT("ODYSSEY_CREW_%02d"), Number);
	ApplySpec(Next);
	return true;
}

float UOdysseyAvatarComponent::LegOffsetCm() const { return Fits[CrewNumber-1].LegOffset; }
float UOdysseyAvatarComponent::ShoulderScale() const { return Fits[CrewNumber-1].Width; }

void UOdysseyAvatarComponent::RequestIdentity()
{
	if (IdentityHandle.IsValid())
	{
		IdentityHandle->CancelHandle();
		IdentityHandle.Reset();
	}
	const int32 Desired = IdentityOf(Spec.FacePreset);
	if (Desired==CrewNumber) return;
	IdentityHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(IdentityPaths(Desired),
		FStreamableDelegate::CreateUObject(this, &UOdysseyAvatarComponent::IdentityReady));
}

void UOdysseyAvatarComponent::IdentityReady()
{
	const TSharedPtr<FStreamableHandle> KeepAlive = MoveTemp(IdentityHandle);
	const int32 Desired = IdentityOf(Spec.FacePreset);
	const auto Paths = IdentityPaths(Desired);
	auto* FaceAsset = Cast<USkeletalMesh>(Paths[0].ResolveObject());
	auto* HairAsset = Cast<USkeletalMesh>(Paths[1].ResolveObject());
	auto* Body = CastChecked<ACharacter>(GetOwner())->GetMesh();
	if (!Head || !Hair || !FaceAsset || !HairAsset || !Body->GetSkeletalMeshAsset() ||
		FaceAsset->GetSkeleton()!=Body->GetSkeletalMeshAsset()->GetSkeleton() ||
		HairAsset->GetSkeleton()!=FaceAsset->GetSkeleton())
	{
		UE_LOG(LogOdysseyAvatar, Warning, TEXT("Incomplete crew identity %d. Keeping previous selection."),Desired);
		return;
	}
	CrewNumber = Desired;
	Head->EmptyOverrideMaterials();
	Hair->EmptyOverrideMaterials();
	Head->SetSkeletalMeshAsset(FaceAsset);
	Hair->SetSkeletalMeshAsset(HairAsset);
	Head->SetLeaderPoseComponent(Body,true);
	Hair->SetLeaderPoseComponent(Body,true);
	Hair->SetVisibility(CurrentHelmet==EOdysseyHelmet::Off);
	ApplyColors();
	ApplyLod();
}

void UOdysseyAvatarComponent::RequestMesh()
{
	const UOdysseyCharacterSettings* Config = GetDefault<UOdysseyCharacterSettings>();
	if (Config->PlayerMesh.IsNull())
	{
		if (Config->bPlaceholderWhenNoMesh) BuildPlaceholder();
		return;
	}
	if (LoadHandle.IsValid() && LoadHandle->IsLoadingInProgress()) LoadHandle->CancelHandle();
	TArray<FSoftObjectPath> Paths { Config->PlayerMesh.ToSoftObjectPath() };
	if (Config->PlayerMesh.ToSoftObjectPath() == CrewPath(TEXT("Flight")))
	{
		Paths.Append(IdentityPaths(IdentityOf(Spec.FacePreset)));
	}
	if (!Config->PlayerAnimClass.IsNull()) Paths.Add(Config->PlayerAnimClass.ToSoftObjectPath());
	// Placeholder while the mesh streams in (it may live in a later Play Asset Delivery pack).
	if (Config->bPlaceholderWhenNoMesh) BuildPlaceholder();
	LoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateUObject(this, &UOdysseyAvatarComponent::OnMeshLoaded));
}

void UOdysseyAvatarComponent::OnMeshLoaded()
{
	const TSharedPtr<FStreamableHandle> KeepAlive = MoveTemp(LoadHandle);
	const UOdysseyCharacterSettings* Config = GetDefault<UOdysseyCharacterSettings>();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMesh* Mesh = Config->PlayerMesh.Get();
	if (!Character || !Mesh)
	{
		UE_LOG(LogOdysseyAvatar, Warning, TEXT("Player mesh %s unavailable; keeping the placeholder."), *Config->PlayerMesh.ToString());
		return;
	}
	USkeletalMeshComponent* Body = Character->GetMesh();
	Body->SetSkeletalMeshAsset(Mesh);
	Body->SetRelativeLocationAndRotation(Config->MeshOffset, Config->MeshRotation);
	if (UClass* Anim = Config->PlayerAnimClass.Get())
	{
		Body->SetAnimInstanceClass(Anim);
	}
	else if (Config->PlayerMesh.ToSoftObjectPath() == CrewPath(TEXT("Flight")))
	{
		Body->SetAnimInstanceClass(UOdysseyCrewAnimInstance::StaticClass());
	}
	ClearPlaceholder();
	if (Config->PlayerMesh.ToSoftObjectPath() == CrewPath(TEXT("Flight")))
	{
		AttachCrewParts();
	}
	ApplyColors();
	ApplyLod();
}

void UOdysseyAvatarComponent::AttachCrewParts()
{
	auto* Character = CastChecked<ACharacter>(GetOwner());
	auto* Body = Character->GetMesh();
	const int32 Desired = IdentityOf(Spec.FacePreset);
	const auto Paths = IdentityPaths(Desired);
	auto* FaceAsset = Cast<USkeletalMesh>(Paths[0].ResolveObject());
	auto* HairAsset = Cast<USkeletalMesh>(Paths[1].ResolveObject());
	if (!FaceAsset || !HairAsset) return;
	CrewNumber = Desired;
	auto CreatePart = [&](const TCHAR* Name, USkeletalMesh* Asset)
	{
		auto* Part = NewObject<USkeletalMeshComponent>(Character, FName(Name));
		Part->SetupAttachment(Body);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetGenerateOverlapEvents(false);
		Part->SetSkeletalMeshAsset(Asset);
		Part->RegisterComponent();
		Part->SetLeaderPoseComponent(Body);
		Part->bSyncAttachParentLOD = true;
		return Part;
	};
	Head = CreatePart(TEXT("CrewHead"), FaceAsset);
	Hair = CreatePart(TEXT("CrewHair"), HairAsset);
	HelmetShell = CreatePart(TEXT("CrewHelmet"), nullptr);
	Visor = CreatePart(TEXT("CrewVisor"), nullptr);
	Body->ComponentTags.AddUnique(TEXT("Odyssey.Seated"));
	Body->SetOwnerNoSee(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// Use the reference toe direction to accommodate the FBX scene basis without moving the capsule.
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	auto Rest = [&](FName Bone)
	{
		FTransform Transform = FTransform::Identity;
		for (int32 Index = Skeleton.FindBoneIndex(Bone); Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
			Transform *= Skeleton.GetRefBonePose()[Index];
		return Transform.GetLocation();
	};
	const FVector Toes = (Rest(TEXT("ball_l")) + Rest(TEXT("ball_r"))) - (Rest(TEXT("foot_l")) + Rest(TEXT("foot_r")));
	Body->SetRelativeRotation(FRotator(0, -Toes.Rotation().Yaw, 0));
	if (auto* Vehicle = Cast<AOdysseyVehicleBase>(Character->GetAttachParentActor()))
	{
		Character->SetActorTransform(Vehicle->GetSeatedCharacterTransform(), false, nullptr, ETeleportType::TeleportPhysics);
		Character->SetActorHiddenInGame(false);
	}
	if (RequestedOutfit != CurrentOutfit || RequestedHelmet != CurrentHelmet) Wear(RequestedOutfit, RequestedHelmet);
	if (const auto* Player = Cast<AOdysseyPlayerCharacter>(Character)) UpdateLocalView(Player->bFirstPersonView);
}

void UOdysseyAvatarComponent::Wear(EOdysseyOutfit Outfit, EOdysseyHelmet Helmet)
{
	RequestedOutfit = Outfit;
	RequestedHelmet = Helmet;
	if (!HasCrewBody()) return;
	if (WardrobeHandle.IsValid()) WardrobeHandle->CancelHandle();
	TArray<FSoftObjectPath> Paths { CrewPath(OutfitName(Outfit)) };
	if (Helmet != EOdysseyHelmet::Off) Paths.Add(CrewPath(TEXT("Helmet")));
	if (Helmet == EOdysseyHelmet::Sealed) Paths.Add(CrewPath(TEXT("Visor")));
	WardrobeHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths,
		FStreamableDelegate::CreateUObject(this, &UOdysseyAvatarComponent::OutfitReady));
}

void UOdysseyAvatarComponent::OutfitReady()
{
	const TSharedPtr<FStreamableHandle> KeepAlive = MoveTemp(WardrobeHandle);
	auto* Body = CastChecked<ACharacter>(GetOwner())->GetMesh();
	auto* Garment = Cast<USkeletalMesh>(CrewPath(OutfitName(RequestedOutfit)).ResolveObject());
	auto* Shell = RequestedHelmet != EOdysseyHelmet::Off ? Cast<USkeletalMesh>(CrewPath(TEXT("Helmet")).ResolveObject()) : nullptr;
	auto* Glass = RequestedHelmet == EOdysseyHelmet::Sealed ? Cast<USkeletalMesh>(CrewPath(TEXT("Visor")).ResolveObject()) : nullptr;
	if (!Garment || (RequestedHelmet != EOdysseyHelmet::Off && !Shell) || (RequestedHelmet == EOdysseyHelmet::Sealed && !Glass))
	{
		UE_LOG(LogOdysseyAvatar, Warning, TEXT("Could not stream complete crew outfit. Keeping previous fit."));
		return;
	}
	Body->EmptyOverrideMaterials();
	Body->SetSkeletalMesh(Garment, false);
	HelmetShell->SetSkeletalMeshAsset(Shell);
	Visor->SetSkeletalMeshAsset(Glass);
	for (auto* Part : {Head.Get(), Hair.Get(), HelmetShell.Get(), Visor.Get()})
		Part->SetLeaderPoseComponent(Body, true);
	Hair->SetVisibility(!Shell);
	CurrentOutfit = RequestedOutfit;
	CurrentHelmet = RequestedHelmet;
	ApplyColors();
	ApplyLod();
}

void UOdysseyAvatarComponent::UpdateLocalView(bool bFirstPerson)
{
	if (!Head) return;
	const auto* Character = CastChecked<ACharacter>(GetOwner());
	const auto* Vehicle = Cast<AOdysseyVehicleBase>(Character->GetAttachParentActor());
	auto* PC = Cast<APlayerController>(Vehicle ? Vehicle->GetController() : Character->GetController());
	const auto* Camera = PC ? Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager) : nullptr;
	const bool bCockpit = Vehicle && Camera && (Camera->GetActiveKind() == EOdysseyCameraKind::RocketCockpit ||
		(Camera->GetActiveKind() == EOdysseyCameraKind::VehicleCockpit && Camera->GetActiveProfileId() != TEXT("passenger")));
	const bool bInTransit = Vehicle && Character->GetController();
	if (bInTransit) PC = Cast<APlayerController>(Character->GetController());
	const bool bHide = PC && PC->IsLocalController() && (Vehicle && !bInTransit ? bCockpit : bFirstPerson);
	if (bLocalHeadHidden == bHide && (!bHide || HiddenFor.Get() == PC)) return;
	for (auto* Part : {Head.Get(), Hair.Get(), HelmetShell.Get(), Visor.Get()})
	{
		if (HiddenFor.IsValid()) HiddenFor->HiddenPrimitiveComponents.Remove(Part);
		if (bHide) PC->HiddenPrimitiveComponents.AddUnique(Part);
	}
	HiddenFor = bHide ? PC : nullptr;
	bLocalHeadHidden = bHide;
}

void UOdysseyAvatarComponent::SetExpression(float Smile, float Concern, float JawOpen, float Rounded)
{
	if (!Head) return;
	Head->SetMorphTarget(TEXT("Smile"), FMath::Clamp(Smile, 0.f, 1.f));
	Head->SetMorphTarget(TEXT("Concern"), FMath::Clamp(Concern, 0.f, 1.f));
	Head->SetMorphTarget(TEXT("JawOpen"), FMath::Clamp(JawOpen, 0.f, 1.f));
	Head->SetMorphTarget(TEXT("Rounded"), FMath::Clamp(Rounded, 0.f, 1.f));
}

void UOdysseyAvatarComponent::ReachFor(const FVector& WorldTarget)
{
	ReachPoint = WorldTarget;
	ReachTime = .65f;
}

bool UOdysseyAvatarComponent::GetReach(FVector& Target, float& Alpha) const
{
	Target = ReachPoint;
	Alpha = FMath::Clamp(FMath::Min(ReachTime, .65f - ReachTime) / .23f, 0.f, 1.f);
	return Alpha > 0.f;
}

void UOdysseyAvatarComponent::UpdateCrew(float DeltaTime, bool bFirstPerson)
{
	if (!Head) return;
	UpdateLocalView(bFirstPerson);
	ReachTime = FMath::Max(0.f, ReachTime - DeltaTime);
	NextBlink -= DeltaTime;
	if (NextBlink > .21f) return;
	const float Blink = FMath::Clamp(FMath::Min((.21f - NextBlink) / .074f, NextBlink / .136f), 0.f, 1.f);
	Head->SetMorphTarget(TEXT("Blink_L"), Blink);
	Head->SetMorphTarget(TEXT("Blink_R"), Blink);
	if (NextBlink <= 0.f) NextBlink = FMath::FRandRange(2.3f, 5.1f);
}

void UOdysseyAvatarComponent::BuildPlaceholder()
{
	if (bPlaceholder || !HasPlaceholderAssets()) return;
	AActor* Owner = GetOwner();
	USceneComponent* Root = Owner ? Owner->GetRootComponent() : nullptr;
	if (!Root) return;
	for (const FPart& P : GParts)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, FName(P.Name));
		C->SetStaticMesh(P.Shape == 0 ? CylinderMesh.Get() : P.Shape == 1 ? SphereMesh.Get() : CubeMesh.Get());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->CastShadow = true;
		C->ComponentTags.Add(FName(P.ColorKey));
		C->SetupAttachment(Root);
		C->SetRelativeLocation(P.Location);
		C->SetRelativeScale3D(P.Scale);
		C->RegisterComponent();
		C->CreateDynamicMaterialInstance(0, ShapeMaterial);
		PlaceholderParts.Add(C);
	}
	bPlaceholder = true;
	ApplyColors();
}

void UOdysseyAvatarComponent::ClearPlaceholder()
{
	for (UStaticMeshComponent* C : PlaceholderParts)
	{
		if (C) C->DestroyComponent();
	}
	PlaceholderParts.Reset();
	bPlaceholder = false;
}

void UOdysseyAvatarComponent::ApplyColors()
{
	const FLinearColor White(0.8f, 0.82f, 0.85f);
	if (bPlaceholder)
	{
		for (UStaticMeshComponent* C : PlaceholderParts)
		{
			if (!C || C->ComponentTags.Num() == 0) continue;
			const FString Key = C->ComponentTags[0].ToString();
			const FString* Hex = Spec.Find(Key);
			const FLinearColor Color = Hex ? FOdysseyAvatarSpec::ParseColor(*Hex, White) : VisorTint;
			if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0)))
			{
				Mid->SetVectorParameterValue(ShapeColorParam, Color);
			}
		}
		return;
	}
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (!Body) return;
	const UOdysseyCharacterSettings* Config = GetDefault<UOdysseyCharacterSettings>();
	if (HasCrewBody())
	{
		const FOdysseyAvatarSpec Defaults;
		for (auto* Part : {Body, Head.Get(), Hair.Get(), HelmetShell.Get()})
		{
			if (!Part->GetSkeletalMeshAsset()) continue;
			for (const TPair<FName, FString>& Slot : Config->SlotColorKeys)
			{
				const int32 Index = Part->GetMaterialIndex(Slot.Key);
				const FString* Hex = Spec.Find(Slot.Value);
				const FString* Default = Defaults.Find(Slot.Value);
				if (Index == INDEX_NONE || !Hex || !Default) continue;
				UMaterialInterface* Base = Part->GetSkeletalMeshAsset()->GetMaterials()[Index].MaterialInterface;
				if (CrewNumber>1 && Slot.Key == TEXT("Skin"))
				{
					// Bare hands on the Base uniform share the selected head's complexion.
					const int32 Skin = Head->GetMaterialIndex(TEXT("Skin"));
					if (Skin!=INDEX_NONE) Base = Head->GetSkeletalMeshAsset()->GetMaterials()[Skin].MaterialInterface;
				}
				if (CrewNumber>1 && Slot.Key == TEXT("Hair"))
				{
					if (auto* Dye = Cast<UMaterialInterface>(IdentityPaths(CrewNumber)[2].TryLoad())) Base = Dye;
				}
#if PLATFORM_ANDROID || PLATFORM_IOS
				if (CrewNumber>1 && Slot.Key == TEXT("Skin"))
				{
					if (auto* Lite = Cast<UMaterialInterface>(IdentityPaths(CrewNumber).Last().TryLoad())) Base = Lite;
				}
				else if (Slot.Key == TEXT("Skin") || Slot.Key == TEXT("Suit"))
				{
					const FString Path = FString::Printf(TEXT("/Game/Characters/Master01/Materials/MI_M01_%sLite.MI_M01_%sLite"),
						*Slot.Key.ToString(), *Slot.Key.ToString());
					if (auto* Lite = LoadObject<UMaterialInterface>(nullptr, *Path)) Base = Lite;
				}
#endif
				Part->SetMaterial(Index, Base);
				if (*Hex == *Default) continue;
				if (auto* MID = Part->CreateDynamicMaterialInstance(Index, Base))
				{
					MID->SetVectorParameterValue(Config->ColorParameter, FOdysseyAvatarSpec::ParseColor(*Hex, White));
				}
			}
		}
		return;
	}
	for (const TPair<FName, FString>& Slot : Config->SlotColorKeys)
	{
		const int32 Index = Body->GetMaterialIndex(Slot.Key);
		const FString* Hex = Spec.Find(Slot.Value);
		if (Index == INDEX_NONE || !Hex) continue;
		if (UMaterialInstanceDynamic* Mid = Body->CreateDynamicMaterialInstance(Index))
		{
			Mid->SetVectorParameterValue(Config->ColorParameter, FOdysseyAvatarSpec::ParseColor(*Hex, White));
		}
	}
}

void UOdysseyAvatarComponent::ApplyLod()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (!Body || !Body->GetSkeletalMeshAsset()) return;
	const UOdysseySettingsSubsystem* Settings = UOdysseySettingsSubsystem::Get(this);
	const EOdysseyQualityPreset Preset = Settings ? Settings->GetSettings().Preset : EOdysseyQualityPreset::Auto;
	const bool bMobile = PLATFORM_ANDROID || PLATFORM_IOS;
	const int32 LodCount = Body->GetSkeletalMeshAsset()->GetLODNum();
	const int32 Floor = HasCrewBody() && bMobile ? 2 : MinLodForPreset(Preset, bMobile);
	for (auto* Part : {Body, Head.Get(), Hair.Get(), HelmetShell.Get(), Visor.Get()})
	{
		if (!Part || !Part->GetSkeletalMeshAsset()) continue;
		Part->OverrideMinLOD(FMath::Clamp(Floor, 0, FMath::Max(0, LodCount - 1)));
	}
}

void UOdysseyAvatarComponent::HandleSettingsChanged()
{
	ApplyLod();
}
