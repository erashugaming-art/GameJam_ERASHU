#if WITH_DEV_AUTOMATION_TESTS

#include "EnemyAutomationArena.h"
#include "EnemyEncounter.h"
#include "PondArenaVisionWidget.h"
#include "PondSpawnDirector.h"
#include "Engine/Engine.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/FileManager.h"
#include "../Limbs/LimbManagerComponent.h"
#include "../Limbs/LimbSlotComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

namespace
{
void CapturePondVision(const TCHAR* Name)
{
    if (FParse::Param(FCommandLine::Get(), TEXT("CapturePondVision")))
    {
        const FString Folder = FPaths::ProjectSavedDir() / TEXT("Screenshots/PondVision");
        IFileManager::Get().MakeDirectory(*Folder, true);
        FScreenshotRequest::RequestScreenshot(Folder / Name, true, false);
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPondArenaVisionTest, "ErashuJam.Enemies.PondArenaVision",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FPondArenaVisionTest::RunTest(const FString&)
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
    if (!TestNotNull(TEXT("Standalone arena world"), World))
    {
        return false;
    }

    StartEnemyAutomationArena(*World);
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, WorldRef = TWeakObjectPtr<UWorld>(World)]
    {
        UWorld* Arena = WorldRef.Get();
        if (!Arena)
        {
            AddError(TEXT("The arena closed before vision could be checked"));
            return true;
        }
        TActorIterator<AEnemyEncounter> It(Arena);
        AEnemyEncounter* Encounter = It ? *It : nullptr;
        if (!TestNotNull(TEXT("The existing encounter starts vision"), Encounter))
        {
            return true;
        }

        Encounter->EnemyDamage = 0.f;
        Encounter->bPrototypeAutoAttack = false;
        UPondArenaVision* Vision = Encounter->ArenaVision;
        ULimbManagerComponent* Limbs = Encounter->PlayerLimbs.Get();
        ACharacter* Player = Encounter->Player.Get();
        USpringArmComponent* Arm = Vision->CameraArm.Get();
        if (!TestNotNull(TEXT("Camera arm was found on the active camera"), Arm)
            || !TestNotNull(TEXT("Local vision draws its overlay"), Vision->Widget.Get())
            || !TestNotNull(TEXT("The player has the existing limb manager"), Limbs)
            || !TestNotNull(TEXT("Possessed arena character"), Player))
        {
            return true;
        }

        const ULimbDataAsset* HeadAsset = nullptr;
        for (const ULimbDataAsset* Asset : Limbs->Catalog)
        {
            if (Asset && Asset->Data.Type == ELimbType::Head)
            {
                HeadAsset = Asset;
                break;
            }
        }
        if (!TestNotNull(TEXT("Existing head asset"), HeadAsset))
        {
            return true;
        }
        const FLimbData Head = HeadAsset->Data;
        TestTrue(TEXT("The shipped head has a positive range stat"), Head.Modifiers.AttackRange > 0.f);
        TestFalse(TEXT("The head card includes the real range bonus"), Head.GetAttackRangeText().IsEmpty());

        TArray<FName> HeadSlots;
        for (const ELimbSlotType Type : {ELimbSlotType::Top, ELimbSlotType::Shoulder})
        {
            for (const ULimbSlotComponent* Slot : Limbs->GetAvailableSlots(Head))
            {
                if (Slot->SlotType == Type)
                {
                    HeadSlots.Add(Slot->GetRuntimeId());
                }
            }
        }
        if (!TestEqual(TEXT("The head fits the top and both shoulders"), HeadSlots.Num(), 3))
        {
            return true;
        }

        const float BaseRange = Encounter->GetPlayerAttackRange();
        const float BaseLength = Arm->TargetArmLength;
        const FRotator BaseTilt = Arm->GetRelativeRotation();
        AddInfo(FString::Printf(TEXT("Head bonus %.2f, base attack radius %.2f, base camera arm %.2f"),
            Head.Modifiers.AttackRange, BaseRange, BaseLength));
        TestEqual(TEXT("Zero heads use the base attack range"), BaseRange, Encounter->PlayerBaseAttackRange);
        TestEqual(TEXT("Fog starts just outside real attack range"), Vision->Widget->FogStartRadius,
            BaseRange + Encounter->VisionSettings.FogPadding);

        if (FParse::Param(FCommandLine::Get(), TEXT("CapturePondVision")))
        {
            Encounter->SpawnDirector->Stop();
            Arena->GetTimerManager().ClearTimer(Encounter->PulseHandle);
            Player->GetController()->StopMovement();
            Player->GetCharacterMovement()->DisableMovement();
            for (const auto& Pair : Encounter->Enemies)
            {
                if (ACharacter* Enemy = Pair.Value.Character.Get())
                {
                    if (AController* Controller = Enemy->GetController())
                    {
                        Controller->StopMovement();
                    }
                    Enemy->GetCharacterMovement()->DisableMovement();
                }
            }
        }
        const FVector Ground = Player->GetActorLocation() - FVector(0, 0, Player->GetSimpleCollisionHalfHeight());
        const FVector BeyondFog = Ground + FVector(BaseRange + 240.f, 0, 0);
        Encounter->ShowArenaWarningCircle(BeyondFog, 100.f, 12.f);
        Encounter->ShowArenaWarningLine(BeyondFog, Ground + FVector(BaseRange + 100.f, 100.f, 0), 12.f);
        TestTrue(TEXT("A circle warning stays registered beyond the view radius"),
            Vision->Widget->Warnings.ContainsByPredicate([&](const auto& Warning)
            { return Warning.Start == BeyondFog && Warning.Radius == 100.f; }));
        TestTrue(TEXT("A line warning stays registered beyond the view radius"),
            Vision->Widget->Warnings.ContainsByPredicate([&](const auto& Warning)
            { return Warning.Start == BeyondFog && Warning.Radius == 0.f; }));
        CapturePondVision(TEXT("0-heads.png"));

        const TWeakObjectPtr<AEnemyEncounter> Ref(Encounter);
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref, Head, HeadSlots, BaseRange, BaseLength]
        {
            if (!Ref.IsValid() || !Ref->PlayerLimbs.IsValid())
            {
                return;
            }
            ULimbManagerComponent& Manager = *Ref->PlayerLimbs.Get();
            TestTrue(TEXT("Attach the head to a shoulder"), Manager.AttachLimb(Head, HeadSlots[1]));
            TestEqual(TEXT("The shoulder head contributes its exact attack range"), Ref->GetPlayerAttackRange(),
                BaseRange + Head.Modifiers.AttackRange);
            TestEqual(TEXT("The overlay immediately reflects the new range"), Ref->ArenaVision->Widget->FogStartRadius,
                Ref->GetPlayerAttackRange() + Ref->VisionSettings.FogPadding);
            TestEqual(TEXT("One head targets four percent more distance"), Ref->ArenaVision->TargetArmLength, BaseLength * 1.04f);
            TestTrue(TEXT("The camera interpolates rather than jumping"),
                FMath::IsNearlyEqual(Ref->ArenaVision->CameraArm->TargetArmLength, BaseLength));
        }, .4f));

        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref, BaseLength]
        {
            if (!Ref.IsValid() || !Ref->PlayerLimbs.IsValid())
            {
                return;
            }
            TestTrue(TEXT("The camera reaches the one-head target"),
                FMath::IsNearlyEqual(Ref->ArenaVision->CameraArm->TargetArmLength, BaseLength * 1.04f, .2f));
            CapturePondVision(TEXT("1-head.png"));
        }, .6f));

        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref, Head, HeadSlots]
        {
            if (!Ref.IsValid() || !Ref->PlayerLimbs.IsValid())
            {
                return;
            }
            ULimbManagerComponent& Manager = *Ref->PlayerLimbs.Get();
            const float OneHeadRange = Ref->GetPlayerAttackRange();
            TestTrue(TEXT("Mount the second head on top"), Manager.AttachLimb(Head, HeadSlots[0]));
            TestEqual(TEXT("The top head contributes the same attack range"), Ref->GetPlayerAttackRange(),
                OneHeadRange + Head.Modifiers.AttackRange);
            TestTrue(TEXT("Mount a third head"), Manager.AttachLimb(Head, HeadSlots[2]));
            TestEqual(TEXT("Three equipped heads are counted"), Manager.CountMountedType(ELimbType::Head), 3);
        }, .3f));

        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref, Head, BaseRange, BaseLength, BaseTilt]
        {
            if (!Ref.IsValid())
            {
                return;
            }
            TestEqual(TEXT("Three heads add their actual modifiers"), Ref->GetPlayerAttackRange(),
                BaseRange + 3.f * Head.Modifiers.AttackRange);
            TestEqual(TEXT("Fog radius and attack range stay in sync"), Ref->ArenaVision->Widget->FogStartRadius,
                Ref->GetPlayerAttackRange() + Ref->VisionSettings.FogPadding);
            const USpringArmComponent* Camera = Ref->ArenaVision->CameraArm.Get();
            TestTrue(TEXT("The camera reaches the twelve percent upper limit"),
                FMath::IsNearlyEqual(Camera->TargetArmLength, BaseLength * 1.12f, .2f));
            TestTrue(TEXT("The overhead camera keeps its original tilt"), Camera->GetRelativeRotation().Equals(BaseTilt));
            CapturePondVision(TEXT("3-heads.png"));
        }, .6f));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.25f));
        return true;
    }));
    return true;
}

#endif
