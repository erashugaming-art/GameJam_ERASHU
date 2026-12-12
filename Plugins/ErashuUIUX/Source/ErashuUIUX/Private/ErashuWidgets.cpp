#include "ErashuUIUX.h"
#include "ErashuPondStyle.h"
#include "Components/NativeWidgetHost.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CommonInputModeTypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/RichTextBlock.h"
#include "Components/SceneCaptureComponent2D.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SInputKeySelector.h"
#include "Widgets/Images/SImage.h"
#include "Brushes/SlateColorBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/DragAndDrop.h"
#include "Rendering/DrawElements.h"
#include "UObject/UnrealType.h"
namespace EUI
{
FLinearColor C(const TCHAR *Hex)
{
    return FLinearColor(FColor::FromHex(Hex));
}
const FLinearColor Ivory = ErashuPond::Cream(), Muted = C(TEXT("BCD0BA")), Gold = ErashuPond::Coral(),
                   Teal = ErashuPond::Mint(), Red = ErashuPond::Coral(), Dark = ErashuPond::Forest();
FSlateFontInfo Font(int32 Size = 24, bool Serif = false)
{
    return ErashuPond::Font(Size, Serif);
}
const FSlateBrush *White()
{
    return FCoreStyle::Get().GetBrush("WhiteBrush");
}
const FButtonStyle *ButtonStyle()
{
    static FButtonStyle Style = FButtonStyle()
                                    .SetNormal(FSlateRoundedBoxBrush(C(TEXT("204A49")), 14.f, C(TEXT("618780")), 1.f))
                                    .SetHovered(FSlateRoundedBoxBrush(C(TEXT("315E56")), 14.f, Gold, 2.f))
                                    .SetPressed(FSlateRoundedBoxBrush(C(TEXT("163D3C")), 14.f, Gold, 2.f))
                                    .SetNormalPadding(FMargin(18, 12))
                                    .SetPressedPadding(FMargin(18, 14, 18, 10));
    return &Style;
}
const FTextBlockStyle *KeyStyle()
{
    static FTextBlockStyle Style = FTextBlockStyle().SetFont(Font(23)).SetColorAndOpacity(Ivory);
    return &Style;
}
const FSliderStyle *SliderStyle()
{
    static FSliderStyle Style = []() {
        FSliderStyle S = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
        FSlateBrush Bar = *White();
        Bar.TintColor = Muted.CopyWithNewOpacity(.35);
        FSlateBrush Thumb = *White();
        Thumb.ImageSize = FVector2D(7, 19);
        Thumb.TintColor = Gold;
        S.SetNormalBarImage(Bar)
            .SetHoveredBarImage(Bar)
            .SetNormalThumbImage(Thumb)
            .SetHoveredThumbImage(Thumb)
            .SetBarThickness(3);
        return S;
    }();
    return &Style;
}
const FTableRowStyle *RowStyle()
{
    static FTableRowStyle S = []() {
        auto R = FCoreStyle::Get().GetWidgetStyle<FTableRowStyle>("TableView.Row");
        FSlateColorBrush Base(Dark), Hover(C(TEXT("254640"))), Selected(C(TEXT("3A5144")));
        R.SetEvenRowBackgroundBrush(Base)
            .SetOddRowBackgroundBrush(Base)
            .SetEvenRowBackgroundHoveredBrush(Hover)
            .SetOddRowBackgroundHoveredBrush(Hover)
            .SetActiveBrush(Selected)
            .SetInactiveBrush(Selected)
            .SetActiveHoveredBrush(Hover)
            .SetInactiveHoveredBrush(Hover)
            .SetTextColor(Ivory)
            .SetSelectedTextColor(Ivory);
        return R;
    }();
    return &S;
}
const FComboBoxStyle *ComboStyle()
{
    static FComboBoxStyle S = []() {
        auto C = FCoreStyle::Get().GetWidgetStyle<FComboBoxStyle>("ComboBox");
        auto B = C.ComboButtonStyle;
        B.SetButtonStyle(*ButtonStyle()).SetMenuBorderBrush(FSlateColorBrush(Dark));
        C.SetComboButtonStyle(B);
        return C;
    }();
    return &S;
}
FString ActionLabel(FName Id)
{
    static TMap<FName, FString> Labels = {{"MoveUp", TEXT("Yukarı")},
                                          {"MoveDown", TEXT("Aşağı")},
                                          {"MoveLeft", TEXT("Sol")},
                                          {"MoveRight", TEXT("Sağ")},
                                          {"MoveUpSecondary", TEXT("Yukarı · alternatif")},
                                          {"MoveDownSecondary", TEXT("Aşağı · alternatif")},
                                          {"MoveLeftSecondary", TEXT("Sol · alternatif")},
                                          {"MoveRightSecondary", TEXT("Sağ · alternatif")},
                                          {"Jump", TEXT("Zıpla")},
                                          {"Pause", TEXT("Duraklat")},
                                          {"Assembly", TEXT("Beden inceleme")},
                                          {"WingAbility", TEXT("Kanat hamlesi")},
                                          {"MoveTo", TEXT("Hareket hedefi")}};
    return Labels.FindRef(Id);
}
TSharedRef<STextBlock> Text(const FString &S, int32 Size = 24, FLinearColor Color = Ivory, bool Serif = false)
{
    return SNew(STextBlock)
        .Text(FText::FromString(S))
        .Font(Font(Size, Serif))
        .ColorAndOpacity(Color)
        .AutoWrapText(true);
}
TSharedRef<SWidget> Button(const FString &Label, TFunction<void()> Fn)
{
    auto LabelWidget = Text(Label);
    LabelWidget->SetAutoWrapText(false);
    return SNew(SButton).ButtonStyle(ButtonStyle()).OnClicked_Lambda([Fn]() {
        Fn();
        return FReply::Handled();
    })[LabelWidget];
}
TSharedRef<SWidget> Rule()
{
    return SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Gold * .35f)];
}
FSlateBrush *TextureBrush(const TCHAR *Path)
{
    auto *B = new FSlateBrush();
    B->SetResourceObject(LoadObject<UTexture2D>(nullptr, Path));
    B->DrawAs = ESlateBrushDrawType::Image;
    return B;
}
const FSlateBrush *Backdrop()
{
    static FSlateBrush *B = TextureBrush(TEXT("/Game/UIUX/Revision2/Art/T_Backdrop.T_Backdrop"));
    return B;
}
UErashuUISubsystem *Model(UUserWidget *W)
{
    return W && W->GetGameInstance() ? W->GetGameInstance()->GetSubsystem<UErashuUISubsystem>() : nullptr;
}
void Run(UUserWidget *W, FName Function, int32 *Arg = nullptr)
{
    if (W)
        if (UFunction *F = W->FindFunction(Function))
            W->ProcessEvent(F, Arg);
}
int32 Int(UObject *O, FName Name)
{
    if (auto *P = FindFProperty<FIntProperty>(O->GetClass(), Name))
        return P->GetPropertyValue_InContainer(O);
    return -1;
}
double Number(UObject *O, FName Name)
{
    if (auto *P = FindFProperty<FDoubleProperty>(O->GetClass(), Name))
        return P->GetPropertyValue_InContainer(O);
    return 0;
}
void Number(UObject *O, FName Name, double V)
{
    if (auto *P = FindFProperty<FDoubleProperty>(O->GetClass(), Name))
        P->SetPropertyValue_InContainer(O, V);
}
} // namespace EUI
#include "ErashuPondMenu.h"

