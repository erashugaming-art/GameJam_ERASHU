#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "JellyGameplayVFXSubsystem.generated.h"

class AController;
class UDamageType;
class UNiagaraSystem;

/**
 * Plays the jelly gameplay hit VFX:
 * - a hit burst when the player takes damage
 * - a hit burst when any other pawn (enemies) takes damage
 * Damage is observed through the engine's AActor::OnTakeAnyDamage delegate,
 * which Apply Damage already broadcasts for both the player and enemies.
 */
UCLASS()
class UJellyGameplayVFXSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	UPROPERTY()
	TObjectPtr<UNiagaraSystem> PlayerHitSystem;

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> EnemyHitSystem;

	FDelegateHandle ActorSpawnedHandle;
	void WatchActor(AActor* Actor);

	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
		AController* InstigatedBy, AActor* DamageCauser);
};
