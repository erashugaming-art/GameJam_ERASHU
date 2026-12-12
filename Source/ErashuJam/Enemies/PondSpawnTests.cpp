#if WITH_DEV_AUTOMATION_TESTS

#include "EnemyAutomationArena.h"
#include "EnemyEncounter.h"
#include "PondSpawnDirector.h"
#include "PondSpawnPoint.h"
#include "PondSpawnWarningWidget.h"
#include "../Limbs/LimbManagerComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPondThreatLedgerTest, "ErashuJam.Enemies.PondThreatLedger",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FPondThreatLedgerTest::RunTest(const FString&)
{
    FPondThreatLedger Ledger;
    TestTrue(TEXT("Two groups can fit the same budget"), Ledger.CanReserve(6, 3, 1, 8, 4));
    const int32 Elite = Ledger.Reserve(4, true, TEXT("Reeds"));
    const int32 Pair = Ledger.Reserve(2, false, TEXT("Bank"));
    TestFalse(TEXT("Pending elite blocks another elite"), Ledger.CanReserve(4, 1, 1, 12, 4));
    TestFalse(TEXT("Pending points limit concurrent warnings"), Ledger.CanReserve(3, 1, 0, 8, 4));
    TestFalse(TEXT("Pending slots count toward the separate actor cap"), Ledger.CanReserve(1, 1, 0, 8, 2));
    TestEqual(TEXT("Warnings reserve six points"), Ledger.GetReservedPoints(), 6);
    Ledger.Activate(Elite);
    Ledger.Activate(Elite);
    TestEqual(TEXT("An elite costs four active points after spawn"), Ledger.GetActivePoints(), 4);
    TestEqual(TEXT("The other warning retains two reserved points"), Ledger.GetReservedPoints(), 2);
    TestFalse(TEXT("An active elite also blocks the next elite"), Ledger.CanReserve(4, 1, 1, 12, 4));
    Ledger.Release(Pair);
    Ledger.Release(Pair);
    TestEqual(TEXT("Cancellation refunds precisely once"), Ledger.GetReservedPoints(), 0);
    TestEqual(TEXT("Canceling a warning preserves active points"), Ledger.GetActivePoints(), 4);
    TSet<FName> Routes;
    Ledger.GetOccupiedRoutes(Routes);
    TestTrue(TEXT("Only the active entry route remains occupied"), Routes.Num() == 1 && Routes.Contains(TEXT("Reeds")));
    Ledger.Release(Elite);
    Ledger.Release(Elite);
    TestEqual(TEXT("Death followed by despawn refunds precisely once"), Ledger.GetActivePoints(), 0);
    TestTrue(TEXT("The elite slot is available again"), Ledger.CanReserve(4, 1, 1, 8, 4));
    return true;
}

namespace
{
class FPondWait : public IAutomationLatentCommand
{
public:
    FPondWait(FAutomationTestBase& InTest, const TCHAR* InDescription, TFunction<bool()> InCondition)
        : Test(InTest), Description(InDescription), Condition(MoveTemp(InCondition))
    {
    }

    bool Update() override
    {
        if (Started == 0.)
        {
            Started = FPlatformTime::Seconds();
        }
        if (Condition())
        {
            return true;
        }
        if (FPlatformTime::Seconds() - Started > 8.)
        {
            Test.AddError(FString::Printf(TEXT("Timed out waiting for %s"), Description));
            return true;
        }
        return false;
    }

private:
    FAutomationTestBase& Test;
    const TCHAR* Description;
    TFunction<bool()> Condition;
    double Started = 0.;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPondSpawnFlowTest, "ErashuJam.Enemies.PondSpawnFlow",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FPondSpawnFlowTest::RunTest(const FString&)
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
    if (!TestNotNull(TEXT("Standalone game world"), World))
    {
        return false;
    }
    TActorIterator<AEnemyEncounter> It(World);
    AEnemyEncounter* Encounter = It ? *It : nullptr;
    if (!TestNotNull(TEXT("The map starts the existing encounter"), Encounter))
    {
        return false;
    }

