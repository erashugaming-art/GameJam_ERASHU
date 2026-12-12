#include "PondSpawnDirector.h"

#include "Components/CapsuleComponent.h"
#include "EnemyEncounter.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "PondSpawnWarningWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogPondSpawn, Log, All);

void UPondSpawnDirector::Prepare(AEnemyEncounter& InEncounter, const FPondSpawnSettings& InSettings,
    const TArray<FEncounterEnemyVariant>& InVariants, TSubclassOf<ACharacter> DefaultClass)
{
    Encounter = &InEncounter;
    Settings = InSettings;
    Variants = InVariants;
    Classes.Reserve(Variants.Num());
    for (const FEncounterEnemyVariant& Variant : Variants)
    {
        TSubclassOf<ACharacter> Class = DefaultClass;
        if (!Variant.CharacterClass.IsNull())
        {
            Class = Variant.CharacterClass.LoadSynchronous();
        }
        Classes.Add(Class);
        if (!Class)
        {
            UE_LOG(LogPondSpawn, Warning, TEXT("Pond variant %s has no available character class"), *Variant.Id.ToString());
        }
    }
}

void UPondSpawnDirector::Start(ACharacter& InPlayer)
{
    Player = &InPlayer;
    if (bRunning || Settings.Phases.IsEmpty() || Settings.Waves.IsEmpty())
    {
        return;
    }

    if (APlayerController* PC = GetWorld()->GetFirstPlayerController();
        Settings.bUseScreenWarning && PC && PC->IsLocalController())
    {
        WarningWidget = CreateWidget<UPondSpawnWarningWidget>(PC);
        if (WarningWidget)
        {
            WarningWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
            WarningWidget->AddToPlayerScreen(40);
        }
    }
    bRunning = true;
    AdvancePhase();
}

void UPondSpawnDirector::AdvancePhase()
{
    FTimerManager& Timers = GetWorld()->GetTimerManager();
    Timers.ClearTimer(CheckTimer);
    if (!bRunning || bSuspended)
    {
        return;
    }
    if (++Phase == Settings.Phases.Num())
    {
        Phase = 0;
        ++Wave;
    }
    bPhaseGroupSent = false;
    LastGroupPattern = INDEX_NONE;
    Timers.SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, FMath::Max(.1f, Settings.Phases[Phase].Duration));
    CancelPending();
    if (bRunning && !bSuspended && !Settings.Phases[Phase].Patterns.IsEmpty())
    {
        ScheduleCheck(.01f);
    }
}

void UPondSpawnDirector::ScheduleCheck(float Delay)
{
    // A warning may never cross a phase boundary, including the recovery phase.
    FTimerManager& Timers = GetWorld()->GetTimerManager();
    if (bRunning && !bSuspended && Timers.GetTimerRemaining(PhaseTimer) > Delay + FMath::Max(.1f, Settings.WarningSeconds))
    {
        Timers.SetTimer(CheckTimer, this, &ThisClass::CheckSpawn, FMath::Max(.01f, Delay));
    }
}

bool UPondSpawnDirector::CanSpawn() const
{
    return bRunning && !bSuspended && Player.IsValid() && !UGameplayStatics::IsGamePaused(this);
}

void UPondSpawnDirector::CheckSpawn()
{
    if (!CanSpawn())
    {
        ScheduleCheck(Settings.RetryInterval);
        return;
    }
    const FPondSpawnPhase& PhaseSettings = Settings.Phases[Phase];
    const bool bRepeat = PhaseSettings.MaxGroupInterval > 0.f || PhaseSettings.MinGroupInterval > 0.f;
    if (bPhaseGroupSent && !bRepeat)
    {
        return;
    }
    const FPondSpawnWave& WaveSettings = Settings.Waves[FMath::Min(Wave, Settings.Waves.Num() - 1)];
    if (!Threat.CanReserve(1, 1, 0, WaveSettings.ThreatBudget, Encounter->MaxAlive))
    {
        ScheduleCheck(Settings.RetryInterval);
        return;
    }
    const FPondSpawnLocations Locations(*GetWorld(), *Player.Get(), Encounter->SpawnMinDistance,
        Encounter->SpawnMaxDistance, Encounter->bAllowDirectArenaMovement);
    TArray<FPondEntry> Entries = Locations.MakeEntries();
    // Randomize equal choices while still preferring separate entry routes in a group.
    for (int32 Index = Entries.Num() - 1; Index > 0; --Index)
    {
        Entries.Swap(Index, FMath::RandRange(0, Index));
    }
    TArray<int32, TInlineAllocator<8>> PatternOrder;
    const int32 PatternCount = PhaseSettings.Patterns.Num();
    for (int32 Index = 0; Index < PatternCount; ++Index)
    {
        PatternOrder.Add(PhaseSettings.bRotateGroupPatterns ? (LastGroupPattern + 1 + Index) % PatternCount : Index);
    }
    if (PhaseSettings.bRotateGroupPatterns)
    {
        PatternOrder.StableSort([&PhaseSettings](int32 A, int32 B)
        {
            return PhaseSettings.Patterns[A].Members.Num() > PhaseSettings.Patterns[B].Members.Num();
        });
    }
    for (const int32 PatternIndex : PatternOrder)
    {
        if (TryPattern(PhaseSettings.Patterns[PatternIndex], WaveSettings, Locations, Entries))
        {
            LastGroupPattern = PatternIndex;
            bPhaseGroupSent = true;
            if (bRepeat)
            {
                const float Min = FMath::Max(.1f, PhaseSettings.MinGroupInterval);
                ScheduleCheck(FMath::FRandRange(Min, FMath::Max(Min, PhaseSettings.MaxGroupInterval)));
            }
            return;
        }
        if (!CanSpawn())
        {
            return;
        }
    }
    ScheduleCheck(FMath::Max(.1f, Settings.RetryInterval));
}

