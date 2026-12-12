#include "PondSpawnPoint.h"

#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "EnemyEncounterSubsystem.h"
#include "Engine/World.h"

APondSpawnPoint::APondSpawnPoint()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
#if WITH_EDITORONLY_DATA
    UArrowComponent* Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
    if (Arrow)
    {
        Arrow->SetupAttachment(GetRootComponent());
    }
#endif
}

void APondSpawnPoint::BeginPlay()
{
    Super::BeginPlay();
    if (UEnemyEncounterSubsystem* Subsystem = GetWorld()->GetSubsystem<UEnemyEncounterSubsystem>())
    {
        Subsystem->RegisterPoint(this);
    }
}

void APondSpawnPoint::EndPlay(EEndPlayReason::Type Reason)
{
    if (UEnemyEncounterSubsystem* Subsystem = GetWorld()->GetSubsystem<UEnemyEncounterSubsystem>())
    {
        Subsystem->UnregisterPoint(this);
    }
    Super::EndPlay(Reason);
}
