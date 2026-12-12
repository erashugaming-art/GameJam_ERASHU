#include "PondSpawnWarningWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"

void UPondSpawnWarningWidget::AddWarning(const FPondSpawnWarning& Warning)
{
    if (Warnings.IsEmpty())
    {
        ForceVolatile(true);
    }
    Warnings.Add(Warning.Id, Warning);
}

void UPondSpawnWarningWidget::RemoveWarning(int32 Id)
{
    Warnings.Remove(Id);
    if (Warnings.IsEmpty())
    {
        ForceVolatile(false);
    }
}

int32 UPondSpawnWarningWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer,
    const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
    const APlayerController* PC = GetOwningPlayer();
    if (!PC || Warnings.IsEmpty() || UGameplayStatics::IsGamePaused(this))
    {
        return Layer;
    }

    const FVector2D Size = Geometry.GetLocalSize();
    const FVector2D Center = Size * .5;
    if (Size.GetMin() <= 64.)
    {
        return Layer;
    }
    FVector ViewLocation;
    FRotator ViewRotation;
    PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
    for (const auto& Pair : Warnings)
    {
        const FPondSpawnWarning& Warning = Pair.Value;
        FVector2D Position;
        const bool bProjected = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
            PC, Warning.Location, Position, true);
        if (!bProjected)
        {
            const FVector Relative = ViewRotation.UnrotateVector(Warning.Location - ViewLocation);
            const FVector2D Direction = FVector2D(Relative.Y, -Relative.Z).GetSafeNormal();
            Position = Center + (Direction.IsNearlyZero() ? FVector2D(0, 1) : Direction) * Size.GetMax();
        }
        const FVector2D Clamped(FMath::Clamp(Position.X, 32., Size.X - 32.),
            FMath::Clamp(Position.Y, 32., Size.Y - 32.));
        const FVector2D Outward = (Position - Center).GetSafeNormal();
        const FLinearColor Color = Warning.Tier == EPondEnemyTier::Three
            ? FLinearColor(1.f, .25f, .28f) : FLinearColor(1.f, .76f, .27f);
        TArray<FVector2D> Line;
        if (bProjected && Position.Equals(Clamped))
        {
            for (int32 Index = 0; Index <= 24; ++Index)
            {
                const double Angle = 2. * PI * Index / 24.;
                Line.Add(Clamped + FVector2D(FMath::Cos(Angle) * 22., FMath::Sin(Angle) * 13.));
            }
        }
        else
        {
            const FVector2D Side(-Outward.Y, Outward.X);
            Line = {Clamped - Outward * 10. + Side * 11., Clamped + Outward * 10.,
                Clamped - Outward * 10. - Side * 11.};
        }
        FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(),
            Line, ESlateDrawEffect::None, FLinearColor::Black, true, 7.f);
        FSlateDrawElement::MakeLines(Elements, Layer + 2, Geometry.ToPaintGeometry(),
            Line, ESlateDrawEffect::None, Color, true, 3.f);
    }
    return Layer + 2;
}
