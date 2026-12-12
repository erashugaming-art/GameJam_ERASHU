#include "SemenderMechanics.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "../Limbs/LimbManagerComponent.h"
#include "../Limbs/LimbSlotComponent.h"
#include "TimerManager.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const FName DroppedTag(TEXT("SemenderPlayerDrop"));
bool InSemender(const UObject* Context)
{
    return UGameplayStatics::GetCurrentLevelName(Context) == TEXT("L_Semender");
}

template<class T>
T* FindNearby(const APawn& Pawn, double Range = 260.)
{
    T* Found = nullptr;
    double Best = FMath::Square(Range);
    for (TActorIterator<T> It(Pawn.GetWorld()); It; ++It)
    {
        const double Distance = FVector::DistSquared(Pawn.GetActorLocation(), It->GetActorLocation());
        if (Distance < Best)
        {
            Found = *It;
            Best = Distance;
        }
    }
    return Found;
}
}

ASemenderPuzzleDoor::ASemenderPuzzleDoor()
{
    Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
    SetRootComponent(Panel);
    Clearance = CreateDefaultSubobject<UBoxComponent>(TEXT("ClosingClearance"));
    Clearance->SetupAttachment(Panel);
    Clearance->SetAbsolute(true, true, true);
    Clearance->SetBoxExtent(FVector(65, 75, 120));
    Clearance->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

void ASemenderPuzzleDoor::BeginPlay()
{
    Super::BeginPlay();
    ClosedPosition = GetActorLocation();
    Clearance->SetWorldLocation(ClosedPosition);
    Clearance->SetWorldRotation(GetActorRotation());
}

void ASemenderPuzzleDoor::SetOpen(bool bOpen)
{
    if (InSemender(this) && (bOpen != bTargetOpen))
    {
        bTargetOpen = bOpen;
        SetActorTickEnabled(true);
    }
}

void ASemenderPuzzleDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    TArray<AActor*> Pawns;
    Clearance->GetOverlappingActors(Pawns, APawn::StaticClass());
    const FVector OpenPosition = ClosedPosition + GetActorRotation().RotateVector(OpenOffset);
    const FVector Target = bTargetOpen || !Pawns.IsEmpty() ? OpenPosition : ClosedPosition;
    const FVector Next = FMath::VInterpConstantTo(GetActorLocation(), Target, DeltaSeconds,
        OpenOffset.Size() / FMath::Max(.05f, TravelSeconds));
    SetActorLocation(Next, true);
    if (GetActorLocation().Equals(Target, .5) && (bTargetOpen || Pawns.IsEmpty()))
    {
        SetActorTickEnabled(false);
    }
}

ASemenderPressurePlate::ASemenderPressurePlate()
{
    Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
    SetRootComponent(Plate);
    Sensor = CreateDefaultSubobject<UBoxComponent>(TEXT("WeightSensor"));
    Sensor->SetupAttachment(Plate);
    Sensor->SetBoxExtent(FVector(65,65,48));
    Sensor->SetRelativeLocation(FVector(0,0,45));
    Sensor->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
}

void ASemenderPressurePlate::BeginPlay()
{
    Super::BeginPlay();
    if (InSemender(this))
    {
        RestLocation = GetActorLocation();
        GetWorldTimerManager().SetTimer(SampleTimer, this, &ThisClass::Sample, .12f, true);
    }
}

void ASemenderPressurePlate::Sample()
{
    if (!IsValid(Door))
    {
        return;
    }
    TArray<AActor*> Objects;
    Sensor->GetOverlappingActors(Objects);
    float Weight = 0.f;
    for (AActor* Object : Objects)
    {
        if (Object->ActorHasTag(DroppedTag))
        {
            if (const auto* Root = Cast<UPrimitiveComponent>(Object->GetRootComponent()))
            {
                Weight += Root->GetMass();
            }
        }
    }
    const bool bPressed = Weight >= RequiredMass;
    SetActorLocation(RestLocation - FVector(0., 0., bPressed ? 4. : 0.));
    Door->SetOpen(bPressed);
}

