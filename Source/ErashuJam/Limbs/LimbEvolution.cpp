#include "LimbManagerComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LimbSlotComponent.h"

int32 ULimbManagerComponent::GetCollectedLimbCount(ELimbType Type) const
{
    if (bUseManualLimbCampaign)
    {
        return RunHistory.FindRef(Type);
    }
    return CollectedLimbs.FindRef(Type);
}

bool ULimbManagerComponent::EvolveIfReady()
{
    if (AttachedLimbs.Num() < 5)
    {
        return false;
    }
    if (MaxEvolutions > 0 && EvolutionCount >= MaxEvolutions)
    {
        // The evolution that would come next is replaced by whatever listens here (the encounter's boss).
        if (!bEvolutionLimitReported)
        {
            bEvolutionLimitReported = true;
            OnEvolutionLimitReached.Broadcast();
        }
        return false;
    }

    if (bUseEncounterLifeForms)
    {
        if (ActiveLifeForm == ELimbLifeForm::WaterDragon)
        {
            bCampaignComplete = true;
            return false;
        }
        const auto Next = static_cast<ELimbLifeForm>(static_cast<int32>(ActiveLifeForm) + 1);
        const ULimbFormData* Form = FindEncounterForm(Next);
        if (!Form || !ApplyCampaignForm(*Form))
        {
            UE_LOG(LogTemp, Warning, TEXT("L_NPC life form %d could not be applied"), static_cast<int32>(Next));
            return false;
        }
        ActiveLifeForm = Next;
        FormLevel = static_cast<int32>(Next) + 1;
        PreloadNextEncounterForm();
        ++EvolutionCount;
        UE_LOG(LogTemp, Display, TEXT("L_NPC life form advanced to %d"), FormLevel);
        return true;
    }

    TArray<FName> SlotsToClear;
    AttachedLimbs.GetKeys(SlotsToClear);
    for (FName SlotId : SlotsToClear)
    {
        ++StoredLimbs.FindOrAdd(AttachedLimbs.FindChecked(SlotId).Data.Type);
        DestroyMountedLimb(SlotId);
    }

    ++FormLevel;
    ++EvolutionCount;
    UStaticMesh* FormMesh = (FormLevel % 2 != 0 && IsValid(AdvancedTorsoMesh))
        ? AdvancedTorsoMesh.Get() : EvolvedTorsoMesh.Get();
    if (IsValid(FormMesh))
    {
        if (UStaticMeshComponent* Torso = Cast<UStaticMeshComponent>(PrototypeTorso))
        {
            Torso->SetStaticMesh(FormMesh);
            HideOriginalBodyMeshes();
        }
        else
        {
            SetupPrototypeTorso(FormMesh);
        }
    }
    return true;
}

int32 ULimbManagerComponent::CountMountedType(ELimbType Type) const
{
    int32 Count = 0;
    for (const auto& Pair : AttachedLimbs)
    {
        Count += Pair.Value.Data.Type == Type;
    }
    return Count;
}

int32 ULimbManagerComponent::CountOwnedType(ELimbType Type) const
{
    return CountMountedType(Type) + StoredLimbs.FindRef(Type);
}

ELimbFusion ULimbManagerComponent::GetAvailableFusion() const
{
    if (bUseManualLimbCampaign)
    {
        return ELimbFusion::None;
    }
    const auto CanFuse = [this](ELimbType Source, int32 Required, const FLimbData& Result, ELimbType ResultType)
    {
        const int32 MountedNeeded = FMath::Max(0, Required - StoredLimbs.FindRef(Source));
        return Result.Type == ResultType && CountMountedType(Source) >= MountedNeeded
            && !FindFusionDestination(Result, Source, MountedNeeded).IsNone();
    };

    if (CanFuse(ELimbType::Wing, 2, DragonWingResult, ELimbType::DragonWing))
    {
        return ELimbFusion::DragonWing;
    }
    return CanFuse(ELimbType::Arm, 5, WingResult, ELimbType::Wing)
        ? ELimbFusion::Wing : ELimbFusion::None;
}