    StartEnemyAutomationArena(*World);
    UPondSpawnDirector* Director = Encounter->SpawnDirector;
    Encounter->bPrototypeAutoAttack = false;
    Encounter->EnemyDamage = 0.f;
    const TWeakObjectPtr<AEnemyEncounter> Ref(Encounter);
    ADD_LATENT_AUTOMATION_COMMAND(FPondWait(*this, TEXT("the live UI entering gameplay"), [Ref]
    {
        if (!Ref.IsValid() || UGameplayStatics::IsGamePaused(Ref.Get()))
        {
            return !Ref.IsValid();
        }
        // The front menu applies the run's saved damage setting when it closes.
        Ref->EnemyDamage = 0.f;
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FPondWait(*this, TEXT("the map's opening group"), [Ref]
    {
        return !Ref.IsValid() || (Ref->GetAliveEnemyCount() >= 2 && Ref->GetReservedThreat() == 0);
    }));

    ADD_LATENT_AUTOMATION_COMMAND(FPondWait(*this, TEXT("a warned pursuer navigating into the arena"), [Ref]
    {
        if (!Ref.IsValid())
        {
            return true;
        }
        const ACharacter* Player = Ref->Player.Get();
        if (!Player)
        {
            return false;
        }
        const FVector Goal = Player->GetActorLocation();
        for (const auto& Pair : Ref->Enemies)
        {
            const AEnemyEncounter::FEnemyState& State = Pair.Value;
            if (const ACharacter* Enemy = State.Character.Get(); Enemy && !State.VariantId.IsNone()
                && State.HoldRouteUntil == 0.
                && FVector::Dist2D(Goal, Enemy->GetActorLocation()) + 35. < FVector::Dist2D(Goal, State.ArrivalLocation))
            {
                return true;
            }
        }
        return false;
    }));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref]
    {
        if (!Ref.IsValid())
        {
            return;
        }
        AEnemyEncounter& Encounter = *Ref.Get();
        UWorld* World = Encounter.GetWorld();
        TestTrue(TEXT("The opening fills at least two tier-one slots within budget"),
            Encounter.GetActiveThreat() >= 2
            && Encounter.GetActiveThreat() <= Encounter.SpawnDirector->Settings.Waves[0].ThreatBudget
            && Encounter.GetActiveThreat() == Encounter.GetAliveEnemyCount());

        AEnemyEncounter* Duplicate = World->SpawnActor<AEnemyEncounter>();
        if (TestNotNull(TEXT("Duplicate encounter fixture"), Duplicate))
        {
            TestFalse(TEXT("A second encounter cannot claim the map"), Duplicate->bOwnsEncounter);
            Duplicate->Destroy();
        }

        TArray<TWeakObjectPtr<ACharacter>> Enemies;
        for (const auto& Pair : Encounter.Enemies)
        {
            Enemies.Add(Pair.Value.Character);
            ACharacter* Enemy = Pair.Value.Character.Get();
            USkeletalMeshComponent* Visual = Enemy ? FindObjectFast<USkeletalMeshComponent>(Enemy, TEXT("PondEnemyVisual")) : nullptr;
            if (TestNotNull(TEXT("A living enemy has a Caner skeletal mesh"), Visual))
            {
                TestFalse(TEXT("The visual has no gameplay collision"), Visual->IsCollisionEnabled());
                UAnimSingleNodeInstance* Anim = Visual->GetSingleNodeInstance();
                if (TestNotNull(TEXT("The enemy visual has a single-node animation instance"), Anim))
                {
                    TestNotNull(TEXT("The enemy starts its movement clip"), Anim->GetCurrentAsset());
                    TestTrue(TEXT("The movement clip is playing"), Anim->IsPlaying());
                }
                const FName Variant = Pair.Value.VariantId;
                if (Variant == TEXT("Chaser") || Variant == TEXT("ShoreGuard"))
                {
                    TestEqual(TEXT("Opening variants use their own meshes"), GetNameSafe(Visual->GetSkeletalMeshAsset()),
                        FString(Variant == TEXT("Chaser") ? TEXT("1-SuBoceği-animated") : TEXT("1__Kızıl_Kerevit-animated")));
                }
            }
        }
        if (Enemies.Num() < 2 || !Enemies[0].IsValid() || !Enemies[1].IsValid())
        {
            AddError(TEXT("The opening did not supply two enemies for refund checks"));
            return;
        }
        const int32 Initial = Encounter.GetActiveThreat();
        UGameplayStatics::ApplyDamage(Enemies[0].Get(), 100000.f, nullptr, nullptr, nullptr);
        TestEqual(TEXT("Real health death refunds one point immediately"), Encounter.GetActiveThreat(), Initial - 1);
        Enemies[0]->Destroy();
        TestEqual(TEXT("Despawn following death cannot refund twice"), Encounter.GetActiveThreat(), Initial - 1);
        Enemies[1]->Destroy();
        TestEqual(TEXT("Live despawn refunds one point"), Encounter.GetActiveThreat(), Initial - 2);
        for (const TWeakObjectPtr<ACharacter>& Enemy : Enemies)
        {
            if (Enemy.IsValid())
            {
                Enemy->Destroy();
            }
        }

        UPondSpawnDirector& Director = *Encounter.SpawnDirector;
        Director.Wave = 0;
        Director.Phase = 0;
        Director.AdvancePhase();
        World->GetTimerManager().ClearTimer(Director.CheckTimer);
        Director.CheckSpawn();
        const int32 FirstPattern = Director.LastGroupPattern;
        TestEqual(TEXT("The first reinforcement sends a pair"), Encounter.GetReservedThreat(), 2);
        Director.CancelPending();
        World->GetTimerManager().ClearTimer(Director.CheckTimer);
        Director.CheckSpawn();
        TestEqual(TEXT("The next reinforcement sends another pair"), Encounter.GetReservedThreat(), 2);
        TestTrue(TEXT("Successive paired reinforcements change formation"), Director.LastGroupPattern != FirstPattern);
        Director.Phase = INDEX_NONE;
        Director.AdvancePhase();
    }, 0.f));

