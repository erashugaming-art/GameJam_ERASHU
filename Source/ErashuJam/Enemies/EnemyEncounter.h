#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PondArenaVision.h"
#include "PondSpawnData.h"
#include "UObject/ObjectKey.h"
#include "EnemyEncounter.generated.h"

class ACharacter;
class APlayerController;
class UActorComponent;
class UEnemyHealthLink;
class ULimbManagerComponent;
class UUserWidget;
class UNiagaraSystem;
class UAnimationAsset;
class USkeletalMeshComponent;
class UPondSpawnDirector;
class UPondCombatFeedbackWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEncounterWindup, ACharacter*, Enemy, float, Seconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEncounterEnemyDefeated, AActor*, Enemy, int32, ExperienceAward);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FEncounterProgressChanged, int32, Level, int32, Experience, int32, Required);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEncounterPlayerDefeated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEncounterBossSpawned, ACharacter*, Boss);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEncounterWon);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPondSpawnWarningStarted, const FPondSpawnWarning&, Warning);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FPondSpawnWarningResolved, int32, Id, bool, bSpawned);

UCLASS(Blueprintable)
class ERASHUJAM_API AEnemyEncounter : public AActor
{
    GENERATED_BODY()

public:
    AEnemyEncounter();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
    TSoftClassPtr<ACharacter> EnemyClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
    TSoftClassPtr<UActorComponent> HealthClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|VFX")
    TObjectPtr<UNiagaraSystem> EnemyDeathEffect;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|VFX")
    TObjectPtr<UNiagaraSystem> PlayerLevelUpEffect;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Player", meta=(ClampMin="1"))
    float PlayerStartingHealth = 100.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Player")
    bool bShowDefeatScreen = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Spawn")
    TObjectPtr<UPondSpawnData> SpawnData;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Spawn", meta=(EditCondition="SpawnData == nullptr"))
    FPondSpawnSettings SpawnSettings;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Spawn", meta=(EditCondition="SpawnData == nullptr"))
    TArray<FEncounterEnemyVariant> Variants;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Spawn", meta=(ClampMin="1"))
    int32 MaxAlive = 12;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter", meta=(ClampMin="1"))
    float SpawnMinDistance = 650.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter", meta=(ClampMin="1"))
    float SpawnMaxDistance = 1250.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Attack", meta=(ClampMin="1"))
    float MeleeRange = 145.f;

