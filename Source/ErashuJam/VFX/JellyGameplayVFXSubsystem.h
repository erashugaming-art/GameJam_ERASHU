#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "JellyGameplayVFXSubsystem.generated.h"

class AController;
class UDamageType;
class UNiagaraSystem;
class UMaterialInstanceDynamic;
class UMeshComponent;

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

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> EnemyFlashMaterial;

	struct FEnemyFlash
	{
		TArray<TWeakObjectPtr<UMeshComponent>> Meshes;
		FTimerHandle Timer;
	};
	TMap<FObjectKey, FEnemyFlash> EnemyFlashes;

	FDelegateHandle ActorSpawnedHandle;
	void WatchActor(AActor* Actor);
	void FlashEnemy(AActor& Actor);
	void ClearEnemyFlash(FObjectKey ActorKey);

	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
		AController* InstigatedBy, AActor* DamageCauser);
};
