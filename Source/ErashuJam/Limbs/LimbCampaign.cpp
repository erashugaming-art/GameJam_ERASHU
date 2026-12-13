#include "LimbCampaign.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "LimbManagerComponent.h"
#include "LimbSlotComponent.h"

void FLimbStageProgress::Register(ELimbType Type)
{
    ++Total;
    ++Remaining;
    ++AvailableByType.FindOrAdd(Type);
    Progress = static_cast<float>(Collected) / Total;
}

void FLimbStageProgress::Record(ELimbType Type)
{
    check(Remaining > 0);
    ++Collected;
    --Remaining;
    ++CollectedByType.FindOrAdd(Type);
    Progress = static_cast<float>(Collected) / Total;
}

ALimbPickup::ALimbPickup()
{
    PrimaryActorTick.bCanEverTick = false;
    Root = CreateDefaultSubobject<USphereComponent>(TEXT("PickupRoot"));
    SetRootComponent(Root);
    Root->InitSphereRadius(24.f);
    Root->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StaticVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticVisual"));
    StaticVisual->SetupAttachment(Root);
    StaticVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SkeletalVisual = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalVisual"));
    SkeletalVisual->SetupAttachment(Root);
    SkeletalVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ALimbPickup::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    const FLimbData Data = GetPickupData();
    StaticVisual->SetStaticMesh(Data.SkeletalMesh ? nullptr : Data.StaticMesh.Get());
    SkeletalVisual->SetSkeletalMeshAsset(Data.SkeletalMesh);
    StaticVisual->SetRelativeTransform(VisualTransform);
    SkeletalVisual->SetRelativeTransform(VisualTransform);
}

FLimbData ALimbPickup::GetPickupData() const
{
    return IsValid(LimbAsset) ? LimbAsset->Data : LimbOverride;
}

FName ALimbPickup::GetRunId() const
{
    return InstanceId.IsNone() ? FName(*GetPathName()) : InstanceId;
}

bool ULimbHistorySave::AccumulateRun(FGuid RunId, const TMap<ELimbType, int32>& Totals)
{
    if (!RunId.IsValid() || RecordedRuns.Contains(RunId))
    {
        return false;
    }
    RecordedRuns.Add(RunId);
    for (const auto& Entry : Totals)
    {
        if (Entry.Value > 0)
        {
            LifetimeCollected.FindOrAdd(Entry.Key) += Entry.Value;
        }
    }
    return true;
}

#define LOCTEXT_NAMESPACE "LimbCampaign"

namespace
{
constexpr float PickupDistance = 175.f;
constexpr int32 CampaignSlotCount = 5;
constexpr double EncounterBodyScale = 1.35;
constexpr double EncounterGroundClearance = 6.0;
constexpr float FormWalkSpeed = 383.5f;
constexpr float FormSprintSpeed = 590.f;

void FitEncounterBody(ACharacter& Character, UMeshComponent& Body)
{
    UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
    const FBoxSphereBounds Bounds = Body.CalcBounds(Body.GetRelativeTransform());
    const double BodyBottom = Bounds.Origin.Z - Bounds.BoxExtent.Z;
    const double CapsuleBottom = -Capsule->GetUnscaledCapsuleHalfHeight();
    Body.AddRelativeLocation(FVector(0.0, 0.0, CapsuleBottom + EncounterGroundClearance - BodyBottom));

}

void ApplyFormRadius(ACharacter& Character, float BaseRadius, float TargetWidth)
{
    UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
    const float CurrentRadius = Capsule->GetUnscaledCapsuleRadius();
    const float RadiusLimit = FMath::Min(BaseRadius * 1.25f, Capsule->GetUnscaledCapsuleHalfHeight());
    const float TargetRadius = FMath::Clamp(TargetWidth, BaseRadius, RadiusLimit);
    if (FMath::IsNearlyEqual(TargetRadius, CurrentRadius))
    {
        return;
    }

    FCollisionQueryParams Query(SCENE_QUERY_STAT(LimbEncounterBodyFit), false, &Character);
    FCollisionResponseParams Responses;
    Capsule->InitSweepCollisionParams(Query, Responses);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(
        TargetRadius * Capsule->GetShapeScale(), Capsule->GetScaledCapsuleHalfHeight());
    if (TargetRadius < CurrentRadius || !Capsule->IsQueryCollisionEnabled() || !Character.GetWorld()->OverlapBlockingTestByChannel(
        Capsule->GetComponentLocation(), Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(),
        Shape, Query, Responses))
    {
        Capsule->SetCapsuleRadius(TargetRadius);
        Character.GetCharacterMovement()->bForceNextFloorCheck = true;
    }
}


FSoftObjectPath EncounterFormPath(ELimbLifeForm Form)
{
    switch (Form)
    {
        case ELimbLifeForm::Axolotl: return FSoftObjectPath(TEXT("/Game/Axolotl/Campaign/DA_Axolotl.DA_Axolotl"));
        case ELimbLifeForm::ShoreCrab: return FSoftObjectPath(TEXT("/Game/Axolotl/Campaign/DA_ShoreCrab.DA_ShoreCrab"));
        case ELimbLifeForm::TreeFrog: return FSoftObjectPath(TEXT("/Game/Axolotl/Campaign/DA_TreeFrog.DA_TreeFrog"));
        case ELimbLifeForm::WaterDragon: return FSoftObjectPath(TEXT("/Game/Axolotl/Campaign/DA_WaterDragon.DA_WaterDragon"));
    }
    return FSoftObjectPath();
}

FText FormName(ELimbLifeForm Form)
{
    switch (Form)
    {
        case ELimbLifeForm::Axolotl: return LOCTEXT("Axolotl", "Aksolotl");
        case ELimbLifeForm::ShoreCrab: return LOCTEXT("Crab", "Kıyı Yengeci");
        case ELimbLifeForm::TreeFrog: return LOCTEXT("Frog", "Ağaç Kurbağası");
        case ELimbLifeForm::WaterDragon: return LOCTEXT("Dragon", "Su Ejderi");
    }
    return FText::GetEmpty();
}
}

