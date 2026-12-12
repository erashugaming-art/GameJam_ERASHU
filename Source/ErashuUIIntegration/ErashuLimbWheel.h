#pragma once
#include "Fonts/FontMeasure.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/SOverlay.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInstanceDynamic.h"

// Presentation only: all choices return to the validated gameplay adapter.
class SErashuLimbWheel : public SCompoundWidget
{
  public:
    SLATE_BEGIN_ARGS(SErashuLimbWheel) {}
    SLATE_ARGUMENT(UErashuLiveLimbWidget *, Owner) SLATE_END_ARGS() TWeakObjectPtr<UErashuLiveLimbWidget> Owner;
    FSlateBrush Portrait;
    int32 Hover = INDEX_NONE, LastStage = -1;
    float Age = 0, Transition = 0;
    TArray<float> Highlights;
    void Construct(const FArguments &A)
    {
        Owner = A._Owner;
        SetCanTick(true);
        ChildSlot
            [SNew(SBackgroundBlur).BlurStrength(24).LowQualityFallbackBrush(FCoreStyle::Get().GetBrush("WhiteBrush"))];
    }
    virtual bool SupportsKeyboardFocus() const override
    {
        return true;
    }
    int32 Count() const
    {
        return Owner.IsValid() ? Owner->GetRadialCount() : 0;
    }
    FVector2D Center(const FGeometry &G) const
    {
        return G.GetLocalSize() * .5f;
    }
    float Radius(const FGeometry &G) const
    {
        return FMath::Min(G.GetLocalSize().X * .32f, G.GetLocalSize().Y * .36f);
    }
    int32 Hit(const FGeometry &G, FVector2D P) const
    {
        auto V = P - Center(G);
        float R = Radius(G);
        if (V.Size() < R * .47f || V.Size() > R * 1.10f || Count() == 0)
            return INDEX_NONE;
        float Angle = FMath::Atan2(V.Y,V.X);
        for (int32 I=0; I<Count(); ++I) {
            float Start,End; Bounds(I,Start,End);
            float Offset = FMath::Fmod(Angle-Start+4*PI,2*PI);
            if (Offset <= End-Start) return I;
        }
        return INDEX_NONE;
    }
    void Bounds(int32 I,float &Start,float &End) const {
        const int32 N=Count();
        float A=Owner->GetRadialAngle(I);
        float Prev=Owner->GetRadialAngle((I+N-1)%N)-(I==0?2*PI:0);
        float Next=Owner->GetRadialAngle((I+1)%N)+(I==N-1?2*PI:0);
        Start=(Prev+A)*.5f; End=(A+Next)*.5f;
    }

