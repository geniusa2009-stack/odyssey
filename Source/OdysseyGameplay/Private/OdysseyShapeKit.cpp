#include "OdysseyShapeKit.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	UStaticMesh* Mesh(int32 Shape)
	{
		static UStaticMesh* Cache[4] = {};
		static const TCHAR* Paths[4] = {TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
			TEXT("/Engine/BasicShapes/Sphere.Sphere"), TEXT("/Engine/BasicShapes/Cone.Cone")};
		Shape = FMath::Clamp(Shape, 0, 3);
		if (!Cache[Shape])
		{
			Cache[Shape] = LoadObject<UStaticMesh>(nullptr, Paths[Shape]);
			if (Cache[Shape]) Cache[Shape]->AddToRoot();  // engine content, lives for the session
		}
		return Cache[Shape];
	}

	UMaterialInterface* Material()
	{
		static UMaterialInterface* Cache = nullptr;
		if (!Cache)
		{
			Cache = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			if (Cache) Cache->AddToRoot();
		}
		return Cache;
	}
}

namespace OdysseyShapeKit
{
	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, FName Name, int32 Shape, const FVector& Loc, const FRotator& Rot,
		const FVector& ScaleM, const FLinearColor& Color, bool bCollision, float Emissive)
	{
		if (!Owner)
		{
			return nullptr;
		}
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, Name);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
		C->SetStaticMesh(Mesh(Shape));
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetRelativeScale3D(ScaleM);
		C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bCollision)
		{
			C->SetCollisionProfileName(TEXT("BlockAll"));
		}
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		SetColor(C, Color, Emissive);
		return C;
	}

	void SetColor(UStaticMeshComponent* Part, const FLinearColor& Color, float Emissive)
	{
		if (!Part || !Material())
		{
			return;
		}
		UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
		if (!Mid)
		{
			Mid = Part->CreateDynamicMaterialInstance(0, Material());
		}
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color * (1.f + Emissive));
		}
	}
}
