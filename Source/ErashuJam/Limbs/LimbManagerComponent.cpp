#include "LimbManagerComponent.h"

#include "LimbSlotComponent.h"
#include "LimbUpgradeWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/CollisionProfile.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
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
    PrimaryComponentTick.bCanEverTick = false;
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
        PrototypeSlots = RegisterPrototypeSlots(GetOwner()->GetRootComponent());
    }
    if (APawn* Pawn = Cast<APawn>(GetOwner()))
    {
        Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &ThisClass::HandleControllerChanged);
        SetInputController(GetLocalController());
    }
}

void ULimbManagerComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    FinishUpgrade(false, NAME_None, false);
    SetInputController(nullptr);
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
    RootVisual.AttachmentTransform = PrototypeTorsoTransform;
    PrototypeTorso = CreateVisual(RootVisual, GetOwner()->GetRootComponent(), false);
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
        if (!CollectionWidget && Controller->GetLocalPlayer() && Controller->GetLocalPlayer()->ViewportClient)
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
            if (bBindWingAbility)
            {
                LimbInput->BindKey(EKeys::Q, IE_Pressed, this, &ThisClass::TriggerWingAbility).bConsumeInput = false;
            }
#if !UE_BUILD_SHIPPING
            if (bEnablePrototypeInput)
            {
                LimbInput->BindKey(EKeys::L, IE_Pressed, this, &ThisClass::TriggerPrototypeUpgrade).bConsumeInput = false;
            }
#endif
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
    return Entry && IsValid(*Entry) && (*Entry)->IsRegistered()
        && Data.Type != ELimbType::Torso && !Data.Id.IsNone()
        && (IsValid(Data.StaticMesh) || IsValid(Data.SkeletalMesh))
        && ((*Entry)->SlotType == ELimbSlotType::Universal || Data.CompatibleSlotTypes.IsEmpty()
            || Data.CompatibleSlotTypes.Contains((*Entry)->SlotType));
}

bool ULimbManagerComponent::CanPlaceUpgradeAt(const FLimbData& Data, FName SlotId) const
{
    return CanAttachLimb(Data, SlotId);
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
    APlayerController* Controller = GetLocalController();
    ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
    UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient : nullptr;
    if (bUpgradeOpen || !Viewport || !UpgradeWidgetClass)
    {
        return false;
    }

    Options = GenerateLimbOptions();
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
    PreviewMesh = nullptr;
    FinishUpgrade(true, LimbId);
    return true;
}

bool ULimbManagerComponent::PlaceSelectedLimbInEmptySlot(FName SlotId)
{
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
        USkeletalMeshComponent* Skeletal = NewObject<USkeletalMeshComponent>(GetOwner());
        Skeletal->SetSkeletalMesh(Data.SkeletalMesh);
        Visual = Skeletal;
    }
    else if (IsValid(Data.StaticMesh))
    {
        UStaticMeshComponent* Static = NewObject<UStaticMeshComponent>(GetOwner());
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
    Visual->SetRelativeTransform(Data.AttachmentTransform);
    Visual->RegisterComponent();
    Visual->SetComponentTickEnabled(false);
    return Visual;
}

bool ULimbManagerComponent::MountLimb(const FLimbData& Data, FName SlotId, UMeshComponent* ExistingVisual)
{
    if (!CanAttachLimb(Data, SlotId))
    {
        return false;
    }
    UMeshComponent* Visual = ExistingVisual ? ExistingVisual : CreateVisual(Data, Slots.FindChecked(SlotId), false);
    if (!IsValid(Visual))
    {
        return false;
    }
    Visual->SetCastShadow(true);
    // Skeletal meshes can animate once mounted.
    if (USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(Visual))
    {
        Skeletal->SetComponentTickEnabled(true);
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
    if (!IsSlotOccupied(SlotId))
    {
        return false;
    }
    DestroyMountedLimb(SlotId);
    RecalculateCharacterStats();
    OnUpgradeChanged.Broadcast();
    return true;
}

void ULimbManagerComponent::RecalculateCharacterStats()
{
    const bool bEvolved = EvolveIfReady();
    CurrentModifiers = FLimbStats();
    for (const auto& Pair : AttachedLimbs)
    {
        CurrentModifiers += Pair.Value.Data.Modifiers;
    }
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        UpdateLegClearance(*Character);
        if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
        {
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

