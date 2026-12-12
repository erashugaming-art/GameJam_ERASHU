#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EnemyEncounterSubsystem.generated.h"

class AEnemyEncounter;
class APondSpawnPoint;

UCLASS(Config=Game)
class UEnemyEncounterSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void OnWorldBeginPlay(UWorld& World) override;

    bool ClaimEncounter(AEnemyEncounter* Encounter);
    AEnemyEncounter* GetActiveEncounter() const { return ActiveEncounter.Get(); }
    void ReleaseEncounter(AEnemyEncounter* Encounter);
    void RegisterPoint(APondSpawnPoint* Point);
    void UnregisterPoint(APondSpawnPoint* Point);
    const TArray<TWeakObjectPtr<APondSpawnPoint>>& GetPoints() const { return Points; }
    bool UsesAuthoredPoints() const { return bHasAuthoredPoints; }

private:
    TWeakObjectPtr<AEnemyEncounter> ActiveEncounter;
    TArray<TWeakObjectPtr<APondSpawnPoint>> Points;
    bool bHasAuthoredPoints = false;

    UPROPERTY(Config)
    TArray<FName> AutoStartMaps;
};
