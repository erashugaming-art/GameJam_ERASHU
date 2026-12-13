#include "PondAttackVisual.h"

#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float UpdateSeconds = 1.f / 30.f;
}

APondAttackVisual::APondAttackVisual()
{
    PrimaryActorTick.bCanEverTick = false;
    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInstance> Material(
        TEXT("/Game/Developers/Selim/VFX/Materials/MI_Jelly_Projectile.MI_Jelly_Projectile"));
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Trail(
        TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_AttackTrail.NS_Jelly_AttackTrail"));
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> BubbleBurst(
        TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_Splat.NS_Jelly_Splat"));
    SphereMesh = Sphere.Object;
    ProjectileMaterial = Material.Object;
    TrailSystem = Trail.Object;
    BubbleBurstSystem = BubbleBurst.Object;
}

void APondAttackVisual::Start(AActor* Source, const FVector& Direction, EPondAttackVisual Mode,
    float ImpactSeconds, const FVector& ImpactLocation)
{
    SourceActor = Source;
    SprayDirection = Direction.GetSafeNormal2D();
    if (SprayDirection.IsNearlyZero())
    {
        SprayDirection = FVector::ForwardVector;
    }
    VisualMode = Mode;
    BubbleTravelSeconds = FMath::Max(.05f, ImpactSeconds);
    BubbleImpactLocation = ImpactLocation + FVector(0, 0, 35.f);
    BubbleLifetime = FMath::Max(.65f, ImpactSeconds + .12f);
    const bool bSpit = Mode == EPondAttackVisual::Spit;
    const bool bBubble = Mode == EPondAttackVisual::Bubble;
    DynamicMaterial = ProjectileMaterial
        ? UMaterialInstanceDynamic::Create(ProjectileMaterial, this) : nullptr;
    if (DynamicMaterial)
    {
        DynamicMaterial->SetVectorParameterValue(TEXT("BaseColor"), bSpit
            ? FLinearColor(.95f, .48f, .62f) : bBubble
                ? FLinearColor(.55f, .85f, 1.f) : FLinearColor(.24f, .68f, 1.f));
        DynamicMaterial->SetVectorParameterValue(TEXT("RimColor"), bSpit
            ? FLinearColor(1.f, .79f, .87f) : FLinearColor(.83f, 1.f, 1.f));
        DynamicMaterial->SetScalarParameterValue(TEXT("OpacityCenter"), bBubble ? .16f : .70f);
        DynamicMaterial->SetScalarParameterValue(TEXT("OpacityEdge"), bBubble ? .65f : .9f);
        DynamicMaterial->SetScalarParameterValue(TEXT("RimGlow"), bBubble ? .9f : .25f);
    }
    if (bSpit || bBubble)
    {
        const int32 Count = bBubble ? 3 : 1;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            EmitDrop();
        }
    }
    GetWorldTimerManager().SetTimer(UpdateHandle, this, &ThisClass::UpdateDrops, UpdateSeconds, true);
}

void APondAttackVisual::EmitDrop()
{
    if (!SourceActor.IsValid())
    {
        return;
    }
    const bool bSpit = VisualMode == EPondAttackVisual::Spit;
    const bool bBubble = VisualMode == EPondAttackVisual::Bubble;
    const bool bDragon = VisualMode == EPondAttackVisual::DragonSpray;
    const float Angle = bDragon ? 33.f : bSpit ? 0.f : 9.f;
    const FVector SpreadDirection = SprayDirection.RotateAngleAxis(FMath::FRandRange(-Angle, Angle), FVector::UpVector);
    FVector Origin = SourceActor->GetActorLocation() + SprayDirection * 55.f + FVector(0, 0, bDragon ? 45.f : 24.f);
    if (bBubble)
    {
        const FVector Side = FVector::CrossProduct(FVector::UpVector, SprayDirection);
        Origin += Side * ((ActiveDrops.Num() - 1) * 12.f);
    }
    const FVector Direction = bBubble ? (BubbleImpactLocation - Origin).GetSafeNormal() : SpreadDirection;
    FDrop& Drop = ActiveDrops.AddDefaulted_GetRef();
    Drop.Position = Origin;
    Drop.Velocity = bBubble ? (BubbleImpactLocation - Origin) / BubbleTravelSeconds
        : Direction * (bSpit ? 1150.f : 900.f);
    if (!bBubble)
    {
        Drop.Velocity.Z = FMath::FRandRange(-25.f, 25.f);
    }
    Drop.Life = bSpit ? .38f : bBubble ? BubbleLifetime : .52f;
    Drop.Size = bSpit ? .11f : bBubble ? FMath::FRandRange(.18f, .24f)
        : bDragon ? FMath::FRandRange(.045f, .075f) : FMath::FRandRange(.035f, .06f);
    if (bSpit || bBubble)
    {
        if (TrailSystem)
        {
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, TrailSystem, Drop.Position,
                Direction.Rotation(), FVector(bBubble ? .40f : .55f), true, true,
                ENCPoolMethod::AutoRelease);
        }
        if (bSpit)
        {
            return;
        }
    }
    UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetStaticMesh(SphereMesh);
    Mesh->SetMaterial(0, DynamicMaterial ? static_cast<UMaterialInterface*>(DynamicMaterial.Get())
        : ProjectileMaterial.Get());
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);
    AddInstanceComponent(Mesh);
    Mesh->RegisterComponent();
    Mesh->SetWorldTransform(FTransform(FRotator::ZeroRotator, Drop.Position, FVector(Drop.Size)));
    DropMeshes.Add(Mesh);
}

