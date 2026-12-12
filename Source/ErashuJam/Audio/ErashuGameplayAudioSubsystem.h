#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ErashuGameplayAudioSubsystem.generated.h"

class AController;
class AEnemyEncounter;
class UAudioComponent;
class UDamageType;
class USoundBase;

/**
 * Plays the gameplay SFX without touching other systems:
 * - attack: the player damages something
 * - hit / hurt: an enemy / the player takes damage (AActor::OnTakeAnyDamage)
 * - enemy death / player death / level up: AEnemyEncounter's delegates
 * Sounds are loaded from /Game/Audio/SFX; a missing asset simply stays silent.
 */
UCLASS()
class UErashuGameplayAudioSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	UPROPERTY() TObjectPtr<USoundBase> AttackSound;
	UPROPERTY() TObjectPtr<USoundBase> HitSound;
	UPROPERTY() TObjectPtr<USoundBase> HurtSound;
	UPROPERTY() TObjectPtr<USoundBase> EnemyDeathSound;
	UPROPERTY() TObjectPtr<USoundBase> PlayerDeathSound;
	UPROPERTY() TObjectPtr<USoundBase> LevelUpSound;

	// The hurt sound is a long voice clip: let it finish instead of stacking copies.
	UPROPERTY() TObjectPtr<UAudioComponent> HurtPlayback;

	FDelegateHandle ActorSpawnedHandle;
	TMap<TWeakObjectPtr<AEnemyEncounter>, int32> EncounterLevels;
	double LastAttackTime = -1.0;
	double LastHitTime = -1.0;

	void WatchActor(AActor* Actor);
	void Play(USoundBase* Sound, bool bUISound = false) const;
	void PlayHurt();

	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
		AController* InstigatedBy, AActor* DamageCauser);

	UFUNCTION()
	void HandleEnemyDefeated(AActor* Enemy, int32 ExperienceAward);

	UFUNCTION()
	void HandlePlayerDefeated();

	UFUNCTION()
	void HandleProgressChanged(int32 Level, int32 Experience, int32 Required);
};
