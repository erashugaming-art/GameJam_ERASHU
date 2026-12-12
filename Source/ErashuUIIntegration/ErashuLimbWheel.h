#pragma once
#include "Engine/TextureRenderTarget2D.h"
#include "ErashuPondStyle.h"
#include "Fonts/FontMeasure.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace LimbSelection
{
inline FLinearColor Red()
{
    return ErashuPond::Color(TEXT("EF354D"));
}
inline FString Key(int32 I)
{
    return I < 9 ? FString::FromInt(I + 1) : I == 9 ? TEXT("0") : TEXT("•");
}
inline TSharedRef<STextBlock> Text(const FString &S, int32 Size, FLinearColor C = ErashuPond::Cream())
{
    return SNew(STextBlock)
        .Text(FText::FromString(S))
        .Font(ErashuPond::Font(Size, true))
        .ColorAndOpacity(C)
        .AutoWrapText(true);
}
} // namespace LimbSelection

// Socket directions come from the same projected anchors used for the model pins.
class SErashuSocketMap : public SLeafWidget
{
  public:
    SLATE_BEGIN_ARGS(SErashuSocketMap) {}
    SLATE_ARGUMENT(UErashuLiveLimbWidget *, Owner)
    SLATE_ARGUMENT(TSharedPtr<FSlateBrush>, Portrait)
    SLATE_END_ARGS()
    TWeakObjectPtr<UErashuLiveLimbWidget> Owner;
    TSharedPtr<FSlateBrush> Portrait;
    int32 Hover = INDEX_NONE;
    TArray<float> Highlights;
    void Construct(const FArguments &A)
    {
        Owner = A._Owner;
        Portrait = A._Portrait;
        Highlights.Init(0, Count());
        SetCanTick(true);
    }
    virtual FVector2D ComputeDesiredSize(float) const override
    {
        return FVector2D(1280, 720);
    }
    virtual bool SupportsKeyboardFocus() const override
    {
        return true;
    }
    static FVector2D Middle()
    {
        return FVector2D(640, 360);
    }
    static FVector2D ImageSize()
    {
        return FVector2D(250, 250);
    }
    static FVector2D ImagePosition()
    {
        return Middle() - ImageSize() * .5;
    }
    int32 Count() const
    {
        return Owner.IsValid() ? Owner->GetRadialCount() : 0;
    }
    void Bounds(int32 I, float &Start, float &End) const
    {
        const int32 N = Count();
        const float A = Owner->GetRadialAngle(I);
        const float Previous = Owner->GetRadialAngle((I + N - 1) % N) - (I == 0 ? 2 * PI : 0);
        const float Next = Owner->GetRadialAngle((I + 1) % N) + (I == N - 1 ? 2 * PI : 0);
        Start = (Previous + A) * .5f;
        End = (A + Next) * .5f;
    }
    int32 Pick(FVector2D P) const
    {
        const FVector2D V = P - Middle();
        if (V.Size() < 182 || V.Size() > 270 || Count() == 0)
            return INDEX_NONE;
        const float Angle = FMath::Atan2(V.Y, V.X);
        for (int32 I = 0; I < Count(); ++I)
        {
            float A, B;
            Bounds(I, A, B);
            if (FMath::Fmod(Angle - A + 4 * PI, 2 * PI) <= B - A)
                return I;
        }
        return INDEX_NONE;
    }
    virtual void Tick(const FGeometry &G, double T, float D) override
    {
        SLeafWidget::Tick(G, T, D);
        for (int32 I = 0; I < Highlights.Num(); ++I)
            Highlights[I] = Owner.IsValid() && Owner->RadialReducedMotion()
                                ? (I == Hover ? 1.f : 0.f)
                                : FMath::FInterpTo(Highlights[I], I == Hover ? 1.f : 0.f, D, 18.f);
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    virtual FReply OnMouseMove(const FGeometry &G, const FPointerEvent &E) override
    {
        int32 I = Pick(G.AbsoluteToLocal(E.GetScreenSpacePosition()));
        if (I != Hover)
        {
            Hover = I;
            if (Owner.IsValid())
                Owner->HoverRadial(I);
        }
        return FReply::Handled();
    }
    virtual void OnMouseLeave(const FPointerEvent &E) override
    {
        SLeafWidget::OnMouseLeave(E);
        Hover = INDEX_NONE;
        if (Owner.IsValid())
            Owner->HoverRadial(INDEX_NONE);
    }
    virtual FReply OnMouseButtonDown(const FGeometry &G, const FPointerEvent &E) override
    {
        if (!Owner.IsValid())
            return FReply::Unhandled();
        if (E.GetEffectingButton() == EKeys::RightMouseButton)
        {
            Owner->RequestBack();
            return FReply::Handled();
        }
        if (E.GetEffectingButton() == EKeys::LeftMouseButton)
        {
            auto Keep = SharedThis(this);
            const int32 I = Pick(G.AbsoluteToLocal(E.GetScreenSpacePosition()));
            if (I != INDEX_NONE)
            {
                Hover = I;
                Owner->HoverRadial(I);
                Owner->ChooseRadial(I);
            }
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    virtual FReply OnKeyDown(const FGeometry &, const FKeyEvent &E) override
    {
        if (E.GetKey() == EKeys::Escape && Owner.IsValid())
        {
            Owner->RequestBack();
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    void Arc(FSlateWindowElementList &Out, const FGeometry &G, int32 L, FVector2D C, float R0, float R1, float A,
             float B, FLinearColor Color) const
    {
        TArray<FSlateVertex> V;
        TArray<SlateIndex> I;
        const int32 N = 32;
        auto X = G.GetAccumulatedRenderTransform();
        for (int32 J = 0; J <= N; ++J)
        {
            float T = FMath::Lerp(A, B, float(J) / N);
            FVector2D D(FMath::Cos(T), FMath::Sin(T));
            for (float R : {R0, R1})
                V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(X, FVector2f(C + D * R), FVector2f(0, 0),
                                                                         Color.ToFColor(true)));
            if (J < N)
            {
                int32 K = J * 2;
                I.Append({SlateIndex(K), SlateIndex(K + 1), SlateIndex(K + 2), SlateIndex(K + 1), SlateIndex(K + 3),
                          SlateIndex(K + 2)});
            }
        }
        auto H = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
        FSlateDrawElement::MakeCustomVerts(Out, L, H, V, I, nullptr, 0, 0);
    }

    static void Label(FSlateWindowElementList &O, const FGeometry &G, int32 L, FVector2D P, const FString &S,
                      int32 Size, FLinearColor Color)
    {
        auto Font = ErashuPond::Font(Size, true);
        auto Ext = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Font);
        FSlateDrawElement::MakeText(O, L, G.ToPaintGeometry(Ext, FSlateLayoutTransform(P - Ext * .5)), S, Font,
                                    ESlateDrawEffect::None, Color);
    }
    static void Line(FSlateWindowElementList &O, const FGeometry &G, int32 L, FVector2D A, FVector2D B, FLinearColor C,
                     float Width)
    {
        TArray<FVector2D> Points = {A, B};
        FSlateDrawElement::MakeLines(O, L, G.ToPaintGeometry(), Points, ESlateDrawEffect::None, C, true, Width);
    }
    virtual int32 OnPaint(const FPaintArgs &, const FGeometry &G, const FSlateRect &, FSlateWindowElementList &O,
                          int32 L, const FWidgetStyle &, bool) const override
    {
        if (!Owner.IsValid())
            return L;
        const FVector2D C = Middle();
        const auto Cream = ErashuPond::Cream(), Mint = ErashuPond::Mint(), Red = LimbSelection::Red();
        Label(O, G, L, FVector2D(640, 43), TEXT("Bağlantını seç"), 27, Cream);
        Label(O, G, L, FVector2D(640, 78),
              Owner->GetSelectedLimbName() + TEXT("  ·  ") +
                  (Owner->IsRearSocketView() ? TEXT("Sırttan görünüm") : TEXT("Kuşbakışı görünüm")),
              13, Mint);
        Arc(O, G, L, C, 0, 182, 0, 2 * PI, FLinearColor::Black);
        if (Portrait && Portrait->GetResourceObject())
            FSlateDrawElement::MakeBox(O, L + 1, G.ToPaintGeometry(ImageSize(), FSlateLayoutTransform(ImagePosition())),
                                       Portrait.Get());
        for (int32 I = 0; I < Count(); ++I)
        {
            float A, B;
            Bounds(I, A, B);
            const float Gap = FMath::Min(.018f, (B - A) * .08f);
            const bool Valid = Owner->CanChooseRadial(I), Active = I == Hover && Valid;
            const float H = Highlights.IsValidIndex(I) ? Highlights[I] : 0;
            const auto Fill =
                Active ? Red.CopyWithNewOpacity(.92f) : ErashuPond::Forest().CopyWithNewOpacity(Valid ? .90f : .50f);
            Arc(O, G, L + 2, C, 184, 258 + H * 6, A + Gap, B - Gap, Fill);
            Arc(O, G, L + 3, C, 258 + H * 6, 260 + H * 6, A + Gap, B - Gap,
                Active ? Cream : Mint.CopyWithNewOpacity(Valid ? .6f : .18f));
            const float Angle = Owner->GetRadialAngle(I);
            const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
            const float LabelAngle = (A + B) * .5f;
            const FVector2D Position = C + FVector2D(FMath::Cos(LabelAngle), FMath::Sin(LabelAngle)) * 220;
            Label(O, G, L + 4, Position + FVector2D(0, -10), LimbSelection::Key(I), 16,
                  Valid ? Cream : Cream.CopyWithNewOpacity(.35f));
            Label(O, G, L + 4, Position + FVector2D(0, 13), Owner->GetRadialLabel(I), 12,
                  Valid ? Cream : Cream.CopyWithNewOpacity(.35f));
            if (Owner->Assembly && Owner->Assembly->Preview)
            {
                bool Visible = false;
                const auto Pin =
                    Owner->Assembly->Preview->ProjectMount(Owner->GetRadialSocket(I), ImageSize(), Visible) +
                    ImagePosition();
                if (Visible)
                {
                    if (Active)
                        Line(O, G, L + 5, C + Direction * 183, Pin, Red, 2.5f);
                    Arc(O, G, L + 6, Pin, 0, Active ? 9 : 3.5f, 0, 2 * PI, Active ? Red : Mint.CopyWithNewOpacity(.8f));
                    if (Active)
                        Arc(O, G, L + 6, Pin, 10, 12, 0, 2 * PI, Cream);
                }
            }
        }
        Label(O, G, L + 7, FVector2D(640, 655),
              Hover == INDEX_NONE ? TEXT("Dilim seç · Kırmızı pin, takılacak soketi gösterir")
                                  : Owner->GetRadialStatus(),
              13, Cream);
        Label(O, G, L + 7, FVector2D(640, 685), TEXT("1–9 / 0  Hızlı seçim     ·     Sağ tık / Esc  Kartlara dön"), 11,
              Mint);
        return L + 8;
    }
};

// Keeps the previous gameplay adapter; only the choice presentation changes.
class SErashuLimbWheel : public SCompoundWidget
{
  public:
    SLATE_BEGIN_ARGS(SErashuLimbWheel) {}
    SLATE_ARGUMENT(UErashuLiveLimbWidget *, Owner) SLATE_END_ARGS() TWeakObjectPtr<UErashuLiveLimbWidget> Owner;
    TSharedPtr<FSlateBrush> Portrait = MakeShared<FSlateBrush>();
    TSharedPtr<SBox> Content;
    TSharedPtr<SErashuSocketMap> Map;
    TSharedPtr<SButton> FirstCard;
    TArray<TSharedPtr<SButton>> EntryButtons;
    TArray<TSharedPtr<FSlateBrush>> CardIcons;
    FButtonStyle CardStyle;
    struct FEntryMotion
    {
        float Age = 0;
        bool Reduced = false;
    };
    TSharedRef<FEntryMotion> EntryMotion = MakeShared<FEntryMotion>();
    float RenderClock = 0;
    void Construct(const FArguments &A)
    {
        Owner = A._Owner;
        SetCanTick(true);
        CardStyle =
            FButtonStyle()
                .SetNormal(
                    FSlateRoundedBoxBrush(ErashuPond::Forest(), 18.f, ErashuPond::Mint().CopyWithNewOpacity(.45), 1.f))
                .SetHovered(FSlateRoundedBoxBrush(ErashuPond::Color(TEXT("285D57")), 18.f, ErashuPond::Coral(), 3.f))
                .SetPressed(FSlateRoundedBoxBrush(ErashuPond::Color(TEXT("1C4544")), 18.f, ErashuPond::Cream(), 3.f))
                .SetNormalPadding(FMargin(18, 14))
                .SetPressedPadding(FMargin(18, 16, 18, 12));
        ChildSlot[SNew(SOverlay) + SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength(14)] +
                  SOverlay::Slot()[SNew(SBorder)
                                       .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                                       .BorderBackgroundColor(
                                           FLinearColor(.012, .035, .036, .12))[SNew(SScaleBox).Stretch(
                                           EStretch::ScaleToFit)[SNew(SBox).WidthOverride(1280).HeightOverride(
                                           720)[SAssignNew(Content, SBox)]]]]];
        if (Owner.IsValid())
            Owner->OnSelectionPresentationChanged.BindSP(SharedThis(this), &SErashuLimbWheel::Rebuild);
        Rebuild();
    }
    virtual bool SupportsKeyboardFocus() const override
    {
        return true;
    }
    virtual FReply OnKeyDown(const FGeometry &, const FKeyEvent &E) override
    {
        if (E.GetKey() == EKeys::Escape && Owner.IsValid())
        {
            Owner->RequestBack();
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    virtual FReply OnMouseButtonDown(const FGeometry &, const FPointerEvent &E) override
    {
        if (E.GetEffectingButton() == EKeys::RightMouseButton && Owner.IsValid())
        {
            Owner->RequestBack();
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    void Rebuild()
    {
        if (!Owner.IsValid() || !Content)
            return;
        if (Owner->Assembly && Owner->Assembly->Preview)
        {
            Owner->Assembly->Preview->SetActive(Owner->GetRadialStage() == 1);
            Portrait->SetResourceObject(Owner->Assembly->Preview->Target);
        }
        if (Owner->GetRadialStage() == 2)
        {
            const int32 FusionIndex=Owner->GetFusionChoiceIndex();
            TWeakObjectPtr<UErashuLiveLimbWidget> Weak=Owner;
            Content->SetContent(SNew(SOverlay)+SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[
                SNew(SBox).WidthOverride(540).HeightOverride(400)[
                    SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                        .BorderBackgroundColor(ErashuPond::Forest().CopyWithNewOpacity(.96)).Padding(26)[
                            SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight()[LimbSelection::Text(TEXT("Evrim"),28)]
                            +SVerticalBox::Slot().AutoHeight().Padding(0,8)[LimbSelection::Text(Owner->GetRadialLabel(FusionIndex),20)]
                            +SVerticalBox::Slot().AutoHeight().Padding(0,5)[LimbSelection::Text(Owner->GetLimbCardDescription(FusionIndex),14,ErashuPond::Mint())]
                            +SVerticalBox::Slot().AutoHeight().Padding(0,18)[LimbSelection::Text(TEXT("SONUÇ STATLARI"),13,ErashuPond::Coral())]
                            +SVerticalBox::Slot().FillHeight(1)[LimbSelection::Text(Owner->GetLimbCardStats(FusionIndex),17)]
                            +SVerticalBox::Slot().AutoHeight()[SNew(SButton).ButtonStyle(&CardStyle)
                                .OnClicked_Lambda([Weak]{if(Weak.IsValid())Weak->ConfirmFusion();return FReply::Handled();})[
                                    LimbSelection::Text(TEXT("Evrimi onayla"),18)]]
                            +SVerticalBox::Slot().AutoHeight().Padding(0,10)[SNew(SButton).ButtonStyle(&CardStyle)
                                .OnClicked_Lambda([Weak]{if(Weak.IsValid())Weak->RequestBack();return FReply::Handled();})[
                                    LimbSelection::Text(TEXT("Kartlara dön"),14)]]
                        ]]]);
            return;
        }
        if (Owner->GetRadialStage() == 1)
        {
            SAssignNew(Map, SErashuSocketMap).Owner(Owner.Get()).Portrait(Portrait);
            Content->SetContent(Map.ToSharedRef());
            FSlateApplication::Get().SetKeyboardFocus(Map);
            return;
        }
        EntryMotion->Age = 0;
        EntryMotion->Reduced = Owner->RadialReducedMotion();
        EntryButtons.Empty();
        CardIcons.Empty();
        Map.Reset();
        FirstCard.Reset();
        const int32 Count = Owner->GetRadialCount(), Columns = FMath::Clamp(Count, 1, 3);
        auto Grid = SNew(SUniformGridPanel)
                        .SlotPadding(FMargin(8))
                        .MinDesiredSlotWidth(250)
                        .MinDesiredSlotHeight(190);
        for (int32 I = 0; I < Count; ++I)
        {
            auto Icon = MakeShared<FSlateBrush>();
            Icon->SetResourceObject(Owner->GetRadialIcon(I));
            Icon->ImageSize = FVector2D(76);
            CardIcons.Add(Icon);
            auto Card =
                SNew(SVerticalBox) +
                SVerticalBox::Slot().AutoHeight()
                    [SNew(SHorizontalBox) +
                     SHorizontalBox::Slot().AutoWidth().VAlign(
                         VAlign_Center)[SNew(SBox).WidthOverride(56).HeightOverride(
                         56)[SNew(SImage).Image_Lambda([Icon]() -> const FSlateBrush * { return &Icon.Get(); })]] +
                     SHorizontalBox::Slot()
                         .FillWidth(1)
                         .VAlign(VAlign_Center)
                         .Padding(
                             10,
                             0)[SNew(SVerticalBox) +
                                SVerticalBox::Slot().AutoHeight()[LimbSelection::Text(Owner->GetRadialLabel(I), 18)] +
                                SVerticalBox::Slot().AutoHeight().Padding(
                                    0, 4)[LimbSelection::Text(Owner->GetLimbCardType(I), 12, ErashuPond::Mint())]]] +
                SVerticalBox::Slot().FillHeight(1).Padding(0, 12, 0, 6)[LimbSelection::Text(
                    Owner->GetLimbCardDescription(I), 12, ErashuPond::Cream().CopyWithNewOpacity(.78))] +
                SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)[LimbSelection::Text(
                    Owner->GetLimbCardStats(I),11,ErashuPond::Mint())] +
                SVerticalBox::Slot().AutoHeight()[LimbSelection::Text(
                    LimbSelection::Key(I) + TEXT("  ·  Bu parçayı seç"), 11, ErashuPond::Coral())];
            TSharedPtr<SButton> Button;
            TWeakObjectPtr<UErashuLiveLimbWidget> Weak = Owner;
            Grid->AddSlot(I % Columns,
                          I / Columns)[SAssignNew(Button, SButton)
                                           .ButtonStyle(&CardStyle)
                                           .RenderTransform_Lambda([Motion = EntryMotion, I] {
                                               float T = Motion->Reduced
                                                             ? 1.f
                                                             : FMath::Clamp((Motion->Age - I * .045f) / .36f, 0.f, 1.f);
                                               float Ease = FMath::InterpEaseOut(0.f, 1.f, T, 3.f);
                                               return FSlateRenderTransform(FVector2D(0, -75.f * (1 - Ease)));
                                           })
                                           .OnClicked_Lambda([Weak, I] {
                                               if (Weak.IsValid())
                                                   Weak->ChooseRadial(I);
                                               return FReply::Handled();
                                           })
                                           .OnHovered_Lambda([Weak, I] {
                                               if (Weak.IsValid())
                                                   Weak->HoverRadial(I);
                                           })[Card]];
            EntryButtons.Add(Button);
            Button->SetRenderOpacity(EntryMotion->Reduced ? 1.f : 0.f);
            if (I == 0)
                FirstCard = Button;
        }
        Content->SetContent(
            SNew(SOverlay) +
            SOverlay::Slot()
                .HAlign(HAlign_Center)
                .VAlign(VAlign_Center)
                    [SNew(SBox)
                         .WidthOverride(Columns * 282.f)
                         .HeightOverride(Count <= 3 ? 490 : 630)
                             [SNew(SVerticalBox) +
                              SVerticalBox::Slot().AutoHeight().Padding(
                                  8, 0, 8, 4)[LimbSelection::Text(TEXT("Bir uzuv seç"), 27)] +
                              SVerticalBox::Slot().AutoHeight().Padding(8, 0, 8, 18)[LimbSelection::Text(
                                  TEXT("Özellikleri karşılaştır, sonra soketini seç."), 13, ErashuPond::Mint())] +
                              SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox) + SScrollBox::Slot()[Grid]] +
                              SVerticalBox::Slot().AutoHeight().Padding(8,10,8,0)[
                                  SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                                  .BorderBackgroundColor(ErashuPond::Forest().CopyWithNewOpacity(.92)).Padding(12)[
                                      SNew(STextBlock)
                                      .Text_Lambda([Weak=TWeakObjectPtr<UErashuLiveLimbWidget>(Owner)]{
                                          if(!Weak.IsValid())return FText::GetEmpty();
                                          return FText::FromString(Weak->GetCharacterStatsDisplay(Weak->GetHoveredCardIndex()));
                                      })
                                      .Font(ErashuPond::Font(13,true)).ColorAndOpacity(ErashuPond::Cream())
                                  ]] +
                              SVerticalBox::Slot().AutoHeight().Padding(8, 16, 8, 0)[LimbSelection::Text(
                                  TEXT("Kartı tıkla veya numarasına bas.   ·   Esc / Sağ tık: Vazgeç"), 11,
                                  ErashuPond::Cream())]]]);
        if (FirstCard)
            FSlateApplication::Get().SetKeyboardFocus(FirstCard);
    }
    virtual void Tick(const FGeometry &G, double T, float D) override
    {
        SCompoundWidget::Tick(G, T, D);
        EntryMotion->Age += D;
        for (int32 I = 0; I < EntryButtons.Num(); ++I)
            EntryButtons[I]->SetRenderOpacity(
                EntryMotion->Reduced ? 1.f : FMath::Clamp((EntryMotion->Age - I * .045f) / .20f, 0.f, 1.f));
        RenderClock += D;
        if (RenderClock >= 1.f / 30 && Owner.IsValid() && Owner->GetRadialStage() == 1 && Owner->Assembly &&
            Owner->Assembly->Preview)
        {
            RenderClock = 0;
            Owner->Assembly->Preview->Render();
        }
    }
};
