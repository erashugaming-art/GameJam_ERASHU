#include "EnemyDefeatWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "EnemyDefeat"

void UEnemyDefeatWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetIsFocusable(true);

    UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Canvas;

    UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
    Shade->SetBrushColor(FLinearColor(.025f, .018f, .029f, .82f));
    UCanvasPanelSlot* Background = Canvas->AddChildToCanvas(Shade);
    Background->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    Background->SetOffsets(FMargin(0));

    UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
    Title->SetText(LOCTEXT("Defeated", "Yenildin"));
    FSlateFontInfo TitleFont = Title->GetFont();
    TitleFont.Size = 36;
    Title->SetFont(TitleFont);
    Content->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);

    UButton* Restart = WidgetTree->ConstructWidget<UButton>();
    UTextBlock* RestartLabel = WidgetTree->ConstructWidget<UTextBlock>();
    RestartLabel->SetText(LOCTEXT("Restart", "Yeniden Başlat (R)"));
    Restart->AddChild(RestartLabel);
    Restart->OnClicked.AddDynamic(this, &ThisClass::RestartLevel);
    Content->AddChildToVerticalBox(Restart)->SetPadding(FMargin(0, 16, 0, 0));
    TitleText = Title;
    RestartText = RestartLabel;
    ShadeBorder = Shade;

    UCanvasPanelSlot* Center = Canvas->AddChildToCanvas(Content);
    Center->SetAnchors(FAnchors(.5f));
    Center->SetAlignment(FVector2D(.5f));
    Center->SetAutoSize(true);
}

void UEnemyDefeatWidget::SetVictory()
{
    if (TitleText)
    {
        TitleText->SetText(LOCTEXT("Victory", "Kazandın!"));
        TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, .86f, .42f)));
    }
    if (RestartText)
    {
        RestartText->SetText(LOCTEXT("PlayAgain", "Tekrar Oyna (R)"));
    }
    if (ShadeBorder)
    {
        ShadeBorder->SetBrushColor(FLinearColor(.02f, .06f, .045f, .82f));
    }
}

FReply UEnemyDefeatWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::R)
    {
        RestartLevel();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void UEnemyDefeatWidget::ActivateDefeatInput()
{
    APlayerController* Controller = GetOwningPlayer();
    UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (bDefeatInputActive || !Controller || !Viewport)
    {
        return;
    }

    PreviousCaptureMode = Viewport->GetMouseCaptureMode();
    PreviousLockMode = Viewport->GetMouseLockMode();
    bPreviousIgnoreInput = Viewport->IgnoreInput();
    bPreviousHideCursorDuringCapture = Viewport->HideCursorDuringCapture();
    bPreviousShowCursor = Controller->bShowMouseCursor;
    bDefeatInputActive = true;

    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(TakeWidget());
    Controller->SetInputMode(InputMode);
    Controller->bShowMouseCursor = true;
    bOwnsPause = !UGameplayStatics::IsGamePaused(this) && Controller->SetPause(true);
}

void UEnemyDefeatWidget::RestoreGameplayInput()
{
    if (!bDefeatInputActive)
    {
        return;
    }
    bDefeatInputActive = false;

    if (APlayerController* Controller = GetOwningPlayer())
    {
        FInputModeGameOnly InputMode;
        InputMode.SetConsumeCaptureMouseDown(false);
        Controller->SetInputMode(InputMode);
        Controller->bShowMouseCursor = bPreviousShowCursor;
        if (bOwnsPause)
        {
            Controller->SetPause(false);
        }
    }
    if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
    {
        Viewport->SetIgnoreInput(bPreviousIgnoreInput);
        Viewport->SetMouseCaptureMode(PreviousCaptureMode);
        Viewport->SetMouseLockMode(PreviousLockMode);
        Viewport->SetHideCursorDuringCapture(bPreviousHideCursorDuringCapture);
    }
}

void UEnemyDefeatWidget::NativeDestruct()
{
    RestoreGameplayInput();
    Super::NativeDestruct();
}

void UEnemyDefeatWidget::RestartLevel()
{
    UWorld* World = GetWorld();
    if (!World || bRestartRequested)
    {
        return;
    }
    bRestartRequested = true;
    const FName Level(*UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()));
    RestoreGameplayInput();
    UGameplayStatics::OpenLevel(this, Level);
}

#undef LOCTEXT_NAMESPACE
