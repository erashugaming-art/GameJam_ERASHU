#include "PondBossHealthWidget.h"

#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
constexpr float TrailUpdateSeconds = 1.f / 30.f;
constexpr float TrailDelaySeconds = .35f;
constexpr float TrailSpeed = .6f;
constexpr float BarMaxWidth = 760.f;
constexpr float BarHeight = 20.f;
constexpr float BarBottomMargin = 46.f;
constexpr float BarBorder = 3.f;
}

UPondBossHealthWidget::UPondBossHealthWidget(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UPondBossHealthWidget::SetBossName(const FText& Name)
{
    BossName = Name;
    InvalidateLayoutAndVolatility();
}

void UPondBossHealthWidget::SetHealth(float Current, float Max)
{
    CurrentHealth = FMath::Max(0.f, Current);
    MaxHealth = FMath::Max(1.f, Max);
    Percent = FMath::Clamp(CurrentHealth / MaxHealth, 0.f, 1.f);
    if (Percent >= TrailPercent)
    {
        TrailPercent = Percent;
    }
    else
    {
        ForceVolatile(true);
        GetWorld()->GetTimerManager().SetTimer(TrailTimer, this, &ThisClass::UpdateTrail, TrailUpdateSeconds, true,
            TrailDelaySeconds);
    }
    InvalidateLayoutAndVolatility();
}

void UPondBossHealthWidget::UpdateTrail()
{
    TrailPercent = FMath::Max(Percent, TrailPercent - TrailSpeed * TrailUpdateSeconds);
    if (TrailPercent <= Percent)
    {
        GetWorld()->GetTimerManager().ClearTimer(TrailTimer);
        ForceVolatile(false);
        InvalidateLayoutAndVolatility();
    }
}

void UPondBossHealthWidget::NativeDestruct()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(TrailTimer);
    }
    Super::NativeDestruct();
}

int32 UPondBossHealthWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style,
    bool bEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
    const FVector2D Size = Geometry.GetLocalSize();
    const float Width = FMath::Min(BarMaxWidth, float(Size.X) * .6f);
    const FVector2D Origin((Size.X - Width) * .5, Size.Y - BarBottomMargin - BarHeight);
    const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

    auto Box = [&](int32 BoxLayer, const FVector2D& Position, const FVector2D& BoxSize, const FLinearColor& Color)
    {
        if (BoxSize.X > 0. && BoxSize.Y > 0.)
        {
            FSlateDrawElement::MakeBox(Elements, BoxLayer,
                Geometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Position)), White, ESlateDrawEffect::None, Color);
        }
    };

    Box(Layer + 1, Origin - FVector2D(BarBorder), FVector2D(Width, BarHeight) + FVector2D(BarBorder * 2.f),
        FLinearColor(.02f, .015f, .02f, .9f));
    Box(Layer + 2, Origin, FVector2D(Width, BarHeight), FLinearColor(.16f, .03f, .04f, .95f));
    Box(Layer + 3, Origin, FVector2D(Width * TrailPercent, BarHeight), FLinearColor(1.f, .86f, .55f, .95f));
    Box(Layer + 4, Origin, FVector2D(Width * Percent, BarHeight), FLinearColor(.86f, .06f, .07f, 1.f));
    Box(Layer + 5, Origin, FVector2D(Width * Percent, BarHeight * .35f), FLinearColor(1.f, .35f, .3f, .55f));

    const auto FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    FSlateFontInfo NameFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20);
    NameFont.OutlineSettings.OutlineSize = 2;
    NameFont.OutlineSettings.OutlineColor = FLinearColor(.04f, .035f, .04f);
    const FString Name = BossName.ToString();
    const FVector2D NameSize = FontMeasure->Measure(Name, NameFont);
    FSlateDrawElement::MakeText(Elements, Layer + 6,
        Geometry.ToPaintGeometry(NameSize, FSlateLayoutTransform(FVector2D(Origin.X, Origin.Y - NameSize.Y - 6.f))),
        Name, NameFont, ESlateDrawEffect::None, FLinearColor(1.f, .92f, .86f));

    FSlateFontInfo ValueFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 12);
    ValueFont.OutlineSettings.OutlineSize = 1;
    ValueFont.OutlineSettings.OutlineColor = FLinearColor(.04f, .035f, .04f);
    const FString Value = FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(CurrentHealth), FMath::RoundToInt(MaxHealth));
    const FVector2D ValueSize = FontMeasure->Measure(Value, ValueFont);
    FSlateDrawElement::MakeText(Elements, Layer + 6,
        Geometry.ToPaintGeometry(ValueSize, FSlateLayoutTransform(Origin + (FVector2D(Width, BarHeight) - ValueSize) * .5)),
        Value, ValueFont, ESlateDrawEffect::None, FLinearColor::White);
    return Layer + 6;
}
