#include "EnemyEncounterSubsystem.h"

#include "EnemyEncounter.h"
#include "PondSpawnPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

bool UEnemyEncounterSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UEnemyEncounterSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    const FName MapName(*UGameplayStatics::GetCurrentLevelName(&World));
    if (World.GetNetMode() == NM_Client
        || !AutoStartMaps.Contains(MapName)
        || TActorIterator<AEnemyEncounter>(&World))
    {
        return;
    }

    AEnemyEncounter* Encounter = World.SpawnActorDeferred<AEnemyEncounter>(AEnemyEncounter::StaticClass(),
        FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Encounter)
    {
        return;
    }

    Encounter->EnemyClass = TSoftClassPtr<ACharacter>(FSoftObjectPath(
        TEXT("/Game/Developers/BeyzaNurKisliağıl/BeyzaBlueprints/Enemy/BP_EnemyCharacter.BP_EnemyCharacter_C")));
    Encounter->HealthClass = TSoftClassPtr<UActorComponent>(FSoftObjectPath(
        TEXT("/Game/Developers/BeyzaNurKisliağıl/BeyzaBlueprints/Enemy/BPC_Health.BPC_Health_C")));
    Encounter->bPrototypeAutoAttack = true;
    Encounter->bProvidePrototypeLimbManager = true;
    Encounter->bAllowDirectArenaMovement = true;
    Encounter->FinishSpawning(FTransform::Identity);
}

bool UEnemyEncounterSubsystem::ClaimEncounter(AEnemyEncounter* Encounter)
{
    if (ActiveEncounter.IsValid())
    {
        return ActiveEncounter.Get() == Encounter;
    }
    ActiveEncounter = Encounter;
    return true;
}

void UEnemyEncounterSubsystem::ReleaseEncounter(AEnemyEncounter* Encounter)
{
    if (ActiveEncounter == Encounter)
    {
        ActiveEncounter.Reset();
    }
}

void UEnemyEncounterSubsystem::RegisterPoint(APondSpawnPoint* Point)
{
    bHasAuthoredPoints = true;
    Points.AddUnique(Point);
}

void UEnemyEncounterSubsystem::UnregisterPoint(APondSpawnPoint* Point)
{
    Points.Remove(Point);
}
