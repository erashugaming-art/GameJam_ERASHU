#include "LimbManagerComponent.h"

#include "LimbSlotComponent.h"
#include "LimbUpgradeWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/CollisionProfile.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"

namespace
{
FTransform GetReferenceBoneTransform(const FReferenceSkeleton& Skeleton, int32 Index)
{
    FTransform Transform = FTransform::Identity;
    const auto& Pose = Skeleton.GetRefBonePose();
    for (; Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
    {
        Transform *= Pose[Index];
    }
    return Transform;
}

void UpdateLimbAnimation(USkeletalMeshComponent* Mesh, UAnimSequence* Sequence, float Rate, float StartPhase)
{
    if (!IsValid(Mesh) || !IsValid(Sequence))
    {
        return;
    }
    UAnimSingleNodeInstance* Instance = Mesh->GetSingleNodeInstance();
    if (!Instance || Instance->GetCurrentAsset() != Sequence)
    {
        Mesh->PlayAnimation(Sequence, true);
        Mesh->SetPosition(Sequence->GetPlayLength() * StartPhase, false);
    }
    Mesh->SetPlayRate(Rate);
}

TArray<FLimbSlotData> MakeTorsoSlots(float Reach, float Height)
{
    TArray<FLimbSlotData> Slots;
    const auto Add = [&Slots](const TCHAR* Id, ELimbSlotType Type, FVector Location, FRotator Rotation)
    {
        FLimbSlotData& Slot = Slots.AddDefaulted_GetRef();
        Slot.Id = Id;
        Slot.Type = Type;
        Slot.RelativeTransform = FTransform(Rotation, Location);
    };
    Add(TEXT("Slot_Top"), ELimbSlotType::Top, FVector(0, 0, Height), FRotator(90, 0, 0));
    Add(TEXT("Slot_Shoulder_L"), ELimbSlotType::Shoulder, FVector(0, -Reach, Height * .55), FRotator(0, -90, 0));
    Add(TEXT("Slot_Shoulder_R"), ELimbSlotType::Shoulder, FVector(0, Reach, Height * .55), FRotator(0, 90, 0));
    Add(TEXT("Slot_Bottom_L"), ELimbSlotType::Bottom, FVector(0, -Reach * .5, -Height), FRotator(-70, -90, 0));
    Add(TEXT("Slot_Bottom_R"), ELimbSlotType::Bottom, FVector(0, Reach * .5, -Height), FRotator(-70, 90, 0));
    return Slots;
}
}

FLimbStats& FLimbStats::operator+=(const FLimbStats& Other)
{
    Damage += Other.Damage;
    MovementSpeed += Other.MovementSpeed;
    Health += Other.Health;
    AttackSpeed += Other.AttackSpeed;
    AttackRange += Other.AttackRange;
    return *this;
}

FText FLimbData::GetAttackRangeText() const
{
    if (Modifiers.AttackRange == 0.f)
    {
        return FText::GetEmpty();
    }
    FNumberFormattingOptions Format;
    Format.SetAlwaysSign(true);
    const FText Value = FText::AsNumber(Modifiers.AttackRange, &Format);
    if (Type == ELimbType::Head && Modifiers.AttackRange > 0.f)
    {
        return FText::Format(NSLOCTEXT("Limb", "HeadRange", "Menzil {0} · Görüş genişler"), Value);
    }
    return FText::Format(NSLOCTEXT("Limb", "PartRange", "Menzil {0}"), Value);
}

ULimbManagerComponent::ULimbManagerComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    UpgradeWidgetClass = ULimbUpgradeWidget::StaticClass();

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    PrototypeTorsoMesh = Cube.Object;
    EvolvedTorsoMesh = Sphere.Object;
    AdvancedTorsoMesh = Cube.Object;
    WingResult.Id = TEXT("Wing");
    WingResult.Type = ELimbType::Wing;
    WingResult.StaticMesh = Cone.Object;
    WingResult.Rarity = ELimbRarity::Rare;
    WingResult.AttachmentTransform = FTransform(FRotator(68, 0, 0), FVector(31, 0, 0), FVector(.30, .16, .75));
    DragonWingResult = WingResult;
    DragonWingResult.Id = TEXT("DragonWing");
    DragonWingResult.Type = ELimbType::DragonWing;
    DragonWingResult.Rarity = ELimbRarity::Legendary;
    DragonWingResult.AttachmentTransform.SetScale3D(FVector(.52, .25, 1.12));
    PrototypeTorsoTransform = FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(.72, .72, .84));
    PrototypeRootSlots = MakeTorsoSlots(37.f, 43.f);
    static ConstructorHelpers::FObjectFinder<ULimbDataAsset> Arm(TEXT("/Game/MainJam/Limbs/DA_Limb_Arm.DA_Limb_Arm"));
    static ConstructorHelpers::FObjectFinder<ULimbDataAsset> Leg(TEXT("/Game/MainJam/Limbs/DA_Limb_Leg.DA_Limb_Leg"));
    static ConstructorHelpers::FObjectFinder<ULimbDataAsset> Head(TEXT("/Game/MainJam/Limbs/DA_Limb_Head.DA_Limb_Head"));
    for (ULimbDataAsset* Asset : { Arm.Object.Get(), Leg.Object.Get(), Head.Object.Get() })
    {
        if (Asset)
        {
            Catalog.Add(Asset);
        }
    }
}

void ULimbManagerComponent::BeginPlay()
{
    Super::BeginPlay();
    TInlineComponentArray<ULimbSlotComponent*> AuthoredSlots(GetOwner());
    for (ULimbSlotComponent* Slot : AuthoredSlots)
    {
        RegisterSlot(Slot);
    }
    if (bUsePrototypeTorso)
    {
        SetupPrototypeTorso(PrototypeTorsoMesh);
    }
    if (Slots.IsEmpty())
    {
        USceneComponent* SlotParent = PrototypeSkeletalTorso && PrototypeTorso
            ? PrototypeTorso.Get() : GetOwner()->GetRootComponent();
        PrototypeSlots = RegisterPrototypeSlots(SlotParent);
    }
    for (const auto& Entry : StartingLimbs)
    {
        if (!bUseManualLimbCampaign && IsValid(Entry.Value))
        {
            MountLimb(Entry.Value->Data, Entry.Key, nullptr);
        }
    }
    if (!AttachedLimbs.IsEmpty())
    {
        RecalculateCharacterStats();
    }
    if (bUseManualLimbCampaign)
    {
        BeginManualLimbCampaign();
    }
    SetComponentTickEnabled(bEnableKeyboardMovement || (TorsoWalkAnimation && Cast<USkeletalMeshComponent>(PrototypeTorso)));
    for (int32 Index = 0; !bUseManualLimbCampaign && Index < StartingPickups.Num(); ++Index)
    {
        const ULimbDataAsset* Asset = StartingPickups[Index];
        if (!IsValid(Asset) || !IsValid(Asset->Data.SkeletalMesh))
        {
            continue;
        }
        const float Angle = 2.f * PI * Index / StartingPickups.Num();
        const FVector Center = GetOwner()->GetActorLocation()
            + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * 85.f;
        const FVector Origin = Asset->Data.SkeletalMesh->GetBounds().Origin;
        SpawnDroppedLimb(Asset->Data, FTransform(Center - Origin), Center, 8.f);
    }
    if (APawn* Pawn = Cast<APawn>(GetOwner()))
    {
        Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &ThisClass::HandleControllerChanged);
        SetInputController(GetLocalController());
        if (APlayerController* Controller = GetLocalController())
        {
            SetLimbCountPlayer(Controller->GetLocalPlayer());
        }
    }
}

