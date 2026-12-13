#include "LimbUpgradeWidget.h"

#include "LimbManagerComponent.h"
#include "LimbSlotComponent.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SWidget.h"

#define LOCTEXT_NAMESPACE "LimbUpgrade"

namespace
{
const FLinearColor PanelColor(.027f, .042f, .057f, .98f);
const FLinearColor TextColor(.91f, .96f, .97f);
const FLinearColor Green(.13f, .43f, .25f);
const FLinearColor Red(.48f, .12f, .16f);
const FLinearColor Yellow(.94f, .70f, .23f);

constexpr int32 SlotShortcutCount = 5;

int32 FindSlotShortcut(const FKey& Key)
{
    const FKey NumberKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
    const FKey NumpadKeys[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive };
    for (int32 Index = 0; Index < SlotShortcutCount; ++Index)
    {
        if (Key == NumberKeys[Index] || Key == NumpadKeys[Index])
        {
            return Index;
        }
    }
    return INDEX_NONE;
}

UTextBlock* MakeText(UWidgetTree* Tree, const FText& Text, int32 Size, FLinearColor Color = TextColor,
    FName Name = NAME_None)
{
    UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Label->SetText(Text);
    Label->SetColorAndOpacity(FSlateColor(Color));
    FSlateFontInfo Font = Label->GetFont();
    Font.Size = Size;
    Label->SetFont(Font);
    return Label;
}

ULimbUpgradeButton* MakeButton(UWidgetTree* Tree, const FText& Label, FLinearColor Color, TFunction<void()> Action,
    int32 FontSize = 15, FLinearColor Foreground = TextColor)
{
    ULimbUpgradeButton* Button = Tree->ConstructWidget<ULimbUpgradeButton>();
    Button->SetBackgroundColor(Color);
    Button->AddChild(MakeText(Tree, Label, FontSize, Foreground));
    Button->BindAction(MoveTemp(Action));
    return Button;
}

UBorder* MakePanel(UWidgetTree* Tree, UWidget* Content, FMargin Padding, FLinearColor Color = PanelColor)
{
    UBorder* Border = Tree->ConstructWidget<UBorder>();
    Border->SetBrushColor(Color);
    Border->SetPadding(Padding);
    Border->AddChild(Content);
    return Border;
}

FText LimbTypeName(ELimbType Type)
{
    switch (Type)
    {
        case ELimbType::Arm: return LOCTEXT("Arm", "Kol");
        case ELimbType::Leg: return LOCTEXT("Leg", "Bacak");
        case ELimbType::Head: return LOCTEXT("Head", "Kafa");
        case ELimbType::Torso: return LOCTEXT("Torso", "Gövde");
        case ELimbType::Wing: return LOCTEXT("Wing", "Kanat");
        case ELimbType::DragonWing: return LOCTEXT("DragonWing", "Ejder Kanadı");
        case ELimbType::Claw: return LOCTEXT("Claw", "Kıskaç");
        case ELimbType::Tail: return LOCTEXT("Tail", "Kuyruk");
    }
    return FText::GetEmpty();
}

FText RarityName(ELimbRarity Rarity)
{
    switch (Rarity)
    {
        case ELimbRarity::Common: return LOCTEXT("Common", "Yaygın");
        case ELimbRarity::Uncommon: return LOCTEXT("Uncommon", "Sıra dışı");
        case ELimbRarity::Rare: return LOCTEXT("Rare", "Nadir");
        case ELimbRarity::Epic: return LOCTEXT("Epic", "Destansı");
        case ELimbRarity::Legendary: return LOCTEXT("Legendary", "Efsanevi");
    }
    return FText::GetEmpty();
}

FText FormatModifiers(const FLimbData& Data)
{
    const FLimbStats& Stats = Data.Modifiers;
    TArray<FText> Lines;
    const auto Add = [&Lines](const FText& Name, float Value)
    {
        if (Value != 0.f)
        {
            Lines.Add(FText::Format(LOCTEXT("Modifier", "{0}  {1}{2}"), Name,
                Value > 0.f ? FText::FromString(TEXT("+")) : FText::GetEmpty(), FText::AsNumber(Value)));
        }
    };
    Add(LOCTEXT("Damage", "Hasar"), Stats.Damage);
    Add(LOCTEXT("MoveSpeed", "Hareket hızı"), Stats.MovementSpeed * LimbMovementSpeedBonusScale);
    Add(LOCTEXT("Health", "Maks. sağlık"), Stats.Health);
    Add(LOCTEXT("AttackSpeed", "Saldırı hızı"), Stats.AttackSpeed);
    const FText Range = Data.GetAttackRangeText();
    if (!Range.IsEmpty())
    {
        Lines.Add(Range);
    }
    return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

UWidget* MakeIllustration(UWidgetTree* Tree, const FLimbData& Data)
{
    UImage* Image = Tree->ConstructWidget<UImage>();
    if (IsValid(Data.Icon))
    {
        Image->SetBrushFromTexture(Data.Icon);
    }
    else
    {
        const bool bHead = Data.Type == ELimbType::Head;
        FSlateRoundedBoxBrush Brush(FLinearColor(.29f, .67f, .67f), bHead ? 32.f : 12.f);
        Image->SetBrush(Brush);
        if (!bHead)
        {
            Image->SetRenderTransformAngle(Data.Type == ELimbType::Arm ? -32.f : 17.f);
        }
    }
    USizeBox* Size = Tree->ConstructWidget<USizeBox>();
    Size->SetWidthOverride(IsValid(Data.Icon) || Data.Type == ELimbType::Head ? 64 : 26);
    Size->SetHeightOverride(64);
    Size->AddChild(Image);
    return Size;
}
}

void ULimbCollectionWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetVisibility(ESlateVisibility::HitTestInvisible);
    UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Root;
    Counter = MakeText(WidgetTree, FText::GetEmpty(), 17, TextColor, TEXT("LimbCounter"));
    UCanvasPanelSlot* Top = Root->AddChildToCanvas(MakePanel(WidgetTree, Counter, FMargin(14, 8)));
    Top->SetAnchors(FAnchors(.5f, 0.f));
    Top->SetAlignment(FVector2D(.5f, 0.f));
    Top->SetPosition(FVector2D(0.f, 18.f));
    Top->SetAutoSize(true);
}

