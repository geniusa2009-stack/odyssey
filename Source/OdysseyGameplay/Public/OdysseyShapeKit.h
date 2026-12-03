// Tinted engine basic shapes for placeholder geometry built at runtime (consoles, the hangar gate,
// the surface complex). Shapes: 0 cube, 1 cylinder, 2 sphere, 3 cone; scale in metres (1 = 100 cm).
#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;
class USceneComponent;

namespace OdysseyShapeKit
{
	ODYSSEYGAMEPLAY_API UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, FName Name, int32 Shape, const FVector& Loc,
		const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color, bool bCollision = false, float Emissive = 0.f);
	ODYSSEYGAMEPLAY_API void SetColor(UStaticMeshComponent* Part, const FLinearColor& Color, float Emissive = 0.f);
}
