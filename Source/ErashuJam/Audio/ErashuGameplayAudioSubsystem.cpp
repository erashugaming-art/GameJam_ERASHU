#include "ErashuGameplayAudioSubsystem.h"

#include "../Enemies/EnemyEncounter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"

namespace ErashuGameplayAudio
{
	const TCHAR* AttackPath = TEXT("/Game/Audio/SFX/SFX_Attack.SFX_Attack");
	const TCHAR* HitPath = TEXT("/Game/Audio/SFX/SFX_Hit.SFX_Hit");
	const TCHAR* HurtPath = TEXT("/Game/Audio/SFX/SFX_Hurt.SFX_Hurt");
	const TCHAR* EnemyDeathPath = TEXT("/Game/Audio/SFX/SFX_EnemyDeath.SFX_EnemyDeath");
	const TCHAR* PlayerDeathPath = TEXT("/Game/Audio/SFX/SFX_PlayerDeath.SFX_PlayerDeath");
	const TCHAR* LevelUpPath = TEXT("/Game/Audio/SFX/SFX_LevelUp.SFX_LevelUp");

	// Multi-target attacks hit several enemies in the same frame; play one sound, not a stack.
	constexpr double MinRepeatSeconds = 0.06;

	// Overall SFX loudness (1 = as imported).
	constexpr float Volume = 2.f;

	USoundBase* LoadSound(const TCHAR* Path)
	{
		// LOAD_NoWarn: until the WAVs are imported the game just runs silent.
		return LoadObject<USoundBase>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

bool UErashuGameplayAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UErashuGameplayAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	using namespace ErashuGameplayAudio;
	AttackSound = LoadSound(AttackPath);
	HitSound = LoadSound(HitPath);
	HurtSound = LoadSound(HurtPath);
	EnemyDeathSound = LoadSound(EnemyDeathPath);
	PlayerDeathSound = LoadSound(PlayerDeathPath);
	LevelUpSound = LoadSound(LevelUpPath);

	// Actors already in the level, then every actor spawned later (enemy waves, encounters).
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		WatchActor(*It);
	}
	ActorSpawnedHandle = InWorld.AddOnActorSpawnedHandler(
		FOnActorSpawned::FDelegate::CreateUObject(this, &ThisClass::WatchActor));
}

void UErashuGameplayAudioSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
	EncounterLevels.Reset();
	Super::Deinitialize();
}

void UErashuGameplayAudioSubsystem::WatchActor(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return;
	}
	if (Actor->IsA<APawn>())
	{
		Actor->OnTakeAnyDamage.AddUniqueDynamic(this, &ThisClass::HandleDamage);
	}
	else if (AEnemyEncounter* Encounter = Cast<AEnemyEncounter>(Actor))
	{
		EncounterLevels.Add(Encounter, Encounter->GetEncounterLevel());
		Encounter->OnEnemyDefeated.AddUniqueDynamic(this, &ThisClass::HandleEnemyDefeated);
		Encounter->OnPlayerDefeated.AddUniqueDynamic(this, &ThisClass::HandlePlayerDefeated);
		Encounter->OnProgressChanged.AddUniqueDynamic(this, &ThisClass::HandleProgressChanged);
	}
}

void UErashuGameplayAudioSubsystem::Play(USoundBase* Sound, bool bUISound) const
{
	if (!Sound)
	{
		return;
	}
	// Top-down camera: 2D playback keeps every cue audible no matter where the listener sits.
	// UI sounds keep playing while the game is paused (level-up upgrade screen).
	UGameplayStatics::PlaySound2D(this, Sound, ErashuGameplayAudio::Volume, 1.f, 0.f, nullptr, nullptr, bUISound);
}

void UErashuGameplayAudioSubsystem::PlayHurt()
{
	if (!HurtSound || (IsValid(HurtPlayback) && HurtPlayback->IsPlaying()))
	{
		return;
	}
	HurtPlayback = UGameplayStatics::SpawnSound2D(this, HurtSound, ErashuGameplayAudio::Volume);
}

void UErashuGameplayAudioSubsystem::HandleDamage(AActor* DamagedActor, float Damage, const UDamageType*,
	AController*, AActor* DamageCauser)
{
	if (!IsValid(DamagedActor) || !FMath::IsFinite(Damage) || Damage <= 0.f)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const APawn* Victim = Cast<APawn>(DamagedActor);
	if (Victim && Victim->IsPlayerControlled())
	{
		PlayHurt();
		return;
	}

	const APawn* Attacker = Cast<APawn>(DamageCauser);
	if (Attacker && Attacker->IsPlayerControlled() && Now - LastAttackTime >= ErashuGameplayAudio::MinRepeatSeconds)
	{
		LastAttackTime = Now;
		Play(AttackSound);
	}
	if (Now - LastHitTime >= ErashuGameplayAudio::MinRepeatSeconds)
	{
		LastHitTime = Now;
		Play(HitSound);
	}
}

void UErashuGameplayAudioSubsystem::HandleEnemyDefeated(AActor*, int32)
{
	Play(EnemyDeathSound);
}

void UErashuGameplayAudioSubsystem::HandlePlayerDefeated()
{
	Play(PlayerDeathSound, true);
}

void UErashuGameplayAudioSubsystem::HandleProgressChanged(int32 Level, int32, int32)
{
	// The delegate has no sender, so compare against every encounter's last known level.
	bool bLeveledUp = false;
	for (auto& Pair : EncounterLevels)
	{
		if (const AEnemyEncounter* Encounter = Pair.Key.Get())
		{
			const int32 Current = Encounter->GetEncounterLevel();
			bLeveledUp |= Current > Pair.Value;
			Pair.Value = Current;
		}
	}
	if (bLeveledUp)
	{
		Play(LevelUpSound, true);
	}
}