TArray<UMeshComponent*> ULimbManagerComponent::GetActiveFormPreviewMeshes() const
{
    TArray<UMeshComponent*> Meshes;
    if (IsValid(PrototypeTorso))
    {
        Meshes.Add(PrototypeTorso);
        for (const auto& Entry : AttachedLimbs)
        {
            if (IsValid(Entry.Value.Mesh))
            {
                Meshes.Add(Entry.Value.Mesh);
            }
        }
    }
    return Meshes;
}

void ULimbManagerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick)
{
    Super::TickComponent(DeltaTime, TickType, ThisTick);
    if (bEnableKeyboardMovement || bUseManualLimbCampaign || bUseEncounterLifeForms)
    {
        MoveWithKeyboard();
    }
    if (bUseFrogJump)
    {
        UpdateFrogJump(DeltaTime);
    }
    if (!TorsoWalkAnimation)
    {
        return;
    }
    const float Speed = GetOwner()->GetVelocity().Size2D();
    const bool bMoving = Speed > 2.f;
    int32 Feet = 0;
    for (const auto& Entry : AttachedLimbs)
    {
        Feet += Entry.Value.Data.Type == ELimbType::Arm || Entry.Value.Data.Type == ELimbType::Leg;
    }

    const bool bFormLocomotion = bUseEncounterLifeForms || bUseManualLimbCampaign;
    const float ReferenceSpeed = bFormLocomotion ? FMath::Max(180.f, WalkAnimationSpeed) : WalkAnimationSpeed;
    const float Rate = (bUseFrogJump ? FrogJump.AnimationRate : 1.f) * (bMoving ? FMath::Clamp(Speed / FMath::Max(1.f, ReferenceSpeed), .35f, bFormLocomotion ? 4.f : 2.2f) : 1.f);
    UAnimSequence* BodyMotion = Feet <= 1 && TorsoCrawlAnimation ? TorsoCrawlAnimation.Get() : TorsoWalkAnimation.Get();
    UpdateLimbAnimation(Cast<USkeletalMeshComponent>(PrototypeTorso),
        bMoving ? BodyMotion : PrototypeTorsoAnimation.Get(), Rate, 0.f);
    const bool bCrab = ActiveLifeForm == ELimbLifeForm::ShoreCrab;
    const TArray<ULimbSlotComponent*> AnimSlots = bCrab ? GetSlots() : TArray<ULimbSlotComponent*>();
    for (const auto& Entry : AttachedLimbs)
    {
        const FLimbData& Data = Entry.Value.Data;
        const bool bHead = Data.Type == ELimbType::Head;
        ULimbSlotComponent* Slot = Slots.FindRef(Entry.Key);
        const int32 SlotIndex = bCrab ? FMath::Max(0, AnimSlots.IndexOfByKey(Slot)) : 0;
        const bool bLeft = Slot && GetOwner()->GetActorTransform().InverseTransformPosition(Slot->GetComponentLocation()).Y < 0.f;
        const float Phase = bCrab
            ? (Data.Type == ELimbType::Leg && bMoving ? (bLeft ? .5f : 0.f) : SlotIndex * .2f)
            : (bHead || Feet != 4 ? static_cast<float>(GetTypeHash(Entry.Key) % 16) / 16.f : 0.f);
        UAnimSequence* Clip = bMoving && Data.MovingAnimation ? Data.MovingAnimation.Get() : Data.MountedAnimation.Get();
        USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(Entry.Value.Mesh);
        float LimbRate = Rate;
        if (bCrab && bMoving && Data.Type == ELimbType::Leg)
        {
            const FVector LocalVelocity = GetOwner()->GetActorTransform().InverseTransformVectorNoScale(GetOwner()->GetVelocity());
            const double Direction = FMath::Abs(LocalVelocity.Y) > FMath::Abs(LocalVelocity.X) ? LocalVelocity.Y : LocalVelocity.X;
            LimbRate = Direction < 0 ? -Rate : Rate;
        }
        const double LandingAge = bUseFrogJump && FrogLandingTime >= 0.
            ? GetWorld()->GetTimeSeconds() - FrogLandingTime : 1.;
        const bool bWindup = !FrogJumpDirection.IsNearlyZero();
        if (bUseFrogJump && IsFrogHindLeg(Data) && Data.MovingAnimation
            && (bWindup || bFrogAirborne || LandingAge < .14))
        {
            Clip = Data.MovingAnimation;
            UpdateLimbAnimation(Mesh, Clip, 0.f, 0.f);
            if (Mesh)
            {
                if (UAnimSingleNodeInstance* Instance = Mesh->GetSingleNodeInstance())
                {
                    const float PhasePosition = bWindup ? .65f : bFrogAirborne ? .15f
                        : FMath::Lerp(.65f, 0.f, static_cast<float>(LandingAge / .14));
                    Instance->SetPosition(Clip->GetPlayLength() * PhasePosition, false);
                }
            }
        }
        else
        {
            UpdateLimbAnimation(Mesh, Clip, LimbRate, Phase);
        }
        if (IsValid(Mesh) && !Data.AttachmentBone.IsNone() && Mesh->DoesSocketExist(Data.AttachmentBone))
        {
            const FTransform Anchor = Mesh->GetSocketTransform(Data.AttachmentBone, RTS_Component);
            Mesh->SetRelativeTransform(Anchor.Inverse() * ResolveSlotAlignment(Data, Slot));
        }
    }
}

FTransform ULimbManagerComponent::ResolveSlotAlignment(const FLimbData& Data, const ULimbSlotComponent* Slot)
{
    if (Slot)
    {
        if (const FTransform* Alignment = Slot->LimbAlignmentById.Find(Data.Id))
        {
            return *Alignment;
        }
    }
    return Data.AttachmentTransform;
}

