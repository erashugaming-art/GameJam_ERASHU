#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "PondEnemy.generated.h"

UINTERFACE(BlueprintType, Blueprintable)
class ERASHUJAM_API UPondEnemy : public UInterface
{
    GENERATED_BODY()
};

class ERASHUJAM_API IPondEnemy
{
    GENERATED_BODY()

public:
    // Called by the encounter once the warned arrival's attack grace period ends.
    UFUNCTION(BlueprintImplementableEvent, Category="Pond Enemy")
    void OnPondCombatReady(FName VariantId);
};