    virtual void Tick(const FGeometry &G, double T, float D) override
    {
        SCompoundWidget::Tick(G, T, D);
        Age += D;
        Transition += D;
        if (Highlights.Num() != Count())
            Highlights.Init(0, Count());
        for (int32 I = 0; I < Highlights.Num(); ++I)
            Highlights[I] = FMath::FInterpTo(Highlights[I], I == Hover ? 1.f : 0.f, D, 16.f);
        if (Owner.IsValid())
        {
            if (Owner->RadialReducedMotion())
            {
                Age = 1;
                for (int32 I = 0; I < Highlights.Num(); ++I)
                    Highlights[I] = I == Hover ? 1.f : 0.f;
            }
            if (Owner->GetRadialStage() != LastStage)
            {
                LastStage = Owner->GetRadialStage();
                Transition = 0;
                Hover = INDEX_NONE;
                Highlights.Init(0, Count());
            }
            auto *A = Owner->Assembly.Get();
            if (A && A->Preview)
            {
                A->Preview->Render();
                Portrait.SetResourceObject(A->Preview->CaptureMaterial);
            }
        }
    }
    virtual FReply OnMouseMove(const FGeometry &G, const FPointerEvent &E) override
    {
        Hover = Hit(G, G.AbsoluteToLocal(E.GetScreenSpacePosition()));
        if (Owner.IsValid())
            Owner->HoverRadial(Hover);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonDown(const FGeometry &G, const FPointerEvent &E) override
    {
        if (E.GetEffectingButton() == EKeys::LeftMouseButton)
        {
            int32 I = Hit(G, G.AbsoluteToLocal(E.GetScreenSpacePosition()));
            auto Keep = SharedThis(this);
            if (Owner.IsValid() && I != INDEX_NONE)
                Owner->ChooseRadial(I);
            return FReply::Handled();
        }
        if (E.GetEffectingButton() == EKeys::RightMouseButton && Owner.IsValid())
        {
            Owner->RequestBack();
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
    void Label(FSlateWindowElementList &O, const FGeometry &G, int32 L, FVector2D P, const FString &S, int32 Size,
               FLinearColor C) const
    {
        auto Font = FCoreStyle::GetDefaultFontStyle("Regular", Size);
        auto Ext = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Font);
        FSlateDrawElement::MakeText(O, L, G.ToPaintGeometry(Ext, FSlateLayoutTransform(P - Ext * .5f)), S, Font,
                                    ESlateDrawEffect::None, C);
    }
    virtual int32 OnPaint(const FPaintArgs &Args, const FGeometry &G, const FSlateRect &Clip,
                          FSlateWindowElementList &O, int32 L, const FWidgetStyle &Style, bool Enabled) const override
    {
        int32 B = SCompoundWidget::OnPaint(Args, G, Clip, O, L, Style, Enabled) + 1;
        if (!Owner.IsValid())
            return B;
        auto C = Center(G);
        float R =
            Radius(G) *
            FMath::Lerp(.97f, 1.f, (Owner->RadialReducedMotion() ? 1.f : FMath::Clamp(Transition / .16f, 0.f, 1.f)));
        float In = FMath::Clamp(Age / .22f, 0.f, 1.f);
        FSlateDrawElement::MakeBox(O, B, G.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"),
                                   ESlateDrawEffect::None, FLinearColor(.012, .022, .024, .65 * In));
        Arc(O, G, B + 1, C, 0, R * .455f, 0, 2 * PI, FLinearColor(.025, .047, .05, .94 * In));
        if (Portrait.GetResourceObject())
            FSlateDrawElement::MakeBox(
                O, B + 2, G.ToPaintGeometry(FVector2D(R * .85f), FSlateLayoutTransform(C - FVector2D(R * .425f))),
                &Portrait);
        for (int32 I = 0; I < Count(); ++I)
        {
            bool Valid = Owner->CanChooseRadial(I);
            bool Active = I == Hover;
            float A, Beta; Bounds(I,A,Beta); A+=.018f; Beta-=.018f;
            FLinearColor Fill = Active ? (Valid ? FLinearColor(.15, .38, .36, .96) : FLinearColor(.30, .12, .12, .95))
                                       : FLinearColor(.035, .067, .074, .90);
            float Highlight = Highlights.IsValidIndex(I) ? Highlights[I] : 0;
            Fill = FMath::Lerp(FLinearColor(.035, .067, .074, .90),
                               Valid ? FLinearColor(.15, .38, .36, .96) : FLinearColor(.30, .12, .12, .95), Highlight);
            Arc(O, G, B + 3, C, R * .49f, R * (1.f + .035f * Highlight), A, Beta, Fill);
            Arc(O, G, B + 4, C, R * 1.045f, R * 1.053f, A, Beta,
                Active ? FLinearColor(.88, .73, .43, In) : FLinearColor(.40, .47, .46, .55));
            float T = Owner->GetRadialAngle(I);
            auto P = C + FVector2D(FMath::Cos(T), FMath::Sin(T)) * R * .75f;
            if (auto *Icon = Owner->GetRadialIcon(I))
            {
                FSlateBrush Brush;
                Brush.SetResourceObject(Icon);
                float Size = R * .18f;
                FSlateDrawElement::MakeBox(
                    O, B + 5, G.ToPaintGeometry(FVector2D(Size), FSlateLayoutTransform(P - FVector2D(Size * .5f))),
                    &Brush, ESlateDrawEffect::None, FLinearColor(1, 1, 1, Valid ? 1 : .25));
            }
            Label(O, G, B + 5, P - FVector2D(0, 46), FString::FromInt(I + 1), FMath::RoundToInt(R * .067f),
                  FLinearColor(.86, .73, .46, Valid ? 1 : .35));
            Label(O, G, B + 5, P + FVector2D(0, 36), Owner->GetRadialLabel(I), FMath::RoundToInt(R * .069f),
                  FLinearColor(.94, .93, .86, Valid ? 1 : .38));
        }
        // Socket markers use the actual player's slot transforms, projected over the live model.
        if (Owner->GetRadialStage() == 1 && Owner->Assembly && Owner->Assembly->Preview)
        {
            auto *A = Owner->Assembly.Get();
            for (int32 I = 0; I < A->SessionDefinition->Mounts.Num(); ++I)
            {
                bool Visible = false;
                auto P = A->Preview->ProjectMount(A->SessionDefinition->Mounts[I].Id, FVector2D(R * .85f), Visible) +
                         C - FVector2D(R * .425f);
                if (Visible)
                {
                    Arc(O, G, B + 6, P, 3, Hover == I ? 9 : 6, 0, 2 * PI,
                        Hover == I ? FLinearColor(1, .79, .36) : FLinearColor(.42, .79, .74));
                    Label(O,G,B+7,P+FVector2D(0,-14),FString::FromInt(I+1),11,FLinearColor(.90,.85,.66));
                    if (Hover==I) {
                        float Angle=Owner->GetRadialAngle(I);
                        TArray<FVector2D> Points={P,C+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*R*.49f};
                        FSlateDrawElement::MakeLines(O,B+6,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,FLinearColor(.9,.73,.4,.8),true,1.5f);
                    }
                }
            }
        }
        float HeadY = C.Y - R - 62;
        Label(O, G, B + 7, FVector2D(C.X, HeadY),
              Owner->GetRadialStage() == 0 ? TEXT("01 / UZVUNU SEÇ") : TEXT("02 / BAĞLANTIYI SEÇ"), 24,
              FLinearColor(.93, .91, .82));
        Label(O, G, B + 7, FVector2D(C.X, C.Y + R + 44), Owner->GetRadialStatus(), 16, FLinearColor(.83, .85, .80));
        Label(O, G, B + 7, FVector2D(C.X, C.Y + R + 74),
              TEXT("1–5  Hızlı seçim    ·    Fare  Seç    ·    Sağ tık / Esc  Geri"), 13, FLinearColor(.56, .65, .64));
        return B + 8;
    }
};