void ULimbManagerComponent::MoveWithKeyboard()
{
    APlayerController* Controller = GetLocalController();
    APawn* Pawn = Cast<APawn>(GetOwner());
    if (!Controller || !Pawn || bUpgradeOpen || !FrogJumpDirection.IsNearlyZero())
    {
        bKeyboardMoving = false;
        return;
    }
    const FVector Direction = GetKeyboardDirection(*Controller);
    if (Direction.IsNearlyZero())
    {
        bKeyboardMoving = false;
        return;
    }
    if (!bKeyboardMoving)
    {
        Controller->StopMovement();
        bKeyboardMoving = true;
    }
    if ((!bUseManualLimbCampaign && !bUseEncounterLifeForms) || !Pawn->IsA<ACharacter>())
    {
        Pawn->SetActorRotation(Direction.Rotation());
    }
    Pawn->AddMovementInput(Direction.GetSafeNormal());
}

void ULimbManagerComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorld()->GetTimerManager().ClearTimer(PickupRefreshTimer);
    GetWorld()->GetTimerManager().ClearTimer(GrowthTimer);
    FinishUpgrade(false, NAME_None, false);
    for (const auto& Entry : DroppedLimbs)
    {
        if (IsValid(Entry.Key))
        {
            Entry.Key->Destroy();
        }
    }
    DroppedLimbs.Reset();
    SetInputController(nullptr);
    SetLimbCountPlayer(nullptr);
    if (APawn* Pawn = Cast<APawn>(GetOwner()))
    {
        Pawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &ThisClass::HandleControllerChanged);
    }
    TArray<FName> MountedSlots;
    AttachedLimbs.GetKeys(MountedSlots);
    for (FName SlotId : MountedSlots)
    {
        DestroyMountedLimb(SlotId);
    }
    for (ULimbSlotComponent* Slot : PrototypeSlots)
    {
        if (IsValid(Slot))
        {
            Slot->RuntimeId = NAME_None;
            Slot->DestroyComponent();
        }
    }
    if (IsValid(PrototypeTorso))
    {
        PrototypeTorso->DestroyComponent();
    }
    for (const TWeakObjectPtr<UMeshComponent>& HiddenMesh : HiddenBodyMeshes)
    {
        if (UMeshComponent* Mesh = HiddenMesh.Get())
        {
            Mesh->SetVisibility(true);
        }
    }
    HiddenBodyMeshes.Reset();
    for (const auto& Pair : Slots)
    {
        if (IsValid(Pair.Value))
        {
            Pair.Value->RuntimeId = NAME_None;
        }
    }
    Slots.Reset();
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        if (Reason == EEndPlayReason::Destroyed && !Character->IsActorBeingDestroyed())
        {
            UpdateLegClearance(*Character);
        }
        if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
        {
            Movement->MaxWalkSpeed = FMath::Max(0.f, Movement->MaxWalkSpeed - AppliedSpeedBonus);
        }
    }
    Super::EndPlay(Reason);
}

void ULimbManagerComponent::SetupPrototypeTorso(UStaticMesh* Mesh)
{
    FLimbData RootVisual;
    RootVisual.StaticMesh = Mesh;
    RootVisual.SkeletalMesh = PrototypeSkeletalTorso;
    RootVisual.AttachmentTransform = PrototypeTorsoTransform;
    if ((bEnableKeyboardMovement || bUseEncounterLifeForms) && IsValid(PrototypeSkeletalTorso))
    {
        const FReferenceSkeleton& Skeleton = PrototypeSkeletalTorso->GetRefSkeleton();
        const int32 Head = Skeleton.FindBoneIndex(TEXT("head"));
        const int32 Tail = Skeleton.FindBoneIndex(TEXT("tail_01"));
        if (Head != INDEX_NONE && Tail != INDEX_NONE)
        {
            const FVector Forward = GetReferenceBoneTransform(Skeleton, Head).GetLocation()
                - GetReferenceBoneTransform(Skeleton, Tail).GetLocation();
            const FQuat Align(FVector::UpVector, -FMath::DegreesToRadians(Forward.Rotation().Yaw));
            RootVisual.AttachmentTransform.ConcatenateRotation(Align);
        }
    }
    PrototypeTorso = CreateVisual(RootVisual, GetOwner()->GetRootComponent(), false);
    if (USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(PrototypeTorso))
    {
        Skeletal->SetComponentTickEnabled(true);
        if (IsValid(PrototypeTorsoAnimation))
        {
            Skeletal->PlayAnimation(PrototypeTorsoAnimation, true);
        }
    }
    HideOriginalBodyMeshes();
}

void ULimbManagerComponent::HideOriginalBodyMeshes()
{
    if (!IsValid(PrototypeTorso))
    {
        return;
    }
    // Some player Blueprints use extra static meshes to render their original body.
    static const FName KeepOnLimbEvolution(TEXT("KeepOnLimbEvolution"));
    TInlineComponentArray<UMeshComponent*> BodyMeshes(GetOwner());
    for (UMeshComponent* BodyMesh : BodyMeshes)
    {
        if (IsValid(BodyMesh) && BodyMesh != PrototypeTorso && BodyMesh->IsVisible()
            && !BodyMesh->ComponentHasTag(KeepOnLimbEvolution))
        {
            HiddenBodyMeshes.AddUnique(BodyMesh);
            BodyMesh->SetVisibility(false);
        }
    }
}

APlayerController* ULimbManagerComponent::GetLocalController() const
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    return Controller && Controller->IsLocalController() ? Controller : nullptr;
}

void ULimbManagerComponent::HandleControllerChanged(APawn*, AController*, AController*)
{
    APlayerController* Controller = GetLocalController();
    if (bUpgradeOpen && UpgradeController.Get() != Controller)
    {
        FinishUpgrade(false, NAME_None);
    }
    SetInputController(Controller);
    SetLimbCountPlayer(Controller ? Controller->GetLocalPlayer() : nullptr);
}