ASemenderNarrowPassage::ASemenderNarrowPassage()
{
    Barrier = CreateDefaultSubobject<UBoxComponent>(TEXT("PassageBarrier"));
    SetRootComponent(Barrier);
    Barrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Barrier->SetCollisionResponseToAllChannels(ECR_Ignore);
    Barrier->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void ASemenderNarrowPassage::BeginPlay()
{
    Super::BeginPlay();
    Barrier->SetBoxExtent(FVector(18.,OpeningWidth*.5,OpeningHeight*.5));
}

bool ASemenderNarrowPassage::Blocks(const APawn& Pawn, const ULimbManagerComponent& Manager) const
{
    const FTransform Local = GetActorTransform().Inverse();
    FBox Box(ForceInit);
    for (const UMeshComponent* Mesh : Manager.GetActiveFormPreviewMeshes())
    {
        if (IsValid(Mesh))
        {
            Box += Mesh->CalcBounds(Mesh->GetComponentTransform() * Local).GetBox();
        }
    }
    double Width = Box.IsValid ? Box.GetSize().Y : 0.;
    double Height = Box.IsValid ? Box.GetSize().Z : 0.;
    if (const auto* Character = Cast<ACharacter>(&Pawn))
    {
        Width = FMath::Max(Width, Character->GetCapsuleComponent()->GetScaledCapsuleRadius()*2.);
        Height = FMath::Max(Height, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*2.);
    }
    return Width > OpeningWidth || Height > OpeningHeight;
}

ASemenderLimbPuzzleSocket::ASemenderLimbPuzzleSocket()
{
    Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("LimbAnchor"));
    SetRootComponent(Anchor);
    AcceptedTypes = {ELimbType::Claw, ELimbType::Arm, ELimbType::Leg, ELimbType::Tail};
}

bool ASemenderLimbPuzzleSocket::Accepts(ELimbType Type) const
{
    return InSemender(this) && !MountedVisual && IsValid(Door) && AcceptedTypes.Contains(Type);
}

bool ASemenderLimbPuzzleSocket::Place(AActor& Dropped)
{
    if (!InSemender(this) || MountedVisual || !Dropped.ActorHasTag(DroppedTag) || !IsValid(Door))
    {
        return false;
    }
    const UMeshComponent* Original = Dropped.FindComponentByClass<UMeshComponent>();
    if (!Original)
    {
        return false;
    }
    if (const auto* Skeletal = Cast<USkeletalMeshComponent>(Original))
    {
        auto* Visual = NewObject<USkeletalMeshComponent>(this);
        Visual->SetSkeletalMeshAsset(Skeletal->GetSkeletalMeshAsset());
        MountedVisual = Visual;
    }
    else if (const auto* Static = Cast<UStaticMeshComponent>(Original))
    {
        auto* Visual = NewObject<UStaticMeshComponent>(this);
        Visual->SetStaticMesh(Static->GetStaticMesh());
        MountedVisual = Visual;
    }
    if (!MountedVisual)
    {
        return false;
    }
    MountedVisual->SetupAttachment(Anchor);
    MountedVisual->SetRelativeScale3D(Original->GetComponentScale());
    MountedVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MountedVisual->RegisterComponent();
    Dropped.Destroy();
    Door->SetOpen(true);
    return true;
}

void ASemenderSacrificeGate::Unlock()
{
    bUnlocked = true;
    SetOpen(true);
}
void ASemenderMechanicManager::BeginPlay()
{
    Super::BeginPlay();
    if (!InSemender(this))
    {
        return;
    }
    for (TActorIterator<ASemenderNarrowPassage> It(GetWorld()); It; ++It)
    {
        Passages.Add(*It);
    }
    for (TActorIterator<ALimbPickup> It(GetWorld()); It; ++It)
    {
        AuthoredLimbTypes.Add(It->GetPickupData());
    }
    GetWorldTimerManager().SetTimer(PollTimer, this, &ThisClass::Poll, .1f, true);
}

