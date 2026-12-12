#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PondArenaVisionWidget.generated.h"

class ACharacter;

UCLASS()
class UPondArenaVisionWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void InitializeVision(ACharacter& InPlayer, float InFadeWidth, float InOpacity);
    void SetFogStartRadius(float Radius) { FogStartRadius = Radius; }
    void AddWarning(const FVector& Start, const FVector& End, float Radius, float Seconds);

protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    friend class FPondArenaVisionTest;

    struct FGroundWarning
    {
        FVector Start;
        FVector End;
        float Radius = 0.f;
        double ExpiresAt = 0.;
    };

    TWeakObjectPtr<ACharacter> Player;
    TArray<FGroundWarning> Warnings;
    float FogStartRadius = 0.f;
    float FadeWidth = 1.f;
    float Opacity = 0.f;
};