void ULimbCollectionWidget::UpdateCounts(const ULimbManagerComponent& Manager)
{
    if (Counter)
    {
        const FText LifeForm = Manager.GetLifeFormDisplayName();
        const FText FormLabel = LifeForm.IsEmpty() ? FText::AsNumber(Manager.GetFormLevel()) : LifeForm;
        Counter->SetText(FText::Format(LOCTEXT("CollectedLimbsAndWings",
            "Form {0}  ·  Kol {1}  ·  Bacak {2}  ·  Kafa {3}  ·  Kanat {4}  ·  Ejder Kanadı {5}"),
            FormLabel,
            FText::AsNumber(Manager.GetCollectedLimbCount(ELimbType::Arm)),
            FText::AsNumber(Manager.GetCollectedLimbCount(ELimbType::Leg)),
            FText::AsNumber(Manager.GetCollectedLimbCount(ELimbType::Head)),
            FText::AsNumber(Manager.CountOwnedType(ELimbType::Wing)),
            FText::AsNumber(Manager.CountOwnedType(ELimbType::DragonWing))));
    }
}

void ULimbUpgradeButton::BindAction(TFunction<void()> InAction)
{
    Action = MoveTemp(InAction);
    OnClicked.AddUniqueDynamic(this, &ThisClass::RunAction);
}

void ULimbUpgradeButton::RunAction()
{
    if (Action)
    {
        Action();
    }
}

void ULimbUpgradeButton::BindDoubleClickAction(TFunction<void()> InAction)
{
    DoubleClickAction = MoveTemp(InAction);
}

TSharedRef<SWidget> ULimbUpgradeButton::RebuildWidget()
{
    TSharedRef<SWidget> Widget = Super::RebuildWidget();
    if (DoubleClickAction)
    {
        Widget->SetOnMouseDoubleClick(FPointerEventHandler::CreateUObject(this, &ThisClass::HandleDoubleClick));
    }
    return Widget;
}

FReply ULimbUpgradeButton::HandleDoubleClick(const FGeometry&, const FPointerEvent& Event)
{
    if (Event.GetEffectingButton() == EKeys::LeftMouseButton && DoubleClickAction)
    {
        DoubleClickAction();
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

ULimbUpgradeWidget::ULimbUpgradeWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SetIsFocusable(true);
    bSupportsActivationFocus = false;
}

class FLimbSlotShortcutInputProcessor : public IInputProcessor
{
public:
    explicit FLimbSlotShortcutInputProcessor(ULimbUpgradeWidget* InWidget) : Widget(InWidget) {}

    virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}

    virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        ULimbUpgradeWidget* ActiveWidget = Widget.Get();
        ULocalPlayer* LocalPlayer = ActiveWidget ? ActiveWidget->GetOwningLocalPlayer() : nullptr;
        const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
        return ActiveWidget && ActiveWidget->IsActivated() && ActiveWidget->IsInViewport()
            && SlateUser.IsValid() && static_cast<uint32>(SlateUser->GetUserIndex()) == Event.GetUserIndex()
            && ActiveWidget->HandleSlotShortcut(Event);
    }

