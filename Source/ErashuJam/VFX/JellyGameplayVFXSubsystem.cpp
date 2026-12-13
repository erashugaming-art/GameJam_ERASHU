#include "JellyGameplayVFXSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

namespace JellyGameplayVFX
{
	const TCHAR* PlayerHitPath = TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_PlayerHit.NS_Jelly_PlayerHit");
	const TCHAR* EnemyHitPath = TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_EnemyHit.NS_Jelly_EnemyHit");
	const TCHAR* EnemyFlashPath = TEXT("/Game/Developers/Selim/VFX/Materials/MI_Jelly_VFX_EnemyHit.MI_Jelly_VFX_EnemyHit");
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
	if (UMaterialInterface* BaseFlash = LoadObject<UMaterialInterface>(nullptr, JellyGameplayVFX::EnemyFlashPath))
	{
		EnemyFlashMaterial = UMaterialInstanceDynamic::Create(BaseFlash, this);
		EnemyFlashMaterial->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(1.f, .015f, .025f));
		EnemyFlashMaterial->SetVectorParameterValue(TEXT("RimColor"), FLinearColor(1.f, .12f, .16f));
		EnemyFlashMaterial->SetScalarParameterValue(TEXT("OpacityCenter"), .72f);
		EnemyFlashMaterial->SetScalarParameterValue(TEXT("OpacityEdge"), .95f);
		EnemyFlashMaterial->SetScalarParameterValue(TEXT("RimGlow"), 1.8f);
	}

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
		for (auto& Entry : EnemyFlashes)
		{
			World->GetTimerManager().ClearTimer(Entry.Value.Timer);
			for (const TWeakObjectPtr<UMeshComponent>& Mesh : Entry.Value.Meshes)
			{
				if (Mesh.IsValid() && Mesh->GetOverlayMaterial() == EnemyFlashMaterial)
				{
					Mesh->SetOverlayMaterial(nullptr);
				}
			}
		}
		EnemyFlashes.Reset();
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
	const bool bPlayerHit = Pawn && Pawn->IsPlayerControlled();
	UNiagaraSystem* System = bPlayerHit ? PlayerHitSystem.Get() : EnemyHitSystem.Get();
	if (System)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, DamagedActor->GetActorLocation(),
			FRotator::ZeroRotator, FVector::OneVector, true, true, ENCPoolMethod::AutoRelease);
	}
	if (!bPlayerHit)
	{
		FlashEnemy(*DamagedActor);
	}
}

void UJellyGameplayVFXSubsystem::FlashEnemy(AActor& Actor)
{
	if (!EnemyFlashMaterial)
	{
		return;
	}
	const FObjectKey Key(&Actor);
	FEnemyFlash& Flash = EnemyFlashes.FindOrAdd(Key);
	if (Flash.Meshes.IsEmpty())
	{
		TInlineComponentArray<UMeshComponent*> Meshes(&Actor);
		for (UMeshComponent* Mesh : Meshes)
		{
			if (IsValid(Mesh) && Mesh->IsVisible() && !Mesh->GetOverlayMaterial())
			{
				Mesh->SetOverlayMaterial(EnemyFlashMaterial);
				Flash.Meshes.Add(Mesh);
			}
		}
	}
	GetWorld()->GetTimerManager().SetTimer(Flash.Timer,
		FTimerDelegate::CreateUObject(this, &ThisClass::ClearEnemyFlash, Key), .16f, false);
}

void UJellyGameplayVFXSubsystem::ClearEnemyFlash(FObjectKey ActorKey)
{
	FEnemyFlash Flash;
	if (!EnemyFlashes.RemoveAndCopyValue(ActorKey, Flash))
	{
		return;
	}
	for (const TWeakObjectPtr<UMeshComponent>& Mesh : Flash.Meshes)
	{
		if (Mesh.IsValid() && Mesh->GetOverlayMaterial() == EnemyFlashMaterial)
		{
			Mesh->SetOverlayMaterial(nullptr);
		}
	}
}
