#include "CursorFollowSubsystem.h"

#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Limbs/LimbManagerComponent.h"
#include "TimerManager.h"

void UCursorFollowSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);

    constexpr float CursorUpdateInterval = 1.f / 30.f;
    FTimerManagerTimerParameters Parameters;
    Parameters.bLoop = true;
    Parameters.bMaxOncePerFrame = true;
    World.GetTimerManager().SetTimer(CursorTimer, this, &ThisClass::UpdateCursorTarget, CursorUpdateInterval, Parameters);
}

void UCursorFollowSubsystem::OnWorldEndPlay(UWorld& World)
{
    World.GetTimerManager().ClearTimer(CursorTimer);
    ObserveCharacter(nullptr);
    Super::OnWorldEndPlay(World);
}

void UCursorFollowSubsystem::ObserveCharacter(ACharacter* Character)
{
    if (ObservedCharacter.Get() == Character)
    {
        return;
    }

    if (ACharacter* Previous = ObservedCharacter.Get())
    {
        Previous->OnCharacterMovementUpdated.RemoveDynamic(this, &ThisClass::ApplyMovementInput);
    }
    ObservedCharacter = Character;
    if (Character)
    {
        Character->OnCharacterMovementUpdated.AddUniqueDynamic(this, &ThisClass::ApplyMovementInput);
    }
}

void UCursorFollowSubsystem::UpdateCursorTarget()
{
    CursorTarget.Reset();
    ObservedController.Reset();

    APlayerController* Controller = GetWorldRef().GetFirstPlayerController();
    static const FName TopDownController(TEXT("BP_BeyzaTopDownController_C"));
    if (!Controller || !Controller->IsLocalController() || Controller->GetClass()->GetFName() != TopDownController)
    {
        ObserveCharacter(nullptr);
        return;
    }

    // Only Enhanced Input can remove the Blueprint action's event bindings.
    if (Controller->InputComponent != ConfiguredInput.Get())
    {
        auto* Input = Cast<UEnhancedInputComponent>(Controller->InputComponent);
        if (Input)
        {
            static const FName ClickAction(TEXT("IA_SetDestination_Click"));
            const auto& Bindings = Input->GetActionEventBindings();
            for (int32 Index = Bindings.Num() - 1; Index >= 0; --Index)
            {
                const UInputAction* Action = Bindings[Index]->GetAction();
                if (Action && Action->GetFName() == ClickAction)
                {
                    Input->RemoveBindingByHandle(Bindings[Index]->GetHandle());
                }
            }
        }
        ConfiguredInput = Controller->InputComponent;
    }

    ObservedController = Controller;
    ACharacter* Character = Controller->GetCharacter();
    ObserveCharacter(Character);
    if (!Character || Controller->IsMoveInputIgnored() || !Controller->bShowMouseCursor)
    {
        return;
    }

    FVector Origin, Direction;
    if (!Controller->DeprojectMousePositionToWorld(Origin, Direction) || FMath::IsNearlyZero(Direction.Z))
    {
        return;
    }

    const double GroundHeight = Character->GetCharacterMovement()->GetActorFeetLocation().Z;
    const double Distance = (GroundHeight - Origin.Z) / Direction.Z;
    if (Distance > 0.0)
    {
        CursorTarget = Origin + Direction * Distance;
    }
}

void UCursorFollowSubsystem::ApplyMovementInput(float, FVector, FVector)
{
    ACharacter* Character = ObservedCharacter.Get();
    if (!Character || !CursorTarget.IsSet())
    {
        return;
    }

    const APlayerController* Controller = ObservedController.Get();
    if (!Controller || Controller->GetPawn() != Character || Controller->IsMoveInputIgnored() || !Controller->bShowMouseCursor)
    {
        return;
    }

    if (const ULimbManagerComponent* Limbs = Character->FindComponentByClass<ULimbManagerComponent>();
        Limbs && Limbs->IsEncounterLifeFormsActive())
    {
        return;
    }

    if (Controller->IsInputKeyDown(EKeys::W) || Controller->IsInputKeyDown(EKeys::A)
        || Controller->IsInputKeyDown(EKeys::S) || Controller->IsInputKeyDown(EKeys::D))
    {
        return;
    }

    // Character Movement consumes input on each update, so reuse the last sampled target.
    const FVector Offset = CursorTarget.GetValue() - Character->GetActorLocation();
    constexpr double StopRadius = 35.0;
    constexpr double SlowdownRange = 100.0;
    const double Scale = FMath::Clamp((Offset.Size2D() - StopRadius) / SlowdownRange, 0.0, 1.0);
    if (Scale > 0.0)
    {
        Character->AddMovementInput(Offset.GetSafeNormal2D(), Scale);
    }
}