void ULimbManagerComponent::BeginManualLimbCampaign()
{
    CampaignRunId = FGuid::NewGuid();
    MaxLimbs = CampaignSlotCount;
    for (TActorIterator<ALimbPickup> It(GetWorld()); It; ++It)
    {
        ALimbPickup* Pickup = *It;
        const FLimbData Data = Pickup->GetPickupData();
        const FName Id = Pickup->GetRunId();
        if ((!Data.StaticMesh && !Data.SkeletalMesh) || Data.Type == ELimbType::Torso || Data.Id.IsNone())
        {
            UE_LOG(LogTemp, Warning, TEXT("Limb campaign: invalid pickup %s"), *Pickup->GetPathName());
            continue;
        }
        if (SeenPickupIds.Contains(Id))
        {
            UE_LOG(LogTemp, Warning, TEXT("Limb campaign: duplicate pickup ID %s"), *Id.ToString());
            continue;
        }
        SeenPickupIds.Add(Id);
        AuthoredPickups.Add(Pickup);
        StageProgress.FindOrAdd(Pickup->Form).Register(Data.Type);
    }

    for (int32 Index = 0; Index <= static_cast<int32>(ELimbLifeForm::WaterDragon); ++Index)
    {
        const auto Form = static_cast<ELimbLifeForm>(Index);
        if (GetStageProgress(Form).Total == 0)
        {
            UE_LOG(LogTemp, Warning, TEXT("Limb campaign: no manually placed pickups for %s"), *FormName(Form).ToString());
        }
    }
    for (const ULimbFormData* Form : CampaignForms)
    {
        if (IsValid(Form) && Form->Form == ActiveLifeForm)
        {
            ApplyCampaignForm(*Form);
            break;
        }
    }
    UpdateAuthoredPickupVisibility();
    GetWorld()->GetTimerManager().SetTimer(PickupRefreshTimer, this, &ThisClass::RefreshNearbyAuthoredPickup, .18f, true);
}

FLimbStageProgress ULimbManagerComponent::GetStageProgress(ELimbLifeForm Form) const
{
    return StageProgress.FindRef(Form);
}

TArray<FLimbData> ULimbManagerComponent::GetLimbInventory() const
{
    TArray<FLimbData> Result;
    for (const auto& Entry : CampaignInventory)
    {
        const ELimbLifeForm* Form = CollectedPickupForms.Find(Entry.Key);
        if (Form && *Form == ActiveLifeForm && !GetUpgradeSlots(Entry.Value).IsEmpty())
        {
            Result.Add(Entry.Value);
        }
    }
    Result.Sort([](const FLimbData& A, const FLimbData& B)
    {
        return A.RunInstanceId.LexicalLess(B.RunInstanceId);
    });
    return Result;
}