bool UPondSpawnDirector::TryPattern(const FPondSpawnPattern& Pattern, const FPondSpawnWave& WaveSettings,
    const FPondSpawnLocations& Locations, const TArray<FPondEntry>& Entries)
{
    if (Pattern.FirstWave > Wave + 1 || Pattern.Members.IsEmpty())
    {
        return false;
    }

    int64 Cost = 0;
    int32 Elites = 0;
    for (const FPondSpawnSlot& Slot : Pattern.Members)
    {
        if (Slot.Tier > WaveSettings.MaxTier)
        {
            return false;
        }
        Cost += Settings.GetCost(Slot.Tier);
        Elites += Slot.Tier == EPondEnemyTier::Three;
    }
    if (!Threat.CanReserve(Cost, Pattern.Members.Num(), Elites, WaveSettings.ThreatBudget, Encounter->MaxAlive))
    {
        return false;
    }

    TSet<FName> Occupied;
    Threat.GetOccupiedRoutes(Occupied);
    if (!Locations.HasEscape(Entries, Occupied))
    {
        return false;
    }
    TArray<FMember> Members;
    for (const FPondSpawnSlot& Slot : Pattern.Members)
    {
        FMember Member;
        if (!SelectMember(Slot, Locations, Entries, Members, Occupied, Member))
        {
            return false;
        }
        Occupied.Add(Member.Entry.Route);
        Members.Add(MoveTemp(Member));
    }
    return WarnGroup(MoveTemp(Members));
}

bool UPondSpawnDirector::SelectMember(const FPondSpawnSlot& Slot, const FPondSpawnLocations& Locations,
    const TArray<FPondEntry>& Entries, const TArray<FMember>& Members, const TSet<FName>& Occupied,
    FMember& Member) const
{
    TOptional<FMember> SameRoute;
    const int32 FirstVariant = Variants.IsEmpty() ? 0 : FMath::RandHelper(Variants.Num());
    for (int32 Offset = 0; Offset < Variants.Num(); ++Offset)
    {
        const int32 Index = (FirstVariant + Offset) % Variants.Num();
        const FEncounterEnemyVariant& Variant = Variants[Index];
        const ACharacter* Defaults = Classes[Index].GetDefaultObject();
        if (!Defaults || Variant.Tier != Slot.Tier || Variant.Role != Slot.Role || Variant.FirstWave > Wave + 1
            || (!Slot.VariantPool.IsEmpty() && !Slot.VariantPool.Contains(Variant.Id)))
        {
            continue;
        }
        const float Radius = Defaults->GetCapsuleComponent()->GetScaledCapsuleRadius();
        const auto IsNearEntry = [this, Radius](const FMember& Other, const FPondEntry& Candidate)
        {
            const float OtherRadius = Classes[Other.VariantIndex].GetDefaultObject()
                ->GetCapsuleComponent()->GetScaledCapsuleRadius();
            return (Candidate.bAuthored && Candidate.Point == Other.Entry.Point)
                || FVector::DistSquared2D(Candidate.Location, Other.Entry.Location) < FMath::Square(Radius + OtherRadius + 12.f);
        };
        for (FPondEntry Entry : Entries)
        {
            if (!Locations.Resolve(Entry, Variant, *Defaults)
                || Members.ContainsByPredicate([&](const FMember& Other) { return IsNearEntry(Other, Entry); }))
            {
                continue;
            }
            bool bNearPending = false;
            for (const auto& Pair : Pending)
            {
                bNearPending |= Pair.Value.Members.ContainsByPredicate(
                    [&](const FMember& Other) { return IsNearEntry(Other, Entry); });
            }
            if (bNearPending)
            {
                continue;
            }
            if (Occupied.Contains(Entry.Route))
            {
                if (!SameRoute && Locations.HasEscape(Entries, Occupied))
                {
                    SameRoute.Emplace(FMember{Entry, Index});
                }
                continue;
            }
            TSet<FName> WithEntry = Occupied;
            WithEntry.Add(Entry.Route);
            if (Locations.HasEscape(Entries, WithEntry))
            {
                Member = {Entry, Index};
                return true;
            }
        }
    }
    if (SameRoute)
    {
        Member = SameRoute.GetValue();
        return true;
    }
    return false;
}