FName ULimbManagerComponent::FindFusionDestination(const FLimbData& Result, ELimbType Source, int32 MountedNeeded) const
{
    FName EmptySlot;
    for (const ULimbSlotComponent* Slot : GetSlots())
    {
        const FName Id = Slot->GetRuntimeId();
        if (!IsCompatible(Result, Id))
        {
            continue;
        }
        if (const FAttachedLimb* Existing = AttachedLimbs.Find(Id))
        {
            if (MountedNeeded > 0 && Existing->Data.Type == Source)
            {
                return Id;
            }
        }
        else if (EmptySlot.IsNone() && AttachedLimbs.Num() - MountedNeeded < MaxLimbs)
        {
            EmptySlot = Id;
        }
    }
    return EmptySlot;
}

bool ULimbManagerComponent::ConfirmFusion()
{
    const ELimbFusion Fusion = GetAvailableFusion();
    if (!bUpgradeOpen || SelectedOption != INDEX_NONE || Fusion == ELimbFusion::None)
    {
        return false;
    }

    const bool bDragon = Fusion == ELimbFusion::DragonWing;
    const ELimbType SourceType = bDragon ? ELimbType::Wing : ELimbType::Arm;
    const FLimbData& Result = bDragon ? DragonWingResult : WingResult;
    const int32 Required = bDragon ? 2 : 5;
    const int32 StoredUsed = FMath::Min(Required, StoredLimbs.FindRef(SourceType));
    const int32 MountedNeeded = Required - StoredUsed;
    const FName Destination = FindFusionDestination(Result, SourceType, MountedNeeded);
    if (Destination.IsNone())
    {
        return false;
    }
    TArray<FName> Sources;
    if (IsSlotOccupied(Destination))
    {
        Sources.Add(Destination);
    }
    for (const ULimbSlotComponent* Slot : GetSlots())
    {
        if (Sources.Num() == MountedNeeded)
        {
            break;
        }
        const FName Id = Slot->GetRuntimeId();
        const FAttachedLimb* Existing = AttachedLimbs.Find(Id);
        if (Id != Destination && Existing && Existing->Data.Type == SourceType)
        {
            Sources.Add(Id);
        }
    }

    if (Sources.Num() != MountedNeeded)
    {
        return false;
    }
    UMeshComponent* Visual = CreateVisual(Result, Slots.FindChecked(Destination), false);
    if (!IsValid(Visual))
    {
        return false;
    }
    if (Cast<USkeletalMeshComponent>(Visual))
    {
        Visual->SetComponentTickEnabled(true);
    }
    for (FName Source : Sources)
    {
        DestroyMountedLimb(Source);
    }
    StoredLimbs.FindOrAdd(SourceType) -= StoredUsed;
    FAttachedLimb& Limb = AttachedLimbs.Add(Destination);
    Limb.Data = Result;
    Limb.Mesh = Visual;
    FinishUpgrade(true, Result.Id);
    return true;
}

bool ULimbManagerComponent::ActivateWingAbility()
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());
    UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
    UWorld* World = GetWorld();
    if (!World || !Movement || bUpgradeOpen || World->IsPaused() || !Movement->IsMovingOnGround()
        || World->GetTimeSeconds() < WingAbilityReadyAt)
    {
        return false;
    }

    const bool bDragon = CountMountedType(ELimbType::DragonWing) > 0;
    const int32 Wings = CountMountedType(ELimbType::Wing);
    if (!bDragon && Wings == 0)
    {
        return false;
    }

    FVector Direction = Movement->Velocity.GetSafeNormal2D();
    if (Direction.IsNearlyZero())
    {
        Direction = Character->GetActorForwardVector().GetSafeNormal2D();
    }
    const FVector2D Launch = bDragon ? DragonWingLaunch : Wings >= 2 ? WingLaunch : GlideLaunch;
    Character->LaunchCharacter(Direction * Launch.X + FVector::UpVector * Launch.Y, true, true);
    WingAbilityReadyAt = World->GetTimeSeconds() + FMath::Max(0.f, WingCooldown);
    return true;
}

void ULimbManagerComponent::TriggerWingAbility()
{
    ActivateWingAbility();
}