void ULimbManagerComponent::SetLimbCountPlayer(ULocalPlayer* Player)
{
    if (LimbCountWidget && LimbCountPlayer.Get() == Player)
    {
        return;
    }
    if (LimbCountWidget && LimbCountPlayer.IsValid() && LimbCountPlayer->ViewportClient)
    {
        LimbCountPlayer->ViewportClient->RemoveViewportWidgetForPlayer(LimbCountPlayer.Get(), LimbCountWidget.ToSharedRef());
    }
    LimbCountWidget.Reset();
    LimbCountPlayer.Reset();
    if ((!bEnablePrototypePickup && !bUseManualLimbCampaign) || !IsValid(Player) || !Player->ViewportClient)
    {
        return;
    }
    LimbCountPlayer = Player;
    const TWeakObjectPtr<ULimbManagerComponent> WeakManager(this);
    LimbCountWidget = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(18.f)
        [
            SNew(SBorder).Padding(FMargin(12.f, 7.f))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [
                SNew(STextBlock).Text_Lambda([WeakManager]
                {
                    const ULimbManagerComponent* Manager = WeakManager.Get();
                    if (!Manager)
                    {
                        return FText::GetEmpty();
                    }
                    if (Manager->bUseManualLimbCampaign)
                    {
                        return Manager->GetCampaignHUDText();
                    }
                    return FText::Format(NSLOCTEXT("LimbHUD", "Counts", "Kol {0}   Bacak {1}   Kafa {2}   Kuyruk {3}"),
                        Manager->CountMountedType(ELimbType::Arm), Manager->CountMountedType(ELimbType::Leg),
                        Manager->CountMountedType(ELimbType::Head), Manager->CountMountedType(ELimbType::Tail));
                })
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SProgressBar).Visibility(bUseManualLimbCampaign ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
                    .Percent_Lambda([WeakManager]() -> TOptional<float>
                    {
                        const ULimbManagerComponent* Manager = WeakManager.Get();
                        return Manager ? Manager->GetStageProgress(Manager->ActiveLifeForm).Progress : 0.f;
                    })
                ]
            ]
        ];
    Player->ViewportClient->AddViewportWidgetForPlayer(Player, LimbCountWidget.ToSharedRef(), 5);
}

void ULimbManagerComponent::SetInputController(APlayerController* Controller)
{
    if (CollectionWidget && CollectionWidget->GetOwningPlayer() != Controller)
    {
        CollectionWidget->RemoveFromParent();
        CollectionWidget = nullptr;
    }
    if (InputController.IsValid() && LimbInput)
    {
        InputController->PopInputComponent(LimbInput);
    }
    InputController.Reset();
    if (Controller)
    {
        if (!bEnablePrototypePickup && !bUseManualLimbCampaign && !CollectionWidget && Controller->GetLocalPlayer() && Controller->GetLocalPlayer()->ViewportClient)
        {
            CollectionWidget = CreateWidget<ULimbCollectionWidget>(Controller);
            if (CollectionWidget && CollectionWidget->AddToPlayerScreen(60))
            {
                CollectionWidget->UpdateCounts(*this);
            }
        }
        if (!LimbInput)
        {
            LimbInput = NewObject<UInputComponent>(GetOwner());
            LimbInput->RegisterComponent();
            if (bBindWingAbility && !bUseManualLimbCampaign)
            {
                LimbInput->BindKey(EKeys::Q, IE_Pressed, this, &ThisClass::TriggerWingAbility).bConsumeInput = false;
            }
#if !UE_BUILD_SHIPPING
            if (bEnablePrototypeInput && !bUseManualLimbCampaign)
            {
                LimbInput->BindKey(EKeys::L, IE_Pressed, this, &ThisClass::TriggerPrototypeUpgrade).bConsumeInput = false;
            }
#endif
            for (const FKey& Key : {EKeys::LeftShift, EKeys::RightShift})
            {
                FInputKeyBinding SprintDown(FInputChord(Key), IE_Pressed);
                SprintDown.bConsumeInput = false;
                SprintDown.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ThisClass::SetFormSprinting, true);
                LimbInput->KeyBindings.Add(MoveTemp(SprintDown));
                FInputKeyBinding SprintUp(FInputChord(Key), IE_Released);
                SprintUp.bConsumeInput = false;
                SprintUp.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ThisClass::SetFormSprinting, false);
                LimbInput->KeyBindings.Add(MoveTemp(SprintUp));
            }
            LimbInput->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ThisClass::CampaignJump).bConsumeInput = false;
            LimbInput->BindKey(EKeys::SpaceBar, IE_Released, this, &ThisClass::StopCampaignJump).bConsumeInput = false;
            if (bUseManualLimbCampaign)
            {
                LimbInput->BindKey(EKeys::L, IE_Pressed, this, &ThisClass::TriggerPrototypeUpgrade);
            }
            if (bEnablePrototypePickup || bUseManualLimbCampaign)
            {
                const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
                for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
                {
                    FInputKeyBinding Binding(FInputChord(Keys[Index]), IE_Pressed);
                    Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ThisClass::DropPrototypeSlot, Index);
                    LimbInput->KeyBindings.Add(MoveTemp(Binding));
                    if (bUseManualLimbCampaign)
                    {
                        FInputKeyBinding ReturnBinding(FInputChord(Keys[Index], true, false, false, false), IE_Pressed);
                        ReturnBinding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ThisClass::ReturnPrototypeSlot, Index);
                        LimbInput->KeyBindings.Add(MoveTemp(ReturnBinding));
                    }
                }
                LimbInput->BindKey(EKeys::E, IE_Pressed, this, &ThisClass::TriggerPrototypePickup);
            }
        }
        Controller->PushInputComponent(LimbInput);
        InputController = Controller;
    }
    else if (LimbInput)
    {
        LimbInput->DestroyComponent();
        LimbInput = nullptr;
    }
}

void ULimbManagerComponent::TriggerPrototypeUpgrade()
{
    BeginLimbUpgrade();
}

bool ULimbManagerComponent::RegisterSlot(ULimbSlotComponent* Slot)
{
    if (!IsValid(Slot) || Slot->GetOwner() != GetOwner() || Slot->SlotId.IsNone()
        || !Slot->RuntimeId.IsNone() || Slots.Contains(Slot->SlotId))
    {
        return false;
    }
    Slots.Add(Slot->SlotId, Slot);
    Slot->RuntimeId = Slot->SlotId;
    Slot->Manager = this;
    if (Slot->IsRegistered())
    {
        OnUpgradeChanged.Broadcast();
    }
    return true;
}

bool ULimbManagerComponent::UnregisterSlot(FName SlotId)
{
    if (IsSlotOccupied(SlotId))
    {
        return false;
    }
    if (TObjectPtr<ULimbSlotComponent>* Slot = Slots.Find(SlotId))
    {
        if (PreviewSlot == SlotId)
        {
            ClearPreview();
        }
        if (IsValid(*Slot))
        {
            (*Slot)->RuntimeId = NAME_None;
            (*Slot)->Manager.Reset();
        }
        Slots.Remove(SlotId);
        OnUpgradeChanged.Broadcast();
        return true;
    }
    return false;
}

