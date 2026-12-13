#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EnemyHealthLink.generated.h"

class AController;
class UDamageType;

DECLARE_MULTICAST_DELEGATE_TwoParams(FEnemyHealthDied, AActor*, AController*);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FEnemyHealthDamageApplied, AActor*, AController*, float);

UCLASS()
class UEnemyHealthLink : public UActorComponent
{
    GENERATED_BODY()

public:
    FEnemyHealthDied OnDied;
    FEnemyHealthDamageApplied OnDamageApplied;
    bool Connect(TSubclassOf<UActorComponent> HealthClass, float MissingHealthOverride);
    void ScaleStartingHealth(float Scale);
    void SetLimbHealthBonus(float Bonus);
    bool IsDead() const { return bDead; }
    bool GetHealth(float& OutCurrent, float& OutMax) const;

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY() TObjectPtr<UActorComponent> Health;
    TWeakObjectPtr<AController> LastDamageInstigator;
    bool bDead = false;
    float AppliedLimbHealthBonus = 0.f;

    UFUNCTION() void HandleDeath();
    UFUNCTION() void HandleDamage(AActor* Actor, float Damage, const UDamageType* DamageType,
        AController* Instigator, AActor* Causer);
};
