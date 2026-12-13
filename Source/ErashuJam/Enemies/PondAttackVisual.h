#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PondAttackVisual.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNiagaraSystem;

enum class EPondAttackVisual : uint8 { Spit, Bubble, ShortSpray, DragonSpray };

// Trail Niagara bursts for the early forms and short-lived water meshes for the later forms.
UCLASS()
class ERASHUJAM_API APondAttackVisual : public AActor
{
    GENERATED_BODY()

public:
    APondAttackVisual();
    void Start(AActor* Source, const FVector& Direction, EPondAttackVisual Mode,
        float ImpactSeconds, const FVector& ImpactLocation);
    void BurstAt(const FVector& Location);

private:
    struct FDrop
    {
        FVector Position;
        FVector Velocity;
        float Age = 0.f;
        float Life = .5f;
        float Size = .08f;
        float LastEffectAge = 0.f;
    };

    UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> ProjectileMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
    UPROPERTY() TObjectPtr<UNiagaraSystem> TrailSystem;
    UPROPERTY() TObjectPtr<UNiagaraSystem> BubbleBurstSystem;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> DropMeshes;
    TWeakObjectPtr<AActor> SourceActor;
    TArray<FDrop> ActiveDrops;
    FTimerHandle UpdateHandle;
    FVector SprayDirection = FVector::ForwardVector;
    EPondAttackVisual VisualMode = EPondAttackVisual::Spit;
    float Elapsed = 0.f;
    float BubbleLifetime = .65f;
    float BubbleTravelSeconds = .65f;
    FVector BubbleImpactLocation = FVector::ZeroVector;

    void UpdateDrops();
    void EmitDrop();
};