void ULimbManagerComponent::HandleSlotDestroyed(FName SlotId)
{
    const bool bWasOccupied = IsSlotOccupied(SlotId);
    if (bWasOccupied)
    {
        DestroyMountedLimb(SlotId);
    }
    if (SlotId == PreviewSlot)
    {
        ClearPreview();
    }
    Slots.Remove(SlotId);
    if (bWasOccupied)
    {
        RecalculateCharacterStats();
    }
    OnUpgradeChanged.Broadcast();
}

TArray<TObjectPtr<ULimbSlotComponent>> ULimbManagerComponent::RegisterPrototypeSlots(USceneComponent* Parent)
{
    TArray<TObjectPtr<ULimbSlotComponent>> Created;
    if (!IsValid(Parent))
    {
        return Created;
    }
    for (const FLimbSlotData& Definition : PrototypeRootSlots)
    {
        if (Definition.Id.IsNone()
            || (!Definition.SocketName.IsNone() && !Parent->DoesSocketExist(Definition.SocketName)))
        {
            continue;
        }
        ULimbSlotComponent* Slot = NewObject<ULimbSlotComponent>(GetOwner());
        Slot->SlotId = Definition.Id;
        Slot->SlotType = Definition.Type;
        Slot->LimbAlignmentById = Definition.LimbAlignmentById;
        if (RegisterSlot(Slot))
        {
            Slot->SetupAttachment(Parent, Definition.SocketName);
            Slot->SetRelativeTransform(Definition.RelativeTransform);
            Slot->RegisterComponent();
            Created.Add(Slot);
        }
        else
        {
            Slot->DestroyComponent();
        }
    }
    return Created;
}

bool ULimbManagerComponent::IsSlotOccupied(FName SlotId) const
{
    return AttachedLimbs.Contains(SlotId);
}

bool ULimbManagerComponent::CanAttachLimb(const FLimbData& Data, FName SlotId) const
{
    return AttachedLimbs.Num() < MaxLimbs && !IsSlotOccupied(SlotId) && IsCompatible(Data, SlotId);
}

bool ULimbManagerComponent::IsCompatible(const FLimbData& Data, FName SlotId) const
{
    const TObjectPtr<ULimbSlotComponent>* Entry = Slots.Find(SlotId);
    return (!bUseManualLimbCampaign || CampaignInventory.Contains(Data.RunInstanceId))
        && Entry && IsValid(*Entry) && (*Entry)->IsRegistered()
        && Data.Type != ELimbType::Torso && !Data.Id.IsNone()
        && (IsValid(Data.StaticMesh) || IsValid(Data.SkeletalMesh))
        && ((*Entry)->SlotType == ELimbSlotType::Universal || Data.CompatibleSlotTypes.IsEmpty()
            || Data.CompatibleSlotTypes.Contains((*Entry)->SlotType));
}

bool ULimbManagerComponent::CanPlaceUpgradeAt(const FLimbData& Data, FName SlotId) const
{
    return CanAttachLimb(Data, SlotId)
        || ((bEnablePrototypePickup || bUseManualLimbCampaign) && IsSlotOccupied(SlotId) && IsCompatible(Data, SlotId));
}

TArray<ULimbSlotComponent*> ULimbManagerComponent::GetSlots() const
{
    TArray<ULimbSlotComponent*> Result;
    for (const auto& Pair : Slots)
    {
        if (IsValid(Pair.Value) && Pair.Value->IsRegistered())
        {
            Result.Add(Pair.Value);
        }
    }
    Result.Sort([](const ULimbSlotComponent& A, const ULimbSlotComponent& B)
    {
        return A.GetRuntimeId().LexicalLess(B.GetRuntimeId());
    });
    return Result;
}

bool ULimbManagerComponent::BeginLimbUpgrade()
{
    return OpenUpgrade(bUseManualLimbCampaign ? GetLimbInventory() : GenerateLimbOptions());
}

bool ULimbManagerComponent::OpenUpgrade(TArray<FLimbData> NewOptions)
{
    APlayerController* Controller = GetLocalController();
    ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
    UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient : nullptr;
    if (bUpgradeOpen || !Viewport || !UpgradeWidgetClass)
    {
        return false;
    }

    Options = MoveTemp(NewOptions);
    if (Options.IsEmpty() && GetAvailableFusion() == ELimbFusion::None)
    {
        return false;
    }
    UpgradeWidget = CreateWidget<ULimbUpgradeWidget>(Controller, UpgradeWidgetClass);
    if (!UpgradeWidget)
    {
        Options.Reset();
        return false;
    }
    const bool bAlreadyPaused = UGameplayStatics::IsGamePaused(this);
    if (!bAlreadyPaused && !Controller->SetPause(true))
    {
        UpgradeWidget = nullptr;
        Options.Reset();
        return false;
    }

    bOwnsPause = !bAlreadyPaused;
    SetFormSprinting(false);
    bUpgradeOpen = true;
    UpgradeController = Controller;
    bHadMouseCursor = Controller->bShowMouseCursor;
    bViewportIgnoredInput = Viewport->IgnoreInput();
    bViewportHidCursorDuringCapture = Viewport->HideCursorDuringCapture();
    PreviousCaptureMode = Viewport->GetMouseCaptureMode();
    PreviousLockMode = Viewport->GetMouseLockMode();
    if (const TSharedPtr<FSlateUser> SlateUser = LocalPlayer->GetSlateUser())
    {
        PreviousFocus = SlateUser->GetFocusedWidget();
    }

    UpgradeWidget->SetManager(this);
    if (!UpgradeWidget->AddToPlayerScreen(50))
    {
        FinishUpgrade(false, NAME_None, false);
        return false;
    }
    UpgradeWidget->ActivateWidget();
    Controller->bShowMouseCursor = true;
    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(UpgradeWidget->TakeWidget());
    Controller->SetInputMode(InputMode);
    OnUpgradeChanged.Broadcast();
    return true;
}

bool ULimbManagerComponent::SelectLimb(int32 OptionIndex)
{
    if (!bUpgradeOpen || !Options.IsValidIndex(OptionIndex) || GetUpgradeSlots(Options[OptionIndex]).IsEmpty())
    {
        return false;
    }
    ClearPreview();
    SelectedOption = OptionIndex;
    OnUpgradeChanged.Broadcast();
    return true;
}

bool ULimbManagerComponent::PreviewLimb(FName SlotId)
{
    if (!bUpgradeOpen || !Options.IsValidIndex(SelectedOption) || !CanPlaceUpgradeAt(Options[SelectedOption], SlotId))
    {
        return false;
    }
    if (PreviewSlot == SlotId && IsValid(PreviewMesh))
    {
        return true;
    }
    ClearPreview();
    PreviewMesh = CreateVisual(Options[SelectedOption], Slots.FindChecked(SlotId), true);
    if (IsValid(PreviewMesh))
    {
        PreviewSlot = SlotId;
    }
    OnUpgradeChanged.Broadcast();
    return IsValid(PreviewMesh);
}

