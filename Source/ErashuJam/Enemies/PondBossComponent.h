#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PondSpawnData.h"
#include "TimerManager.h"
#include "PondBossComponent.generated.h"

class ACharacter;
class AController;
class AEnemyEncounter;
class UEnemyHealthLink;
class UAnimSequence;
class UMaterialInterface;
class UPondBossHealthWidget;
class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FPondBossAreaWarning, FVector, Center, float, Radius, float, Seconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FPondBossAreaImpact, FVector, Center, float, Radius, bool, bHitPlayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPondBossDefeated);

// Turns an encounter enemy character into a boss: bigger body, scaled health and damage, a health bar at the
// bottom of the screen and a periodic red area strike on the player's position.
UCLASS(ClassGroup=(Pond), meta=(BlueprintSpawnableComponent))
class ERASHUJAM_API UPondBossComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPondBossComponent();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
    FText BossName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
    bool bShowHealthBar = true;

    // Replaces the character's visuals. Other visible meshes on the actor are hidden. Defaults to the heron.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance")
    TObjectPtr<USkeletalMesh> BossMesh;

    // Relative to the capsule before Body Scale. The heron's feet sit at its pivot and its beak points along +Y.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance")
    FVector MeshOffset = FVector(0.f, 0.f, -35.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance")
    FRotator MeshRotation = FRotator(0.f, -90.f, 0.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance")
    FVector MeshScale = FVector(1.f);

    // Loops while the boss moves and holds still when it stops.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance")
    TObjectPtr<UAnimSequence> WalkAnimation;

    // Timed so the beak reaches the ground when a melee hit or an area strike lands.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance")
    TObjectPtr<UAnimSequence> AttackAnimation;

    // Seconds into Attack Animation where the beak touches the ground (0.66 for the heron's Beak_Attack).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance", meta=(ClampMin="0"))
    float AttackAnimationHitTime = .66f;

    // Play rate for the area strike. Melee windups speed the animation up to match their shorter delay.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Appearance", meta=(ClampMin="0.1"))
    float AttackAnimationRate = 1.2f;

    // Multiplies the actor's scale once at BeginPlay.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Stats", meta=(ClampMin="0.1"))
    float BodyScale = 2.2f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Stats", meta=(ClampMin="0.1"))
    float HealthScale = 10.f;

    // Scales the encounter's Enemy Damage for the boss's melee hit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Stats", meta=(ClampMin="0"))
    float DamageScale = 2.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Stats", meta=(ClampMin="0.1"))
    float SpeedScale = .8f;

    // Divides the encounter's melee windup and cooldown. 2 hits twice as often.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Stats", meta=(ClampMin="0.1"))
    float AttackSpeedScale = 2.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="0"))
    float FirstAreaAttackDelay = 3.f;

    // Seconds between the end of one attack and the start of the next.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="0.5"))
    float AreaAttackInterval = 6.f;

    // How long the red circle stays on the ground before it deals damage.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="0.1"))
    float AreaWarningSeconds = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="10"))
    float AreaRadius = 280.f;

    // Circles dropped back to back in one attack, each on the player's latest position.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="1"))
    int32 AreaStrikesPerAttack = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="0"))
    float AreaFollowUpDelay = .25f;

    // Aims ahead of a moving player by their velocity times this many seconds (at most half the radius).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="0"))
    float AreaLeadSeconds = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="0"))
    float AreaDamage = 30.f;

    // The boss only casts while the player is within this distance.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack", meta=(ClampMin="100"))
    float AreaCastDistance = 2500.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack")
    FLinearColor AreaOuterColor = FLinearColor(.32f, 0.f, 0.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack")
    FLinearColor AreaFillColor = FLinearColor(1.f, .04f, .02f);

    // Optional. Needs a "Color" vector parameter to be tinted. Defaults to the engine's basic shape material.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss|Area Attack")
    TObjectPtr<UMaterialInterface> AreaMaterial;

    UPROPERTY(BlueprintAssignable, Category="Boss") FPondBossAreaWarning OnAreaAttackWarning;
    UPROPERTY(BlueprintAssignable, Category="Boss") FPondBossAreaImpact OnAreaAttackImpact;
    UPROPERTY(BlueprintAssignable, Category="Boss") FPondBossDefeated OnBossDefeated;

    UFUNCTION(BlueprintPure, Category="Boss") bool IsBossActive() const { return bActive; }

    // Starts an area strike now if none is pending.
    UFUNCTION(BlueprintCallable, Category="Boss") void TriggerAreaAttack();

    const FEncounterEnemyVariant& GetBossVariant() const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY() TObjectPtr<UStaticMesh> DiscMesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> DefaultMaterial;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> AreaOuter;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> AreaFill;
    UPROPERTY() TObjectPtr<UPondBossHealthWidget> HealthBar;

    mutable FEncounterEnemyVariant Variant;
    TWeakObjectPtr<AEnemyEncounter> Encounter;
    TWeakObjectPtr<UEnemyHealthLink> Health;
    FTimerHandle RegisterTimer;
    FTimerHandle AttackTimer;
    FTimerHandle ImpactTimer;
    FTimerHandle FillTimer;
    FTimerHandle AnimationTimer;
    FTimerHandle StrikeAnimationTimer;
    double AttackAnimationEndsAt = 0.;
    bool bWalkPlaying = false;
    FVector AreaCenter = FVector::ZeroVector;
    double AreaStartedAt = 0.;
    int32 StrikesLeft = 0;
    bool bActive = false;

    void TryRegister();
    void ScheduleAreaAttack(float Delay);
    void BeginAreaAttack();
    void ResolveAreaAttack();
    void UpdateAreaFill();
    void SetAreaVisible(bool bVisible);
    UStaticMeshComponent* MakeDisc(const TCHAR* Name, const FLinearColor& Color);
    FVector FindGround(const ACharacter& Target) const;
    void RefreshHealthBar();
    void ApplyAppearance(ACharacter& Owner);
    void UpdateAnimation();
    void PlayAttackAnimation(float Rate);
    void PlayAreaStrikeAnimation();
    UFUNCTION() void HandleEnemyWindup(ACharacter* Enemy, float Seconds);
    void Shutdown();
    void HandleDamageApplied(AActor* Target, AController* DamageInstigator, float Damage);
    void HandleDied(AActor* Actor, AController* DamageInstigator);
    UFUNCTION() void HandlePlayerDefeated();
};