    /** How fast regular enemies turn to face the player, in degrees per second. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Movement", meta=(ClampMin="1"))
    float EnemyTurnRate = 540.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Attack", meta=(ClampMin="0.1"))
    float WindupSeconds = .40f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Attack", meta=(ClampMin="0.1"))
    float AttackCooldown = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Attack", meta=(ClampMin="0"))
    float EnemyDamage = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Attack", meta=(ClampMin="0"))
    float PlayerBaseAttackRange = 420.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Vision")
    FPondArenaVisionSettings VisionSettings;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Experience", meta=(ClampMin="0"))
    int32 ExperiencePerKill = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Experience", meta=(ClampMin="1"))
    int32 StartingExperienceRequired = 20;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Experience", meta=(ClampMin="0"))
    int32 ExperienceGrowth = 5;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Prototype")
    bool bPrototypeAutoAttack = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Prototype")
    bool bProvidePrototypeLimbManager = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Prototype")
    bool bAllowDirectArenaMovement = false;

    // The evolution after this many evolutions is replaced by the boss fight. The boss also comes when no
    // upgrade is left to offer.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss")
    bool bSpawnBossOnFinalEvolution = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss", meta=(ClampMin="1", EditCondition="bSpawnBossOnFinalEvolution"))
    int32 EvolutionsBeforeBoss = 2;

    // Test switch: starts the boss phase as soon as the player connects.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss")
    bool bSpawnBossAtStart = false;

    // Test kısayolu: I tuşu boss aşamasını hemen başlatır.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss")
    bool bBossDebugKey = true;

    // Empty uses Enemy Class. A Pond Boss component is added when the class has none.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss")
    TSoftClassPtr<ACharacter> BossClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss", meta=(ClampMin="0"))
    float BossSpawnDelay = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss", meta=(ClampMin="100"))
    float BossSpawnDistance = 700.f;

    // Stops new waves once the boss phase begins. Enemies already in the arena stay.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss")
    bool bStopSpawnsDuringBoss = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter|Boss")
    bool bShowVictoryScreen = true;

    UPROPERTY(BlueprintAssignable, Category="Encounter|Boss") FEncounterBossSpawned OnBossSpawned;
    UPROPERTY(BlueprintAssignable, Category="Encounter|Boss") FEncounterWon OnEncounterWon;

    UFUNCTION(BlueprintCallable, Category="Encounter|Boss") void StartBossPhase();
    UFUNCTION(BlueprintPure, Category="Encounter|Boss") bool IsBossPhase() const { return bBossPhase; }
    UFUNCTION(BlueprintPure, Category="Encounter|Boss") bool IsEncounterWon() const { return bEncounterWon; }

    UPROPERTY(BlueprintAssignable, Category="Encounter") FEncounterWindup OnEnemyWindup;
    UPROPERTY(BlueprintAssignable, Category="Encounter") FEncounterEnemyDefeated OnEnemyDefeated;
    UPROPERTY(BlueprintAssignable, Category="Encounter") FEncounterProgressChanged OnProgressChanged;
    UPROPERTY(BlueprintAssignable, Category="Encounter") FEncounterPlayerDefeated OnPlayerDefeated;

    UPROPERTY(BlueprintAssignable, Category="Encounter|Spawn") FPondSpawnWarningStarted OnSpawnWarning;
    UPROPERTY(BlueprintAssignable, Category="Encounter|Spawn") FPondSpawnWarningResolved OnSpawnWarningResolved;

    UFUNCTION(BlueprintPure, Category="Encounter|Spawn") int32 GetActiveThreat() const;
    UFUNCTION(BlueprintPure, Category="Encounter|Spawn") int32 GetReservedThreat() const;
    // Adds an enemy placed or spawned outside the spawn director. A Pond Boss component supplies its own scales.
    UFUNCTION(BlueprintCallable, Category="Encounter") bool RegisterExistingEnemy(ACharacter* Enemy);
    UFUNCTION(BlueprintPure, Category="Encounter") ACharacter* GetPlayerCharacter() const { return Player.Get(); }
    UFUNCTION(BlueprintPure, Category="Encounter") int32 GetAliveEnemyCount() const { return Enemies.Num(); }
    UFUNCTION(BlueprintPure, Category="Encounter") int32 GetEncounterLevel() const { return Level; }
    UFUNCTION(BlueprintPure, Category="Encounter") int32 GetExperience() const { return Experience; }
    UFUNCTION(BlueprintCallable, Category="Encounter|Debug", meta=(DevelopmentOnly)) bool DebugAdvanceLevel();
    UFUNCTION(BlueprintPure, Category="Encounter") int32 GetAutoAttackTargetLimit() const;
    UFUNCTION(BlueprintPure, Category="Encounter|Attack") float GetPlayerAttackRange() const;
    UFUNCTION(BlueprintCallable, Category="Encounter|Vision") void ShowArenaWarningCircle(FVector Center, float Radius, float Seconds);
    UFUNCTION(BlueprintCallable, Category="Encounter|Vision") void ShowArenaWarningLine(FVector Start, FVector End, float Seconds);
    UFUNCTION(BlueprintPure, Category="Encounter") bool IsPlayerDefeated() const { return bPlayerDefeated; }
    UFUNCTION(BlueprintPure, Category="Encounter") bool IsDefeatScreenVisible() const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FEnemyEncounterTest;
    friend class FPondSpawnFlowTest;
    friend class FPondArenaVisionTest;
    friend class UPondSpawnDirector;
    struct FEnemyState
    {
        TWeakObjectPtr<ACharacter> Character;
        TWeakObjectPtr<USkeletalMeshComponent> Visual;
        TSoftObjectPtr<UAnimationAsset> MoveAnimation;
        TSoftObjectPtr<UAnimationAsset> AttackAnimation;
        FVector ArrivalLocation = FVector::ZeroVector;
        EPondSpawnSurface Surface = EPondSpawnSurface::Navigation;
        double HoldRouteUntil = 0;
        int32 ThreatId = 0;
        FName VariantId;
        bool bNotifyCombatReady = false;
        double NextMoveAt = 0;
        double NextAttackAt = 0;
        double StrikeAt = 0;
        double ResumeMoveAnimationAt = 0;
        float DamageScale = 1.f;
        float AttackSpeedScale = 1.f;
    };

    TMap<FObjectKey, FEnemyState> Enemies;
    UPROPERTY() TObjectPtr<UPondSpawnDirector> SpawnDirector;
    UPROPERTY() TObjectPtr<UPondArenaVision> ArenaVision;
    UPROPERTY() TSubclassOf<ACharacter> LoadedEnemyClass;
    UPROPERTY() TSubclassOf<UActorComponent> LoadedHealthClass;
    UPROPERTY() TObjectPtr<UUserWidget> DefeatWidget;
    UPROPERTY() TObjectPtr<UPondCombatFeedbackWidget> CombatFeedback;
    TWeakObjectPtr<ACharacter> Player;
    TWeakObjectPtr<ULimbManagerComponent> PlayerLimbs;
    FTimerHandle PulseHandle;
    FTimerHandle AttackFacingTimer;
    FTimerHandle AttackFacingEndTimer;
    FRotator AttackFacingRotation = FRotator::ZeroRotator;
    bool bPreviousOrientRotationToMovement = true;
    bool bReturningToMovementFacing = false;
    double NextPlayerAttackAt = 0;
    double DragonBreathEndAt = 0;
    double NextDragonBreathDamageAt = 0;
    FVector DragonBreathDirection = FVector::ForwardVector;
    int32 Experience = 0;
    int32 Level = 1;
    int32 PendingUpgrades = 0;
    bool bPlayerDefeated = false;
    bool bOwnsEncounter = false;
    bool bBossPhase = false;
    bool bBossKeyBound = false;
    bool bEncounterWon = false;
    FTimerHandle BossTimer;
    FTimerHandle VictoryTimer;

    void SpawnBoss();
    FVector FindBossSpawnLocation(const ACharacter& Target, float HalfHeight) const;
    bool HasNoUpgradeLeft() const;
    UFUNCTION() void HandleBossDefeated();
    UFUNCTION() void HandleEvolutionLimitReached();
    void ShowVictoryScreen();

    void Pulse();
    bool ConnectPlayer();
    bool RegisterEnemy(ACharacter* Enemy, const FEncounterEnemyVariant* Variant = nullptr, int32 ThreatId = 0);
    UEnemyHealthLink* ConnectHealth(AActor* Actor, float MissingHealthOverride = 0.f);
    void UpdateEnemy(ACharacter& Enemy, FEnemyState& State, ACharacter& Target, double Now);
    void AutoAttack(ACharacter& Target, double Now);
    void BeginAttackFacing(ACharacter& Target, const FVector& Direction, float HoldSeconds);
    void UpdateAttackFacing();
    void FinishAttackFacing();
    void CompleteAttackFacing();
    void UpdateDragonBreath(ACharacter& Target, double Now);
    void HandleDamageApplied(AActor* Target, AController* DamageInstigator, float Damage);
    void HandleEnemyDeath(AActor* Actor, AController* DamageInstigator, ACharacter* Enemy);
    bool RemoveEnemy(const AActor* Enemy);
    UFUNCTION() void HandleEnemyEndPlay(AActor* Enemy, EEndPlayReason::Type Reason);
    UFUNCTION() void HandleUpgradeChanged();
    UFUNCTION() void HandleUpgradeFinished(bool bPlaced, FName LimbId);
    UFUNCTION() void HandleLimbStatsChanged(FLimbStats Modifiers);
    void HandlePlayerDeath(AActor* Actor, AController* DamageInstigator);
    void ShowDefeatScreen(APlayerController* Controller, bool bVictory = false);
    int32 RequiredExperience() const;
};