bool ULimbManagerComponent::ConfirmPlacement()
{
    if (!bUpgradeOpen || !IsValid(PreviewMesh) || !Options.IsValidIndex(SelectedOption))
    {
        return false;
    }
    const FLimbData& Data = Options[SelectedOption];
    const FName LimbId = Data.Id;
    if (!MountLimb(Data, PreviewSlot, PreviewMesh))
    {
        return false;
    }
    CampaignInventory.Remove(Data.RunInstanceId);
    PreviewMesh = nullptr;
    if (IsValid(PendingPickup))
    {
        DroppedLimbs.Remove(PendingPickup);
        PendingPickup->Destroy();
    }
    FinishUpgrade(true, LimbId);
    if (bUseManualLimbCampaign)
    {
        CheckCampaignGrowth();
        OnCampaignChanged.Broadcast();
    }
    return true;
}

bool ULimbManagerComponent::PlaceSelectedLimbInEmptySlot(FName SlotId)
{
    if (bEnablePrototypePickup || bUseManualLimbCampaign)
    {
        return PreviewLimb(SlotId) && ConfirmPlacement();
    }
    if (!bUpgradeOpen || !Options.IsValidIndex(SelectedOption))
    {
        return false;
    }
    const FLimbData& Data = Options[SelectedOption];
    const FName LimbId = Data.Id;
    if (!MountLimb(Data, SlotId, nullptr))
    {
        return false;
    }
    FinishUpgrade(true, LimbId);
    return true;
}

void ULimbManagerComponent::CancelPlacement()
{
    FinishUpgrade(false, NAME_None);
}

void ULimbManagerComponent::BackToOptions()
{
    if (bUpgradeOpen)
    {
        ClearPreview();
        SelectedOption = INDEX_NONE;
        OnUpgradeChanged.Broadcast();
    }
}

void ULimbManagerComponent::ClearPreview()
{
    if (IsValid(PreviewMesh))
    {
        PreviewMesh->DestroyComponent();
    }
    PreviewMesh = nullptr;
    PreviewSlot = NAME_None;
}

void ULimbManagerComponent::FinishUpgrade(bool bPlaced, FName LimbId, bool bNotify)
{
    if (!bUpgradeOpen)
    {
        return;
    }

    bUpgradeOpen = false;
    PendingPickup = nullptr;
    ClearPreview();
    Options.Reset();
    SelectedOption = INDEX_NONE;
    if (IsValid(UpgradeWidget))
    {
        UpgradeWidget->DeactivateWidget();
        UpgradeWidget->RemoveFromParent();
        UpgradeWidget = nullptr;
    }
    if (APlayerController* Controller = UpgradeController.Get())
    {
        Controller->bShowMouseCursor = bHadMouseCursor;
        Controller->SetInputMode(FInputModeGameOnly());
        if (ULocalPlayer* LocalPlayer = Controller->GetLocalPlayer(); LocalPlayer && LocalPlayer->ViewportClient)
        {
            UGameViewportClient* Viewport = LocalPlayer->ViewportClient;
            Viewport->SetIgnoreInput(bViewportIgnoredInput);
            Viewport->SetMouseCaptureMode(PreviousCaptureMode);
            Viewport->SetMouseLockMode(PreviousLockMode);
            Viewport->SetHideCursorDuringCapture(bViewportHidCursorDuringCapture);
            if (const TSharedPtr<SWidget> Focus = PreviousFocus.Pin())
            {
                LocalPlayer->GetSlateOperations().SetUserFocus(Focus.ToSharedRef());
            }
        }
        if (bOwnsPause)
        {
            Controller->SetPause(false);
        }
    }
    UpgradeController.Reset();
    PreviousFocus.Reset();
    bOwnsPause = false;
    if (bPlaced)
    {
        RecalculateCharacterStats();
    }
    if (bNotify)
    {
        OnUpgradeFinished.Broadcast(bPlaced, LimbId);
    }
}

UMeshComponent* ULimbManagerComponent::CreateVisual(const FLimbData& Data, USceneComponent* Parent, bool bPreview)
{
    if (!IsValid(Parent))
    {
        return nullptr;
    }
    UMeshComponent* Visual = nullptr;
    if (IsValid(Data.SkeletalMesh))
    {
        USkeletalMeshComponent* Skeletal = NewObject<USkeletalMeshComponent>(Parent->GetOwner());
        Skeletal->SetSkeletalMesh(Data.SkeletalMesh);
        Visual = Skeletal;
    }
    else if (IsValid(Data.StaticMesh))
    {
        UStaticMeshComponent* Static = NewObject<UStaticMeshComponent>(Parent->GetOwner());
        Static->SetStaticMesh(Data.StaticMesh);
        Static->PrimaryComponentTick.bCanEverTick = false;
        Visual = Static;
    }
    if (!Visual)
    {
        return nullptr;
    }
    Visual->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Visual->SetGenerateOverlapEvents(false);
    Visual->SetCanEverAffectNavigation(false);
    Visual->SetCastShadow(!bPreview);
    Visual->SetupAttachment(Parent);
    FTransform Attachment = ResolveSlotAlignment(Data, Cast<ULimbSlotComponent>(Parent));
    if (IsValid(Data.SkeletalMesh) && !Data.AttachmentBone.IsNone())
    {
        const FReferenceSkeleton& Reference = Data.SkeletalMesh->GetRefSkeleton();
        const TArray<FTransform>& RefPose = Reference.GetRefBonePose();
        int32 Index = Reference.FindBoneIndex(Data.AttachmentBone);
        if (Index != INDEX_NONE)
        {
            FTransform Anchor = RefPose[Index];
            while ((Index = Reference.GetParentIndex(Index)) != INDEX_NONE)
            {
                Anchor *= RefPose[Index];
            }
            Attachment = Anchor.Inverse() * Attachment;
        }
    }
    Visual->SetRelativeTransform(Attachment);
    Visual->RegisterComponent();
    Visual->SetComponentTickEnabled(false);
    return Visual;
}