bool UPondSpawnDirector::WarnGroup(TArray<FMember> Members)
{
    const float Seconds = FMath::Max(.1f, Settings.WarningSeconds);
    for (FMember& Member : Members)
    {
        const FEncounterEnemyVariant& Variant = Variants[Member.VariantIndex];
        const int32 Id = Threat.Reserve(Settings.GetCost(Variant.Tier), Variant.Tier == EPondEnemyTier::Three, Member.Entry.Route);
        Member.Warning = {Id, Member.Entry.Location, Member.Entry.Route, Variant.Id, Variant.Family, Variant.Tier, Seconds};
        if (WarningWidget)
        {
            WarningWidget->AddWarning(Member.Warning);
        }
        if (Settings.WarningEffect && GetNetMode() != NM_DedicatedServer)
        {
            const float HalfHeight = Classes[Member.VariantIndex].GetDefaultObject()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const FVector EffectLocation = Member.Entry.Location - FVector(0, 0, HalfHeight);
            Member.Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Settings.WarningEffect, EffectLocation);
        }
    }
    const int32 GroupId = Members[0].Warning.Id;
    TArray<FPondSpawnWarning> Warnings;
    for (const FMember& Member : Members)
    {
        Warnings.Add(Member.Warning);
    }
    FGroup& Group = Pending.Add(GroupId, {MoveTemp(Members), {}});
    GetWorld()->GetTimerManager().SetTimer(Group.Timer,
        FTimerDelegate::CreateUObject(this, &ThisClass::CompleteGroup, GroupId), Seconds, false);
    for (int32 Index = 0; Index < Warnings.Num(); ++Index)
    {
        FGroup* Current = Pending.Find(GroupId);
        if (!Current)
        {
            break;
        }
        Current->Members[Index].bAnnounced = true;
        Encounter->OnSpawnWarning.Broadcast(Warnings[Index]);
    }
    return Pending.Contains(GroupId);
}

void UPondSpawnDirector::CompleteGroup(int32 GroupId)
{
    FGroup Group;
    if (!Pending.RemoveAndCopyValue(GroupId, Group))
    {
        return;
    }

    bool bReady = CanSpawn() && GetWorld()->GetTimerManager().GetTimerRemaining(PhaseTimer) > 0.f;
    if (bReady)
    {
        const FPondSpawnLocations Locations(*GetWorld(), *Player.Get(), Encounter->SpawnMinDistance,
            Encounter->SpawnMaxDistance, Encounter->bAllowDirectArenaMovement);
        TSet<FName> Occupied;
        Threat.GetOccupiedRoutes(Occupied);
        bReady = Locations.HasEscape(Locations.MakeEntries(), Occupied);
        for (FMember& Member : Group.Members)
        {
            const int32 Index = Member.VariantIndex;
            bReady = bReady && Locations.Resolve(Member.Entry, Variants[Index], *Classes[Index].GetDefaultObject())
                && Member.Entry.Location.Equals(Member.Warning.Location, 15.);
        }
    }

    TArray<TWeakObjectPtr<ACharacter>> Spawned;
    int32 RegisteredCount = 0;
    if (bReady)
    {
        for (const FMember& Member : Group.Members)
        {
            if (!CanSpawn())
            {
                break;
            }
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
            const FVector TowardPlayer = Player->GetActorLocation() - Member.Entry.Location;
            const int32 Index = Member.VariantIndex;
            ACharacter* Enemy = GetWorld()->SpawnActor<ACharacter>(Classes[Index], Member.Entry.Location,
                FRotator(0, TowardPlayer.Rotation().Yaw, 0), Params);
            if (!IsValid(Enemy))
            {
                break;
            }

            Spawned.Add(Enemy);
            const FEncounterEnemyVariant& Variant = Variants[Index];
            if (Variant.Surface == EPondSpawnSurface::Air || Variant.Surface == EPondSpawnSurface::Water)
            {
                Enemy->GetCharacterMovement()->SetMovementMode(
                    Variant.Surface == EPondSpawnSurface::Air ? MOVE_Flying : MOVE_Swimming);
            }
            if (!CanSpawn() || !Encounter->RegisterEnemy(Enemy, &Variant, Member.Warning.Id))
            {
                break;
            }
            ++RegisteredCount;
        }
    }

    const bool bGroupSpawned = RegisteredCount == Group.Members.Num()
        && !Spawned.ContainsByPredicate([](const TWeakObjectPtr<ACharacter>& Enemy) { return !Enemy.IsValid(); })
        && CanSpawn();
    if (!bGroupSpawned)
    {
        // Roll back a partial group so a failed actor cannot consume the only group in a phase.
        for (const TWeakObjectPtr<ACharacter>& Enemy : Spawned)
        {
            if (Enemy.IsValid())
            {
                Enemy->Destroy();
            }
        }
        UE_LOG(LogPondSpawn, Verbose, TEXT("Group %d cancelled (points revalidated: %d, actors created: %d/%d)"),
            GroupId, bReady, Spawned.Num(), Group.Members.Num());
    }
    else
    {
        for (const FMember& Member : Group.Members)
        {
            Threat.Activate(Member.Warning.Id);
        }
    }
    for (const FMember& Member : Group.Members)
    {
        ResolveWarning(Member, bGroupSpawned);
    }
    if (!bGroupSpawned && bRunning && !bSuspended && !GetWorld()->GetTimerManager().TimerExists(CheckTimer))
    {
        bPhaseGroupSent = false;
        ScheduleCheck(Settings.RetryInterval);
    }
}