    ADD_LATENT_AUTOMATION_COMMAND(FPondWait(*this, TEXT("concurrent opening reservations"), [Ref]
    {
        return !Ref.IsValid() || Ref->GetReservedThreat() >= 2;
    }));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref]
    {
        if (Ref.IsValid())
        {
            APlayerController* PC = Ref->GetWorld()->GetFirstPlayerController();
            if (TestNotNull(TEXT("Local controller can pause the arena"), PC))
            {
                TestTrue(TEXT("Pause the arena during a warning"), PC->SetPause(true));
            }
        }
    }, 0.f));

    const TSharedRef<double> ResumeTime = MakeShared<double>(0.);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref, ResumeTime]
    {
        if (!Ref.IsValid())
        {
            return;
        }
        AEnemyEncounter& Encounter = *Ref.Get();
        TestEqual(TEXT("Warnings precede actual actors even while manually paused"), Encounter.GetAliveEnemyCount(), 0);
        TestTrue(TEXT("Manual pause preserves the current reservations within budget"),
            Encounter.GetReservedThreat() >= 2 && Encounter.GetReservedThreat() <= 3);
        TestFalse(TEXT("The default game keeps spawn locations off the screen"), bool(Encounter.SpawnDirector->WarningWidget));
        if (APlayerController* PC = Encounter.GetWorld()->GetFirstPlayerController())
        {
            PC->SetPause(false);
        }
        ULimbManagerComponent* Limbs = Encounter.PlayerLimbs.Get();
        if (TestNotNull(TEXT("Existing limb manager"), Limbs)
            && TestTrue(TEXT("Open the real limb selection screen"), Limbs->BeginLimbUpgrade()))
        {
            TestTrue(TEXT("Limb selection pauses the world"), UGameplayStatics::IsGamePaused(&Encounter));
            TestEqual(TEXT("Limb selection cancels every pending reservation"), Encounter.GetReservedThreat(), 0);
            TestTrue(TEXT("Cancelled warning timers were removed"), Encounter.SpawnDirector->Pending.IsEmpty());
            Limbs->CancelPlacement();
            *ResumeTime = Encounter.GetWorld()->GetTimeSeconds();
        }
    }, 1.25f));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref]
    {
        if (Ref.IsValid())
        {
            TestEqual(TEXT("No new warning during the resume delay"), Ref->GetReservedThreat(), 0);
            TestEqual(TEXT("No backlog spawns during the resume delay"), Ref->GetActiveThreat(), 0);
        }
    }, .3f));

    ADD_LATENT_AUTOMATION_COMMAND(FPondWait(*this, TEXT("one fresh group after limb selection"), [this, Ref, ResumeTime]
    {
        if (!Ref.IsValid() || *ResumeTime == 0.)
        {
            return true;
        }
        if (Ref->GetReservedThreat() == 0)
        {
            return false;
        }
        TestTrue(TEXT("A fresh warning respects the configured resume delay"),
            Ref->GetWorld()->GetTimeSeconds() - *ResumeTime >= Ref->SpawnSettings.UpgradeResumeDelay);
        TestEqual(TEXT("Only one group is pending on resume"), Ref->SpawnDirector->Pending.Num(), 1);
        return true;
    }));

    ADD_LATENT_AUTOMATION_COMMAND(FPondWait(*this, TEXT("reservations becoming active"), [Ref]
    {
        return !Ref.IsValid() || (Ref->GetActiveThreat() >= 2 && Ref->GetReservedThreat() == 0);
    }));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref]
    {
        if (!Ref.IsValid())
        {
            return;
        }
        AEnemyEncounter& Encounter = *Ref.Get();
        UWorld* World = Encounter.GetWorld();
        TArray<TWeakObjectPtr<ACharacter>> Enemies;
        for (const auto& Pair : Encounter.Enemies)
        {
            TestTrue(TEXT("A newly arrived enemy has an attack grace period"),
                Pair.Value.NextAttackAt > World->GetTimeSeconds());
            Enemies.Add(Pair.Value.Character);
        }
        for (const TWeakObjectPtr<ACharacter>& Enemy : Enemies)
        {
            if (Enemy.IsValid())
            {
                Enemy->Destroy();
            }
        }

        UPondSpawnDirector& Director = *Encounter.SpawnDirector;
        Director.Wave = 0;
        Director.Phase = 1;
        Director.AdvancePhase();
        World->GetTimerManager().ClearTimer(Director.CheckTimer);
        Director.CheckSpawn();
        TestTrue(TEXT("The first pressure phase keeps sending tier-one threats"),
            Encounter.GetReservedThreat() > 0);
        for (const auto& Pair : Director.Pending)
        {
            for (const auto& Member : Pair.Value.Members)
            {
                TestEqual(TEXT("The first pressure phase excludes upper tiers"), Member.Warning.Tier, EPondEnemyTier::One);
            }
        }
        Director.CancelPending();
        Director.Wave = 3;
        World->GetTimerManager().ClearTimer(Director.CheckTimer);
        Director.CheckSpawn();
        TestEqual(TEXT("A wave-four elite warning reserves four points"), Encounter.GetReservedThreat(), 4);
        for (const auto& Pair : Director.Pending)
        {
            for (const auto& Member : Pair.Value.Members)
            {
                TestEqual(TEXT("Wave four prefers a tier-three warning"), Member.Warning.Tier, EPondEnemyTier::Three);
            }
        }
    }, 0.f));

    ADD_LATENT_AUTOMATION_COMMAND(FPondWait(*this, TEXT("the pressure-phase elite arriving"), [Ref]
    {
        return !Ref.IsValid() || (Ref->GetAliveEnemyCount() == 1 && Ref->GetActiveThreat() == 4);
    }));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref]
    {
        if (!Ref.IsValid())
        {
            return;
        }
        AEnemyEncounter& Encounter = *Ref.Get();
        UPondSpawnDirector& Director = *Encounter.SpawnDirector;
        UWorld* World = Encounter.GetWorld();
        Director.Phase = 1;
        Director.AdvancePhase();
        World->GetTimerManager().ClearTimer(Director.CheckTimer);
        Director.CheckSpawn();
        for (const auto& Pair : Director.Pending)
        {
            for (const auto& Member : Pair.Value.Members)
            {
                TestTrue(TEXT("An active elite blocks new elite warnings"), Member.Warning.Tier != EPondEnemyTier::Three);
            }
        }
        TestTrue(TEXT("Active elite and pending warnings share the budget"),
            Encounter.GetActiveThreat() + Encounter.GetReservedThreat() <= 8);
        TArray<TWeakObjectPtr<ACharacter>> LiveEnemies;
        for (const auto& Pair : Encounter.Enemies)
        {
            LiveEnemies.Add(Pair.Value.Character);
        }
        for (const TWeakObjectPtr<ACharacter>& Enemy : LiveEnemies)
        {
            if (Enemy.IsValid())
            {
                Enemy->Destroy();
            }
        }
        TestEqual(TEXT("The active elite returns all four points on despawn"), Encounter.GetActiveThreat(), 0);

        Director.Wave = 0;
        Director.Phase = INDEX_NONE;
        Director.AdvancePhase();
        World->GetTimerManager().ClearTimer(Director.CheckTimer);
        Director.CheckSpawn();
        TestTrue(TEXT("A group is reserved before its exits become invalid"), Encounter.GetReservedThreat() >= 2);

        ACharacter* Player = Encounter.Player.Get();
        if (!TestNotNull(TEXT("Player for authored-point validation"), Player))
        {
            return;
        }
        const FTransform Transform(Player->GetActorLocation());
        APondSpawnPoint* Point = World->SpawnActorDeferred<APondSpawnPoint>(APondSpawnPoint::StaticClass(), Transform);
        if (!TestNotNull(TEXT("Authored point fixture"), Point))
        {
            return;
        }
        Point->Route = TEXT("UnsafeNearPlayer");
        Point->bEscapeAnchor = true;
        Point->FinishSpawning(Transform);
    }, 0.f));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Ref]
    {
        if (Ref.IsValid())
        {
            TestEqual(TEXT("Revalidating a now-unsafe route refunds the warnings"), Ref->GetReservedThreat(), 0);
            TestEqual(TEXT("The too-close authored point spawns no enemies"), Ref->GetActiveThreat(), 0);
            TestTrue(TEXT("A failed point selection schedules a later check"),
                Ref->GetWorld()->GetTimerManager().TimerExists(Ref->SpawnDirector->CheckTimer));
        }
    }, 1.85f));

    return TestNotNull(TEXT("Spawn director is owned by the existing encounter"), Director);
}

#endif