void APondAttackVisual::UpdateDrops()
{
    Elapsed += UpdateSeconds;
    const float EmissionSeconds = VisualMode == EPondAttackVisual::DragonSpray ? 1.2f
        : VisualMode == EPondAttackVisual::ShortSpray ? .38f : 0.f;
    if (Elapsed <= EmissionSeconds && SourceActor.IsValid())
    {
        EmitDrop();
        if (VisualMode == EPondAttackVisual::DragonSpray)
        {
            EmitDrop();
        }
    }
    for (int32 Index = 0; Index < ActiveDrops.Num(); ++Index)
    {
        FDrop& Drop = ActiveDrops[Index];
        Drop.Age += UpdateSeconds;
        Drop.Position += Drop.Velocity * UpdateSeconds;
        Drop.Velocity.Z -= (VisualMode == EPondAttackVisual::Bubble ? 30.f : 190.f) * UpdateSeconds;
        if (VisualMode == EPondAttackVisual::Spit || VisualMode == EPondAttackVisual::Bubble)
        {
            if (TrailSystem && Drop.Age - Drop.LastEffectAge >= .10f && Drop.Age < Drop.Life)
            {
                UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, TrailSystem, Drop.Position,
                    Drop.Velocity.Rotation(), FVector(VisualMode == EPondAttackVisual::Bubble ? .40f : .55f),
                    true, true, ENCPoolMethod::AutoRelease);
                Drop.LastEffectAge = Drop.Age;
            }
            if (VisualMode == EPondAttackVisual::Spit)
            {
                continue;
            }
        }
        const float Fade = FMath::Clamp((Drop.Life - Drop.Age) / .16f, 0.f, 1.f);
        const FTransform Transform(FRotator::ZeroRotator, Drop.Position, FVector(Drop.Size * Fade));
        DropMeshes[Index]->SetWorldTransform(Transform);
    }
    if (Elapsed > (VisualMode == EPondAttackVisual::Bubble ? BubbleLifetime : EmissionSeconds + .65f))
    {
        GetWorldTimerManager().ClearTimer(UpdateHandle);
        Destroy();
    }
}

void APondAttackVisual::BurstAt(const FVector& Location)
{
    if (VisualMode != EPondAttackVisual::Bubble)
    {
        return;
    }
    if (BubbleBurstSystem)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, BubbleBurstSystem,
            Location + FVector(0, 0, 35.f), FRotator::ZeroRotator, FVector(1.5f),
            true, true, ENCPoolMethod::AutoRelease);
    }
    GetWorldTimerManager().ClearTimer(UpdateHandle);
    Destroy();
}
