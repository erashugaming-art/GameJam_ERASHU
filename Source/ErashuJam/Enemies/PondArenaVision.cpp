#include "PondArenaVision.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnemyEncounter.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "../Limbs/LimbManagerComponent.h"
#include "PondArenaVisionWidget.h"

namespace
{
USpringArmComponent* FindCameraArm(const APlayerController& Controller)
{
    const AActor* ViewTarget = Controller.GetViewTarget();
    if (!ViewTarget)
    {
        return nullptr;
    }

    const TInlineComponentArray<UCameraComponent*> Cameras(ViewTarget);
    const TInlineComponentArray<USpringArmComponent*> Arms(ViewTarget);
    for (const UCameraComponent* Camera : Cameras)
    {
        if (Camera->IsActive())
        {
            for (const USceneComponent* Parent = Camera->GetAttachParent(); Parent; Parent = Parent->GetAttachParent())
            {
                for (USpringArmComponent* Arm : Arms)
                {
                    if (Parent == Arm)
                    {
                        return Arm;
                    }
                }
            }
        }
    }
    return nullptr;
}
}

void UPondArenaVision::Start(AEnemyEncounter& InEncounter, APlayerController& Controller, ACharacter& InPlayer,
    ULimbManagerComponent* InLimbs, const FPondArenaVisionSettings& InSettings)
{
    Stop();
    if (!InSettings.bEnabled || !Controller.IsLocalController())
    {
        return;
    }

    Settings = InSettings;
    Encounter = &InEncounter;
    PlayerController = &Controller;
    Limbs = InLimbs;
    Widget = CreateWidget<UPondArenaVisionWidget>(&Controller);
    if (Widget)
    {
        Widget->InitializeVision(InPlayer, Settings.FogFadeWidth, Settings.FogOpacity);
        Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
        Widget->ForceVolatile(true);
        if (!Widget->AddToPlayerScreen(10))
        {
            Widget = nullptr;
        }
    }
    InEncounter.OnEnemyWindup.AddUniqueDynamic(this, &ThisClass::HandleEnemyWindup);
    if (InLimbs)
    {
        InLimbs->OnStatsChanged.AddUniqueDynamic(this, &ThisClass::HandleStatsChanged);
    }
    UpdateVision();
}

void UPondArenaVision::Stop()
{
    GetWorld()->GetTimerManager().ClearTimer(ZoomTimer);
    if (ULimbManagerComponent* Manager = Limbs.Get())
    {
        Manager->OnStatsChanged.RemoveDynamic(this, &ThisClass::HandleStatsChanged);
    }
    if (AEnemyEncounter* Director = Encounter.Get())
    {
        Director->OnEnemyWindup.RemoveDynamic(this, &ThisClass::HandleEnemyWindup);
    }
    if (USpringArmComponent* Arm = CameraArm.Get())
    {
        const float FormScale = Limbs.IsValid() ? static_cast<float>(Limbs->GetFormCameraScale()) : 1.f;
        Arm->TargetArmLength = BaseArmLength * FormScale / BaseFormCameraScale;
    }
    if (Widget)
    {
        Widget->RemoveFromParent();
        Widget = nullptr;
    }
    CameraArm.Reset();
    PlayerController.Reset();
    Limbs.Reset();
    Encounter.Reset();
}

void UPondArenaVision::HandleStatsChanged(FLimbStats)
{
    UpdateVision();
}

float UPondArenaVision::GetFogStartRadius() const
{
    const AEnemyEncounter* Director = Encounter.Get();
    return Director ? Director->GetPlayerAttackRange() + FMath::Max(0.f, Settings.FogPadding) : 0.f;
}

void UPondArenaVision::UpdateVision()
{
    if (Widget)
    {
        Widget->SetFogStartRadius(GetFogStartRadius());
    }

    const APlayerController* Controller = PlayerController.Get();
    USpringArmComponent* Arm = Controller ? FindCameraArm(*Controller) : nullptr;
    if (Arm != CameraArm.Get())
    {
        GetWorld()->GetTimerManager().ClearTimer(ZoomTimer);
        if (USpringArmComponent* Previous = CameraArm.Get())
        {
            Previous->TargetArmLength = BaseArmLength;
        }
        CameraArm = Arm;
        BaseArmLength = Arm ? Arm->TargetArmLength : 0.f;
        BaseFormCameraScale = Limbs.IsValid() ? static_cast<float>(Limbs->GetFormCameraScale()) : 1.f;
        TargetArmLength = BaseArmLength;
    }
    if (!Arm)
    {
        return;
    }

    const int32 Heads = Limbs.IsValid() ? (Limbs->IsEncounterLifeFormsActive()
        ? Limbs->CountOwnedType(ELimbType::Head) : Limbs->CountMountedType(ELimbType::Head)) : 0;
    const float Progress = FMath::Min(1.f, Heads * (1.f / FMath::Max(1, Settings.HeadsForMaxZoom)));
    const float FormScale = Limbs.IsValid() ? static_cast<float>(Limbs->GetFormCameraScale()) : 1.f;
    const float NewLength = BaseArmLength * FormScale / BaseFormCameraScale
        * (1.f + FMath::Max(0.f, Settings.MaxHeadZoomPercent) * .01f * Progress);
    if (FMath::IsNearlyEqual(TargetArmLength, NewLength))
    {
        return;
    }
    TargetArmLength = NewLength;
    if (Settings.ZoomSeconds <= 0.f)
    {
        Arm->TargetArmLength = TargetArmLength;
        return;
    }

    FromArmLength = Arm->TargetArmLength;
    ZoomStartedAt = GetWorld()->GetTimeSeconds();
    GetWorld()->GetTimerManager().SetTimer(ZoomTimer, this, &ThisClass::UpdateCamera, 1.f / 60.f, true);
}

void UPondArenaVision::UpdateCamera()
{
    USpringArmComponent* Arm = CameraArm.Get();
    if (!Arm)
    {
        GetWorld()->GetTimerManager().ClearTimer(ZoomTimer);
        return;
    }

    const float Progress = FMath::Clamp((GetWorld()->GetTimeSeconds() - ZoomStartedAt) / Settings.ZoomSeconds, 0., 1.);
    Arm->TargetArmLength = FMath::SmoothStep(0.f, 1.f, Progress) * (TargetArmLength - FromArmLength) + FromArmLength;
    if (Progress >= 1.f)
    {
        GetWorld()->GetTimerManager().ClearTimer(ZoomTimer);
    }
}

bool UPondArenaVision::CanDrawWarnings() const
{
    return IsValid(Widget) && Widget->IsInViewport();
}

void UPondArenaVision::HandleEnemyWindup(ACharacter* Enemy, float Seconds)
{
    if (IsValid(Enemy) && Encounter.IsValid())
    {
        const FVector Feet = Enemy->GetActorLocation() - FVector::UpVector *
            Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        ShowCircle(Feet, Encounter->MeleeRange, Seconds);
    }
}

void UPondArenaVision::ShowCircle(const FVector& Center, float Radius, float Seconds)
{
    if (Widget && Radius > 0.f && Seconds > 0.f)
    {
        Widget->AddWarning(Center, Center, Radius, Seconds);
    }
}

void UPondArenaVision::ShowLine(const FVector& Start, const FVector& End, float Seconds)
{
    if (Widget && Seconds > 0.f && !Start.Equals(End))
    {
        Widget->AddWarning(Start, End, 0.f, Seconds);
    }
}