private:
    TWeakObjectPtr<ULimbUpgradeWidget> Widget;
};

void ULimbUpgradeWidget::SetManager(ULimbManagerComponent* InManager)
{
    Manager = InManager;
    if (bUseNativeLayout)
    {
        Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
        WidgetTree->RootWidget = Canvas;
    }
}

void ULimbUpgradeWidget::NativeOnActivated()
{
    Super::NativeOnActivated();
    if (IsValid(Manager))
    {
        Manager->OnUpgradeChanged.AddUniqueDynamic(this, &ThisClass::Refresh);
    }
    if (!SlotShortcutInput && FSlateApplication::IsInitialized())
    {
        SlotShortcutInput = MakeShared<FLimbSlotShortcutInputProcessor>(this);
        FSlateApplication::Get().RegisterInputPreProcessor(SlotShortcutInput);
    }
}

void ULimbUpgradeWidget::NativeOnDeactivated()
{
    UnregisterSlotShortcutInput();
    if (IsValid(Manager))
    {
        Manager->OnUpgradeChanged.RemoveDynamic(this, &ThisClass::Refresh);
    }
    Super::NativeOnDeactivated();
}

void ULimbUpgradeWidget::NativeDestruct()
{
    UnregisterSlotShortcutInput();
    Super::NativeDestruct();
}

void ULimbUpgradeWidget::UnregisterSlotShortcutInput()
{
    if (SlotShortcutInput && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().UnregisterInputPreProcessor(SlotShortcutInput);
    }
    SlotShortcutInput.Reset();
}

bool ULimbUpgradeWidget::HandleSlotShortcut(const FKeyEvent& Event)
{
    const int32 SlotIndex = FindSlotShortcut(Event.GetKey());
    if (SlotIndex == INDEX_NONE || !IsValid(Manager) || Manager->GetSelectedOption() == INDEX_NONE)
    {
        return false;
    }
    const TArray<ULimbSlotComponent*> Slots = Manager->GetSlots();
    if (!Event.IsRepeat() && Slots.IsValidIndex(SlotIndex))
    {
        Manager->PlaceSelectedLimbInEmptySlot(Slots[SlotIndex]->GetRuntimeId());
    }
    return true;
}

