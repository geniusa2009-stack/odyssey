#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "OdysseyCrewAnimInstance.generated.h"

// The native pose graph is shared by all four modular outfits. Only PreUpdate reads the world.
UCLASS(Transient, Blueprintable)
class ODYSSEYPLAYER_API UOdysseyCrewAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;
};
