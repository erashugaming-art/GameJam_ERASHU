#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PondSpawnLocations.h"
#include "PondThreatLedger.h"
#include "TimerManager.h"
#include "PondSpawnDirector.generated.h"

class AEnemyEncounter;
class UNiagaraComponent;
class UPondSpawnWarningWidget;

UCLASS()
class UPondSpawnDirector : public UActorComponent
{
    GENERATED_BODY()

public:
    void Prepare(AEnemyEncounter& InEncounter, const FPondSpawnSettings& InSettings,
        const TArray<FEncounterEnemyVariant>& InVariants, TSubclassOf<ACharacter> DefaultClass);
    void Start(ACharacter& InPlayer);
    void SuspendForUpgrade();
    void ResumeAfterUpgrade();
    void Stop();

    int32 TrackExisting();
    void Release(int32 Id) { Threat.Release(Id); }
    int32 GetReservedThreat() const { return Threat.GetReservedPoints(); }
    int32 GetActiveThreat() const { return Threat.GetActivePoints(); }

private:
    friend class FPondSpawnFlowTest;

    struct FMember
    {
        FPondEntry Entry;
        int32 VariantIndex = INDEX_NONE;
        FPondSpawnWarning Warning;
        TWeakObjectPtr<UNiagaraComponent> Effect;
        bool bAnnounced = false;
    };

    struct FGroup
    {
        TArray<FMember> Members;
        FTimerHandle Timer;
    };

    UPROPERTY() TObjectPtr<AEnemyEncounter> Encounter;
    UPROPERTY() FPondSpawnSettings Settings;
    UPROPERTY() TArray<FEncounterEnemyVariant> Variants;
    UPROPERTY() TArray<TSubclassOf<ACharacter>> Classes;
    UPROPERTY() TObjectPtr<UPondSpawnWarningWidget> WarningWidget;
    TWeakObjectPtr<ACharacter> Player;
    FPondThreatLedger Threat;
    TMap<int32, FGroup> Pending;
    FTimerHandle PhaseTimer;
    FTimerHandle CheckTimer;
    FTimerHandle ResumeTimer;
    int32 Wave = 0;
    int32 Phase = INDEX_NONE;
    int32 LastGroupPattern = INDEX_NONE;
    bool bRunning = false;
    bool bSuspended = false;
    bool bPhaseGroupSent = false;

    void AdvancePhase();
    void CheckSpawn();
    void ScheduleCheck(float Delay);
    bool CanSpawn() const;
    bool TryPattern(const FPondSpawnPattern& Pattern, const FPondSpawnWave& WaveSettings,
        const FPondSpawnLocations& Locations, const TArray<FPondEntry>& Entries);
    bool SelectMember(const FPondSpawnSlot& Slot, const FPondSpawnLocations& Locations,
        const TArray<FPondEntry>& Entries, const TArray<FMember>& Members, const TSet<FName>& Occupied,
        FMember& Member) const;
    bool WarnGroup(TArray<FMember> Members);
    void CompleteGroup(int32 GroupId);
    void ResolveWarning(const FMember& Member, bool bSpawned);
    void CancelPending();
    void FinishResume();
};
