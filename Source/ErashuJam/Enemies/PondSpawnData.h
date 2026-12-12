#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PondSpawnData.generated.h"

class ACharacter;
class UAnimationAsset;
class UNiagaraSystem;
class USkeletalMesh;
class UStaticMesh;
class USkeletalMesh;
class UAnimationAsset;

UENUM(BlueprintType)
enum class EPondEnemyFamily : uint8 { Fish, Crayfish, WaterInsect, Heron };

UENUM(BlueprintType)
enum class EPondEnemyTier : uint8 { One, Two, Three };

UENUM(BlueprintType)
enum class EPondEnemyRole : uint8 { Pursuer, RouteHolder };

UENUM(BlueprintType)
enum class EPondSpawnSurface : uint8 { Navigation, Ground, Water, Air };

USTRUCT(BlueprintType)
struct FEncounterEnemyVariant
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy") FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy", meta=(ClampMin="1")) int32 FirstWave = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy", meta=(ClampMin="0.1")) float HealthScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy", meta=(ClampMin="0.1")) float SpeedScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy", meta=(ClampMin="0")) float DamageScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy") EPondEnemyFamily Family = EPondEnemyFamily::Fish;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy") EPondEnemyTier Tier = EPondEnemyTier::One;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy") EPondEnemyRole Role = EPondEnemyRole::Pursuer;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy") EPondSpawnSurface Surface = EPondSpawnSurface::Navigation;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy") FName RequiredRegion;
    // An empty reference uses the encounter's existing enemy class.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy") TSoftClassPtr<ACharacter> CharacterClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") TObjectPtr<UStaticMesh> MarkerMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") FRotator MarkerRotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") FVector MarkerScale = FVector(.4f);
    // When set, this replaces the character's prototype mesh and shape marker.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") TSoftObjectPtr<USkeletalMesh> VisualMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") TSoftObjectPtr<UAnimationAsset> LoopAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") TSoftObjectPtr<UAnimationAsset> AttackAnimation;
    // Higher values shorten the melee windup and cooldown. Kept last so positional initializers stay valid.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy", meta=(ClampMin="0.1")) float AttackSpeedScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") TSoftObjectPtr<USkeletalMesh> VisualMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") TSoftObjectPtr<UAnimationAsset> LoopAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Appearance") TSoftObjectPtr<UAnimationAsset> AttackAnimation;
};

USTRUCT(BlueprintType)
struct FPondSpawnSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Spawn") EPondEnemyTier Tier = EPondEnemyTier::One;
    UPROPERTY(EditAnywhere, Category="Spawn") EPondEnemyRole Role = EPondEnemyRole::Pursuer;
    UPROPERTY(EditAnywhere, Category="Spawn") TArray<FName> VariantPool;
};

USTRUCT(BlueprintType)
struct FPondSpawnPattern
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="1")) int32 FirstWave = 1;
    UPROPERTY(EditAnywhere, Category="Spawn") TArray<FPondSpawnSlot> Members;
};

USTRUCT(BlueprintType)
struct FPondSpawnPhase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0.1")) float Duration = 10.f;
    // Zero sends at most one group during this phase. An empty pattern list sends none.
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0")) float MinGroupInterval = 0.f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0")) float MaxGroupInterval = 0.f;
    UPROPERTY(EditAnywhere, Category="Spawn") TArray<FPondSpawnPattern> Patterns;
    // Rotate between equally sized groups while keeping smaller groups as fallbacks.
    UPROPERTY(EditAnywhere, Category="Spawn") bool bRotateGroupPatterns = false;
};

USTRUCT(BlueprintType)
struct FPondSpawnWave
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="1")) int32 ThreatBudget = 3;
    UPROPERTY(EditAnywhere, Category="Spawn") EPondEnemyTier MaxTier = EPondEnemyTier::One;
};

USTRUCT(BlueprintType)
struct FPondSpawnSettings
{
    GENERATED_BODY()

    FPondSpawnSettings();

    UPROPERTY(EditAnywhere, Category="Spawn") TArray<FPondSpawnWave> Waves;
    UPROPERTY(EditAnywhere, Category="Spawn") TArray<FPondSpawnPhase> Phases;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="1")) int32 TierOneCost = 1;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="1")) int32 TierTwoCost = 2;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="1")) int32 TierThreeCost = 4;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0.1")) float RetryInterval = .22f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0.1")) float WarningSeconds = .35f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0.1")) float ArrivalAttackDelay = 1.4f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0")) float UpgradeResumeDelay = .75f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="0")) float RouteHoldSeconds = 5.f;
    UPROPERTY(EditAnywhere, Category="Spawn", meta=(ClampMin="1")) float RouteGuardRadius = 350.f;
    UPROPERTY(EditAnywhere, Category="Spawn") bool bUseScreenWarning = false;
    UPROPERTY(EditAnywhere, Category="Spawn") TObjectPtr<UNiagaraSystem> WarningEffect = nullptr;

    int32 GetCost(EPondEnemyTier Tier) const;
};

UCLASS(BlueprintType)
class ERASHUJAM_API UPondSpawnData : public UDataAsset
{
    GENERATED_BODY()

public:
    UPondSpawnData();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") FPondSpawnSettings Settings;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn") TArray<FEncounterEnemyVariant> Variants;
};

TArray<FEncounterEnemyVariant> MakeDefaultPondVariants();

USTRUCT(BlueprintType)
struct FPondSpawnWarning
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Spawn") int32 Id = 0;
    UPROPERTY(BlueprintReadOnly, Category="Spawn") FVector Location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Spawn") FName Route;
    UPROPERTY(BlueprintReadOnly, Category="Spawn") FName Variant;
    UPROPERTY(BlueprintReadOnly, Category="Spawn") EPondEnemyFamily Family = EPondEnemyFamily::Fish;
    UPROPERTY(BlueprintReadOnly, Category="Spawn") EPondEnemyTier Tier = EPondEnemyTier::One;
    UPROPERTY(BlueprintReadOnly, Category="Spawn") float Seconds = 0.f;
};