void ULimbManagerComponent::UpdateAuthoredPickupVisibility()
{
    for (const TWeakObjectPtr<ALimbPickup>& Entry : AuthoredPickups)
    {
        if (ALimbPickup* Pickup = Entry.Get())
        {
            Pickup->SetActorHiddenInGame(Pickup->Form != ActiveLifeForm);
        }
    }
}

void ULimbManagerComponent::RefreshNearbyAuthoredPickup()
{
    ALimbPickup* Nearest = nullptr;
    float BestDistance = FMath::Square(PickupDistance);
    for (const TWeakObjectPtr<ALimbPickup>& Entry : AuthoredPickups)
    {
        ALimbPickup* Pickup = Entry.Get();
        if (!Pickup || Pickup->Form != ActiveLifeForm || CollectedPickupIds.Contains(Pickup->GetRunId()))
        {
            continue;
        }
        const float Distance = FVector::DistSquared(Pickup->GetActorLocation(), GetOwner()->GetActorLocation());
        if (Distance < BestDistance)
        {
            BestDistance = Distance;
            Nearest = Pickup;
        }
    }
    bool bNearDrop = false;
    for (const auto& Entry : DroppedLimbs)
    {
        bNearDrop |= IsValid(Entry.Key) && FVector::DistSquared(Entry.Key->GetActorLocation(),
            GetOwner()->GetActorLocation()) < BestDistance;
    }
    if (NearbyAuthoredPickup.Get() != Nearest || bNearDroppedCampaignLimb != bNearDrop)
    {
        NearbyAuthoredPickup = Nearest;
        bNearDroppedCampaignLimb = bNearDrop;
        OnCampaignChanged.Broadcast();
    }
}

bool ULimbManagerComponent::CollectCampaignPickup()
{
    if (bUpgradeOpen)
    {
        return false;
    }
    RefreshNearbyAuthoredPickup();
    AActor* NearestDrop = nullptr;
    ALimbPickup* Authored = NearbyAuthoredPickup.Get();
    const FVector Origin = GetOwner()->GetActorLocation();
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    const double HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.;
    const auto DistanceToPlayer = [Origin, HalfHeight](const FVector& Location)
    {
        const FVector Offset = Location - Origin;
        return Offset.SizeSquared2D() + FMath::Square(FMath::Max(0., FMath::Abs(Offset.Z) - HalfHeight));
    };
    double BestDistance = Authored ? DistanceToPlayer(Authored->GetActorLocation()) : FMath::Square(PickupDistance);
    for (const auto& Entry : DroppedLimbs)
    {
        if (IsValid(Entry.Key))
        {
            const double Distance = DistanceToPlayer(Entry.Key->GetActorLocation());
            if (Distance < BestDistance)
            {
                BestDistance = Distance;
                NearestDrop = Entry.Key;
            }
        }
    }
    if (NearestDrop)
    {
        FLimbData Data;
        DroppedLimbs.RemoveAndCopyValue(NearestDrop, Data);
        CampaignInventory.Add(Data.RunInstanceId, Data);
        NearestDrop->Destroy();
        OnCampaignChanged.Broadcast();
        return true;
    }
    if (!Authored)
    {
        return false;
    }

    FLimbData Data = Authored->GetPickupData();
    Data.RunInstanceId = Authored->GetRunId();
    CollectedPickupIds.Add(Data.RunInstanceId);
    CollectedPickupForms.Add(Data.RunInstanceId, ActiveLifeForm);
    CampaignInventory.Add(Data.RunInstanceId, Data);
    StageProgress.FindChecked(ActiveLifeForm).Record(Data.Type);
    ++RunHistory.FindOrAdd(Data.Type);
    Authored->Destroy();
    NearbyAuthoredPickup.Reset();
    TryAdvanceLifeForm();
    OnCampaignChanged.Broadcast();
    return true;
}

bool ULimbManagerComponent::ReturnLimbToInventory(FName SlotId)
{
    const FAttachedLimb* Limb = AttachedLimbs.Find(SlotId);
    if (!bUseManualLimbCampaign || !Limb || Limb->Data.RunInstanceId.IsNone())
    {
        return false;
    }
    const FLimbData Data = Limb->Data;
    if (!RemoveLimb(SlotId))
    {
        return false;
    }
    CampaignInventory.Add(Data.RunInstanceId, Data);
    OnCampaignChanged.Broadcast();
    return true;
}

