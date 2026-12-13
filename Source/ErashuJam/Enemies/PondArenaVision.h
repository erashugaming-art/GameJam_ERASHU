#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "../Limbs/LimbTypes.h"
#include "TimerManager.h"
#include "PondArenaVision.generated.h"

class ACharacter;
class AEnemyEncounter;
class APlayerController;
class ULimbManagerComponent;
class UPondArenaVisionWidget;
class USpringArmComponent;

USTRUCT(BlueprintType)
struct FPondArenaVisionSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vision") bool bEnabled = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vision", meta=(ClampMin="0")) float FogPadding = 16.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vision", meta=(ClampMin="1")) float FogFadeWidth = 200.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vision", meta=(ClampMin="0", ClampMax="1")) float FogOpacity = .94f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0")) float MaxHeadZoomPercent = 40.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera", meta=(ClampMin="1")) int32 HeadsForMaxZoom = 10;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0")) float ZoomSeconds = .35f;
};

UCLASS()
class UPondArenaVision : public UActorComponent
{
    GENERATED_BODY()

public:
    void Start(AEnemyEncounter& InEncounter, APlayerController& Controller, ACharacter& InPlayer,
        ULimbManagerComponent* InLimbs, const FPondArenaVisionSettings& InSettings);
    void Stop();

    bool CanDrawWarnings() const;
    float GetFogStartRadius() const;
    void ShowCircle(const FVector& Center, float Radius, float Seconds);
    void ShowLine(const FVector& Start, const FVector& End, float Seconds);

private:
    friend class FPondArenaVisionTest;

    UPROPERTY() TObjectPtr<UPondArenaVisionWidget> Widget;
    TWeakObjectPtr<AEnemyEncounter> Encounter;
    TWeakObjectPtr<APlayerController> PlayerController;
    TWeakObjectPtr<ULimbManagerComponent> Limbs;
    TWeakObjectPtr<USpringArmComponent> CameraArm;
    FPondArenaVisionSettings Settings;
    FTimerHandle ZoomTimer;
    float BaseArmLength = 0.f;
    float BaseFormCameraScale = 1.f;
    float FromArmLength = 0.f;
    float TargetArmLength = 0.f;
    double ZoomStartedAt = 0.;

    void UpdateVision();
    void UpdateCamera();
    UFUNCTION() void HandleStatsChanged(FLimbStats Modifiers);
    UFUNCTION() void HandleEnemyWindup(ACharacter* Enemy, float Seconds);
};
