#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PondSpawnData.h"
#include "PondSpawnPoint.generated.h"

class APhysicsVolume;

UCLASS(Blueprintable)
class ERASHUJAM_API APondSpawnPoint : public AActor
{
    GENERATED_BODY()

public:
    APondSpawnPoint();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") FName Route;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") FName Region;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") bool bAllowSpawn = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") bool bEscapeAnchor = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn", meta=(EditCondition="bEscapeAnchor"))
    bool bAllowGroundEscape = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") TArray<EPondEnemyFamily> Families;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") TArray<EPondSpawnSurface> Surfaces;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") TObjectPtr<APhysicsVolume> WaterVolume;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
};