bool ULimbManagerComponent::TryAdvanceLifeForm()
{
    if (!bUseManualLimbCampaign || bCampaignComplete || !GetStageProgress(ActiveLifeForm).IsComplete())
    {
        return false;
    }
    if (ActiveLifeForm == ELimbLifeForm::WaterDragon)
    {
        bCampaignComplete = true;
        OnCampaignChanged.Broadcast();
        return true;
    }
    const auto Next = static_cast<ELimbLifeForm>(static_cast<int32>(ActiveLifeForm) + 1);
    for (const ULimbFormData* Form : CampaignForms)
    {
        if (IsValid(Form) && Form->Form == Next && ApplyCampaignForm(*Form))
        {
            ActiveLifeForm = Next;
            UpdateAuthoredPickupVisibility();
            FormLevel = static_cast<int32>(Next) + 1;
            OnFormEvolved.Broadcast(FormLevel);
            OnCampaignChanged.Broadcast();
            return true;
        }
    }
    UE_LOG(LogTemp, Warning, TEXT("Limb campaign: missing or invalid form configuration for %s"), *FormName(Next).ToString());
    return false;
}

const ULimbFormData* ULimbManagerComponent::FindEncounterForm(ELimbLifeForm Form) const
{
    for (const ULimbFormData* ConfiguredForm : CampaignForms)
    {
        if (IsValid(ConfiguredForm) && ConfiguredForm->Form == Form)
        {
            return ConfiguredForm;
        }
    }
    return Cast<ULimbFormData>(EncounterFormPath(Form).TryLoad());
}

FText ULimbManagerComponent::GetLifeFormDisplayName() const
{
    return bUseManualLimbCampaign || bUseEncounterLifeForms ? FormName(ActiveLifeForm) : FText::GetEmpty();
}

bool ULimbManagerComponent::EnableEncounterLifeForms()
{
    if (bUseManualLimbCampaign || bUseEncounterLifeForms || !AttachedLimbs.IsEmpty())
    {
        return false;
    }
    const ULimbFormData* Start = FindEncounterForm(ELimbLifeForm::Axolotl);
    if (!Start)
    {
        return false;
    }
    if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        EncounterBaseCapsuleRadius = Character->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
    }
    CarriedEncounterModifiers = FLimbStats();
    bUseEncounterLifeForms = true;
    if (!ApplyCampaignForm(*Start))
    {
        bUseEncounterLifeForms = false;
        return false;
    }
    ActiveLifeForm = ELimbLifeForm::Axolotl;
    MaxLimbs = CampaignSlotCount;
    TArray<TObjectPtr<ULimbDataAsset>> RealLimbs;
    for (const TCHAR* Part : {TEXT("Head"), TEXT("FrontLeft"), TEXT("FrontRight"),
        TEXT("RearLeft"), TEXT("RearRight"), TEXT("Tail")})
    {
        const FString Name = FString::Printf(TEXT("DA_Axolotl_%s"), Part);
        if (ULimbDataAsset* Asset = LoadObject<ULimbDataAsset>(nullptr,
            *FString::Printf(TEXT("/Game/Axolotl/Playable/%s.%s"), *Name, *Name)))
        {
            RealLimbs.Add(Asset);
        }
    }
    if (!RealLimbs.IsEmpty())
    {
        Catalog = MoveTemp(RealLimbs);
    }
    RecalculateCharacterStats();
    PreloadNextEncounterForm();
    return true;
}

void ULimbManagerComponent::PreloadNextEncounterForm()
{
    NextEncounterFormLoad.Reset();
    if (ActiveLifeForm != ELimbLifeForm::WaterDragon)
    {
        const auto Next = static_cast<ELimbLifeForm>(static_cast<int32>(ActiveLifeForm) + 1);
        if (!CampaignForms.ContainsByPredicate([Next](const ULimbFormData* Form)
            { return IsValid(Form) && Form->Form == Next; }))
        {
            NextEncounterFormLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(EncounterFormPath(Next));
        }
    }
}