class SErashuSettingsPanel : public SCompoundWidget
{
  public:
    SLATE_BEGIN_ARGS(SErashuSettingsPanel) {}
    SLATE_ARGUMENT(UErashuSettingsPanel *, Owner) SLATE_END_ARGS() TWeakObjectPtr<UErashuSettingsPanel> Owner;
    FErashuPreferences Draft;
    int32 Tab = 0;
    bool Capturing = false;
    bool Modal = false;
    bool FocusModal = false;
    bool VideoPending = false;
    bool ExitAfterApply = false;
    double VideoDeadline = 0;
    FString Status, DialogText, AcceptLabel, RejectLabel, ThirdLabel;
    TFunction<void()> AcceptAction, RejectAction, ThirdAction;
    TSharedPtr<SVerticalBox> Body;
    TSharedPtr<SButton> SafeModalButton;
    TSharedPtr<SButton> FirstTab;
    TWeakPtr<SWidget> PreviousFocus;
    bool HadModal = false;
    TArray<TSharedPtr<SInputKeySelector>> KeySelectors;
    bool CapturesKey() const
    {
        for (auto K : KeySelectors)
            if (K && K->GetIsSelectingKey())
                return true;
        return false;
    }
    TArray<TSharedPtr<FString>> Quality, Window, Fps, Resolution, Difficulty;
    void Construct(const FArguments &A)
    {
        Owner = A._Owner;
        Draft = EUI::Model(Owner.Get())->Committed;
        for (auto S : {TEXT("Düşük"), TEXT("Orta"), TEXT("Yüksek"), TEXT("Çok yüksek")})
            Quality.Add(MakeShared<FString>(S));
        for (auto S : {TEXT("Tam ekran"), TEXT("Çerçevesiz"), TEXT("Pencere")})
            Window.Add(MakeShared<FString>(S));
        for (auto S : {TEXT("60"), TEXT("90"), TEXT("120"), TEXT("144"), TEXT("Sınırsız")})
            Fps.Add(MakeShared<FString>(S));
        for (auto S : {TEXT("1280 x 720"), TEXT("1600 x 900"), TEXT("1920 x 1080"), TEXT("2560 x 1440")})
            Resolution.Add(MakeShared<FString>(S));
        for (auto S : {TEXT("Rahat"), TEXT("Standart"), TEXT("Zorlu")})
            Difficulty.Add(MakeShared<FString>(S));
        auto Main =
            SNew(SVerticalBox) +
            SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0,
                                                      12)[EUI::Text(TEXT("KENDİ RİTMİNİ BUL"), 17, EUI::Gold)] +
            SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 30)[EUI::Text(TEXT("Ayarlar"), 49, EUI::Ivory, true)];
        auto Tabs = SNew(SHorizontalBox);
        TArray<FString> Names = {TEXT("Ses"), TEXT("Kontroller"), TEXT("Görüntü"), TEXT("Arayüz"), TEXT("Oynanış")};
        for (int32 I = 0; I < Names.Num(); ++I)
        {
            auto TabButton = StaticCastSharedRef<SButton>(EUI::Button(Names[I], [this, I]() {
                Tab = I;
                Rebuild();
            }));
            if (I == 0)
                FirstTab = TabButton;
            Tabs->AddSlot().FillWidth(1).Padding(
                0, 0, 12, 0)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[TabButton] +
                             SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(
                                 3)[SNew(SBorder).BorderImage(EUI::White()).BorderBackgroundColor_Lambda([this, I]() {
                                 return Tab == I ? EUI::Gold : FLinearColor::Transparent;
                             })]]];
        }

        Main->AddSlot().AutoHeight().Padding(0, 0, 0, 22)[Tabs];
        Main->AddSlot().AutoHeight()[EUI::Rule()];
        Main->AddSlot().FillHeight(1).Padding(
            10, 26)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Body, SVerticalBox)]];
        Main->AddSlot().AutoHeight().Padding(
            0, 8)[SNew(STextBlock)
                      .Text_Lambda([this]() {
                          return FText::FromString(
                              Status.IsEmpty()
                                  ? (Dirty() ? TEXT("Kaydedilmemiş değişiklikler var.") : TEXT("Ayarların güncel."))
                                  : Status);
                      })
                      .Font(EUI::Font(20))
                      .ColorAndOpacity(EUI::Muted)];
        Main->AddSlot()
            .AutoHeight()[SNew(SHorizontalBox) +
                          SHorizontalBox::Slot().AutoWidth().Padding(
                              0, 0, 18, 0)[EUI::Button(TEXT("Uygula ve kaydet"), [this]() { Apply(false); })] +
                          SHorizontalBox::Slot().AutoWidth().Padding(
                              0, 0, 18, 0)[EUI::Button(TEXT("Geri dön"), [this]() { Back(); })] +
                          SHorizontalBox::Slot().FillWidth(1)[SNew(SSpacer)] +
                          SHorizontalBox::Slot().AutoWidth()[EUI::Button(TEXT("Varsayılanlar"), [this]() {
                              Open(
                                  TEXT("Bütün ayarları varsayılan değerlere döndürmek istiyor musun?"), TEXT("Sıfırla"),
                                  [this]() {
                                      Draft = FErashuPreferences();
                                      Draft.Defaults();
                                      EUI::Model(Owner.Get())->PreviewAudio(Draft);
                                      Rebuild();
                                  },
                                  TEXT("Vazgeç"), []() {});
                          })]];
        ChildSlot[SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(EUI::Backdrop())] +
                  SOverlay::Slot().Padding(170, 60, 170,
                                           65)[SNew(SBox).IsEnabled_Lambda([this]() { return !Modal; })[Main]] +
                  SOverlay::Slot()[BuildModal()]];
        Rebuild();
    }
    bool Dirty() const
    {
        return !Draft.Same(EUI::Model(Owner.Get())->Committed);
    }
    void Begin()
    {
        Draft = EUI::Model(Owner.Get())->Committed;
        Status.Empty();
        Modal = false;
        VideoPending = false;
        Capturing = false;
        Rebuild();
    }
    void Open(FString Message, FString Yes, TFunction<void()> OnYes, FString No, TFunction<void()> OnNo,
              FString Third = FString(), TFunction<void()> OnThird = nullptr)
    {
        PreviousFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
        DialogText = Message;
        AcceptLabel = Yes;
        RejectLabel = No;
        ThirdLabel = Third;
        AcceptAction = MoveTemp(OnYes);
        RejectAction = MoveTemp(OnNo);
        ThirdAction = MoveTemp(OnThird);
        Modal = true;
        FocusModal = true;
    }
    TSharedRef<SWidget> BuildModal()
    {
        auto Buttons = SNew(SHorizontalBox) +
                       SHorizontalBox::Slot().FillWidth(1).Padding(
                           0, 0, 16, 0)[SAssignNew(SafeModalButton, SButton)
                                            .ButtonStyle(EUI::ButtonStyle())
                                            .OnClicked_Lambda([this]() {
                                                auto Fn = RejectAction;
                                                Modal = false;
                                                if (Fn)
                                                    Fn();
                                                return FReply::Handled();
                                            })[SNew(STextBlock)
                                                   .Text_Lambda([this]() { return FText::FromString(RejectLabel); })
                                                   .Font(EUI::Font())
                                                   .AutoWrapText(true)]] +
                       SHorizontalBox::Slot().FillWidth(1).Padding(
                           0, 0, 16, 0)[SNew(SButton)
                                            .ButtonStyle(EUI::ButtonStyle())
                                            .OnClicked_Lambda([this]() {
                                                auto Fn = AcceptAction;
                                                Modal = false;
                                                if (Fn)
                                                    Fn();
                                                return FReply::Handled();
                                            })[SNew(STextBlock)
                                                   .Text_Lambda([this]() { return FText::FromString(AcceptLabel); })
                                                   .Font(EUI::Font())
                                                   .AutoWrapText(true)]] +
                       SHorizontalBox::Slot().FillWidth(
                           1)[SNew(SButton)
                                  .ButtonStyle(EUI::ButtonStyle())
                                  .Visibility_Lambda([this]() {
                                      return ThirdLabel.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible;
                                  })
                                  .OnClicked_Lambda([this]() {
                                      auto Fn = ThirdAction;
                                      Modal = false;
                                      if (Fn)
                                          Fn();
                                      return FReply::Handled();
                                  })[SNew(STextBlock)
                                         .Text_Lambda([this]() { return FText::FromString(ThirdLabel); })
                                         .Font(EUI::Font())
                                         .AutoWrapText(true)]];
        return SNew(SBorder)
            .BorderImage(EUI::White())
            .BorderBackgroundColor(FLinearColor(0, 0, 0, .88f))
            .Visibility_Lambda([this]() { return Modal ? EVisibility::Visible : EVisibility::Collapsed; })
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)[SNew(SBox).WidthOverride(
                1100)[SNew(SBorder)
                          .BorderImage(EUI::White())
                          .BorderBackgroundColor(EUI::Dark)
                          .Padding(50)[SNew(SVerticalBox) +
                                       SVerticalBox::Slot().AutoHeight().Padding(
                                           0, 0, 0, 35)[SNew(STextBlock)
                                                            .Text_Lambda([this]() {
                                                                FString Message = DialogText;
                                                                if (VideoPending)
                                                                    Message += FString::Printf(
                                                                        TEXT("\nGeri almaya kalan: %d sn"),
                                                                        FMath::Max(0, FMath::CeilToInt(
                                                                                          VideoDeadline -
                                                                                          FPlatformTime::Seconds())));
                                                                return FText::FromString(Message);
                                                            })
                                                            .Font(EUI::Font(27))
                                                            .ColorAndOpacity(EUI::Ivory)
                                                            .AutoWrapText(true)] +
                                       SVerticalBox::Slot().AutoHeight()[Buttons]]]];
    }

    virtual void Tick(const FGeometry &G, double T, float D) override
    {
        SCompoundWidget::Tick(G, T, D);
        if (FocusModal && Modal)
        {
            FocusModal = false;
            FSlateApplication::Get().SetKeyboardFocus(SafeModalButton, EFocusCause::SetDirectly);
        }
        if (HadModal && !Modal)
        {
            auto Focus = PreviousFocus.Pin();
            FSlateApplication::Get().SetKeyboardFocus(Focus ? Focus : FirstTab);
        }
        HadModal = Modal;
        if (VideoPending && FPlatformTime::Seconds() > VideoDeadline)
        {
            Modal = false;
            RevertVideo();
        }
    }
    bool Back()
    {
        if (CapturesKey())
            return false;
        if (VideoPending)
        {
            Modal = false;
            RevertVideo();
            return true;
        }
        if (Modal)
        {
            Modal = false;
            return true;
        }
        if (Dirty())
        {
            Open(
                TEXT("Değişiklikleri kaydetmeden ayrılmak istiyor musun?"), TEXT("Uygula ve dön"),
                [this]() { Apply(true); }, TEXT("Vazgeç"), []() {}, TEXT("Kaydetmeden dön"),
                [this]() {
                    EUI::Model(Owner.Get())->PreviewAudio(EUI::Model(Owner.Get())->Committed);
                    if (Owner->OnExit)
                        Owner->OnExit();
                });
        }
        else if (Owner->OnExit)
            Owner->OnExit();
        return true;
    }
    void FinishApply()
    {
        VideoPending = false;
        if (EUI::Model(Owner.Get())->CommitSettings(Draft))
        {
            if (!Owner->GetWorld()->IsPlayInEditor())
            {
                auto *GS = GEngine->GetGameUserSettings();
                GS->SetVSyncEnabled(Draft.VSync);
                GS->SetFrameRateLimit(Draft.FrameLimit);
                GS->SetOverallScalabilityLevel(Draft.Quality);
                GS->ApplyNonResolutionSettings();
                GS->SaveSettings();
            }
            Status = TEXT("Ayarlar kaydedildi.");
            if (ExitAfterApply && Owner->OnExit)
                Owner->OnExit();
        }
        else
            Status = TEXT("Ayarlar kaydedilemedi. Değişikliklerin bu ekranda korunuyor.");
    }
    void RevertVideo()
    {
        VideoPending = false;
        auto *GS = GEngine->GetGameUserSettings();
        GS->RevertVideoMode();
        GS->ApplyResolutionSettings(false);
        auto &Old = EUI::Model(Owner.Get())->Committed;
        Draft.Resolution = Old.Resolution;
        Draft.WindowMode = Old.WindowMode;
        Status = TEXT("Önceki görüntü ayarına dönüldü.");
        Rebuild();
    }
    void Apply(bool Exit)
    {
        ExitAfterApply = Exit;
        Draft.ClampValues();
        auto *GS = GEngine->GetGameUserSettings();
        bool VideoChanged = Draft.Resolution != EUI::Model(Owner.Get())->Committed.Resolution ||
                            Draft.WindowMode != EUI::Model(Owner.Get())->Committed.WindowMode;
        if (Owner->GetWorld()->IsPlayInEditor())
        {
            FinishApply();
            if (VideoChanged)
                Status = TEXT("Kaydedildi. Pencere ayarını bağımsız oyunda uygula.");
            return;
        }
        if (VideoChanged)
        {
            if (GEngine->GameViewport && GEngine->GameViewport->Viewport)
            {
                GS->SetScreenResolution(GEngine->GameViewport->Viewport->GetSizeXY());
                GS->SetFullscreenMode(GEngine->GameViewport->Viewport->GetWindowMode());
            }
            GS->ConfirmVideoMode();
            GS->SetScreenResolution(Draft.Resolution);
            GS->SetFullscreenMode(Draft.WindowMode == 0   ? EWindowMode::Fullscreen
                                  : Draft.WindowMode == 1 ? EWindowMode::WindowedFullscreen
                                                          : EWindowMode::Windowed);
            GS->ApplyResolutionSettings(false);
            VideoPending = true;
            VideoDeadline = FPlatformTime::Seconds() + 15;
            Open(
                TEXT("Yeni görüntü ayarlarını korumak istiyor musun?"), TEXT("Koru"),
                [this]() {
                    GEngine->GetGameUserSettings()->ConfirmVideoMode();
                    FinishApply();
                },
                TEXT("Geri al"), [this]() { RevertVideo(); });
        }
        else
        {
            FinishApply();
        }
    }
    TSharedRef<SWidget> Slider(FString Label, float FErashuPreferences::*Member, float Min = 0, float Max = 1,
                               FName Channel = NAME_None)
    {
        return SNew(SHorizontalBox) +
               SHorizontalBox::Slot().FillWidth(.32f).VAlign(VAlign_Center).Padding(0, 18)[EUI::Text(Label, 25)] +
               SHorizontalBox::Slot()
                   .FillWidth(.52f)
                   .VAlign(VAlign_Center)
                   .Padding(15, 18)[SNew(SSlider)
                                        .Style(EUI::SliderStyle())
                                        .MinValue(Min)
                                        .MaxValue(Max)
                                        .Value_Lambda([this, Member]() { return Draft.*Member; })
                                        .OnValueChanged_Lambda([this, Member, Channel](float V) {
                                            Draft.*Member = V;
                                            Status.Empty();
                                            if (!Channel.IsNone())
                                                EUI::Model(Owner.Get())->PreviewAudio(Draft);
                                        })] +
               SHorizontalBox::Slot()
                   .AutoWidth()
                   .VAlign(VAlign_Center)
                   .Padding(18, 18)[SNew(SBox).WidthOverride(95)[SNew(STextBlock)
                                                                     .Text_Lambda([this, Member]() {
                                                                         return FText::FromString(FString::Printf(
                                                                             TEXT("%d%%"),
                                                                             FMath::RoundToInt((Draft.*Member) * 100)));
                                                                     })
                                                                     .Font(EUI::Font())]] +
               SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(135).Visibility(
                   Channel.IsNone() ? EVisibility::Collapsed
                                    : EVisibility::Visible)[EUI::Button(TEXT("Dene"), [this, Channel]() {
                   EUI::Model(Owner.Get())->PreviewAudio(Draft);
                   EUI::Model(Owner.Get())->TestAudio(Channel);
               })]];
    }

    TSharedRef<SWidget> Check(FString Label, bool FErashuPreferences::*Member)
    {
        auto LabelWidget = EUI::Text(Label, 25);
        LabelWidget->SetAutoWrapText(false);
        return SNew(SCheckBox)
            .Padding(FMargin(12, 16))
            .IsChecked_Lambda(
                [this, Member]() { return Draft.*Member ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
            .OnCheckStateChanged_Lambda([this, Member](ECheckBoxState S) {
                Draft.*Member = S == ECheckBoxState::Checked;
                Status.Empty();
            })[LabelWidget];
    }
    TSharedRef<SWidget> Choice(FString Label, TArray<TSharedPtr<FString>> &Options, TFunction<int32()> Get,
                               TFunction<void(int32)> Set)
    {
        return SNew(SHorizontalBox) +
               SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 15)[EUI::Text(Label, 25)] +
               SHorizontalBox::Slot().FillWidth(1).Padding(
                   0,
                   12)[SNew(SComboBox<TSharedPtr<FString>>)
                           .ComboBoxStyle(EUI::ComboStyle())
                           .ItemStyle(EUI::RowStyle())
                           .ForegroundColor(EUI::Ivory)
                           .OptionsSource(&Options)
                           .InitiallySelectedItem(Options[FMath::Clamp(Get(), 0, Options.Num() - 1)])
                           .OnGenerateWidget_Lambda([](TSharedPtr<FString> V) { return EUI::Text(*V, 24); })
                           .OnSelectionChanged_Lambda([this, &Options, Set](TSharedPtr<FString> V, ESelectInfo::Type) {
                               Set(Options.IndexOfByKey(V));
                               Status.Empty();
                           })[SNew(STextBlock)
                                  .Text_Lambda([&Options, Get]() {
                                      return FText::FromString(*Options[FMath::Clamp(Get(), 0, Options.Num() - 1)]);
                                  })
                                  .Font(EUI::Font(25))]];
    }
    void Rebind(FName Action, FKey Key)
    {
        if (!Key.IsValid())
            return;
        if (Key == EKeys::Enter || Key == EKeys::Tab || Key == EKeys::Escape)
        {
            Status = TEXT("Enter, Tab ve Esc menü güvenliği için ayrılmıştır. Başka bir tuş seç.");
            Rebuild();
            return;
        }
        FName Other = EUI::Model(Owner.Get())->FindKeyConflict(Draft, Action, Key);
        if (!Other.IsNone())
        {
            FKey Old = Draft.Keys[Action];
            Open(
                FString::Printf(TEXT("%s zaten %s eyleminde kullanılıyor. İki atama yer değiştirsin mi?"),
                                *Key.GetDisplayName().ToString(), *EUI::ActionLabel(Other)),
                TEXT("Yer değiştir"),
                [this, Other, Action, Key, Old]() {
                    Draft.Keys[Other] = Old;
                    Draft.Keys[Action] = Key;
                    Rebuild();
                },
                TEXT("Vazgeç"), [this]() { Rebuild(); });
        }
        else
        {
            Draft.Keys[Action] = Key;
            Rebuild();
        }
    }
    bool ModelLiveFilter(FName Action) const
    {
        auto *M = EUI::Model(Owner.Get());
        return M->bLiveControls && !M->LiveActions.Contains(Action);
    }
    void KeyRow(FString Label, FName Action)
    {
        TSharedPtr<SInputKeySelector> Selector;
        Body->AddSlot().AutoHeight().Padding(
            0,
            8)[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[EUI::Text(Label, 24)] +
               SHorizontalBox::Slot().FillWidth(
                   1)[SAssignNew(Selector, SInputKeySelector)
                          .TextStyle(EUI::KeyStyle())
                          .ButtonStyle(EUI::ButtonStyle())
                          .SelectedKey_Lambda([this, Action]() { return FInputChord(Draft.Keys.FindRef(Action)); })
                          .KeySelectionText(FText::FromString(TEXT("Bir tuşa bas...")))
                          .AllowModifierKeys(false)
                          .AllowGamepadKeys(false)
                          .EscapeCancelsSelection(true)
                          .OnKeySelected_Lambda([this, Action](const FInputChord &C) { Rebind(Action, C.Key); })]];
        KeySelectors.Add(Selector);
    }

    void Rebuild()
    {
        if (!Body)
            return;
        KeySelectors.Empty();
        Body->ClearChildren();
        auto Add = [this](TSharedRef<SWidget> W) { Body->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[W]; };
        if (Tab == 0)
        {
            Add(EUI::Text(TEXT("Ses düzeyleri"), 30, EUI::Ivory, true));
            Add(EUI::Text(TEXT("Dene ile ilgili ses grubunu dinleyebilirsin. Geri dönersen kaydetmediğin ses "
                               "değişiklikleri geri alınır."),
                          20, EUI::Muted));
            Add(Slider(TEXT("Ana ses"), &FErashuPreferences::Master, 0, 1, "Interface"));
            Add(Slider(TEXT("Müzik"), &FErashuPreferences::Music, 0, 1, "Music"));
            Add(Slider(TEXT("Efektler"), &FErashuPreferences::Effects, 0, 1, "Effects"));
            Add(Slider(TEXT("Arayüz"), &FErashuPreferences::Interface, 0, 1, "Interface"));
        }
        else if (Tab == 1)
        {
            Add(EUI::Text(TEXT("Tuş atamaları"), 30, EUI::Ivory, true));
            Add(EUI::Text(
                TEXT(
                    "Bir atamayı seç, yeni tuşa bas. Esc seçimi iptal eder. Çakışmalar onay verilmeden değiştirilmez."),
                20, EUI::Muted));
            for (auto P : TArray<TPair<FString, FName>>{{TEXT("Yukarı"), "MoveUp"},
                                                        {TEXT("Aşağı"), "MoveDown"},
                                                        {TEXT("Sol"), "MoveLeft"},
                                                        {TEXT("Sağ"), "MoveRight"},
                                                        {TEXT("Yukarı · alternatif"), "MoveUpSecondary"},
                                                        {TEXT("Aşağı · alternatif"), "MoveDownSecondary"},
                                                        {TEXT("Sol · alternatif"), "MoveLeftSecondary"},
                                                        {TEXT("Sağ · alternatif"), "MoveRightSecondary"},
                                                        {TEXT("Zıpla"), "Jump"},
                                                        {TEXT("Duraklat"), "Pause"},
                                                        {TEXT("Beden inceleme"), "Assembly"},
                                                        {TEXT("Kanat hamlesi"), "WingAbility"},
                                                        {TEXT("Hareket hedefi"), "MoveTo"}})
                if (!ModelLiveFilter(P.Value))
                    KeyRow(P.Key, P.Value);
            Add(Slider(TEXT("Fare hassasiyeti"), &FErashuPreferences::Sensitivity, .25, 3));
            Add(Check(TEXT("Dikey bakışı ters çevir"), &FErashuPreferences::InvertY));
        }
        else if (Tab == 2)
        {
            Add(EUI::Text(TEXT("Görüntü"), 30, EUI::Ivory, true));
            Add(Choice(
                TEXT("Pencere modu"), Window, [this]() { return Draft.WindowMode; },
                [this](int32 I) { Draft.WindowMode = I; }));
            Add(Choice(
                TEXT("Çözünürlük"), Resolution,
                [this]() {
                    return Draft.Resolution.X == 1280   ? 0
                           : Draft.Resolution.X == 1600 ? 1
                           : Draft.Resolution.X == 1920 ? 2
                                                        : 3;
                },
                [this](int32 I) {
                    const FIntPoint R[] = {FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080),
                                           FIntPoint(2560, 1440)};
                    Draft.Resolution = R[I];
                }));
            Add(Choice(
                TEXT("Görsel kalite"), Quality, [this]() { return Draft.Quality; },
                [this](int32 I) { Draft.Quality = I; }));
            Add(Choice(
                TEXT("Kare sınırı"), Fps,
                [this]() {
                    return Draft.FrameLimit == 60    ? 0
                           : Draft.FrameLimit == 90  ? 1
                           : Draft.FrameLimit == 120 ? 2
                           : Draft.FrameLimit == 144 ? 3
                                                     : 4;
                },
                [this](int32 I) {
                    const int32 V[] = {60, 90, 120, 144, 0};
                    Draft.FrameLimit = V[I];
                }));
            Add(Check(TEXT("Dikey eşitleme · VSync"), &FErashuPreferences::VSync));
            Add(EUI::Text(TEXT("Pencere değişikliklerinden sonra 15 saniyelik geri alma güvencesi vardır."), 20,
                          EUI::Muted));
        }
        else if (Tab == 3)
        {
            Add(EUI::Text(TEXT("Arayüz ve erişilebilirlik"), 30, EUI::Ivory, true));
            Add(Slider(TEXT("HUD boyutu"), &FErashuPreferences::HudScale, .85, 1.15));
            Add(Slider(TEXT("HUD belirginliği"), &FErashuPreferences::HudOpacity, .5, 1));
            Add(Check(TEXT("Azaltılmış hareket"), &FErashuPreferences::ReducedMotion));
            Add(Check(TEXT("Hasar kenar parlaması"), &FErashuPreferences::DamageFlash));
            Add(EUI::Text(TEXT("Azaltılmış harekette odak işaretleri korunur; dekoratif kayma ve büyümeler durur."), 21,
                          EUI::Muted));
        }
        else
        {
            Add(EUI::Text(TEXT("Yolculuğun ritmi"), 30, EUI::Ivory, true));
            Add(Choice(
                TEXT("Zorluk"), Difficulty, [this]() { return Draft.Difficulty; },
                [this](int32 I) { Draft.Difficulty = I; }));
            Add(SNew(STextBlock)
                    .Text_Lambda([this]() {
                        return FText::FromString(
                            Draft.Difficulty == 0   ? TEXT("Rahat: Daha geniş hata payı. Gelen hasar daha düşüktür.")
                            : Draft.Difficulty == 2 ? TEXT("Zorlu: Hatalar daha fazla can götürür.")
                                                    : TEXT("Standart: Dengeli başlangıç deneyimi."));
                    })
                    .Font(EUI::Font(26))
                    .AutoWrapText(true)
                    .ColorAndOpacity(EUI::Muted));
            Add(EUI::Text(TEXT("Zorluk değişikliği bir sonraki yolculukta uygulanır."), 21, EUI::Gold));
        }
    }
};

