#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TimerManager.h"
#include "PondBossHealthWidget.generated.h"

// Boss health bar drawn at the bottom centre of the screen.
UCLASS()
class UPondBossHealthWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    explicit UPondBossHealthWidget(const FObjectInitializer& Initializer);
    void SetBossName(const FText& Name);
    void SetHealth(float Current, float Max);

protected:
    virtual void NativeDestruct() override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    FText BossName;
    float Percent = 1.f;
    // Trails behind the fill to show the chunk just lost.
    float TrailPercent = 1.f;
    float CurrentHealth = 0.f;
    float MaxHealth = 0.f;
    FTimerHandle TrailTimer;

    void UpdateTrail();
};
