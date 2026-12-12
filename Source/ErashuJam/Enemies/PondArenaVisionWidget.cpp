#include "PondArenaVisionWidget.h"

#include "Components/CapsuleComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "SceneView.h"
#include "Styling/CoreStyle.h"

namespace
{
void DrawArenaFog(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
    const FSceneViewProjectionData& Projection, const FVector& GroundCenter, float StartRadius, float FadeWidth, float Opacity)
{
    constexpr int32 Columns = 48;
    constexpr int32 Rows = 32;
    const FVector2D Size = Geometry.GetLocalSize();
    const FIntRect View = Projection.GetViewRect();
    const FIntRect Constrained = Projection.GetConstrainedViewRect();
    const FMatrix InverseProjection = Projection.ComputeViewProjectionMatrix().InverseFast();
    const FSlateResourceHandle Brush = FSlateApplication::Get().GetRenderer()->GetResourceHandle(
        *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")));

    TArray<FSlateVertex> Vertices;
    Vertices.Reserve((Columns + 1) * (Rows + 1));
    for (int32 Row = 0; Row <= Rows; ++Row)
    {
        for (int32 Column = 0; Column <= Columns; ++Column)
        {
            const FVector2D UV(Column * (1. / Columns), Row * (1. / Rows));
            const FVector2D Pixel(View.Min.X + UV.X * View.Width(), View.Min.Y + UV.Y * View.Height());
            FVector Origin, Direction;
            FSceneView::DeprojectScreenToWorld(Pixel, Constrained, InverseProjection, Origin, Direction);
            const double Intersection = Direction.Z < -UE_SMALL_NUMBER ? (GroundCenter.Z - Origin.Z) / Direction.Z : -1.;
            const double Distance = Intersection >= 0.
                ? FVector::Dist2D(Origin + Direction * Intersection, GroundCenter) : StartRadius + FadeWidth;

            const float Fade = FMath::SmoothStep(double(StartRadius), double(StartRadius + FadeWidth), Distance);
            const FColor Color(8, 18, 22, FMath::RoundToInt(255.f * Opacity * Fade));
            Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geometry.GetAccumulatedRenderTransform(),
                FVector2f(UV * Size), FVector2f(.5f, .5f), Color));
        }
    }

    static const TArray<SlateIndex> Indices = [=]
    {
        TArray<SlateIndex> Result;
        Result.Reserve(Columns * Rows * 6);
        for (int32 Row = 0; Row < Rows; ++Row)
        {
            for (int32 Column = 0; Column < Columns; ++Column)
            {
                const SlateIndex Top = Row * (Columns + 1) + Column;
                const SlateIndex Bottom = Top + Columns + 1;
                Result.Add(Top);
                Result.Add(Top + 1);
                Result.Add(Bottom);
                Result.Add(Top + 1);
                Result.Add(Bottom + 1);
                Result.Add(Bottom);
            }
        }
        return Result;
    }();
    FSlateDrawElement::MakeCustomVerts(Elements, Layer, Brush, Vertices, Indices, nullptr, 0, 0);
}
}

void UPondArenaVisionWidget::InitializeVision(ACharacter& InPlayer, float InFadeWidth, float InOpacity)
{
    Player = &InPlayer;
    FadeWidth = FMath::Max(1.f, InFadeWidth);
    Opacity = FMath::Clamp(InOpacity, 0.f, 1.f);
}

void UPondArenaVisionWidget::AddWarning(const FVector& Start, const FVector& End, float Radius, float Seconds)
{
    const double Now = GetWorld()->GetTimeSeconds();
    Warnings.RemoveAll([Now](const FGroundWarning& Warning) { return Warning.ExpiresAt <= Now; });
    Warnings.Add({Start, End, Radius, Now + Seconds});
}

int32 UPondArenaVisionWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer,
    const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
    const ACharacter* Character = Player.Get();
    const APlayerController* PC = GetOwningPlayer();
    const ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
    FViewport* Viewport = Local && Local->ViewportClient ? Local->ViewportClient->Viewport : nullptr;
    FSceneViewProjectionData Projection;
    if (!Character || !Viewport || !Local->GetProjectionData(Viewport, Projection) || !Projection.IsValidViewRectangle())
    {
        return Layer;
    }

    FVector ViewOrigin;
    FRotator ViewRotation;
    PC->GetPlayerViewPoint(ViewOrigin, ViewRotation);
    if (FogStartRadius > 0.f && Opacity > 0.f && ViewRotation.Vector().Z < -.5)
    {
        const FVector Ground = Character->GetActorLocation() - FVector::UpVector *
            Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        DrawArenaFog(Geometry, Elements, Layer + 1, Projection, Ground, FogStartRadius, FadeWidth, Opacity);
    }

    const FMatrix ViewProjection = Projection.ComputeViewProjectionMatrix();
    const FIntRect View = Projection.GetViewRect();
    const FVector2D Size = Geometry.GetLocalSize();
    const auto Project = [&](const FVector& World, TArray<FVector2D>& Points)
    {
        FVector2D Pixel;
        if (FSceneView::ProjectWorldToScreen(World, Projection.GetConstrainedViewRect(), ViewProjection, Pixel))
        {
            Points.Emplace((Pixel.X - View.Min.X) * Size.X / View.Width(),
                (Pixel.Y - View.Min.Y) * Size.Y / View.Height());
        }
    };

    const double Now = GetWorld()->GetTimeSeconds();
    for (const FGroundWarning& Warning : Warnings)
    {
        if (Warning.ExpiresAt <= Now)
        {
            continue;
        }
        TArray<FVector2D> Points;
        if (Warning.Radius > 0.f)
        {
            constexpr int32 Segments = 40;
            Points.Reserve(Segments + 1);
            for (int32 Index = 0; Index <= Segments; ++Index)
            {
                const double Angle = 2. * PI * Index / Segments;
                Project(Warning.Start + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * Warning.Radius, Points);
            }
        }
        else
        {
            Project(Warning.Start, Points);
            Project(Warning.End, Points);
        }
        if (Points.Num() >= 2)
        {
            FSlateDrawElement::MakeLines(Elements, Layer + 2, Geometry.ToPaintGeometry(),
                Points, ESlateDrawEffect::None, FLinearColor(.14f, .01f, .01f), true, 7.f);
            FSlateDrawElement::MakeLines(Elements, Layer + 3, Geometry.ToPaintGeometry(),
                Points, ESlateDrawEffect::None, FLinearColor(1.f, .33f, .13f), true, 3.f);
        }
    }
    return Layer + 3;
}
