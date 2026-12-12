#if WITH_DEV_AUTOMATION_TESTS

#include "EnemyAutomationArena.h"
#include "EnemyEncounter.h"
#include "EnemyDefeatWidget.h"
#include "EnemyHealthLink.h"
#include "../Limbs/LimbManagerComponent.h"
#include "../Limbs/LimbSlotComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "NiagaraSystem.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyEncounterTest, "ErashuJam.Enemies.EncounterFlow",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEnemyEncounterTest::RunTest(const FString& Parameters)
{
    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game)
        {
            World = Context.World();
            break;
        }
    }
    if (!TestNotNull(TEXT("Game world"), World))
    {
        return false;
    }
    if (Parameters.IsEmpty())
    {
        StartEnemyAutomationArena(*World);
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.75f));
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]
        {
            RunTest(TEXT("ArenaStarted"));
            return true;
        }));
        return true;
    }
    TActorIterator<AEnemyEncounter> Encounters(World);
    if (!TestTrue(TEXT("The arena activates its enemy encounter"), bool(Encounters)))
    {
        return false;
    }
    AEnemyEncounter* Encounter = *Encounters;
    TestEqual(TEXT("Enemy death uses the Hit effect"), GetNameSafe(Encounter->EnemyDeathEffect.Get()),
        FString(TEXT("NS_Jelly_Hit")));
    TestEqual(TEXT("Level up uses the Upgrade effect"), GetNameSafe(Encounter->PlayerLevelUpEffect.Get()),
        FString(TEXT("NS_Jelly_Upgrade")));
    Encounter->bPrototypeAutoAttack = false;
    TestEqual(TEXT("The starting form hits one target per attack"), Encounter->GetAutoAttackTargetLimit(), 1);
    APlayerController* PC = World->GetFirstPlayerController();
    ACharacter* Pawn = PC ? PC->GetCharacter() : nullptr;
    if (!TestNotNull(TEXT("Possessed test character"), Pawn))
    {
        return false;
    }
    ULimbManagerComponent* Limbs = Pawn->FindComponentByClass<ULimbManagerComponent>();
    if (!TestNotNull(TEXT("XP can access limb upgrades"), Limbs))
    {
        return false;
    }
    Limbs->CancelPlacement();

    ACharacter* Enemy = nullptr;
    for (TActorIterator<ACharacter> Actor(World); Actor; ++Actor)
    {
        if (!Actor->IsPlayerControlled())
        {
            const UEnemyHealthLink* Health = Actor->FindComponentByClass<UEnemyHealthLink>();
            if (Health && !Health->IsDead())
            {
                Enemy = *Actor;
                break;
            }
        }
    }
    if (!TestNotNull(TEXT("Encounter has a living, registered enemy"), Enemy))
    {
        return false;
    }
    TestNotNull(TEXT("The enemy has an AI controller"), Enemy->GetController());
    TestTrue(TEXT("Living enemy limit is respected"), Encounter->GetAliveEnemyCount() <= Encounter->MaxAlive);
    const int32 CountBefore = Encounter->GetAliveEnemyCount();
    const int32 LevelBefore = Encounter->GetEncounterLevel();
    const int32 ExperienceBefore = Encounter->GetExperience();
    Encounter->ExperiencePerKill = Encounter->StartingExperienceRequired
        + (LevelBefore - 1) * Encounter->ExperienceGrowth - ExperienceBefore;

    UGameplayStatics::ApplyDamage(Enemy, 100000.f, PC, Pawn, nullptr);
    TestTrue(TEXT("Existing health component reports death"), Enemy->FindComponentByClass<UEnemyHealthLink>()->IsDead());
    TestFalse(TEXT("Defeated enemy no longer blocks movement"), Enemy->GetActorEnableCollision());
    TestEqual(TEXT("Defeated enemy frees one encounter slot"), Encounter->GetAliveEnemyCount(), CountBefore - 1);
    TestEqual(TEXT("A player kill reaching the XP threshold grants one level"),
        Encounter->GetEncounterLevel(), LevelBefore + 1);
    const int32 LevelAfter = Encounter->GetEncounterLevel();
    const int32 ExperienceAfter = Encounter->GetExperience();
    UGameplayStatics::ApplyDamage(Enemy, 100000.f, PC, Pawn, nullptr);
    TestEqual(TEXT("A dead enemy cannot award XP twice"), Encounter->GetExperience(), ExperienceAfter);
    TestEqual(TEXT("A dead enemy cannot grant a duplicate level"), Encounter->GetEncounterLevel(), LevelAfter);
    const TSharedRef<EMouseCaptureMode> CaptureBeforeDefeat = MakeShared<EMouseCaptureMode>(EMouseCaptureMode::NoCapture);
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, LimbManager = TWeakObjectPtr<ULimbManagerComponent>(Limbs),
        LocalPawn = TWeakObjectPtr<ACharacter>(Pawn), ActiveEncounter = TWeakObjectPtr<AEnemyEncounter>(Encounter), CaptureBeforeDefeat]
    {
        if (ULimbManagerComponent* Manager = LimbManager.Get())
        {
            TestEqual(TEXT("The earned level opens the three-card limb screen"), Manager->GetCurrentOptions().Num(), 3);
            Manager->CancelPlacement();
        }
        ACharacter* Defeated = LocalPawn.Get();
        AEnemyEncounter* Director = ActiveEncounter.Get();
        if (TestNotNull(TEXT("The player remains available for the defeat test"), Defeated)
            && TestNotNull(TEXT("The encounter remains available for the defeat test"), Director))
        {
            if (UGameViewportClient* Viewport = Defeated->GetWorld()->GetGameViewport())
            {
                *CaptureBeforeDefeat = Viewport->GetMouseCaptureMode();
            }
            if (ULimbManagerComponent* Manager = LimbManager.Get())
            {
                FLimbData TestArm;
                TestArm.Id = TEXT("TestMultiTargetArm");
                TestArm.StaticMesh = Manager->PrototypeTorsoMesh;
                TestArm.Modifiers.Damage = 100000.f;
                const TArray<ULimbSlotComponent*> Slots = Manager->GetAvailableSlots(TestArm);
                if (TestEqual(TEXT("The starting body has five free slots"), Slots.Num(), 5))
                {
                    for (const ULimbSlotComponent* Slot : Slots)
                    {
                        Manager->AttachLimb(TestArm, Slot->GetRuntimeId());
                    }
                    TestEqual(TEXT("Form two increases the target limit to two"), Director->GetAutoAttackTargetLimit(), 2);
                    TestTrue(TEXT("Equip high-damage test arm in the new form"),
                        Manager->AttachLimb(TestArm, Slots[0]->GetRuntimeId()));

                    for (int32 Index = 0; Index < 3; ++Index)
                    {
                        FActorSpawnParameters Params;
                        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                        const FVector Offset(90 + Index * 40, 0, 95);
                        ACharacter* TestEnemy = Defeated->GetWorld()->SpawnActor<ACharacter>(
                            Director->LoadedEnemyClass, Defeated->GetActorLocation() + Offset, FRotator::ZeroRotator, Params);
                        if (TestTrue(TEXT("Register a nearby attack target"), Director->RegisterEnemy(TestEnemy)))
                        {
                            TestEnemy->SetActorEnableCollision(false);
                        }
                    }
                    const int32 BeforeAttack = Director->GetAliveEnemyCount();
                    Director->AutoAttack(*Defeated, Defeated->GetWorld()->GetTimeSeconds());
                    TestEqual(TEXT("One attack defeats exactly two different enemies at form two"),
                        BeforeAttack - Director->GetAliveEnemyCount(), 2);
                }
            }
            UGameplayStatics::ApplyDamage(Defeated, 100000.f, nullptr, Director, nullptr);
            TestTrue(TEXT("Zero health defeats the player"), Director->IsPlayerDefeated());
            TestTrue(TEXT("The defeat screen opens"), Director->IsDefeatScreenVisible());
            TestEqual(TEXT("Defeat disables character movement"), Defeated->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
            TestFalse(TEXT("Defeat disables character collision"), Defeated->GetActorEnableCollision());
            TestTrue(TEXT("The defeat screen pauses the arena"), UGameplayStatics::IsGamePaused(Defeated));
            TArray<UUserWidget*> DefeatScreens;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Defeated, DefeatScreens, UEnemyDefeatWidget::StaticClass());
            if (TestEqual(TEXT("Exactly one defeat screen is present"), DefeatScreens.Num(), 1))
            {
                UUserWidget* Screen = DefeatScreens[0];
                UFunction* Restart = Screen->FindFunction(TEXT("RestartLevel"));
                if (TestNotNull(TEXT("The defeat screen has a restart action"), Restart))
                {
                    Screen->ProcessEvent(Restart, nullptr);
                }
            }
        }
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, PreviousWorld = TWeakObjectPtr<UWorld>(World), CaptureBeforeDefeat]
    {
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (Context.WorldType != EWorldType::Game || !Context.World())
            {
                continue;
            }
            UWorld* Restarted = Context.World();
            TestTrue(TEXT("Restart loads a fresh game world"), Restarted != PreviousWorld.Get());
            TestFalse(TEXT("The restarted arena runs unpaused"), UGameplayStatics::IsGamePaused(Restarted));
            TActorIterator<AEnemyEncounter> Encounters(Restarted);
            if (TestTrue(TEXT("The encounter returns after restart"), bool(Encounters)))
            {
                TestFalse(TEXT("Restart clears the defeat state"), Encounters->IsPlayerDefeated());
            }
            UGameViewportClient* Viewport = Restarted->GetGameViewport();
            APlayerController* Controller = Restarted->GetFirstPlayerController();
            if (TestNotNull(TEXT("Restart keeps the viewport"), Viewport)
                && TestNotNull(TEXT("Restart creates a local player controller"), Controller))
            {
                TestFalse(TEXT("The defeat menu no longer blocks input at the viewport"), Viewport->IgnoreInput());
                TestEqual(TEXT("Restart restores the previous mouse capture"), Viewport->GetMouseCaptureMode(), *CaptureBeforeDefeat);
                bool bReceivedClick = false;
                UInputComponent* Probe = NewObject<UInputComponent>(Controller);
                FInputKeyBinding& Click = Probe->KeyBindings.Emplace_GetRef(FInputChord(EKeys::LeftMouseButton), IE_Pressed);
                Click.KeyDelegate.GetDelegateForManualSet().BindLambda([&bReceivedClick] { bReceivedClick = true; });
                Controller->PushInputComponent(Probe);
                const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(
                    Controller->GetPlatformUserId());
                Viewport->InputKey(FInputKeyEventArgs::CreateSimulated(
                    EKeys::LeftMouseButton, IE_Pressed, 1.f, -1, Device, false, Viewport->Viewport));
                Controller->PlayerTick(1.f / 60.f);
                Controller->PopInputComponent(Probe);
                Viewport->InputKey(FInputKeyEventArgs::CreateSimulated(
                    EKeys::LeftMouseButton, IE_Released, 0.f, -1, Device, false, Viewport->Viewport));
                TestTrue(TEXT("Left mouse click reaches gameplay input after restart"), bReceivedClick);
            }
            return true;
        }
        AddError(TEXT("No game world after restart"));
        return true;
    }));
    return true;
}

#endif