bool ULimbManagerComponent::MountLimb(const FLimbData& Data, FName SlotId, UMeshComponent* ExistingVisual)
{
    if (ExistingVisual ? !CanPlaceUpgradeAt(Data, SlotId) : !CanAttachLimb(Data, SlotId))
    {
        return false;
    }
    UMeshComponent* Visual = ExistingVisual ? ExistingVisual : CreateVisual(Data, Slots.FindChecked(SlotId), false);
    if (!IsValid(Visual))
    {
        return false;
    }
    if (const FAttachedLimb* Old = AttachedLimbs.Find(SlotId))
    {
        if (!IsValid(Old->Mesh))
        {
            return false;
        }
        const FBoxSphereBounds Bounds = Old->Mesh->Bounds;
        if (bUseManualLimbCampaign && !Old->Data.RunInstanceId.IsNone())
        {
            CampaignInventory.Add(Old->Data.RunInstanceId, Old->Data);
        }
        else if (!SpawnDroppedLimb(Old->Data, Old->Mesh->GetComponentTransform(), Bounds.Origin,
            FMath::Clamp(Bounds.BoxExtent.Z, 5.f, 22.f)))
        {
            return false;
        }
        DestroyMountedLimb(SlotId);
    }
    Visual->SetCastShadow(true);
    if (USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(Visual))
    {
        Skeletal->SetComponentTickEnabled(true);
        if (IsValid(Data.MountedAnimation))
        {
            Skeletal->PlayAnimation(Data.MountedAnimation, true);
        }
    }
    FAttachedLimb& Limb = AttachedLimbs.Add(SlotId);
    Limb.Data = Data;
    Limb.Mesh = Visual;
    ++CollectedLimbs.FindOrAdd(Data.Type);
    return true;
}

bool ULimbManagerComponent::AttachLimb(const FLimbData& Data, FName SlotId)
{
    if (!MountLimb(Data, SlotId, nullptr))
    {
        return false;
    }
    if (PreviewSlot == SlotId)
    {
        ClearPreview();
    }
    RecalculateCharacterStats();
    if (bUseManualLimbCampaign)
    {
        CampaignInventory.Remove(Data.RunInstanceId);
        CheckCampaignGrowth();
        OnCampaignChanged.Broadcast();
    }
    OnUpgradeChanged.Broadcast();
    return true;
}

void ULimbManagerComponent::DestroyMountedLimb(FName SlotId)
{
    FAttachedLimb Limb;
    if (!AttachedLimbs.RemoveAndCopyValue(SlotId, Limb))
    {
        return;
    }
    if (IsValid(Limb.Mesh))
    {
        Limb.Mesh->DestroyComponent();
    }
}

bool ULimbManagerComponent::RemoveLimb(FName SlotId)
{
    if (bUseManualLimbCampaign && bUpgradeOpen)
    {
        return false;
    }
    if (!IsSlotOccupied(SlotId))
    {
        return false;
    }
    DestroyMountedLimb(SlotId);
    RecalculateCharacterStats();
    OnUpgradeChanged.Broadcast();
    return true;
}

void ULimbManagerComponent::DropPrototypeSlot(int32 Index)
{
    const TArray<ULimbSlotComponent*> Available = GetSlots();
    if (Available.IsValidIndex(Index))
    {
        DropLimb(Available[Index]->GetRuntimeId());
    }
}

void ULimbManagerComponent::ReturnPrototypeSlot(int32 Index)
{
    const TArray<ULimbSlotComponent*> Available = GetSlots();
    if (Available.IsValidIndex(Index))
    {
        ReturnLimbToInventory(Available[Index]->GetRuntimeId());
    }
}

void ULimbManagerComponent::CampaignJump()
{
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && (bUseManualLimbCampaign || bUseEncounterLifeForms) && Character->GetCharacterMovement()->JumpZVelocity > 0.f)
    {
        if (bUseFrogJump)
        {
            StartFrogJump(*Character);
        }
        else
        {
            Character->Jump();
        }
    }
}

void ULimbManagerComponent::StopCampaignJump()
{
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && (bUseManualLimbCampaign || bUseEncounterLifeForms))
    {
        Character->StopJumping();
    }
}

void ULimbManagerComponent::TriggerPrototypePickup()
{
    PickUpNearestLimb();
}

bool ULimbManagerComponent::DropLimb(FName SlotId)
{
    const FAttachedLimb* Entry = AttachedLimbs.Find(SlotId);
    if (bUpgradeOpen || !Entry || !IsValid(Entry->Mesh) || !GetWorld())
    {
        return false;
    }

    const FBoxSphereBounds Bounds = Entry->Mesh->Bounds;
    if (!SpawnDroppedLimb(Entry->Data, Entry->Mesh->GetComponentTransform(), Bounds.Origin,
        FMath::Clamp(Bounds.BoxExtent.Z, 5.f, 22.f)))
    {
        return false;
    }
    return RemoveLimb(SlotId);
}

bool ULimbManagerComponent::SpawnDroppedLimb(const FLimbData& Data, const FTransform& VisualTransform,
    FVector Center, float Radius)
{
    AActor* Drop = GetWorld()->SpawnActor<AActor>();
    if (!IsValid(Drop))
    {
        return false;
    }
    USphereComponent* PhysicsRoot = NewObject<USphereComponent>(Drop);
    Drop->SetRootComponent(PhysicsRoot);
    PhysicsRoot->SetSphereRadius(Radius);
    PhysicsRoot->SetCollisionProfileName(TEXT("PhysicsActor"));
    PhysicsRoot->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    PhysicsRoot->RegisterComponent();
    Drop->SetActorLocation(Center);

    UMeshComponent* DroppedVisual = CreateVisual(Data, PhysicsRoot, false);
    if (!IsValid(DroppedVisual))
    {
        Drop->Destroy();
        return false;
    }
    DroppedVisual->SetWorldTransform(VisualTransform);
    if (USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(DroppedVisual))
    {
        Skeletal->bPauseAnims = true;
    }
    PhysicsRoot->SetSimulatePhysics(true);
    DroppedLimbs.Add(Drop, Data);
    return true;
}

bool ULimbManagerComponent::PickUpNearestLimb()
{
    if (bUseManualLimbCampaign)
    {
        return CollectCampaignPickup();
    }
    if (bUpgradeOpen)
    {
        return false;
    }
    AActor* Nearest = nullptr;
    float DistanceSquared = FMath::Square(175.f);
    const FLimbData* FoundData = nullptr;
    for (const auto& Entry : DroppedLimbs)
    {
        if (!IsValid(Entry.Key))
        {
            continue;
        }
        const float Distance = FVector::DistSquared(Entry.Key->GetActorLocation(), GetOwner()->GetActorLocation());
        if (Distance < DistanceSquared && !GetUpgradeSlots(Entry.Value).IsEmpty())
        {
            Nearest = Entry.Key;
            FoundData = &Entry.Value;
            DistanceSquared = Distance;
        }
    }
    if (!FoundData || !OpenUpgrade({*FoundData}))
    {
        return false;
    }
    PendingPickup = Nearest;
    return SelectLimb(0);
}

