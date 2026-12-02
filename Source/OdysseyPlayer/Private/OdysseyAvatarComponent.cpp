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
#include "OdysseySaveSubsystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyAvatar, Log, All);

namespace
{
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
		ApplyColors();
		ApplyLod();
		return;
	}
	RequestMesh();
}

void UOdysseyAvatarComponent::RequestMesh()
{
	const UOdysseyCharacterSettings* Config = GetDefault<UOdysseyCharacterSettings>();
	if (Config->PlayerMesh.IsNull())
	{
		if (Config->bPlaceholderWhenNoMesh) BuildPlaceholder();
		return;
	}
	if (LoadHandle.IsValid() && LoadHandle->IsLoadingInProgress()) return;
	TArray<FSoftObjectPath> Paths { Config->PlayerMesh.ToSoftObjectPath() };
	if (!Config->PlayerAnimClass.IsNull()) Paths.Add(Config->PlayerAnimClass.ToSoftObjectPath());
	// Placeholder while the mesh streams in (it may live in a later Play Asset Delivery pack).
	if (Config->bPlaceholderWhenNoMesh) BuildPlaceholder();
	LoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateUObject(this, &UOdysseyAvatarComponent::OnMeshLoaded));
}

void UOdysseyAvatarComponent::OnMeshLoaded()
{
	LoadHandle.Reset();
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
	ClearPlaceholder();
	ApplyColors();
	ApplyLod();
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
	Body->bOverrideMinLod = true;
	Body->SetMinLOD(FMath::Clamp(MinLodForPreset(Preset, bMobile), 0, FMath::Max(0, LodCount - 1)));
}

void UOdysseyAvatarComponent::HandleSettingsChanged()
{
	ApplyLod();
}