bool ULimbManagerComponent::ApplyCampaignForm(const ULimbFormData& Form)
{
    TSet<FName> SlotIds;
    for (const FLimbSlotData& Slot : Form.Slots)
    {
        if (Slot.Id.IsNone() || SlotIds.Contains(Slot.Id))
        {
            return false;
        }
        if (!Slot.SocketName.IsNone())
        {
            const bool bExists = Form.SkeletalBody
                ? Form.SkeletalBody->GetRefSkeleton().FindBoneIndex(Slot.SocketName) != INDEX_NONE
                    || Form.SkeletalBody->FindSocket(Slot.SocketName) != nullptr
                : Form.StaticBody && Form.StaticBody->FindSocket(Slot.SocketName) != nullptr;
            if (!bExists)
            {
                return false;
            }
        }
        SlotIds.Add(Slot.Id);
    }
    if (SlotIds.Num() != CampaignSlotCount || (!Form.StaticBody && !Form.SkeletalBody))
    {
        return false;
    }

    TArray<FName> Mounted;
    AttachedLimbs.GetKeys(Mounted);
    for (FName Id : Mounted)
    {
        const FLimbData Data = AttachedLimbs.FindChecked(Id).Data;
        if (bUseEncounterLifeForms)
        {
            ++StoredLimbs.FindOrAdd(Data.Type);
            CarriedEncounterModifiers += Data.Modifiers;
        }
        else
        {
            CampaignInventory.Add(Data.RunInstanceId, Data);
        }
        DestroyMountedLimb(Id);
    }
    TArray<FName> PreviousSlots;
    Slots.GetKeys(PreviousSlots);
    for (FName Id : PreviousSlots)
    {
        UnregisterSlot(Id);
    }
    for (ULimbSlotComponent* Slot : PrototypeSlots)
    {
        if (IsValid(Slot))
        {
            Slot->DestroyComponent();
        }
    }
    PrototypeSlots.Reset();
    if (PrototypeTorso)
    {
        PrototypeTorso->DestroyComponent();
    }
    if (bUseEncounterLifeForms && Form.Form != ELimbLifeForm::Axolotl)
    {
        Catalog = Form.RewardCatalog;
        if (Catalog.IsEmpty() && Form.Form != ELimbLifeForm::ShoreCrab)
        {
            Catalog = GetDefault<ULimbManagerComponent>()->Catalog;
        }
    }
    PrototypeSkeletalTorso = Form.SkeletalBody;
    PrototypeTorsoMesh = Form.StaticBody;
    PrototypeTorsoTransform = Form.BodyTransform;
    if (bUseEncounterLifeForms)
    {
        PrototypeTorsoTransform.MultiplyScale3D(FVector(EncounterBodyScale));
    }
    PrototypeTorsoAnimation = Form.Idle;
    TorsoWalkAnimation = Form.Walk;
    TorsoCrawlAnimation = Form.Walk;
    WalkAnimationSpeed = Form.WalkSpeed * CampaignScale;
    PrototypeRootSlots = Form.Slots;
    for (FLimbSlotData& Slot : PrototypeRootSlots)
    {
        Slot.Type = ELimbSlotType::Universal;
    }
    FormGroundAdjustment = 0.;
    bUseCrabCamera = Form.Form == ELimbLifeForm::ShoreCrab && Form.SkeletalBody != nullptr;
    if (bUseCrabCamera)
    {
        CrabCameraScale = FMath::Max(1.12, FormCameraScale * 1.08);
    }
    SetupPrototypeTorso(PrototypeTorsoMesh);
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && PrototypeTorso)
    {
        FitEncounterBody(*Character, *PrototypeTorso);
    }
    PrototypeSlots = RegisterPrototypeSlots(PrototypeTorso);
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        auto* Movement = Character->GetCharacterMovement();
        if (FormBaseCapsuleRadius <= 0.f)
        {
            FormBaseCapsuleRadius = EncounterBaseCapsuleRadius > 0.f
                ? EncounterBaseCapsuleRadius : Character->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
        }
        Movement->MaxAcceleration = 3000.f;
        Movement->BrakingDecelerationWalking = 2500.f;
        Character->bUseControllerRotationYaw = false;
        Movement->bUseControllerDesiredRotation = false;
        Movement->bOrientRotationToMovement = true;
        Movement->RotationRate.Yaw = Form.TurnSpeed;
        TInlineComponentArray<USpringArmComponent*> Arms(Character);
        for (USpringArmComponent* Arm : Arms)
        {
            if (!Arm->IsUsingAbsoluteRotation() && !Arm->bUsePawnControlRotation)
            {
                const FQuat WorldRotation = Arm->GetComponentQuat();
                Arm->SetUsingAbsoluteRotation(true);
                Arm->SetWorldRotation(WorldRotation);
            }
        }
        Movement->MaxWalkSpeed = (bFormSprinting ? FormSprintSpeed : FormWalkSpeed) * CampaignScale;
        Movement->JumpZVelocity = Form.JumpSpeed * CampaignScale;
        if (bUseFrogJump)
        {
            Movement->AirControl = PreviousAirControl;
        }
        bUseFrogJump = Form.Form == ELimbLifeForm::TreeFrog;
        FrogJumpDirection = FVector::ZeroVector;
        FrogNextJumpTime = 0.;
        FrogLandingTime = -1.;
        bFrogAirborne = false;
        if (bUseFrogJump)
        {
            PreviousAirControl = Movement->AirControl;
            FrogJumpTiers[0] = Form.WithoutHindLegs;
            FrogJumpTiers[1] = Form.WithOneHindLeg;
            FrogJumpTiers[2] = Form.WithTwoHindLegs;
            UpdateFrogJumpProfile(*Character);
        }
        AppliedSpeedBonus = 0.f;
        UpdateFormClearance(*Character);
    }
    SetComponentTickEnabled(true);
    if (!bUseEncounterLifeForms)
    {
        RecalculateCharacterStats();
    }
    return true;
}