void UPondSpawnDirector::ResolveWarning(const FMember& Member, bool bSpawned)
{
    if (!bSpawned)
    {
        Threat.Release(Member.Warning.Id);
    }
    if (WarningWidget)
    {
        WarningWidget->RemoveWarning(Member.Warning.Id);
    }
    if (UNiagaraComponent* Effect = Member.Effect.Get())
    {
        Effect->DestroyComponent();
    }
    if (Member.bAnnounced)
    {
        Encounter->OnSpawnWarningResolved.Broadcast(Member.Warning.Id, bSpawned);
    }
}

void UPondSpawnDirector::CancelPending()
{
    TMap<int32, FGroup> Cancelled = MoveTemp(Pending);
    for (const auto& Pair : Cancelled)
    {
        FGroup Group = Pair.Value;
        GetWorld()->GetTimerManager().ClearTimer(Group.Timer);
        for (const FMember& Member : Group.Members)
        {
            ResolveWarning(Member, false);
        }
    }
}

int32 UPondSpawnDirector::TrackExisting()
{
    const int32 Id = Threat.Reserve(Settings.GetCost(EPondEnemyTier::One), false, NAME_None);
    Threat.Activate(Id);
    return Id;
}

void UPondSpawnDirector::SuspendForUpgrade()
{
    if (!bRunning)
    {
        return;
    }
    bSuspended = true;
    FTimerManager& Timers = GetWorld()->GetTimerManager();
    Timers.ClearTimer(CheckTimer);
    Timers.ClearTimer(ResumeTimer);
    Timers.PauseTimer(PhaseTimer);
    if (!Pending.IsEmpty())
    {
        bPhaseGroupSent = false;
    }
    CancelPending();
}

void UPondSpawnDirector::ResumeAfterUpgrade()
{
    if (bRunning && bSuspended)
    {
        GetWorld()->GetTimerManager().SetTimer(ResumeTimer, this, &ThisClass::FinishResume,
            FMath::Max(.01f, Settings.UpgradeResumeDelay));
    }
}

void UPondSpawnDirector::FinishResume()
{
    if (UGameplayStatics::IsGamePaused(this))
    {
        ResumeAfterUpgrade();
        return;
    }
    bSuspended = false;
    GetWorld()->GetTimerManager().UnPauseTimer(PhaseTimer);
    const FPondSpawnPhase& Current = Settings.Phases[Phase];
    if (!Current.Patterns.IsEmpty() && (!bPhaseGroupSent || Current.MaxGroupInterval > 0.f || Current.MinGroupInterval > 0.f))
    {
        ScheduleCheck(.01f);
    }
}

void UPondSpawnDirector::Stop()
{
    bRunning = false;
    bSuspended = false;
    FTimerManager& Timers = GetWorld()->GetTimerManager();
    Timers.ClearTimer(CheckTimer);
    Timers.ClearTimer(PhaseTimer);
    Timers.ClearTimer(ResumeTimer);
    CancelPending();
    if (WarningWidget)
    {
        WarningWidget->RemoveFromParent();
        WarningWidget = nullptr;
    }
}