class FErashuLimbDrag : public FDragDropOperation
{
  public:
    DRAG_DROP_OPERATOR_TYPE(FErashuLimbDrag, FDragDropOperation)
    FName Limb, SourceMount;
    FText Caption;
    static TSharedRef<FErashuLimbDrag> New(FName Id, FName Source, FText Name)
    {
        auto Op = MakeShared<FErashuLimbDrag>();
        Op->Limb = Id;
        Op->SourceMount = Source;
        Op->Caption = Name;
        Op->Construct();
        return Op;
    }
    virtual TSharedPtr<SWidget> GetDefaultDecorator() const override
    {
        return SNew(SBorder)
            .BorderImage(EUI::White())
            .BorderBackgroundColor(FLinearColor(.04, .12, .12, .94))
            .Padding(18)[SNew(STextBlock).Text(Caption).Font(EUI::Font(25)).ColorAndOpacity(EUI::Ivory)];
    }
};
class SErashuAssemblyPanel;
class SAnatomyViewport : public SLeafWidget
{
  public:
    SLATE_BEGIN_ARGS(SAnatomyViewport) {}
    SLATE_ARGUMENT(TWeakPtr<SErashuAssemblyPanel>, Panel) SLATE_END_ARGS() TWeakPtr<SErashuAssemblyPanel> Panel;
    mutable FSlateBrush Brush;
    bool Orbiting = false;
    FName DragSource;
    FVector2D LastMouse;
    void Construct(const FArguments &A)
    {
        Panel = A._Panel;
        Brush.DrawAs = ESlateBrushDrawType::Image;
    }
    virtual TOptional<bool> OnQueryShowFocus(EFocusCause) const override
    {
        return false;
    }
    virtual FVector2D ComputeDesiredSize(float) const override
    {
        return FVector2D(880, 770);
    }
    virtual bool SupportsKeyboardFocus() const override
    {
        return true;
    }
    virtual int32 OnPaint(const FPaintArgs &, const FGeometry &, const FSlateRect &, FSlateWindowElementList &, int32,
                          const FWidgetStyle &, bool) const override;
    virtual FReply OnMouseButtonDown(const FGeometry &, const FPointerEvent &) override;
    virtual FReply OnMouseButtonUp(const FGeometry &, const FPointerEvent &) override;
    virtual FReply OnMouseMove(const FGeometry &, const FPointerEvent &) override;
    virtual FReply OnMouseWheel(const FGeometry &, const FPointerEvent &) override;
    virtual FReply OnMouseButtonDoubleClick(const FGeometry &, const FPointerEvent &) override;
    virtual FReply OnDragDetected(const FGeometry &, const FPointerEvent &) override;
    virtual FReply OnDragOver(const FGeometry &, const FDragDropEvent &) override;
    virtual FReply OnDrop(const FGeometry &, const FDragDropEvent &) override;
    virtual void OnDragLeave(const FDragDropEvent &) override;
    virtual FReply OnKeyDown(const FGeometry &, const FKeyEvent &) override;
    FName Hit(const FGeometry &, FVector2D Absolute) const;
    FVector2D Pin(FName Id, FVector2D Size) const;
    FVector2D LabelPosition(FName Id, FVector2D Size) const;
};
class SModuleCard : public SCompoundWidget
{
  public:
    SLATE_BEGIN_ARGS(SModuleCard) {}
    SLATE_ARGUMENT(FName, Id)
    SLATE_ARGUMENT(FText, Name)
    SLATE_ARGUMENT(FText, Description) SLATE_EVENT(FSimpleDelegate, OnSelect) SLATE_END_ARGS() FName Id;
    FText Name;
    FSimpleDelegate OnSelect;
    void Construct(const FArguments &A)
    {
        Id = A._Id;
        Name = A._Name;
        OnSelect = A._OnSelect;
        ChildSlot[SNew(SBorder)
                      .BorderImage(EUI::White())
                      .BorderBackgroundColor_Lambda(
                          [this]() { return IsHovered() ? EUI::C(TEXT("1D3C37")) : EUI::C(TEXT("102427")); })
                      .Padding(
                          22)[SNew(SVerticalBox) +
                              SVerticalBox::Slot().AutoHeight()
                                  [SNew(STextBlock).Text(Name).Font(EUI::Font(27, true)).ColorAndOpacity(EUI::Ivory)] +
                              SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 8)[SNew(STextBlock)
                                                                                         .Text(A._Description)
                                                                                         .Font(EUI::Font(19))
                                                                                         .ColorAndOpacity(EUI::Muted)
                                                                                         .AutoWrapText(true)] +
                              SVerticalBox::Slot().AutoHeight()[EUI::Text(TEXT("SÜRÜKLE · VEYA SEÇ"), 15, EUI::Gold)]]];
    }
    virtual bool SupportsKeyboardFocus() const override
    {
        return true;
    }
    virtual FReply OnMouseButtonDown(const FGeometry &, const FPointerEvent &E) override
    {
        if (E.GetEffectingButton() == EKeys::LeftMouseButton)
        {
            OnSelect.ExecuteIfBound();
            return FReply::Handled()
                .DetectDrag(SharedThis(this), EKeys::LeftMouseButton)
                .SetUserFocus(SharedThis(this));
        }
        return FReply::Unhandled();
    }
    virtual FReply OnDragDetected(const FGeometry &, const FPointerEvent &) override
    {
        return FReply::Handled().BeginDragDrop(FErashuLimbDrag::New(Id, NAME_None, Name));
    }
    virtual FReply OnKeyDown(const FGeometry &, const FKeyEvent &E) override
    {
        if (E.GetKey() == EKeys::Enter || E.GetKey() == EKeys::SpaceBar)
        {
            OnSelect.ExecuteIfBound();
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
};
class SErashuAssemblyPanel : public SCompoundWidget
{
  public:
    SLATE_BEGIN_ARGS(SErashuAssemblyPanel) {}
    SLATE_ARGUMENT(UErashuAssemblyPanel *, Owner) SLATE_END_ARGS() TWeakObjectPtr<UErashuAssemblyPanel> Owner;
    TMap<FName, FName> Draft, Baseline;
    TArray<TMap<FName, FName>> UndoStack;
    FName SelectedLimb = "Arm", SelectedMount = "ShoulderL", HoverMount, DraggedLimb;
    FString Status, Dialog;
    bool Modal = false;
    bool HadModal = false;
    TSharedPtr<SButton> CancelModal;
    TFunction<void()> AcceptAction;
    TSharedPtr<SVerticalBox> LoadoutList;
    TSharedPtr<SAnatomyViewport> View;
    UErashuUISubsystem *Model() const
    {
        return EUI::Model(Owner.Get());
    }
    UErashuAnatomyDefinition *Data() const
    {
        return Owner->SessionDefinition ? Owner->SessionDefinition.Get() : Model()->Anatomy.Get();
    }
    const FErashuLimbDefinition *FindLimb(FName Id) const
    {
        return Data()->Limbs.FindByPredicate([Id](const auto &L) { return L.Id == Id; });
    }
    const FErashuMountDefinition *FindMount(FName Id) const
    {
        return Data()->Mounts.FindByPredicate([Id](const auto &L) { return L.Id == Id; });
    }
    bool CanAttach(FName Limb, FName Mount, FText &Error) const
    {
        if (Owner->ValidateSession)
            return Owner->ValidateSession(Limb, Mount, Error);
        return Model()->CanAttach(Limb, Mount, Error);
    }
    void Construct(const FArguments &A)
    {
        Owner = A._Owner;
        auto Catalog = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(
                                                0, 0, 0, 22)[EUI::Text(TEXT("PARÇALAR"), 19, EUI::Gold)];
        for (auto L : Data()->Limbs)
            if (L.bSelectable)
                Catalog->AddSlot().AutoHeight().Padding(
                    0, 0, 0,
                    18)[SNew(SModuleCard)
                            .Id(L.Id)
                            .Name(L.Name)
                            .Description(L.Description)
                            .OnSelect_Lambda([this, Id = L.Id]() {
                                SelectedLimb = Id;
                                if (Owner->OnSelection)
                                    Owner->OnSelection(Id);
                                Status = TEXT(
                                    "Bir bağlantı seç ve Enter ile tak; veya parçayı model üzerindeki pine sürükle.");
                            })];
        if (!Owner->FusionLabel.IsEmpty())
            Catalog->AddSlot().AutoHeight().Padding(0, 12)[EUI::Button(Owner->FusionLabel, [this]() {
                Dialog = TEXT("Birleşim bu geliştirme hakkını kullanır. Onaylıyor musun?");
                AcceptAction = [this]() {
                    if (Owner->OnFusion)
                        Owner->OnFusion();
                };
                Modal = true;
            })];
        auto Right =
            SNew(SVerticalBox) +
            SVerticalBox::Slot().AutoHeight()[EUI::Text(TEXT("BEDEN BAĞLANTILARI"), 19, EUI::Gold)] +
            SVerticalBox::Slot().FillHeight(1).Padding(
                0, 22)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(LoadoutList, SVerticalBox)]] +
            SVerticalBox::Slot()
                .AutoHeight()[EUI::Button(TEXT("Görünümü sıfırla"), [this]() { Owner->Preview->ResetView(); })];
        auto Content =
            SNew(SVerticalBox) +
            SVerticalBox::Slot().AutoHeight().Padding(
                0, 0, 0, 10)[EUI::Text(TEXT("BİR PARÇA DAHA. YENİ BİR OLASILIK."), 17, EUI::Gold)] +
            SVerticalBox::Slot().AutoHeight().Padding(
                0, 0, 0, 24)[EUI::Text(TEXT("Bedenini bir araya getir."), 43, EUI::Ivory, true)] +
            SVerticalBox::Slot().FillHeight(
                1)[SNew(SHorizontalBox) +
                   SHorizontalBox::Slot().FillWidth(.25f).Padding(0, 10, 28,
                                                                  0)[SNew(SScrollBox) + SScrollBox::Slot()[Catalog]] +
                   SHorizontalBox::Slot().FillWidth(.55f)[SAssignNew(View, SAnatomyViewport).Panel(SharedThis(this))] +
                   SHorizontalBox::Slot().FillWidth(.20f).Padding(25, 10, 0, 0)[Right]] +
            SVerticalBox::Slot().AutoHeight().Padding(
                0, 12)[SNew(STextBlock)
                           .Text_Lambda([this]() { return FText::FromString(Status); })
                           .Font(EUI::Font(20))
                           .ColorAndOpacity(EUI::Muted)
                           .AutoWrapText(true)] +
            SVerticalBox::Slot().AutoHeight()
                [SNew(SHorizontalBox) +
                 SHorizontalBox::Slot().AutoWidth().Padding(
                     0, 0, 16, 0)[EUI::Button(TEXT("Bedenini onayla"), [this]() { Apply(); })] +
                 SHorizontalBox::Slot().AutoWidth().Padding(0, 0,
                                                            16, 0)[EUI::Button(TEXT("Geri al"), [this]() { Undo(); })] +
                 SHorizontalBox::Slot().AutoWidth()[EUI::Button(TEXT("Geri dön"), [this]() { Back(); })] +
                 SHorizontalBox::Slot()
                     .FillWidth(1)
                     .HAlign(HAlign_Right)
                     .VAlign(VAlign_Center)[EUI::Text(
                         Owner->bLiveSession ? TEXT("Kart seç, 1–5 ile hızlı tak\nSürükle: önizle · Onayla: tak")
                                             : TEXT("Sol tuş: döndür · Tekerlek: yakınlaştır\nTab: pin seç · Enter: "
                                                    "tak · Ctrl+Z: geri al"),
                         17, EUI::Muted)]];
        ChildSlot
            [SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(EUI::Backdrop())] +
             SOverlay::Slot().Padding(80, 50, 80,
                                      55)[SNew(SBox).IsEnabled_Lambda([this]() { return !Modal; })[Content]] +
             SOverlay::Slot()
                 [SNew(SBorder)
                      .Visibility_Lambda([this]() { return Modal ? EVisibility::Visible : EVisibility::Collapsed; })
                      .BorderImage(EUI::White())
                      .BorderBackgroundColor(FLinearColor(0, 0, 0, .9f))
                      .HAlign(HAlign_Center)
                      .VAlign(VAlign_Center)[SNew(SBox).WidthOverride(
                          950)[SNew(SBorder)
                                   .BorderImage(EUI::White())
                                   .BorderBackgroundColor(EUI::Dark)
                                   .Padding(45)[SNew(SVerticalBox) +
                                                SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 30)
                                                    [SNew(STextBlock)
                                                         .Text_Lambda([this]() { return FText::FromString(Dialog); })
                                                         .Font(EUI::Font(28))
                                                         .ColorAndOpacity(EUI::Ivory)
                                                         .AutoWrapText(true)] +
                                                SVerticalBox::Slot()
                                                    .AutoHeight()[SNew(SHorizontalBox) +
                                                                  SHorizontalBox::Slot().FillWidth(1).Padding(
                                                                      0, 0, 16, 0)[EUI::Button(TEXT("Onayla"),
                                                                                               [this]() {
                                                                                                   auto F =
                                                                                                       AcceptAction;
                                                                                                   Modal = false;
                                                                                                   if (F)
                                                                                                       F();
                                                                                               })] +
                                                                  SHorizontalBox::Slot().FillWidth(
                                                                      1)[SAssignNew(CancelModal, SButton)
                                                                             .ButtonStyle(EUI::ButtonStyle())
                                                                             .OnClicked_Lambda([this]() {
                                                                                 Modal = false;
                                                                                 return FReply::Handled();
                                                                             })[EUI::Text(TEXT("Vazgeç"))]]]]]]]];
        Begin();
    }
    virtual void Tick(const FGeometry &G, double T, float D) override
    {
        SCompoundWidget::Tick(G, T, D);
        if (Owner.IsValid() && Owner->Preview)
            Owner->Preview->Render();
        if (Modal && !HadModal)
            FSlateApplication::Get().SetKeyboardFocus(CancelModal);
        if (!Modal && HadModal)
            FSlateApplication::Get().SetKeyboardFocus(View);
        HadModal = Modal;
    }
    void Begin()
    {
        Baseline = Owner->bLiveSession ? Owner->InitialLoadout : Model()->Equipment;
        for (const auto &L : Data()->Limbs)
            if (L.bSelectable)
            {
                SelectedLimb = L.Id;
                break;
            }
        if (!Data()->Mounts.IsEmpty())
            SelectedMount = Data()->Mounts[0].Id;
        Draft = Baseline;
        UndoStack.Empty();
        Modal = false;
        Status = TEXT("Bir uzvu modele sürükle. Uygun bağlantılar belirginleşir.");
        Refresh();
    }
    int32 NewCount(const TMap<FName, FName> &Value) const
    {
        TMap<FName, int32> Counts;
        for (auto &P : Value)
            Counts.FindOrAdd(P.Value)++;
        for (auto &P : Baseline)
            Counts.FindOrAdd(P.Value)--;
        int32 Total = 0;
        for (auto &P : Counts)
            Total += FMath::Max(0, P.Value);
        return Total;
    }
    void Refresh()
    {
        if (Owner->Preview)
        {
            auto Visible = Draft;
            if (Owner->bLiveSession)
                for (auto &P : Baseline)
                    Visible.Remove(P.Key);
            Owner->Preview->SetLoadout(Visible);
        }
        if (!LoadoutList)
            return;
        LoadoutList->ClearChildren();
        for (auto M : Data()->Mounts)
        {
            FName Limb = Draft.FindRef(M.Id);
            auto *L = FindLimb(Limb);
            FString Label = M.Label.ToString() + TEXT("\n") + (L ? L->Name.ToString() : TEXT("Boş bağlantı"));
            LoadoutList->AddSlot().AutoHeight().Padding(
                0, 0, 0,
                18)[SNew(SVerticalBox) +
                    SVerticalBox::Slot().AutoHeight()[EUI::Button(Label,
                                                                  [this, Id = M.Id]() {
                                                                      SelectedMount = Id;
                                                                      FSlateApplication::Get().SetKeyboardFocus(View);
                                                                  })] +
                    SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility(
                        L && (!Owner->bLiveSession || !Baseline.Contains(M.Id))
                            ? EVisibility::Visible
                            : EVisibility::Collapsed)[EUI::Button(TEXT("Sök"), [this, Id = M.Id]() {
                        UndoStack.Add(Draft);
                        Draft.Remove(Id);
                        Refresh();
                        Status = TEXT("Parça söküldü. Onaylamadan önce geri alabilirsin.");
                    })]]];
        }
        LoadoutList->AddSlot().AutoHeight()[EUI::Text(
            FString::Printf(TEXT("Yeni parça: %d / %d"), NewCount(Draft), Data()->NewPartsPerVisit), 17, EUI::Gold)];
    }
    bool Attach(FName Limb, FName Mount, FName Source = NAME_None, bool Replace = false)
    {
        FText Error;
        if (!CanAttach(Limb, Mount, Error))
        {
            Status = Error.ToString();
            return false;
        }
        if (Source == Mount)
            return true;
        auto Next = Draft;
        if (Owner->bLiveSession)
        {
            if (!Source.IsNone() && Baseline.Contains(Source))
            {
                Status = TEXT("Takılı uzuv bu geliştirmede taşınamaz.");
                return false;
            }
            if (Baseline.Contains(Mount))
            {
                Status = TEXT("Bu bağlantı dolu. Mevcut bedenin korunuyor.");
                return false;
            }
            for (auto It = Next.CreateIterator(); It; ++It)
                if (!Baseline.Contains(It.Key()) && It.Key() != Source)
                    It.RemoveCurrent();
        }
        if (!Source.IsNone())
        {
            if (Next.FindRef(Source) != Limb)
            {
                Status = TEXT("Taşınan parça artık bu bağlantıda değil.");
                return false;
            }
            Next.Remove(Source);
        }
        if (Next.Contains(Mount) && !Replace)
        {
            Dialog = TEXT("Bu bağlantı dolu. Mevcut parça değiştirilsin mi?");
            AcceptAction = [this, Limb, Mount, Source]() { Attach(Limb, Mount, Source, true); };
            Modal = true;
            return true;
        }
        Next.Add(Mount, Limb);
        if (NewCount(Next) > Data()->NewPartsPerVisit)
        {
            Status =
                TEXT("Bu seçimdeki yeni parça hakkını kullandın. Var olan parçayı taşıyabilir veya geri alabilirsin.");
            return false;
        }
        UndoStack.Add(Draft);
        Draft = Next;
        SelectedMount = Mount;
        Status = FindMount(Mount)->Label.ToString() + TEXT(": ") + FindLimb(Limb)->Name.ToString() +
                 TEXT(" takıldı. Onaylamadan önce inceleyebilirsin.");
        Refresh();
        return true;
    }
    void Undo()
    {
        if (UndoStack.IsEmpty())
        {
            Status = TEXT("Geri alınacak değişiklik yok.");
            return;
        }
        Draft = UndoStack.Pop();
        Modal = false;
        Refresh();
        Status = TEXT("Son değişiklik geri alındı.");
    }
    bool Back()
    {
        if (Modal)
        {
            Modal = false;
            return true;
        }
        if (!Draft.OrderIndependentCompareEqual(Baseline))
        {
            Dialog = TEXT("Bedenindeki değişiklikleri bırakıp geri dönmek istiyor musun?");
            AcceptAction = [this]() {
                Draft = Baseline;
                Refresh();
                if (Owner->OnExit)
                    Owner->OnExit();
            };
            Modal = true;
        }
        else if (Owner->OnExit)
            Owner->OnExit();
        return true;
    }
    void Apply()
    {
        FText Error;
        if (Draft.OrderIndependentCompareEqual(Baseline))
        {
            Status = TEXT("Önce bir bağlantıya parça tak veya mevcut parçanı taşı.");
            return;
        }
        auto KeepAlive = SharedThis(this);
        if (!(Owner->CommitSession ? Owner->CommitSession(Draft, Error) : Model()->CommitEquipment(Draft, Error)))
        {
            Status = Error.ToString();
            return;
        }
        int32 Type = SelectedLimb == "Leg" ? 1 : SelectedLimb == "Shell" ? 2 : 0;
        Baseline = Draft;
        UndoStack.Empty();
        if (Owner->OnApplied)
            Owner->OnApplied(Type);
    }
};
FVector2D SAnatomyViewport::Pin(FName Id, FVector2D Size) const
{
    auto P = Panel.Pin();
    if (!P || !P->Owner->Preview)
        return FVector2D(-1000, -1000);
    double Side = FMath::Min(Size.X, Size.Y);
    bool V;
    return P->Owner->Preview->ProjectMount(Id, FVector2D(Side, Side), V) +
           FVector2D((Size.X - Side) * .5, (Size.Y - Side) * .5);
}
FVector2D SAnatomyViewport::LabelPosition(FName Id, FVector2D Size) const
{
    if (Id == "Slot_Top")
        return FVector2D(Size.X * .5 - 85, Size.Y * .06);
    FString N = Id.ToString();
    bool Left = N.EndsWith("_L") || Id == "ShoulderL" || Id == "HipL" || Id == "Back";
    float Row = N.Contains("Shoulder") ? .29f : (N.Contains("Bottom") || N.Contains("Hip")) ? .77f : .48f;
    return FVector2D(Left ? 5 : Size.X - 185, Size.Y * Row);
}