void ULimbManagerComponent::UpdateFormClearance(ACharacter& Character)
{
    if (!IsValid(PrototypeTorso) || FormBaseCapsuleRadius <= 0.f)
    {
        return;
    }
    const FTransform InverseOwner = Character.GetActorTransform().Inverse();
    const FBoxSphereBounds Body = PrototypeTorso->CalcBounds(
        PrototypeTorso->GetComponentTransform() * InverseOwner);
    FBox Bounds = Body.GetBox();
    for (const auto& Entry : AttachedLimbs)
    {
        if (const UMeshComponent* Mesh = Entry.Value.Mesh.Get(); IsValid(Mesh))
        {
            Bounds += Mesh->CalcBounds(Mesh->GetComponentTransform() * InverseOwner).GetBox();
        }
    }
    const double CapsuleBottom = -Character.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const double ReferenceBottom = Bounds.Min.Z - FormGroundAdjustment;
    const double Adjustment = FMath::Clamp(CapsuleBottom + 2. - ReferenceBottom, 0., 18.);
    PrototypeTorso->AddRelativeLocation(FVector(0, 0, Adjustment - FormGroundAdjustment));
    FormGroundAdjustment = Adjustment;
    const FVector Extent = Bounds.GetExtent();
    ApplyFormRadius(Character, FormBaseCapsuleRadius, static_cast<float>(FMath::Min(Extent.X, Extent.Y)));
    const double DesiredCameraScale = bUseCrabCamera
        ? CrabCameraScale : FMath::Clamp(Extent.GetMax() / 80., 1., 1.55);
    if (!FMath::IsNearlyEqual(DesiredCameraScale, FormCameraScale))
    {
        TInlineComponentArray<USpringArmComponent*> CameraArms(&Character);
        for (USpringArmComponent* Arm : CameraArms)
        {
            Arm->TargetArmLength *= DesiredCameraScale / FormCameraScale;
            Arm->bDoCollisionTest = true;
        }
        FormCameraScale = DesiredCameraScale;
    }
}

void ULimbManagerComponent::SetFormSprinting(bool bSprint)
{
    if ((!bUseEncounterLifeForms && !bUseManualLimbCampaign) || (bSprint && bUpgradeOpen))
    {
        return;
    }
    bFormSprinting = bSprint;
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        Character->GetCharacterMovement()->MaxWalkSpeed =
            (bUseFrogJump ? FrogJump.MovementSpeed : bSprint ? FormSprintSpeed : FormWalkSpeed) * CampaignScale + AppliedSpeedBonus;
    }
}