void ASemenderMechanicManager::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(PollTimer);
    if (Player.IsValid() && Controls)
    {
        Player->PopInputComponent(Controls);
    }
    if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport(); Viewport && Overlay)
    {
        Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    }
    Super::EndPlay(Reason);
}

ULimbManagerComponent* ASemenderMechanicManager::GetLimbs() const
{
    APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
    auto* Manager = Pawn ? Pawn->FindComponentByClass<ULimbManagerComponent>() : nullptr;
    return Manager && !Manager->IsUpgradeOpen() ? Manager : nullptr;
}

TArray<ULimbSlotComponent*> ASemenderMechanicManager::GetSlots(ULimbManagerComponent& Manager) const
{
    auto Slots = Manager.GetSlots();
    Slots.Sort([](const ULimbSlotComponent& A, const ULimbSlotComponent& B)
    {
        return A.GetRuntimeId().LexicalLess(B.GetRuntimeId());
    });
    return Slots;
}

void ASemenderMechanicManager::Poll()
{
    APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
    if (!Controller || !Controller->IsLocalController())
    {
        return;
    }
    if (Player.Get() != Controller)
    {
        if (Player.IsValid() && Controls)
        {
            Player->PopInputComponent(Controls);
        }
        Player = Controller;
        Controls = NewObject<UInputComponent>(this);
        Controls->RegisterComponent();
        Controls->BindKey(EKeys::Tab, IE_Pressed, this, &ThisClass::ToggleMenu);
        Player->PushInputComponent(Controls);
        if (!Overlay)
        {
            Overlay = SNew(SOverlay)
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(18.f)
                [
                    SNew(SBorder).Padding(9.f)
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SAssignNew(MenuRows, SVerticalBox).Visibility(EVisibility::Collapsed)
                        ]
                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SAssignNew(Status, STextBlock).ColorAndOpacity(FLinearColor::White)
                        ]
                    ]
                ];
            if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
            {
                Viewport->AddViewportWidgetContent(Overlay.ToSharedRef());
            }
            Notify(FText::FromString(TEXT("Tab: uzuvlar  •  E: topla")));
        }
    }

    APawn* Pawn = Controller->GetPawn();
    auto* Limbs = Pawn ? Pawn->FindComponentByClass<ULimbManagerComponent>() : nullptr;
    if (!Limbs)
    {
        return;
    }
    for (const auto& Entry : Passages)
    {
        if (auto* Passage = Entry.Get())
        {
            const bool bBlocked = Passage->Blocks(*Pawn, *Limbs);
            Passage->Barrier->SetCollisionEnabled(bBlocked ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
            if (bBlocked && FVector::DistSquared(Pawn->GetActorLocation(), Passage->GetActorLocation()) < FMath::Square(165.))
            {
                Notify(FText::FromString(TEXT("Bu geçitten geçmek için bazı uzuvlarından vazgeçmelisin.")));
            }
        }
    }
}

void ASemenderMechanicManager::Notify(const FText& Message) const
{
    if (Status)
    {
        Status->SetText(Message);
    }
}

void ASemenderMechanicManager::ToggleMenu()
{
    if (!MenuRows || !GetLimbs())
    {
        return;
    }
    bMenuOpen = !bMenuOpen;
    bConfirmDiscard = false;
    MenuRows->SetVisibility(bMenuOpen ? EVisibility::Visible : EVisibility::Collapsed);
    if (bMenuOpen)
    {
        RebuildMenu();
    }
}

