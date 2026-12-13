#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TimerManager.h"
#include "UObject/ObjectKey.h"
#include "PondCombatFeedbackWidget.generated.h"

class USoundBase;

UCLASS()
class UPondCombatFeedbackWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    explicit UPondCombatFeedbackWidget(const FObjectInitializer& Initializer);
    void ShowDamage(const AActor& Target, float Damage, bool bPlayerHit);

protected:
    virtual void NativeDestruct() override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    struct FDamageNumber
    {
        FObjectKey Target;
        FVector Location;
        float Damage;
        double StartedAt;
        bool bPlayerHit;
    };

    TArray<FDamageNumber> Numbers;
    FTimerHandle ClearTimer;
    UPROPERTY() TObjectPtr<USoundBase> SpitSound;
    double RecentPlayerHit = -1.;
    double NextPlayerSoundAt = 0.;
    double NextEnemySoundAt = 0.;

    void ClearFeedback();
    void PlayHitSound(bool bPlayerHit, double Now);
};
