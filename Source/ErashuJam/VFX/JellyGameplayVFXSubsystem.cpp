#include "JellyGameplayVFXSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace JellyGameplayVFX
{
	const TCHAR* PlayerHitPath = TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_PlayerHit.NS_Jelly_PlayerHit");
	const TCHAR* EnemyHitPath = TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_EnemyHit.NS_Jelly_EnemyHit");
}

bool UJellyGameplayVFXSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UJellyGameplayVFXSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	PlayerHitSystem = LoadObject<UNiagaraSystem>(nullptr, JellyGameplayVFX::PlayerHitPath);
	EnemyHitSystem = LoadObject<UNiagaraSystem>(nullptr, JellyGameplayVFX::EnemyHitPath);

	// Pawns already in the level, then every pawn spawned later (enemy waves, respawns).
	for (TActorIterator<APawn> It(&InWorld); It; ++It)
	{
		WatchActor(*It);
	}
	ActorSpawnedHandle = InWorld.AddOnActorSpawnedHandler(
		FOnActorSpawned::FDelegate::CreateUObject(this, &ThisClass::WatchActor));
}

void UJellyGameplayVFXSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
	Super::Deinitialize();
}

void UJellyGameplayVFXSubsystem::WatchActor(AActor* Actor)
{
	if (IsValid(Actor) && Actor->IsA<APawn>())
	{
		Actor->OnTakeAnyDamage.AddUniqueDynamic(this, &ThisClass::HandleDamage);
	}
}
void UJellyGameplayVFXSubsystem::HandleDamage(AActor* DamagedActor, float Damage, const UDamageType*,
	AController*, AActor*)
{
	if (!IsValid(DamagedActor) || !FMath::IsFinite(Damage) || Damage <= 0.f)
	{
		return;
	}

	const APawn* Pawn = Cast<APawn>(DamagedActor);
	UNiagaraSystem* System = Pawn && Pawn->IsPlayerControlled() ? PlayerHitSystem.Get() : EnemyHitSystem.Get();
	if (System)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, DamagedActor->GetActorLocation(),
			FRotator::ZeroRotator, FVector::OneVector, true, true, ENCPoolMethod::AutoRelease);
	}
}