void ULimbManagerComponent::RecalculateCharacterStats()
{
    const bool bEvolved = (bUseEncounterLifeForms || !bEnablePrototypePickup) && !bUseManualLimbCampaign && EvolveIfReady();
    CurrentModifiers = CarriedEncounterModifiers;
    for (const auto& Pair : AttachedLimbs)
    {
        CurrentModifiers += Pair.Value.Data.Modifiers;
    }
    CurrentModifiers.MovementSpeed *= LimbMovementSpeedBonusScale;
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        if (bUseManualLimbCampaign || bUseEncounterLifeForms)
        {
            UpdateFormClearance(*Character);
        }
        else
        {
            UpdateLegClearance(*Character);
        }
        if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
        {
            if (bUseFrogJump)
            {
                UpdateFrogJumpProfile(*Character);
            }
            const float BaseSpeed = Movement->MaxWalkSpeed - AppliedSpeedBonus;
            const float RequestedBonus = bApplyCharacterMovementSpeed ? CurrentModifiers.MovementSpeed : 0.f;
            Movement->MaxWalkSpeed = FMath::Max(0.f, BaseSpeed + RequestedBonus);
            AppliedSpeedBonus = Movement->MaxWalkSpeed - BaseSpeed;
        }
    }
    if (CollectionWidget)
    {
        CollectionWidget->UpdateCounts(*this);
    }
    if (bEvolved)
    {
        OnFormEvolved.Broadcast(FormLevel);
    }
    OnStatsChanged.Broadcast(CurrentModifiers);
    const int32 SlotCount = GetSlots().Num();
    const bool bAllSlotsFilled = SlotCount > 0 && AttachedLimbs.Num() == SlotCount;
    const bool bJustFilled = bAllSlotsFilled && !bAllSlotsWereFilled;
    bAllSlotsWereFilled = bAllSlotsFilled;
    if (bJustFilled)
    {
        OnAllSlotsFilled.Broadcast();
    }
}

void ULimbManagerComponent::UpdateLegClearance(ACharacter& Character)
{
    UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
    const float ShapeScale = Capsule->GetShapeScale();
    if (ShapeScale <= UE_SMALL_NUMBER)
    {
        return;
    }

    const FVector Center = Capsule->GetComponentLocation();
    const float CurrentHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
    float TargetHalfHeight = CurrentHalfHeight - AppliedCapsuleHalfHeight;
    for (const auto& Pair : AttachedLimbs)
    {
        const FAttachedLimb& Limb = Pair.Value;
        if (Limb.Data.Type == ELimbType::Leg && IsValid(Limb.Mesh))
        {
            const FBoxSphereBounds Bounds = Limb.Mesh->CalcBounds(Limb.Mesh->GetComponentTransform());
            const double Bottom = Bounds.Origin.Z - Bounds.BoxExtent.Z;
            TargetHalfHeight = FMath::Max(TargetHalfHeight, static_cast<float>((Center.Z - Bottom) / ShapeScale));
        }
    }

    const float HeightChange = TargetHalfHeight - CurrentHalfHeight;
    if (FMath::IsNearlyZero(HeightChange))
    {
        return;
    }

    // Shift the center by the size change so the bottom of the capsule stays in place.
    const FVector Offset = FVector::UpVector * (HeightChange * ShapeScale);
    const FQuat Rotation = Capsule->GetComponentQuat();
    if (HeightChange > 0.f && Capsule->IsQueryCollisionEnabled())
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(LimbClearance), false, &Character);
        FCollisionResponseParams Responses;
        Capsule->InitSweepCollisionParams(Query, Responses);
        const FCollisionShape Shape = FCollisionShape::MakeCapsule(
            Capsule->GetScaledCapsuleRadius(), TargetHalfHeight * ShapeScale);
        if (GetWorld()->OverlapBlockingTestByChannel(Center + Offset, Rotation, Capsule->GetCollisionObjectType(),
            Shape, Query, Responses))
        {
            return;
        }
    }

    {
        FScopedMovementUpdate MovementUpdate(Capsule, EScopedUpdate::DeferredUpdates);
        Capsule->SetCapsuleHalfHeight(TargetHalfHeight, false);
        Capsule->MoveComponent(Offset, Rotation, false);
        AppliedCapsuleHalfHeight += HeightChange;
    }
    Character.GetCharacterMovement()->bForceNextFloorCheck = true;
}

TArray<ULimbSlotComponent*> ULimbManagerComponent::GetAvailableSlots(const FLimbData& Data) const
{
    return GetSlots().FilterByPredicate([this, &Data](const ULimbSlotComponent* Slot)
    {
        return CanAttachLimb(Data, Slot->GetRuntimeId());
    });
}

TArray<ULimbSlotComponent*> ULimbManagerComponent::GetUpgradeSlots(const FLimbData& Data) const
{
    return GetSlots().FilterByPredicate([this, &Data](const ULimbSlotComponent* Slot)
    {
        return CanPlaceUpgradeAt(Data, Slot->GetRuntimeId());
    });
}

TArray<FLimbData> ULimbManagerComponent::GenerateLimbOptions() const
{
    TArray<const FLimbData*> Candidates;
    TSet<FName> SeenIds;
    const auto AddCandidate = [this, &Candidates, &SeenIds](const FLimbData& Data)
    {
        if (!FMath::IsFinite(Data.SelectionWeight) || Data.SelectionWeight <= 0.f || SeenIds.Contains(Data.Id))
        {
            return;
        }
        for (const auto& Pair : Slots)
        {
            if (CanPlaceUpgradeAt(Data, Pair.Key))
            {
                Candidates.Add(&Data);
                SeenIds.Add(Data.Id);
                return;
            }
        }
    };
    for (const ULimbDataAsset* Asset : Catalog)
    {
        if (IsValid(Asset))
        {
            AddCandidate(Asset->Data);
        }
    }

    TArray<FLimbData> Result;
    if (bEnablePrototypePickup)
    {
        for (const FLimbData* Candidate : Candidates)
        {
            Result.Add(*Candidate);
        }
        return Result;
    }
    while (Result.Num() < 3 && !Candidates.IsEmpty())
    {
        double TotalWeight = 0.;
        for (const FLimbData* Candidate : Candidates)
        {
            TotalWeight += Candidate->SelectionWeight;
        }
        double Roll = FMath::FRand() * TotalWeight;
        int32 Pick = Candidates.Num() - 1;
        for (int32 Index = 0; Index < Candidates.Num(); ++Index)
        {
            Roll -= Candidates[Index]->SelectionWeight;
            if (Roll < 0.)
            {
                Pick = Index;
                break;
            }
        }
        Result.Add(*Candidates[Pick]);
        Candidates.RemoveAtSwap(Pick);
    }
    return Result;
}