void ASemenderMechanicManager::RebuildMenu()
{
    auto* Limbs = GetLimbs();
    if (!MenuRows || !bMenuOpen || !Limbs)
    {
        return;
    }
    MenuRows->ClearChildren();
    auto AddButton = [this](const FText& Label, TFunction<void()> Action)
    {
        MenuRows->AddSlot().AutoHeight().Padding(2.f)[
            SNew(SButton).Text(Label).OnClicked_Lambda([Action = MoveTemp(Action)]()
            {
                Action();
                return FReply::Handled();
            })];
    };
    for (const auto* Slot : GetSlots(*Limbs))
    {
        const FName Id = Slot->GetRuntimeId();
        const FText Label = FText::Format(FText::FromString(TEXT("{0}{1}  |  {2}")),
            FText::FromString(Id == SelectedSlot ? TEXT("▶ ") : TEXT("")),
            FText::FromName(Id), FText::FromString(Limbs->IsSlotOccupied(Id) ? TEXT("Takılı") : TEXT("Boş")));
        AddButton(Label, [this, Id]()
        {
            SelectedSlot = Id;
            bConfirmDiscard = false;
            RebuildMenu();
        });
    }
    if (Limbs->IsSlotOccupied(SelectedSlot))
    {
        AddButton(FText::FromString(TEXT("Çıkar ve envantere koy")), [this]() { Store(); RebuildMenu(); });
        AddButton(FText::FromString(TEXT("Yere bırak")), [this]() { Drop(); RebuildMenu(); });
        AddButton(FText::FromString(TEXT("Mekanizmaya tak")), [this]() { FitMechanism(); RebuildMenu(); });
        AddButton(FText::FromString(bConfirmDiscard ? TEXT("Kalıcı olarak vazgeçmeyi onayla") : TEXT("Vazgeç")),
            [this]() { Discard(); RebuildMenu(); });
    }
    else if (!SelectedSlot.IsNone())
    {
        for (const FLimbData& Item : Limbs->GetLimbInventory())
        {
            AddButton(FText::Format(FText::FromString(TEXT("{0}  •  Tak")), Item.DisplayName),
                [this, Id = Item.RunInstanceId]() { StoredPart = Id; Remount(); RebuildMenu(); });
        }
    }
}

void ASemenderMechanicManager::Discard()
{
    auto* Limbs = GetLimbs();
    if (!Limbs || !Limbs->IsSlotOccupied(SelectedSlot))
    {
        return;
    }
    if (!bConfirmDiscard)
    {
        bConfirmDiscard = true;
        Notify(FText::FromString(TEXT("Bu uzuv geri alınamaz. Kalıcı olarak vazgeçmek için onayla.")));
        return;
    }
    bConfirmDiscard = false;
    if (auto* Gate = FindNearby<ASemenderSacrificeGate>(*Player->GetPawn()); Gate && !Gate->IsUnlocked())
    {
        if (Limbs->RemoveLimb(SelectedSlot))
        {
            Gate->Unlock();
            Notify(FText::FromString(TEXT("Uzuv feda edildi. Geçit açık.")));
        }
    }
    else if (Limbs->RemoveLimb(SelectedSlot))
    {
        Notify(FText::FromString(TEXT("Uzuv kalıcı olarak çıkarıldı.")));
    }
}

void ASemenderMechanicManager::Store()
{
    if (auto* Limbs = GetLimbs(); Limbs && Limbs->IsSlotOccupied(SelectedSlot))
    {
        TSet<FName> Existing;
        for (const FLimbData& Entry : Limbs->GetLimbInventory())
        {
            Existing.Add(Entry.RunInstanceId);
        }
        if (Limbs->ReturnLimbToInventory(SelectedSlot))
        {
            for (const FLimbData& Entry : Limbs->GetLimbInventory())
            {
                if (!Existing.Contains(Entry.RunInstanceId))
                {
                    StoredPart = Entry.RunInstanceId;
                    break;
                }
            }
            Notify(FText::FromString(TEXT("Uzuv envantere kondu. Boş yuva seçip envanterdeki uzva tıkla.")));
        }
    }
}