FReply ULimbUpgradeWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (HandleSlotShortcut(Event))
    {
        return FReply::Handled();
    }
    if (IsValid(Manager) && Manager->GetSelectedOption() != INDEX_NONE)
    {
        if (Event.GetKey() == EKeys::Enter)
        {
            if (!Event.IsRepeat())
            {
                Manager->ConfirmPlacement();
            }
            return FReply::Handled();
        }
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply ULimbUpgradeWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape && IsValid(Manager))
    {
        if (Manager->GetSelectedOption() == INDEX_NONE)
        {
            Manager->CancelPlacement();
        }
        else
        {
            Manager->BackToOptions();
        }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void ULimbUpgradeWidget::Refresh()
{
    if (Canvas)
    {
        Canvas->ClearChildren();
        if (Manager->GetSelectedOption() == INDEX_NONE)
        {
            ShowCards();
        }
        else
        {
            ShowPlacement();
        }
        if (APlayerController* Controller = GetOwningPlayer())
        {
            SetUserFocus(Controller);
        }
    }
    OnLimbUpgradeStateChanged();
}

void ULimbUpgradeWidget::ShowCards()
{
    UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>();
    Body->AddChildToVerticalBox(MakeText(WidgetTree, Manager->GetFormLevel() > 1
        ? LOCTEXT("EvolvedChoose", "Evrilmiş form · Geliştirme")
        : LOCTEXT("Choose", "Bir uzuv seç"), 28));
    UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>();
    if (Manager->bUseManualLimbCampaign)
    {
        UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
        Scroll->SetOrientation(Orient_Horizontal);
        Scroll->AddChild(Cards);
        USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetMaxDesiredWidth(950.f);
        Width->AddChild(Scroll);
        Body->AddChildToVerticalBox(Width)->SetPadding(FMargin(0, 16, 0, 16));
    }
    else
    {
        Body->AddChildToVerticalBox(Cards)->SetPadding(FMargin(0, 16, 0, 16));
    }

    const TArray<FLimbData> Options = Manager->GetCurrentOptions();
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const FLimbData& Data = Options[Index];
        UVerticalBox* Card = WidgetTree->ConstructWidget<UVerticalBox>();
        Card->AddChildToVerticalBox(MakeIllustration(WidgetTree, Data))->SetHorizontalAlignment(HAlign_Center);
        Card->AddChildToVerticalBox(MakeText(WidgetTree, Data.DisplayName, 22))->SetPadding(FMargin(0, 10, 0, 2));
        Card->AddChildToVerticalBox(MakeText(WidgetTree, FText::Format(LOCTEXT("TypeAndRarity", "{0} • {1}"),
            LimbTypeName(Data.Type), RarityName(Data.Rarity)), 14, FLinearColor(.48f, .81f, .78f)));
        UTextBlock* Description = MakeText(WidgetTree, Data.Description, 14);
        Description->SetAutoWrapText(true);
        Card->AddChildToVerticalBox(Description)->SetPadding(FMargin(0, 8, 0, 8));
        Card->AddChildToVerticalBox(MakeText(WidgetTree, FormatModifiers(Data), 15));
        const auto Select = [this, Index]
        {
            Manager->SelectLimb(Index);
        };
        UBorder* PickLabel = MakePanel(WidgetTree, MakeText(WidgetTree, LOCTEXT("Pick", "Seç"), 15), FMargin(6), Green);
        PickLabel->SetHorizontalAlignment(HAlign_Center);
        Card->AddChildToVerticalBox(PickLabel)->SetPadding(FMargin(0, 12, 0, 0));
        ULimbUpgradeButton* Pick = WidgetTree->ConstructWidget<ULimbUpgradeButton>();
        Pick->SetBackgroundColor(FLinearColor::Transparent);
        Pick->BindAction(Select);
        Pick->BindDoubleClickAction(Select);
        Pick->SetIsEnabled(!Manager->GetUpgradeSlots(Data).IsEmpty());
        Pick->AddChild(MakePanel(WidgetTree, Card, FMargin(14), FLinearColor(.07f, .11f, .14f)));
        USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetWidthOverride(202.f);
        Width->AddChild(Pick);
        Cards->AddChild(Width);
    }

    if (const ELimbFusion Fusion = Manager->GetAvailableFusion(); Fusion != ELimbFusion::None)
    {
        const FText Label = Fusion == ELimbFusion::DragonWing
            ? LOCTEXT("FuseDragonWing", "2 kanadı Ejder Kanadına dönüştür")
            : LOCTEXT("FuseWing", "5 kolu kanada dönüştür");
        Body->AddChildToVerticalBox(MakeButton(WidgetTree, Label, Green, [this]
        {
            Manager->ConfirmFusion();
        }))->SetPadding(FMargin(0, 0, 0, 10));
    }
    if (Manager->CountMountedType(ELimbType::Wing) > 0 || Manager->CountMountedType(ELimbType::DragonWing) > 0)
    {
        Body->AddChildToVerticalBox(MakeText(WidgetTree, LOCTEXT("WingControl", "Q · Kanat hamlesi"), 14));
    }

    Body->AddChildToVerticalBox(MakeButton(WidgetTree, LOCTEXT("Cancel", "Vazgeç"), Red, [this]
    {
        Manager->CancelPlacement();
    }))->SetHorizontalAlignment(HAlign_Right);

    UCanvasPanelSlot* Center = Canvas->AddChildToCanvas(MakePanel(WidgetTree, Body, FMargin(22)));
    Center->SetAnchors(FAnchors(.5f));
    Center->SetAlignment(FVector2D(.5f));
    Center->SetAutoSize(true);
}