void ULimbManagerComponent::CheckCampaignGrowth()
{
    if (AttachedLimbs.Num() != CampaignSlotCount)
    {
        return;
    }
    TSet<FName> Ids;
    for (const auto& Entry : AttachedLimbs)
    {
        const FName Id = Entry.Value.Data.RunInstanceId;
        if (!CollectedPickupIds.Contains(Id) || Ids.Contains(Id))
        {
            return;
        }
        Ids.Add(Id);
    }
    TArray<FName> SlotsToClear;
    AttachedLimbs.GetKeys(SlotsToClear);
    for (FName Id : SlotsToClear)
    {
        DestroyMountedLimb(Id);
    }
    ++GrowthCount;
    GrowthStartScale = CampaignScale;
    GrowthTargetScale = FMath::Max(1.f, CampaignGrowthMultiplier) * FMath::Max(CampaignScale, GrowthTargetScale);
    GrowthStartTime = GetWorld()->GetTimeSeconds();
    GetWorld()->GetTimerManager().SetTimer(GrowthTimer, this, &ThisClass::UpdateCampaignGrowth, .025f, true);
    RecalculateCharacterStats();
}

void ULimbManagerComponent::UpdateCampaignGrowth()
{
    constexpr double Duration = .45;
    const double Elapsed = GetWorld()->GetTimeSeconds() - GrowthStartTime;
    const float Alpha = FMath::Clamp(static_cast<float>(Elapsed / Duration), 0.f, 1.f);
    const float Scale = FMath::InterpEaseInOut(GrowthStartScale, GrowthTargetScale, Alpha, 2.f);
    AActor* Owner = GetOwner();
    const float Ratio = Scale / CampaignScale;
    FVector Offset = FVector::ZeroVector;
    if (const ACharacter* Character = Cast<ACharacter>(Owner))
    {
        const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
        const float TargetHalfHeight = Capsule->GetScaledCapsuleHalfHeight() * Ratio;
        Offset.Z = TargetHalfHeight - Capsule->GetScaledCapsuleHalfHeight();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(LimbCampaignGrowth), false, Owner);
        FCollisionResponseParams Responses;
        Capsule->InitSweepCollisionParams(Query, Responses);
        if (Capsule->IsQueryCollisionEnabled() && GetWorld()->OverlapBlockingTestByChannel(
            Capsule->GetComponentLocation() + Offset, Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(),
            FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() * Ratio, TargetHalfHeight), Query, Responses))
        {
            GetWorld()->GetTimerManager().ClearTimer(GrowthTimer);
            return;
        }
    }
    Owner->AddActorWorldOffset(Offset, false);
    Owner->SetActorScale3D(Owner->GetActorScale3D() * Ratio);
    TInlineComponentArray<USpringArmComponent*> CameraArms(Owner);
    for (USpringArmComponent* Arm : CameraArms)
    {
        Arm->TargetArmLength *= Ratio;
    }
    if (ACharacter* Character = Cast<ACharacter>(Owner))
    {
        auto* Movement = Character->GetCharacterMovement();
        Movement->MaxWalkSpeed *= Ratio;
        Movement->JumpZVelocity *= Ratio;
        Movement->bForceNextFloorCheck = true;
    }
    AppliedSpeedBonus *= Ratio;
    WalkAnimationSpeed *= Ratio;
    CampaignScale = Scale;
    if (Alpha >= 1.f)
    {
        GetWorld()->GetTimerManager().ClearTimer(GrowthTimer);
    }
}

FText ULimbManagerComponent::GetCampaignHUDText() const
{
    const FLimbStageProgress Progress = GetStageProgress(ActiveLifeForm);
    FText Prompt;
    if (bNearDroppedCampaignLimb)
    {
        Prompt = LOCTEXT("PickupDrop", "   E: Yerdeki uzvu al");
    }
    else if (const ALimbPickup* Pickup = NearbyAuthoredPickup.Get())
    {
        Prompt = FText::Format(LOCTEXT("Pickup", "   E: {0} al"), Pickup->GetPickupData().DisplayName);
    }
    FString Occupancy;
    for (const ULimbSlotComponent* Slot : GetSlots())
    {
        Occupancy += IsSlotOccupied(Slot->GetRuntimeId()) ? TEXT("● ") : TEXT("○ ");
    }
    const FText FormLabel = bCampaignComplete
        ? FText::Format(LOCTEXT("Completed", "{0} — Tamamlandı"), FormName(ActiveLifeForm))
        : FormName(ActiveLifeForm);
    return FText::Format(LOCTEXT("HUD", "{0}   {1}/{2}   Kalan {3}   Yuva {4}   Büyüme {5}   Envanter {6}   L: Aç{7}"),
        FormLabel, Progress.Collected, Progress.Total, Progress.Remaining,
        FText::FromString(Occupancy), GrowthCount, CampaignInventory.Num(), Prompt);
}

#undef LOCTEXT_NAMESPACE