FName SAnatomyViewport::Hit(const FGeometry &G, FVector2D Absolute) const
{
    auto P = Panel.Pin();
    if (!P)
        return NAME_None;
    FVector2D Local = G.AbsoluteToLocal(Absolute);
    for (auto M : P->Data()->Mounts)
    {
        FVector2D A = Pin(M.Id, G.GetLocalSize()), L = LabelPosition(M.Id, G.GetLocalSize());
        if (FVector2D::Distance(Local, A) < 25 ||
            (Local.X >= L.X && Local.X <= L.X + 170 && Local.Y >= L.Y && Local.Y <= L.Y + 36))
            return M.Id;
    }
    return NAME_None;
}
int32 SAnatomyViewport::OnPaint(const FPaintArgs &, const FGeometry &G, const FSlateRect &,
                                FSlateWindowElementList &Out, int32 Layer, const FWidgetStyle &, bool) const
{
    auto P = Panel.Pin();
    if (!P || !P->Owner->Preview || !P->Owner->Preview->Target)
        return Layer;
    FVector2D Size = G.GetLocalSize();
    float Side = FMath::Min(Size.X, Size.Y);
    FVector2D Origin((Size.X - Side) * .5, (Size.Y - Side) * .5);
    Brush.SetResourceObject(P->Owner->Preview->CaptureMaterial
                                ? static_cast<UObject *>(P->Owner->Preview->CaptureMaterial)
                                : static_cast<UObject *>(P->Owner->Preview->Target));
    FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2D(Side), FSlateLayoutTransform(Origin)), &Brush);
    for (auto M : P->Data()->Mounts)
    {
        FVector2D Pos = Pin(M.Id, Size), Label = LabelPosition(M.Id, Size);
        FText Reason;
        bool Compatible = P->DraggedLimb.IsNone() || P->CanAttach(P->DraggedLimb, M.Id, Reason);
        bool Selected = P->SelectedMount == M.Id || P->HoverMount == M.Id;
        FLinearColor Color = Compatible ? (Selected ? EUI::Teal : EUI::Gold) : EUI::Red;
        TArray<FVector2D> Ring;
        for (int32 I = 0; I <= 8; ++I)
        {
            float A = I * 2 * PI / 8;
            Ring.Add(Pos + FVector2D(FMath::Cos(A), FMath::Sin(A)) * (Selected ? 14 : 10));
        }
        FSlateDrawElement::MakeLines(Out, Layer + 1, G.ToPaintGeometry(), Ring, ESlateDrawEffect::None, Color, true,
                                     Selected ? 3.f : 1.5f);
        FSlateDrawElement::MakeLines(Out, Layer + 1, G.ToPaintGeometry(), {Pos, Label + FVector2D(85, 18)},
                                     ESlateDrawEffect::None, Color * .5f, true, 1);
        FSlateDrawElement::MakeBox(Out, Layer + 2, G.ToPaintGeometry(FVector2D(170, 36), FSlateLayoutTransform(Label)),
                                   EUI::White(), ESlateDrawEffect::None, EUI::Dark.CopyWithNewOpacity(.95));
        FString Text = M.Label.ToString();
        if (!Compatible)
            Text = TEXT("X ") + Text;
        else if (P->Draft.Contains(M.Id))
            Text = TEXT("+ ") + Text;
        FSlateDrawElement::MakeText(
            Out, Layer + 3, G.ToPaintGeometry(FVector2D(160, 32), FSlateLayoutTransform(Label + FVector2D(7, 4))),
            FText::FromString(Text), EUI::Font(18), ESlateDrawEffect::None, Color);
    }
    if (HasKeyboardFocus())
        FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(),
                                     {FVector2D(1, 1), FVector2D(Size.X - 1, 1), FVector2D(Size.X - 1, Size.Y - 1),
                                      FVector2D(1, Size.Y - 1), FVector2D(1, 1)},
                                     ESlateDrawEffect::None, EUI::Gold.CopyWithNewOpacity(.4), true, 1);
    return Layer + 5;
}
FReply SAnatomyViewport::OnMouseButtonDown(const FGeometry &G, const FPointerEvent &E)
{
    auto P = Panel.Pin();
    if (!P || P->Modal)
        return FReply::Handled();
    if (E.GetEffectingButton() != EKeys::LeftMouseButton)
        return FReply::Unhandled();
    FName Id = Hit(G, E.GetScreenSpacePosition());
    if (!Id.IsNone())
    {
        P->SelectedMount = Id;
        DragSource = Id;
        if (P->Draft.Contains(Id) && !(P->Owner->bLiveSession && P->Baseline.Contains(Id)))
            return FReply::Handled()
                .DetectDrag(SharedThis(this), EKeys::LeftMouseButton)
                .SetUserFocus(SharedThis(this));
        return FReply::Handled().SetUserFocus(SharedThis(this));
    }
    Orbiting = true;
    LastMouse = E.GetScreenSpacePosition();
    return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this));
}
FReply SAnatomyViewport::OnMouseButtonUp(const FGeometry &, const FPointerEvent &E)
{
    if (E.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        Orbiting = false;
        return FReply::Handled().ReleaseMouseCapture();
    }
    return FReply::Unhandled();
}
FReply SAnatomyViewport::OnMouseMove(const FGeometry &G, const FPointerEvent &E)
{
    auto P = Panel.Pin();
    if (!P)
        return FReply::Unhandled();
    P->HoverMount = Hit(G, E.GetScreenSpacePosition());
    if (Orbiting && HasMouseCapture())
    {
        FVector2D D = E.GetScreenSpacePosition() - LastMouse;
        LastMouse = E.GetScreenSpacePosition();
        auto Pref = P->Model()->Committed;
        P->Owner->Preview->Orbit(D.X * .4 * Pref.Sensitivity, D.Y * .25 * (Pref.InvertY ? -1 : 1));
        return FReply::Handled();
    }
    return FReply::Unhandled();
}
FReply SAnatomyViewport::OnMouseWheel(const FGeometry &, const FPointerEvent &E)
{
    if (auto P = Panel.Pin())
        P->Owner->Preview->Zoom(E.GetWheelDelta());
    return FReply::Handled();
}
FReply SAnatomyViewport::OnMouseButtonDoubleClick(const FGeometry &, const FPointerEvent &)
{
    if (auto P = Panel.Pin())
        P->Owner->Preview->ResetView();
    return FReply::Handled();
}
FReply SAnatomyViewport::OnDragDetected(const FGeometry &, const FPointerEvent &)
{
    auto P = Panel.Pin();
    if (P && P->Draft.Contains(DragSource))
    {
        FName L = P->Draft[DragSource];
        return FReply::Handled().BeginDragDrop(FErashuLimbDrag::New(L, DragSource, P->FindLimb(L)->Name));
    }
    return FReply::Unhandled();
}
FReply SAnatomyViewport::OnDragOver(const FGeometry &G, const FDragDropEvent &E)
{
    auto Op = E.GetOperationAs<FErashuLimbDrag>();
    auto P = Panel.Pin();
    if (!Op || !P)
        return FReply::Unhandled();
    P->DraggedLimb = Op->Limb;
    P->HoverMount = Hit(G, E.GetScreenSpacePosition());
    FText Reason;
    bool OK = !P->HoverMount.IsNone() && P->CanAttach(Op->Limb, P->HoverMount, Reason);
    Op->SetCursorOverride(OK ? EMouseCursor::GrabHand : EMouseCursor::SlashedCircle);
    P->Status = OK                 ? TEXT("Bırak: bağlantıya tak.")
                : Reason.IsEmpty() ? TEXT("Parçayı model üzerindeki uygun bir pine getir.")
                                   : Reason.ToString();
    return FReply::Handled();
}
void SAnatomyViewport::OnDragLeave(const FDragDropEvent &)
{
    if (auto P = Panel.Pin())
    {
        P->HoverMount = NAME_None;
        P->DraggedLimb = NAME_None;
    }
}
FReply SAnatomyViewport::OnDrop(const FGeometry &G, const FDragDropEvent &E)
{
    auto Op = E.GetOperationAs<FErashuLimbDrag>();
    auto P = Panel.Pin();
    if (!Op || !P)
        return FReply::Unhandled();
    FName Mount = Hit(G, E.GetScreenSpacePosition());
    P->DraggedLimb = NAME_None;
    P->HoverMount = NAME_None;
    if (Mount.IsNone())
    {
        P->Status = TEXT("Bağlantı dışında bırakıldı. Bedenin değişmedi.");
        return FReply::Handled();
    }
    P->SelectedLimb = Op->Limb;
    P->Attach(Op->Limb, Mount, Op->SourceMount);
    return FReply::Handled().SetUserFocus(SharedThis(this));
}
FReply SAnatomyViewport::OnKeyDown(const FGeometry &, const FKeyEvent &E)
{
    auto P = Panel.Pin();
    if (!P)
        return FReply::Unhandled();
    if (P->Modal)
        return FReply::Handled();
    auto &Mounts = P->Data()->Mounts;
    if (Mounts.IsEmpty())
        return FReply::Unhandled();
    const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
    if (P->Owner->bLiveSession)
        for (int32 I = 0; I < 5; ++I)
            if (E.GetKey() == Numbers[I] && Mounts.IsValidIndex(I))
            {
                P->Attach(P->SelectedLimb, Mounts[I].Id);
                return FReply::Handled();
            }
    if (E.GetKey() == EKeys::Tab)
    {
        int32 I = Mounts.IndexOfByPredicate([&](const auto &M) { return M.Id == P->SelectedMount; });
        P->SelectedMount = Mounts[(I + (E.IsShiftDown() ? Mounts.Num() - 1 : 1)) % Mounts.Num()].Id;
        return FReply::Handled();
    }
    if (E.GetKey() == EKeys::Enter || E.GetKey() == EKeys::SpaceBar)
    {
        P->Attach(P->SelectedLimb, P->SelectedMount);
        return FReply::Handled();
    }
    if (E.IsControlDown() && E.GetKey() == EKeys::Z)
    {
        P->Undo();
        return FReply::Handled();
    }
    if (E.GetKey() == EKeys::Left || E.GetKey() == EKeys::Right)
    {
        P->Owner->Preview->Orbit(E.GetKey() == EKeys::Left ? -12 : 12, 0);
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

TSharedRef<SWidget> UErashuSettingsPanel::RebuildWidget()
{
    SAssignNew(Panel, SErashuSettingsPanel).Owner(this);
    return Panel.ToSharedRef();
}
void UErashuSettingsPanel::ReleaseSlateResources(bool B)
{
    Super::ReleaseSlateResources(B);
    Panel.Reset();
}
void UErashuSettingsPanel::BeginEditing()
{
    if (Panel)
        Panel->Begin();
}
bool UErashuSettingsPanel::HandleBack()
{
    return Panel ? Panel->Back() : false;
}
bool UErashuSettingsPanel::IsCapturingKey() const
{
    return Panel && Panel->CapturesKey();
}
TSharedRef<SWidget> UErashuAssemblyPanel::RebuildWidget()
{
    auto *M = EUI::Model(this);
    if (!M || !GetWorld() || GetWorld()->bIsTearingDown)
        return SNullWidget::NullWidget;
    SetIsFocusable(true);
    if (!Preview)
    {
        FActorSpawnParameters P;
        P.ObjectFlags |= RF_Transient;
        Preview = GetWorld()->SpawnActor<AErashuAnatomyPreview>(FVector(0, 0, -100000), FRotator::ZeroRotator, P);
        if (!Preview)
            return SNullWidget::NullWidget;
        Preview->InitializePreview(SessionDefinition ? SessionDefinition.Get() : M->Anatomy.Get());
        if (SourceActor.IsValid())
            Preview->SnapshotActor(SourceActor.Get(), SourceMeshes);
    }
    SAssignNew(Panel, SErashuAssemblyPanel).Owner(this);
    return Panel.ToSharedRef();
}
void UErashuAssemblyPanel::ReleaseSlateResources(bool B)
{
    Super::ReleaseSlateResources(B);
    Panel.Reset();
}
void UErashuAssemblyPanel::BeginEditing()
{
    if (Preview)
        Preview->SetActive(true);
    if (Panel)
        Panel->Begin();
}
bool UErashuAssemblyPanel::HandleBack()
{
    return Panel ? Panel->Back() : false;
}
FName UErashuAssemblyPanel::GetSelectedPart() const
{
    return Panel ? Panel->SelectedLimb : NAME_None;
}
bool UErashuAssemblyPanel::HasOpenDialog() const
{
    return Panel && Panel->Modal;
}
void UErashuAssemblyPanel::FocusInspection()
{
    if (Panel && Panel->View)
        FSlateApplication::Get().SetKeyboardFocus(Panel->View);
}
bool UErashuAssemblyPanel::StagePart(FName L, FName M)
{
    return Panel && Panel->Attach(L, M);
}
bool UErashuAssemblyPanel::ConfirmSession()
{
    if (!Panel)
        return false;
    auto Before = Panel->Baseline;
    Panel->Apply();
    return !Panel || !Before.OrderIndependentCompareEqual(Panel->Baseline);
}
TMap<FName, FName> UErashuAssemblyPanel::GetDraftLoadout() const
{
    return Panel ? Panel->Draft : InitialLoadout;
}
void UErashuAssemblyPanel::UndoSession()
{
    if (Panel)
        Panel->Undo();
}
FUIInputConfig UErashuWorkbenchOverlay::InputConfiguration(UUserWidget *Root)
{
    bool Live = false;
    if (Root)
        if (auto *P = FindFProperty<FBoolProperty>(Root->GetClass(), "LiveSession"))
            Live = P->GetPropertyValue_InContainer(Root);
    bool Game = Live && Root && EUI::Int(Root, "CurrentScreen") == 1;
    return FUIInputConfig(Game ? ECommonInputMode::All : ECommonInputMode::Menu,
                          Game ? EMouseCaptureMode::CaptureDuringMouseDown : EMouseCaptureMode::NoCapture,
                          EMouseLockMode::DoNotLock, false);
}
void UErashuWorkbenchOverlay::ShowScreen(int32 S)
{
    Navigate(S);
}
int32 UErashuWorkbenchOverlay::GetScreen() const
{
    return Legacy ? EUI::Int(Legacy, "CurrentScreen") : -1;
}
TSharedRef<SWidget> UErashuWorkbenchOverlay::RebuildWidget()
{
    if (!WidgetTree)
        WidgetTree = NewObject<UWidgetTree>(this);
    if (!WidgetTree->RootWidget)
    {
        SetIsFocusable(true);
        auto *Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NativeRoot"));
        WidgetTree->RootWidget = Canvas;
        UClass *Old = LoadClass<UUserWidget>(
            nullptr, TEXT("/Game/UIUX/Revision2/Widgets/WBP_AnatomyWorkbench.WBP_AnatomyWorkbench_C"));
        Legacy = CreateWidget<UUserWidget>(GetOwningPlayer(), Old);
        if (auto *Native = FindFProperty<FBoolProperty>(Old, "NativePanels"))
            Native->SetPropertyValue_InContainer(Legacy, true);
        TArray<UWidget *> ThemeLabels;
        Legacy->WidgetTree->GetAllWidgets(ThemeLabels);
        for (auto *Item : ThemeLabels)
            if (auto *Label = Cast<UTextBlock>(Item))
            {
                auto Original = Label->GetFont();
                Label->SetFont(ErashuPond::Font(Original.Size, true));
                Label->SetColorAndOpacity(ErashuPond::Cream());
            }
        for(auto* Item:ThemeLabels)if(auto* Text=Cast<URichTextBlock>(Item)){Text->SetDefaultFont(ErashuPond::Font(22,true));Text->SetDefaultColorAndOpacity(ErashuPond::Cream());}
        auto *LegacySlot = Canvas->AddChildToCanvas(Legacy);
        LegacySlot->SetAnchors(FAnchors(0, 0, 1, 1));
        LegacySlot->SetOffsets(FMargin());
        SettingsPanel = CreateWidget<UErashuSettingsPanel>(GetOwningPlayer(), UErashuSettingsPanel::StaticClass());
        AssemblyPanel = CreateWidget<UErashuAssemblyPanel>(GetOwningPlayer(), UErashuAssemblyPanel::StaticClass());
        auto Mount = [&](const TCHAR *Name, UUserWidget *Child) {
            if (auto *Page = Cast<UCanvasPanel>(Legacy->GetWidgetFromName(Name)))
            {
                Page->ClearChildren();
                auto *S = Page->AddChildToCanvas(Child);
                S->SetAnchors(FAnchors(0, 0, 1, 1));
                S->SetOffsets(FMargin());
            }
        };
        Mount(TEXT("Settings"), SettingsPanel);
        if (!bLiveSession)
            Mount(TEXT("Upgrade"), AssemblyPanel);
        SettingsPanel->OnExit = [this]() {
            Back();
            ApplyVisualPreferences();
        };
        AssemblyPanel->OnExit = [this]() { Navigate(1); };
        AssemblyPanel->OnApplied = [this](int32 Type) {
            if (auto *HUD = Cast<UUserWidget>(Legacy->GetWidgetFromName("HUD")))
                EUI::Run(HUD, "ApplyUpgrade", &Type);
            Navigate(1);
            EUI::Model(this)->TestAudio("Interface");
        };
        PondMenuHost = WidgetTree->ConstructWidget<UNativeWidgetHost>();
        SAssignNew(PondMenu, SErashuPondMenu).Owner(this);
        PondMenuHost->SetContent(PondMenu.ToSharedRef());
        auto *ThemeSlot = Canvas->AddChildToCanvas(PondMenuHost);
        ThemeSlot->SetAnchors(FAnchors(0, 0, 1, 1));
        ThemeSlot->SetOffsets(FMargin());
        ThemeSlot->SetZOrder(50);
        EUI::Model(this)->PreviewAudio(EUI::Model(this)->Committed);
    }
    return Super::RebuildWidget();
}
void UErashuWorkbenchOverlay::Back()
{
    EUI::Run(Legacy, "Back");
}
void UErashuWorkbenchOverlay::Navigate(int32 Screen)
{
    EUI::Run(Legacy, "Navigate", &Screen);
}
// Ana menü (0) açılınca müzik başlar; ayarlar vb. menü ekranlarında sürer, oyuna (1) geçince kısılarak durur.
static const TCHAR *MenuMusicPath = TEXT("/Game/MainJam/Audio/MUS_MainMenu_Life.MUS_MainMenu_Life");
void UErashuWorkbenchOverlay::UpdateMenuMusic(int32 Screen)
{
    const bool bPlaying = MenuMusic && MenuMusic->IsPlaying();
    if (Screen == 0 && !bPlaying)
    {
        auto *Sound = LoadObject<USoundBase>(nullptr, MenuMusicPath);
        if (!Sound)
            return;
        if (!MenuMusic)
        {
            MenuMusic = UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, false);
            if (!MenuMusic)
                return;
            MenuMusic->bIsUISound = true; // oyun duraklatılmışken de çalsın
            MenuMusic->SoundClassOverride = EUI::Model(this)->GetAudioClass("Music");
        }
        MenuMusic->FadeIn(1.5f);
    }
    else if (Screen == 1 && bPlaying)
        MenuMusic->FadeOut(1.2f, 0.f);
}
void UErashuWorkbenchOverlay::NativeTick(const FGeometry &G, float D)
{
    Super::NativeTick(G, D);
    if (!Legacy)
        return;
    int32 Screen = EUI::Int(Legacy, "CurrentScreen");
    if (PondMenuHost)
        PondMenuHost->SetVisibility(Screen == 0 || Screen == 2 || Screen == 4 ? ESlateVisibility::Visible
                                                                              : ESlateVisibility::Collapsed);
    if (Screen != LastScreen)
    {
        UpdateMenuMusic(Screen);
        if ((Screen == 0 || Screen == 2 || Screen == 4) && PondMenu)
        {
            PondMenu->Enter();
            FocusDelay = .36f;
        }
        if (Screen == 5)
        {
            SettingsPanel->BeginEditing();
            FocusDelay = .36f;
        }
        if (Screen == 3)
        {
            AssemblyPanel->BeginEditing();
            FocusDelay = .36f;
        }
        else if (AssemblyPanel && AssemblyPanel->Preview)
            AssemblyPanel->Preview->SetActive(false);
        if (!bLiveSession && Screen == 1 && (LastScreen == 0 || LastScreen == 4))
            EUI::Model(this)->StartNewRun();
        if (Screen != 5)
            ApplyVisualPreferences();
        if (!bLiveSession && Screen == 1)
            SyncEquipmentHUD();
        LastScreen = Screen;
    }
    if (FocusDelay > 0)
    {
        FocusDelay -= D;
        if (FocusDelay <= 0 && Screen == 3 && AssemblyPanel->Panel)
            FSlateApplication::Get().SetKeyboardFocus(AssemblyPanel->Panel->View);
        if (FocusDelay <= 0 && (Screen == 0 || Screen == 2 || Screen == 4) && PondMenu)
            PondMenu->Focus();
        if (FocusDelay <= 0 && Screen == 5 && SettingsPanel->Panel)
            FSlateApplication::Get().SetKeyboardFocus(SettingsPanel->Panel->FirstTab);
    }
    if (Screen != 5)
        ApplyVisualPreferences();
    auto *HUD = Cast<UUserWidget>(Legacy->GetWidgetFromName("HUD"));
    if (HUD && !EUI::Model(this)->Committed.DamageFlash)
        EUI::Number(HUD, "DamagePulse", 0);
}
void UErashuWorkbenchOverlay::SyncEquipmentHUD()
{
    auto *HUD = Cast<UUserWidget>(Legacy->GetWidgetFromName("HUD"));
    if (!HUD)
        return;
    auto *M = EUI::Model(this);
    TArray<FName> Limbs;
    for (const auto &Mount : M->Anatomy->Mounts)
        if (auto *L = M->Equipment.Find(Mount.Id))
            Limbs.Add(*L);
    for (int32 I = 1; I < 5; ++I)
    {
        FName Id = Limbs.IsValidIndex(I - 1) ? Limbs[I - 1] : NAME_None;
        FString Icon = Id == "Arm" ? "T_Arm" : Id == "Leg" ? "T_Leg" : Id == "Shell" ? "T_Shell" : "T_Empty";
        if (auto *Image = Cast<UImage>(HUD->GetWidgetFromName(FName(*FString::Printf(TEXT("Slot%d"), I)))))
            Image->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, *(TEXT("/Game/UIUX/Revision2/Art/") + Icon)),
                                       false);
    }
    if (auto *Caption = Cast<UTextBlock>(HUD->GetWidgetFromName("BodyCaption")))
        Caption->SetText(FText::FromString(FString::Printf(TEXT("BEDENİN · %d UZUV"), Limbs.Num())));
}
void UErashuWorkbenchOverlay::ApplyVisualPreferences()
{
    auto P = EUI::Model(this)->Committed;
    bool Reduced = EUI::Number(Legacy, "Motion") < .5;
    if (Reduced != P.ReducedMotion)
        EUI::Run(Legacy, "ToggleMotion");
    if (auto *HUD = Cast<UUserWidget>(Legacy->GetWidgetFromName("HUD")))
    {
        HUD->SetRenderOpacity(P.HudOpacity);
        TArray<UWidget *> All;
        HUD->WidgetTree->GetAllWidgets(All);
        for (auto *W : All)
        {
            FString N = W->GetName();
            FVector2D Anchor;
            bool Scale = false;
            if (N.StartsWith("Health"))
            {
                Anchor = FVector2D(72, 1016);
                Scale = true;
            }
            else if (N.StartsWith("Slot") || N == "LimbBack" || N.StartsWith("BodyCaption"))
            {
                Anchor = FVector2D(1846, 1016);
                Scale = true;
            }
            else if (N == "LevelText" || N == "XPFill" || N == "XPLabel")
            {
                Anchor = FVector2D(960, 48);
                Scale = true;
            }
            if (Scale)
                if (auto *CanvasSlot = Cast<UCanvasPanelSlot>(W->Slot))
                {
                    W->SetRenderTransformPivot(FVector2D::ZeroVector);
                    W->SetRenderScale(FVector2D(P.HudScale));
                    W->SetRenderTranslation((CanvasSlot->GetPosition() - Anchor) * (P.HudScale - 1));
                }
        }
    }
}
FReply UErashuWorkbenchOverlay::NativeOnPreviewKeyDown(const FGeometry &G, const FKeyEvent &E)
{
    int32 Screen = Legacy ? EUI::Int(Legacy, "CurrentScreen") : -1;
    FKey Key = E.GetKey();
    if (PondMenu && (Screen == 0 || Screen == 2 || Screen == 4) && Key == EKeys::Escape)
    {
        if (PondMenu->Confirm)
            PondMenu->Confirm = 0;
        else if (Screen == 2)
            ShowScreen(1);
        return FReply::Handled();
    }
    auto *M = EUI::Model(this);
    if (bLiveSession && Screen == 4 && Key == EKeys::R)
    {
        if (OnLiveAction)
            OnLiveAction("Retry");
        return FReply::Handled();
    }
    if (Screen == 5)
    {
        if (SettingsPanel->IsCapturingKey())
            return FReply::Unhandled();
        if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
        {
            SettingsPanel->HandleBack();
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    if (Screen == 3)
    {
        if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
        {
            AssemblyPanel->HandleBack();
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    if (bLiveSession && Screen != 1 && (Key == EKeys::F1 || Key == EKeys::F3))
        return FReply::Handled();
    if (Screen == 1)
    {
        if (bLiveSession)
        {
            if (Key == M->Committed.Keys.FindRef("Pause"))
            {
                Back();
                return FReply::Handled();
            }
            if (Key == M->Committed.Keys.FindRef("Assembly"))
            {
                if (OnLiveAction)
                    OnLiveAction("Upgrade");
                return FReply::Handled();
            }
            return FReply::Unhandled();
        }
        if (Key == M->Committed.Keys.FindRef("Pause"))
        {
            Back();
            return FReply::Handled();
        }
        if (Key == M->Committed.Keys.FindRef("Assembly"))
        {
            EUI::Run(Legacy, "OpenUpgrade");
            return FReply::Handled();
        }
        if (Key == EKeys::Escape || Key == EKeys::L)
            return FReply::Handled();
        if (Key == EKeys::H)
        {
            auto *HUD = Cast<UUserWidget>(Legacy->GetWidgetFromName("HUD"));
            if (HUD)
            {
                double Health = FMath::Max(.1, EUI::Number(HUD, "Health") - .15 * M->GetDamageMultiplier());
                EUI::Run(Legacy, "DamagePreview");
                EUI::Number(HUD, "Health", Health);
                if (auto *Text = Cast<URichTextBlock>(HUD->GetWidgetFromName("HealthValue")))
                    Text->SetText(
                        FText::FromString(FString::Printf(TEXT("%d / 100"), FMath::RoundToInt(Health * 100))));
            }
            return FReply::Handled();
        }
    }
    return Super::NativeOnPreviewKeyDown(G, E);
}
void UErashuWorkbenchOverlay::ReleaseSlateResources(bool bReleaseChildren)
{
    if (PondMenuHost)
        PondMenuHost->SetContent(SNullWidget::NullWidget);
    PondMenu.Reset();
    Super::ReleaseSlateResources(bReleaseChildren);
}
void UErashuWorkbenchOverlay::NativeDestruct()
{
    if (PondMenuHost)
        PondMenuHost->SetContent(SNullWidget::NullWidget);
    PondMenu.Reset();
    if (MenuMusic)
        MenuMusic->Stop();
    if (AssemblyPanel && AssemblyPanel->Preview)
        AssemblyPanel->Preview->Destroy();
    Super::NativeDestruct();
}
AErashuUIHost::AErashuUIHost()
{
    // Keep native-loaded UI packages reachable by the cooker without changing shared packaging settings.
    CookDependencies.Add(LoadClass<UUserWidget>(
        nullptr, TEXT("/Game/UIUX/Revision2/Widgets/WBP_AnatomyWorkbench.WBP_AnatomyWorkbench_C")));
    for (const TCHAR *Path :
         {TEXT("/Game/UIUX/Revision3/DA_Anatomy.DA_Anatomy"),
          TEXT("/Game/UIUX/Revision3/Art/M_UIInspection.M_UIInspection"),
          TEXT("/Game/UIUX/Revision3/Art/M_PreviewBone.M_PreviewBone"),
          TEXT("/Game/UIUX/Revision3/Art/M_PreviewMetal.M_PreviewMetal"),
          TEXT("/Game/UIUX/Revision3/Audio/SC_Music.SC_Music"),
          TEXT("/Game/UIUX/Revision3/Audio/SC_Effects.SC_Effects"),
          TEXT("/Game/UIUX/Revision3/Audio/SC_Interface.SC_Interface"), MenuMusicPath,
          TEXT("/Game/UIUX/PondTheme/Art/T_PondMenu.T_PondMenu"),
          TEXT("/Game/UIUX/PondTheme/Art/T_AxolotlHead.T_AxolotlHead"), TEXT("/Game/UIUX/PondTheme/Art/T_Arm.T_Arm"),
          TEXT("/Game/UIUX/PondTheme/Art/T_Leg.T_Leg"), TEXT("/Game/UIUX/PondTheme/Fonts/PondTitle.PondTitle"),
          TEXT("/Game/UIUX/PondTheme/Fonts/PondBody.PondBody"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
          TEXT("/Engine/BasicShapes/Sphere.Sphere")})
        CookDependencies.Add(LoadObject<UObject>(nullptr, Path));
}
void AErashuUIHost::BeginPlay()
{
    Super::BeginPlay();
    auto *PC = UGameplayStatics::GetPlayerController(this, 0);
    if (!PC)
        return;
    if (!GetWorld()->IsPlayInEditor())
    {
        auto P = GetGameInstance()->GetSubsystem<UErashuUISubsystem>()->Committed;
        auto *GS = GEngine->GetGameUserSettings();
        GS->SetVSyncEnabled(P.VSync);
        GS->SetFrameRateLimit(P.FrameLimit);
        GS->SetOverallScalabilityLevel(P.Quality);
        GS->ApplyNonResolutionSettings();
    }
    Interface = CreateWidget<UErashuWorkbenchOverlay>(PC, UErashuWorkbenchOverlay::StaticClass());
    Interface->AddToViewport();
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Interface->TakeWidget());
    PC->SetInputMode(Mode);
    PC->SetShowMouseCursor(true);
}