void ULimbUpgradeWidget::ShowPlacement()
{
    const TArray<FLimbData> Options = Manager->GetCurrentOptions();
    const int32 Selected = Manager->GetSelectedOption();
    if (!Options.IsValidIndex(Selected))
    {
        return;
    }
    const FLimbData& Data = Options[Selected];
    UVerticalBox* Panel = WidgetTree->ConstructWidget<UVerticalBox>();
    Panel->AddChildToVerticalBox(MakeText(WidgetTree, Data.DisplayName, 23));
    Panel->AddChildToVerticalBox(MakeText(WidgetTree, LOCTEXT("SlotPrompt", "1–5: Boş yuvaya hemen tak"), 14));
    UScrollBox* List = WidgetTree->ConstructWidget<UScrollBox>();
    USizeBox* ListSize = WidgetTree->ConstructWidget<USizeBox>();
    ListSize->SetWidthOverride(222.f);
    ListSize->SetMaxDesiredHeight(270.f);
    ListSize->AddChild(List);
    Panel->AddChildToVerticalBox(ListSize)->SetPadding(FMargin(0, 10, 0, 10));

    TArray<FVector2D> MarkerPositions;
    const TArray<ULimbSlotComponent*> Slots = Manager->GetSlots();
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        const ULimbSlotComponent* LimbSlot = Slots[SlotIndex];
        const FName Id = LimbSlot->GetRuntimeId();
        const bool bSelected = Manager->GetPreviewSlot() == Id;
        const bool bAvailable = Manager->CanPlaceUpgradeAt(Data, Id);
        const bool bOccupied = Manager->IsSlotOccupied(Id);
        const FLinearColor Color = bSelected ? Yellow : bAvailable ? Green : Red;
        const FLinearColor Foreground = bSelected ? FLinearColor::Black : TextColor;
        const FText State = bSelected ? LOCTEXT("Selected", "Seçili")
            : bAvailable && bOccupied ? LOCTEXT("Replace", "Değiştir")
            : bAvailable ? LOCTEXT("Available", "Boş")
            : bOccupied ? LOCTEXT("Occupied", "Dolu") : LOCTEXT("Incompatible", "Uyumsuz");
        const FText Number = FText::AsNumber(SlotIndex + 1);
        const FText Label = SlotIndex < SlotShortcutCount
            ? FText::Format(LOCTEXT("ShortcutSlotLabel", "{0} · {1} · {2}"), Number, FText::FromName(Id), State)
            : FText::Format(LOCTEXT("SlotLabel", "{0} · {1}"), FText::FromName(Id), State);
        const auto Select = [this, Id, bAvailable]
        {
            if (bAvailable)
            {
                Manager->PreviewLimb(Id);
            }
        };
        const auto Place = [this, Id]
        {
            if (Manager->GetPreviewSlot() == Id)
            {
                Manager->ConfirmPlacement();
            }
        };
        ULimbUpgradeButton* ListButton = MakeButton(WidgetTree, Label, Color, Select, 12, Foreground);
        ListButton->BindDoubleClickAction(Place);
        List->AddChild(ListButton);

        FVector2D Position;
        if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
            GetOwningPlayer(), LimbSlot->GetComponentLocation(), Position, true))
        {
            const FVector2D Anchor = Position;
            for (int32 Attempt = 0; Attempt < 12; ++Attempt)
            {
                if (!MarkerPositions.ContainsByPredicate([&Position](const FVector2D& Existing)
                    { return FVector2D::DistSquared(Existing, Position) < FMath::Square(25.f); }))
                {
                    break;
                }
                const float Angle = Attempt * UE_PI / 4.f;
                Position = Anchor + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (25.f + 2.f * Attempt);
            }
            MarkerPositions.Add(Position);
            ULimbUpgradeButton* Marker = MakeButton(WidgetTree,
                Number, Color, Select, 12, Foreground);
            Marker->BindDoubleClickAction(Place);
            Marker->SetToolTipText(Label);
            UCanvasPanelSlot* MarkerSlot = Canvas->AddChildToCanvas(Marker);
            MarkerSlot->SetPosition(Position);
            MarkerSlot->SetSize(FVector2D(23.f));
            MarkerSlot->SetAlignment(FVector2D(.5f));
        }
    }
    ULimbUpgradeButton* Confirm = MakeButton(WidgetTree, LOCTEXT("Confirm", "Yerleştirmeyi onayla"), Green,
        [this] { Manager->ConfirmPlacement(); });
    Confirm->SetIsEnabled(!Manager->GetPreviewSlot().IsNone());
    Panel->AddChildToVerticalBox(Confirm);
    Panel->AddChildToVerticalBox(MakeButton(WidgetTree, LOCTEXT("Back", "Uzuv seçimine dön"), FLinearColor(.2f, .28f, .36f),
        [this] { Manager->BackToOptions(); }))->SetPadding(FMargin(0, 5, 0, 0));
    Panel->AddChildToVerticalBox(MakeButton(WidgetTree, LOCTEXT("Cancel", "Vazgeç"), Red,
        [this] { Manager->CancelPlacement(); }))->SetPadding(FMargin(0, 5, 0, 0));

    UCanvasPanelSlot* Side = Canvas->AddChildToCanvas(MakePanel(WidgetTree, Panel, FMargin(14)));
    Side->SetAnchors(FAnchors(.90f, .5f));
    Side->SetAlignment(FVector2D(1.f, .5f));
    Side->SetPosition(FVector2D(-18.f, 0.f));
    Side->SetAutoSize(true);
}

#undef LOCTEXT_NAMESPACE