AActor* ASemenderMechanicManager::DropSelected(ULimbManagerComponent& Manager)
{
    TSet<AActor*> Existing;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        Existing.Add(*It);
    }
    if (!Manager.DropLimb(SelectedSlot))
    {
        return nullptr;
    }
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (!Existing.Contains(*It) && It->GetClass() == AActor::StaticClass()
            && It->FindComponentByClass<UMeshComponent>())
        {
            It->Tags.AddUnique(DroppedTag);
            if (auto* Root = Cast<UPrimitiveComponent>(It->GetRootComponent()))
            {
                Root->SetGenerateOverlapEvents(true);
            }
            return *It;
        }
    }
    return nullptr;
}

void ASemenderMechanicManager::Drop()
{
    if (auto* Limbs = GetLimbs(); Limbs && DropSelected(*Limbs))
    {
        Notify(FText::FromString(TEXT("Uzuv yere bırakıldı. E ile tekrar topla.")));
    }
}

void ASemenderMechanicManager::Remount()
{
    if (auto* Limbs = GetLimbs(); Limbs && !SelectedSlot.IsNone())
    {
        const auto Inventory = Limbs->GetLimbInventory();
        const FLimbData* Item = Inventory.FindByPredicate([this](const FLimbData& Data)
        {
            return Data.RunInstanceId == StoredPart;
        });
        if (!Item && !Inventory.IsEmpty())
        {
            Item = &Inventory[0];
        }
        if (Item && Limbs->CanAttachLimb(*Item, SelectedSlot) && Limbs->AttachLimb(*Item, SelectedSlot))
        {
            StoredPart = NAME_None;
            Notify(FText::FromString(TEXT("Uzuv yeniden takıldı.")));
        }
    }
}

void ASemenderMechanicManager::FitMechanism()
{
    auto* Limbs = GetLimbs();
    if (!Limbs || !Limbs->IsSlotOccupied(SelectedSlot))
    {
        return;
    }
    auto* Socket = FindNearby<ASemenderLimbPuzzleSocket>(*Player->GetPawn());
    if (!Socket)
    {
        return;
    }
    // Read the selected mesh through the slot, then resolve its authored type.
    const auto Slots = GetSlots(*Limbs);
    const auto* Found = Slots.FindByPredicate([this](const ULimbSlotComponent* Slot)
    {
        return Slot->GetRuntimeId() == SelectedSlot;
    });
    if (!Found)
    {
        return;
    }
    TArray<USceneComponent*> SlotVisuals;
    (*Found)->GetChildrenComponents(false, SlotVisuals);
    const auto MatchesVisual = [&SlotVisuals](const FLimbData& Data)
    {
        for (const USceneComponent* Child : SlotVisuals)
        {
            if (const auto* Skeletal = Cast<USkeletalMeshComponent>(Child);
                Skeletal && Skeletal->GetSkeletalMeshAsset() == Data.SkeletalMesh)
            {
                return true;
            }
            if (const auto* Static = Cast<UStaticMeshComponent>(Child); Static && Static->GetStaticMesh() == Data.StaticMesh)
            {
                return true;
            }
        }
        return false;
    };
    const auto TryMount = [&](const FLimbData& Data)
    {
        if (!Socket->Accepts(Data.Type) || !MatchesVisual(Data))
        {
            return false;
        }
        if (AActor* Dropped = DropSelected(*Limbs); Dropped && Socket->Place(*Dropped))
        {
            Notify(FText::FromString(TEXT("Mekanizma tamamlandı.")));
        }
        return true;
    };
    for (const ULimbFormData* Form : Limbs->CampaignForms)
    {
        if (Form)
        {
            for (const ULimbDataAsset* Asset : Form->RewardCatalog)
            {
                if (Asset && TryMount(Asset->Data))
                {
                    return;
                }
            }
        }
    }
    for (const ULimbDataAsset* Asset : Limbs->Catalog)
    {
        if (Asset && TryMount(Asset->Data))
        {
            return;
        }
    }
    for (TActorIterator<ALimbPickup> It(GetWorld()); It; ++It)
    {
        if (TryMount(It->GetPickupData()))
        {
            return;
        }
    }
    Notify(FText::FromString(TEXT("Bu mekanizma seçili uzvu kabul etmiyor.")));
}
