#include "EnemyEncounter.h"

#include "EnemyHealthLink.h"
#include "EnemyDefeatWidget.h"
#include "../Limbs/LimbManagerComponent.h"
#include "AIController.h"
#include "AITypes.h"
#include "EnemyEncounterSubsystem.h"
#include "PondSpawnDirector.h"
#include "PondCombatFeedbackWidget.h"
#include "PondEnemy.h"
#include "PondAttackVisual.h"
#include "PondBossComponent.h"
#include "Animation/AnimationAsset.h"
#include "GameFramework/Controller.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float PulseSeconds = .15f;

bool IsInMelee(const ACharacter& Enemy, const ACharacter& Target, float Range)
{
    return FVector::DistSquared2D(Enemy.GetActorLocation(), Target.GetActorLocation()) <= FMath::Square(Range)
        && FMath::Abs(Enemy.GetActorLocation().Z - Target.GetActorLocation().Z)
            <= Enemy.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

void MoveEnemy(ACharacter& Enemy, AController& Controller, const FVector& Destination, float Acceptance,
    EPondSpawnSurface Surface, bool bAllowFallback)
{
    UPathFollowingComponent* Following = Controller.FindComponentByClass<UPathFollowingComponent>();
    if (!Following)
    {
        return;
    }
    const bool bGround = Surface == EPondSpawnSurface::Navigation || Surface == EPondSpawnSurface::Ground;
    const FVector Origin = bGround ? Enemy.GetCharacterMovement()->GetActorFeetLocation() : Enemy.GetActorLocation();
    FAIMoveRequest Request(Destination);
    Request.SetAcceptanceRadius(Acceptance);
    const FNavAgentProperties& Props = Enemy.GetNavAgentPropertiesRef();
    FNavPathSharedPtr Path;
    if (Surface == EPondSpawnSurface::Navigation)
    {
        UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Enemy.GetWorld());
        const ANavigationData* Data = Navigation ? Navigation->GetNavDataForProps(Props) : nullptr;
        FNavLocation Goal;
        if (Data && Navigation->ProjectPointToNavigation(Destination, Goal, FVector(90, 90, 180), Data))
        {
            FPathFindingQuery Query(&Controller, *Data, Origin, Goal.Location);
            FPathFindingResult Result = Navigation->FindPathSync(Query);
            if (Result.IsSuccessful() || Result.IsPartial())
            {
                Path = Result.Path;
            }
        }
    }
    if (!Path && (Surface != EPondSpawnSurface::Navigation || bAllowFallback))
    {
        Request.SetUsePathfinding(false);
        Path = MakeShared<FNavigationPath, ESPMode::ThreadSafe>(TArray<FVector>{Origin, Destination});
    }
    if (Path && Path->IsValid())
    {
        Following->RequestMove(Request, Path);
    }
}

}

AEnemyEncounter::AEnemyEncounter()
{
    PrimaryActorTick.bCanEverTick = false;
    SetCanBeDamaged(false);
    static ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> Death(
        TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_Hit.NS_Jelly_Hit"));
    static ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> LevelUp(
        TEXT("/Game/Developers/Selim/VFX/Niagara/NS_Jelly_Upgrade.NS_Jelly_Upgrade"));
    EnemyDeathEffect = Death.Get();
    PlayerLevelUpEffect = LevelUp.Get();
    Variants = MakeDefaultPondVariants();
    SpawnDirector = CreateDefaultSubobject<UPondSpawnDirector>(TEXT("PondSpawnDirector"));
    ArenaVision = CreateDefaultSubobject<UPondArenaVision>(TEXT("PondArenaVision"));
}

void AEnemyEncounter::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority())
    {
        return;
    }
    UEnemyEncounterSubsystem* Subsystem = GetWorld()->GetSubsystem<UEnemyEncounterSubsystem>();
    if (Subsystem && !Subsystem->ClaimEncounter(this))
    {
        UE_LOG(LogTemp, Warning, TEXT("Ignoring duplicate enemy encounter %s"), *GetName());
        return;
    }
    bOwnsEncounter = true;
    LoadedEnemyClass = EnemyClass.LoadSynchronous();
    LoadedHealthClass = HealthClass.LoadSynchronous();
    if (!LoadedHealthClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s requires a valid health component class"), *GetName());
        return;
    }
    SpawnDirector->Prepare(*this, SpawnData ? SpawnData->Settings : SpawnSettings,
        SpawnData ? SpawnData->Variants : Variants, LoadedEnemyClass);
    GetWorldTimerManager().SetTimer(PulseHandle, this, &ThisClass::Pulse, PulseSeconds, true);
}

void AEnemyEncounter::EndPlay(const EEndPlayReason::Type Reason)
{
    CompleteAttackFacing();
    GetWorldTimerManager().ClearTimer(PulseHandle);
    GetWorldTimerManager().ClearTimer(BossTimer);
    GetWorldTimerManager().ClearTimer(VictoryTimer);
    if (ULimbManagerComponent* Limbs = PlayerLimbs.Get())
    {
        Limbs->OnStatsChanged.RemoveDynamic(this, &ThisClass::HandleLimbStatsChanged);
    }
    if (bOwnsEncounter)
    {
        SpawnDirector->Stop();
        ArenaVision->Stop();
        if (UEnemyEncounterSubsystem* Subsystem = GetWorld()->GetSubsystem<UEnemyEncounterSubsystem>())
        {
            Subsystem->ReleaseEncounter(this);
        }
    }
    if (IsValid(DefeatWidget))
    {
        DefeatWidget->RemoveFromParent();
        DefeatWidget = nullptr;
    }
    if (CombatFeedback)
    {
        CombatFeedback->RemoveFromParent();
        CombatFeedback = nullptr;
    }
    Super::EndPlay(Reason);
}

UEnemyHealthLink* AEnemyEncounter::ConnectHealth(AActor* Actor, float MissingHealthOverride)
{
    if (UEnemyHealthLink* Link = Actor->FindComponentByClass<UEnemyHealthLink>())
    {
        return Link;
    }
    UEnemyHealthLink* Link = NewObject<UEnemyHealthLink>(Actor);
    Link->RegisterComponent();
    if (!Link->Connect(LoadedHealthClass, MissingHealthOverride))
    {
        Link->DestroyComponent();
        return nullptr;
    }
    return Link;
}

bool AEnemyEncounter::ConnectPlayer()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    ACharacter* Target = PC ? PC->GetCharacter() : nullptr;
    if (!IsValid(Target))
    {
        return false;
    }
    UEnemyHealthLink* Link = ConnectHealth(Target, PlayerStartingHealth);
    if (!Link)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s could not connect the player's health component"), *GetName());
        GetWorldTimerManager().ClearTimer(PulseHandle);
        return false;
    }
    Link->OnDied.AddUObject(this, &ThisClass::HandlePlayerDeath);
    Link->OnDamageApplied.AddUObject(this, &ThisClass::HandleDamageApplied);
    Player = Target;
    if (ULimbManagerComponent* Previous = PlayerLimbs.Get())
    {
        Previous->OnUpgradeChanged.RemoveDynamic(this, &ThisClass::HandleUpgradeChanged);
        Previous->OnUpgradeFinished.RemoveDynamic(this, &ThisClass::HandleUpgradeFinished);
        Previous->OnEvolutionLimitReached.RemoveDynamic(this, &ThisClass::HandleEvolutionLimitReached);
        Previous->OnStatsChanged.RemoveDynamic(this, &ThisClass::HandleLimbStatsChanged);
    }
    PlayerLimbs = Target->FindComponentByClass<ULimbManagerComponent>();
    if (!PlayerLimbs.IsValid() && bProvidePrototypeLimbManager)
    {
        ULimbManagerComponent* Limbs = NewObject<ULimbManagerComponent>(Target, TEXT("EncounterLimbManager"));
        Target->AddInstanceComponent(Limbs);
        Limbs->RegisterComponent();
        PlayerLimbs = Limbs;
    }

    if (ULimbManagerComponent* Limbs = PlayerLimbs.Get())
    {
        if (UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_NPC") && Limbs->EnableEncounterLifeForms())
        {
            UE_LOG(LogTemp, Display, TEXT("L_NPC life forms initialized on %s"), *Target->GetClass()->GetName());
        }
        Limbs->OnUpgradeChanged.AddUniqueDynamic(this, &ThisClass::HandleUpgradeChanged);
        Limbs->OnUpgradeFinished.AddUniqueDynamic(this, &ThisClass::HandleUpgradeFinished);
        if (bSpawnBossOnFinalEvolution)
        {
            Limbs->MaxEvolutions = FMath::Max(1, EvolutionsBeforeBoss);
            Limbs->OnEvolutionLimitReached.AddUniqueDynamic(this, &ThisClass::HandleEvolutionLimitReached);
        }
        Limbs->OnStatsChanged.AddUniqueDynamic(this, &ThisClass::HandleLimbStatsChanged);
        Link->SetLimbHealthBonus(Limbs->GetLimbModifiers().Health);
    }
    if (LoadedEnemyClass)
    {
        for (TActorIterator<ACharacter> Actor(GetWorld(), LoadedEnemyClass); Actor; ++Actor)
        {
            if (*Actor != Target)
            {
                RegisterEnemy(*Actor);
            }
        }
    }
    SpawnDirector->Start(*Target);
    ArenaVision->Start(*this, *PC, *Target, PlayerLimbs.Get(), VisionSettings);
    HandleUpgradeChanged();
    OnProgressChanged.Broadcast(Level, Experience, RequiredExperience());
    if (bBossDebugKey && !bBossKeyBound)
    {
        EnableInput(PC);
        if (InputComponent)
        {
            InputComponent->BindKey(EKeys::I, IE_Pressed, this, &ThisClass::StartBossPhase);
            bBossKeyBound = true;
        }
    }
    if (bSpawnBossAtStart)
    {
        StartBossPhase();
    }
    return true;
}

void AEnemyEncounter::HandleLimbStatsChanged(FLimbStats Modifiers)
{
    if (ACharacter* Target = Player.Get())
    {
        if (UEnemyHealthLink* Link = Target->FindComponentByClass<UEnemyHealthLink>())
        {
            Link->SetLimbHealthBonus(Modifiers.Health);
        }
    }
}

bool AEnemyEncounter::RegisterEnemy(ACharacter* Enemy, const FEncounterEnemyVariant* Variant, int32 ThreatId)
{
    if (!IsValid(Enemy))
    {
        return false;
    }
    const FObjectKey Key(Enemy);
    if (Enemies.Contains(Key))
    {
        return true;
    }
    if (!Variant)
    {
        if (const UPondBossComponent* Boss = Enemy->FindComponentByClass<UPondBossComponent>())
        {
            Variant = &Boss->GetBossVariant();
        }
    }
    UEnemyHealthLink* Link = ConnectHealth(Enemy);
    if (!Link)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s could not connect %s to the encounter's health component"),
            *GetName(), *Enemy->GetName());
        return false;
    }
    if (Link->IsDead())
    {
        return false;
    }

    // The existing BP drives chase and contact damage through actor-owned timers.
    // This encounter takes over those two actions for its own registered enemies.
    GetWorldTimerManager().ClearAllTimersForObject(Enemy);
    Enemy->GetCapsuleComponent()->SetGenerateOverlapEvents(false);
    Enemy->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    if (!Enemy->GetController())
    {
        Enemy->SpawnDefaultController();
    }
    if (AController* Controller = Enemy->GetController())
    {
        Controller->StopMovement();
    }
    // Regular enemies turn smoothly towards their AI focus (the player, set in UpdateEnemy) instead of
    // keeping their spawn yaw. The boss aims its own strikes, so it keeps its rotation handling.
    if (!Enemy->FindComponentByClass<UPondBossComponent>())
    {
        Enemy->bUseControllerRotationYaw = false;
        UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement();
        Movement->bOrientRotationToMovement = false;
        Movement->bUseControllerDesiredRotation = true;
        Movement->RotationRate = FRotator(0.f, EnemyTurnRate, 0.f);
    }
    Link->OnDied.AddUObject(this, &ThisClass::HandleEnemyDeath, Enemy);
    Link->OnDamageApplied.AddUObject(this, &ThisClass::HandleDamageApplied);
    Enemy->OnEndPlay.AddUniqueDynamic(this, &ThisClass::HandleEnemyEndPlay);
    FEnemyState& State = Enemies.Add(Key);
    State.Character = Enemy;
    State.ThreatId = ThreatId ? ThreatId : SpawnDirector->TrackExisting();
    State.ArrivalLocation = Enemy->GetActorLocation();
    if (ThreatId)
    {
        const FPondSpawnSettings& Settings = SpawnData ? SpawnData->Settings : SpawnSettings;
        const double Now = GetWorld()->GetTimeSeconds();
        State.NextAttackAt = Now + FMath::Max(.1f, Settings.ArrivalAttackDelay);
        State.bNotifyCombatReady = Enemy->Implements<UPondEnemy>();
        State.VariantId = Variant ? Variant->Id : NAME_None;
        if (Variant && Variant->Role == EPondEnemyRole::RouteHolder)
        {
            State.HoldRouteUntil = Now + FMath::Max(0.f, Settings.RouteHoldSeconds);
        }
    }
    if (Variant)
    {
        Link->ScaleStartingHealth(FMath::Max(.1f, Variant->HealthScale));
        Enemy->GetCharacterMovement()->MaxWalkSpeed *= FMath::Max(.1f, Variant->SpeedScale);
        State.DamageScale = FMath::Max(0.f, Variant->DamageScale);
        State.AttackSpeedScale = FMath::Max(.1f, Variant->AttackSpeedScale);
        State.Surface = Variant->Surface;
    }
    const TArray<FEncounterEnemyVariant>& AppearanceVariants = SpawnData ? SpawnData->Variants : Variants;
    const FEncounterEnemyVariant* Appearance = Variant ? Variant :
        (AppearanceVariants.IsEmpty() ? nullptr : &AppearanceVariants[0]);
    if (Appearance && GetNetMode() != NM_DedicatedServer)
    {
        static const TArray<FEncounterEnemyVariant> DefaultAppearances = MakeDefaultPondVariants();
        const FEncounterEnemyVariant* DefaultAppearance = DefaultAppearances.FindByPredicate(
            [Appearance](const FEncounterEnemyVariant& Entry) { return Entry.Id == Appearance->Id; });
        const TSoftObjectPtr<USkeletalMesh> VisualMesh = !Appearance->VisualMesh.IsNull()
            ? Appearance->VisualMesh : DefaultAppearance ? DefaultAppearance->VisualMesh
                : TSoftObjectPtr<USkeletalMesh>();
        const TSoftObjectPtr<UAnimationAsset> MoveAnimation = !Appearance->LoopAnimation.IsNull()
            ? Appearance->LoopAnimation : DefaultAppearance ? DefaultAppearance->LoopAnimation
                : TSoftObjectPtr<UAnimationAsset>();
        const TSoftObjectPtr<UAnimationAsset> AttackAnimation = !Appearance->AttackAnimation.IsNull()
            ? Appearance->AttackAnimation : DefaultAppearance ? DefaultAppearance->AttackAnimation
                : TSoftObjectPtr<UAnimationAsset>();
        UCapsuleComponent* Capsule = Enemy->GetCapsuleComponent();
        if (USkeletalMesh* Mesh = VisualMesh.LoadSynchronous())
        {
            USkeletalMeshComponent* Visual = NewObject<USkeletalMeshComponent>(Enemy, TEXT("PondEnemyVisual"));
            Visual->SetupAttachment(Capsule);
            Visual->SetSkeletalMesh(Mesh);
            // The pond enemy meshes are authored facing +Y (head/mandibles on +Y, tail/abdomen on -Y),
            // while the actor's forward is +X. Without this yaw they walk sideways.
            Visual->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
            const FBoxSphereBounds Bounds = Mesh->GetBounds();
            const float LongestSide = 2.f * Bounds.BoxExtent.GetMax();
            const float Scale = LongestSide > UE_SMALL_NUMBER
                ? FMath::Clamp(150.f / LongestSide, .01f, 10.f) : 1.f;
            Visual->SetRelativeScale3D(FVector(Scale));
            Visual->SetRelativeLocation(FVector(0.f, 0.f, -Bounds.Origin.Z * Scale));
            Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Visual->SetGenerateOverlapEvents(false);
            Visual->SetCanEverAffectNavigation(false);
            Enemy->AddInstanceComponent(Visual);
            Visual->RegisterComponent();
            State.Visual = Visual;
            State.MoveAnimation = MoveAnimation;
            State.AttackAnimation = AttackAnimation.IsNull() ? MoveAnimation : AttackAnimation;
            Visual->SetAnimationMode(EAnimationMode::AnimationSingleNode);
            if (UAnimationAsset* Animation = MoveAnimation.LoadSynchronous())
            {
                Visual->PlayAnimation(Animation, true);
            }
            Enemy->GetMesh()->SetVisibility(false);
            TArray<UStaticMeshComponent*> PrototypeMeshes;
            Enemy->GetComponents<UStaticMeshComponent>(PrototypeMeshes);
            for (UStaticMeshComponent* PrototypeMesh : PrototypeMeshes)
            {
                if (PrototypeMesh)
                {
                    PrototypeMesh->SetVisibility(false, true);
                }
            }
        }
        else if (Appearance->MarkerMesh)
        {
            UStaticMeshComponent* Marker = NewObject<UStaticMeshComponent>(Enemy, TEXT("PondEnemyMarker"));
            Marker->SetupAttachment(Capsule);
            Marker->SetAbsolute(false, true, true);
            Marker->SetRelativeLocation(FVector(0, 0, Capsule->GetUnscaledCapsuleHalfHeight() + 45.f));
            Marker->SetRelativeRotation(Appearance->MarkerRotation);
            Marker->SetRelativeScale3D(Appearance->MarkerScale);
            Marker->SetStaticMesh(Appearance->MarkerMesh);
            Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Marker->SetGenerateOverlapEvents(false);
            Marker->SetCanEverAffectNavigation(false);
            Marker->SetCastShadow(false);
            Enemy->AddInstanceComponent(Marker);
            Marker->RegisterComponent();
        }
    }
    return true;
}

void AEnemyEncounter::Pulse()
{
    if (bPlayerDefeated || UGameplayStatics::IsGamePaused(this) || (!Player.IsValid() && !ConnectPlayer()))
    {
        return;
    }

    ACharacter& Target = *Player.Get();
    if (PendingUpgrades > 0 && PlayerLimbs.IsValid())
    {
        if (bBossPhase)
        {
            // No more upgrades once the boss phase has begun.
            PendingUpgrades = 0;
        }
        else if (PlayerLimbs->BeginLimbUpgrade())
        {
            --PendingUpgrades;
            return;
        }
        else if (bSpawnBossOnFinalEvolution && HasNoUpgradeLeft())
        {
            StartBossPhase();
        }
    }

    const double Now = GetWorld()->GetTimeSeconds();
    TArray<FObjectKey> ActiveEnemies;
    Enemies.GenerateKeyArray(ActiveEnemies);
    for (const FObjectKey& Entry : ActiveEnemies)
    {
        if (FEnemyState* State = Enemies.Find(Entry))
        {
            if (ACharacter* Enemy = State->Character.Get())
            {
                UpdateEnemy(*Enemy, *State, Target, Now);
            }
        }
        if (bPlayerDefeated)
        {
            return;
        }
    }
    if (bPrototypeAutoAttack && Now >= NextPlayerAttackAt)
    {
        AutoAttack(Target, Now);
    }
    if (bPrototypeAutoAttack && Now <= DragonBreathEndAt)
    {
        UpdateDragonBreath(Target, Now);
    }
}

bool AEnemyEncounter::RegisterExistingEnemy(ACharacter* Enemy)
{
    if (!bOwnsEncounter || !LoadedHealthClass || bPlayerDefeated || !IsValid(Enemy) || Enemy == Player.Get())
    {
        return false;
    }
    return RegisterEnemy(Enemy);
}

int32 AEnemyEncounter::GetActiveThreat() const
{
    return SpawnDirector->GetActiveThreat();
}

int32 AEnemyEncounter::GetReservedThreat() const
{
    return SpawnDirector->GetReservedThreat();
}

void AEnemyEncounter::HandleUpgradeChanged()
{
    if (PlayerLimbs.IsValid() && PlayerLimbs->IsUpgradeOpen())
    {
        SpawnDirector->SuspendForUpgrade();
    }
}

void AEnemyEncounter::HandleUpgradeFinished(bool, FName)
{
    SpawnDirector->ResumeAfterUpgrade();
}

void AEnemyEncounter::HandleEvolutionLimitReached()
{
    if (bSpawnBossOnFinalEvolution)
    {
        StartBossPhase();
    }
}

bool AEnemyEncounter::HasNoUpgradeLeft() const
{
    const ULimbManagerComponent* Limbs = PlayerLimbs.Get();
    return Limbs && !Limbs->IsUpgradeOpen()
        && (Limbs->bUseManualLimbCampaign ? Limbs->GetLimbInventory() : Limbs->GenerateLimbOptions()).IsEmpty()
        && Limbs->GetAvailableFusion() == ELimbFusion::None;
}

void AEnemyEncounter::StartBossPhase()
{
    if (bBossPhase || bPlayerDefeated || bEncounterWon || !bOwnsEncounter)
    {
        return;
    }
    bBossPhase = true;
    PendingUpgrades = 0;
    if (bStopSpawnsDuringBoss)
    {
        SpawnDirector->Stop();
    }
    GetWorldTimerManager().SetTimer(BossTimer, this, &ThisClass::SpawnBoss, FMath::Max(.01f, BossSpawnDelay));
}

FVector AEnemyEncounter::FindBossSpawnLocation(const ACharacter& Target, float HalfHeight) const
{
    UWorld* World = GetWorld();
    const FVector Origin = Target.GetActorLocation();
    const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PondBossSpawn), false, &Target);
    const float StartAngle = FMath::FRandRange(0.f, 360.f);
    for (int32 Attempt = 0; Attempt < 12; ++Attempt)
    {
        const FVector Direction = FRotator(0.f, StartAngle + Attempt * 30.f, 0.f).Vector();
        const FVector Candidate = Origin + Direction * BossSpawnDistance;
        // Skip spots behind walls so the boss appears where the player can see it.
        if (World->LineTraceTestByChannel(Origin, Candidate, ECC_Visibility, Params))
        {
            continue;
        }
        FNavLocation OnNav;
        if (Navigation && Navigation->ProjectPointToNavigation(Candidate, OnNav, FVector(150.f, 150.f, 500.f)))
        {
            return OnNav.Location + FVector(0, 0, HalfHeight + 5.f);
        }
        FHitResult Ground;
        if (World->LineTraceSingleByChannel(Ground, Candidate + FVector(0, 0, 500.f), Candidate - FVector(0, 0, 1500.f),
            ECC_Visibility, Params))
        {
            return Ground.ImpactPoint + FVector(0, 0, HalfHeight + 5.f);
        }
    }
    return Origin + Target.GetActorForwardVector() * BossSpawnDistance;
}

void AEnemyEncounter::SpawnBoss()
{
    ACharacter* Target = Player.Get();
    if (!Target || bPlayerDefeated || bEncounterWon)
    {
        return;
    }
    TSubclassOf<ACharacter> Class = LoadedEnemyClass;
    if (!BossClass.IsNull())
    {
        Class = BossClass.LoadSynchronous();
    }
    if (!Class)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s has no boss or enemy class to spawn"), *GetName());
        return;
    }
    const ACharacter* Defaults = Class->GetDefaultObject<ACharacter>();
    const float HalfHeight = Defaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Location = FindBossSpawnLocation(*Target, HalfHeight);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    ACharacter* Spawned = GetWorld()->SpawnActor<ACharacter>(Class, Location,
        (Target->GetActorLocation() - Location).GetSafeNormal2D().Rotation(), Params);
    if (!Spawned)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s could not spawn the boss"), *GetName());
        return;
    }
    UPondBossComponent* BossComponent = Spawned->FindComponentByClass<UPondBossComponent>();
    if (!BossComponent)
    {
        BossComponent = NewObject<UPondBossComponent>(Spawned, TEXT("PondBoss"));
        Spawned->AddInstanceComponent(BossComponent);
        BossComponent->RegisterComponent();
    }
    BossComponent->OnBossDefeated.AddUniqueDynamic(this, &ThisClass::HandleBossDefeated);
    RegisterEnemy(Spawned);
    OnBossSpawned.Broadcast(Spawned);
}

void AEnemyEncounter::HandleBossDefeated()
{
    if (bEncounterWon || bPlayerDefeated)
    {
        return;
    }
    bEncounterWon = true;
    SpawnDirector->Stop();
    GetWorldTimerManager().ClearTimer(PulseHandle);
    if (ULimbManagerComponent* Limbs = PlayerLimbs.Get())
    {
        Limbs->CancelPlacement();
    }
    if (ACharacter* Winner = Player.Get())
    {
        Winner->SetCanBeDamaged(false);
    }
    for (const auto& Pair : Enemies)
    {
        const ACharacter* Enemy = Pair.Value.Character.Get();
        if (AController* Controller = Enemy ? Enemy->GetController() : nullptr)
        {
            Controller->StopMovement();
        }
    }
    // Lets the boss death effect play before the screen covers the arena.
    GetWorldTimerManager().SetTimer(VictoryTimer, this, &ThisClass::ShowVictoryScreen, 1.2f);
    OnEncounterWon.Broadcast();
}

void AEnemyEncounter::ShowVictoryScreen()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (bShowVictoryScreen && PC && PC->IsLocalController() && !IsValid(DefeatWidget))
    {
        ArenaVision->Stop();
        ShowDefeatScreen(PC, true);
    }
}

void AEnemyEncounter::UpdateEnemy(ACharacter& Enemy, FEnemyState& State, ACharacter& Target, double Now)
{
    if (State.ResumeMoveAnimationAt > 0 && Now >= State.ResumeMoveAnimationAt)
    {
        State.ResumeMoveAnimationAt = 0;
        if (USkeletalMeshComponent* Visual = State.Visual.Get())
        {
            if (UAnimationAsset* Move = State.MoveAnimation.LoadSynchronous())
            {
                Visual->PlayAnimation(Move, true);
                Visual->SetPlayRate(1.f);
            }
        }
    }
    AController* Controller = Enemy.GetController();
    if (!Controller)
    {
        return;
    }
    if (AAIController* AI = Cast<AAIController>(Controller); AI && AI->GetFocusActor() != &Target
        && !Enemy.FindComponentByClass<UPondBossComponent>())
    {
        AI->SetFocus(&Target);
    }
    if (State.bNotifyCombatReady && Now >= State.NextAttackAt)
    {
        State.bNotifyCombatReady = false;
        IPondEnemy::Execute_OnPondCombatReady(&Enemy, State.VariantId);
        return;
    }
    // Larger bodies (bosses) keep the same reach, measured from their capsule edge.
    const UCapsuleComponent* Capsule = Enemy.GetCapsuleComponent();
    const float Reach = MeleeRange
        + FMath::Max(0.f, Capsule->GetScaledCapsuleRadius() - Capsule->GetUnscaledCapsuleRadius());
    const bool bInRange = IsInMelee(Enemy, Target, Reach);
    const float Windup = FMath::Max(.1f, WindupSeconds / State.AttackSpeedScale);
    if (State.StrikeAt > 0 && Now >= State.StrikeAt)
    {
        State.StrikeAt = 0;
        State.NextAttackAt = Now + FMath::Max(.1f, AttackCooldown / State.AttackSpeedScale);
        if (bInRange && Controller->LineOfSightTo(&Target))
        {
            UGameplayStatics::ApplyDamage(&Target, EnemyDamage * State.DamageScale, Controller, &Enemy, nullptr);
        }
        return;
    }
    if (State.StrikeAt > 0)
    {
        return;
    }
    if (bInRange && Controller->LineOfSightTo(&Target))
    {
        Controller->StopMovement();
        if (Now >= State.NextAttackAt)
        {
            State.StrikeAt = Now + Windup;
            if (USkeletalMeshComponent* Visual = State.Visual.Get())
            {
                if (UAnimationAsset* Attack = State.AttackAnimation.LoadSynchronous())
                {
                    const float AnimationSeconds = Windup + .2f;
                    Visual->PlayAnimation(Attack, false);
                    Visual->SetPlayRate(FMath::Max(.1f, Attack->GetPlayLength() / AnimationSeconds));
                    State.ResumeMoveAnimationAt = Now + AnimationSeconds;
                }
            }
#if ENABLE_DRAW_DEBUG
            if (bPrototypeAutoAttack && !ArenaVision->CanDrawWarnings())
            {
                const FVector Foot = Enemy.GetActorLocation() - FVector::UpVector *
                    (Enemy.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.f);
                DrawDebugCircle(GetWorld(), Foot, MeleeRange, 28, FColor::Red, false, Windup,
                    0, 2.f, FVector::ForwardVector, FVector::RightVector, false);
            }
#endif
            OnEnemyWindup.Broadcast(&Enemy, Windup);
        }
    }
    else if (Now >= State.NextMoveAt)
    {
        State.NextMoveAt = Now + .5;
        const FPondSpawnSettings& Settings = SpawnData ? SpawnData->Settings : SpawnSettings;
        const bool bGuarding = Now < State.HoldRouteUntil
            && FVector::DistSquared2D(Target.GetActorLocation(), State.ArrivalLocation) > FMath::Square(Settings.RouteGuardRadius);
        FVector Destination = bGuarding ? State.ArrivalLocation : Target.GetActorLocation();
        if (State.Surface == EPondSpawnSurface::Navigation || State.Surface == EPondSpawnSurface::Ground)
        {
            const ACharacter& DestinationCharacter = bGuarding ? Enemy : Target;
            Destination.Z -= DestinationCharacter.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        }
        if (!bGuarding || FVector::DistSquared2D(Enemy.GetActorLocation(), Destination) > FMath::Square(40.f))
        {
            MoveEnemy(Enemy, *Controller, Destination, bGuarding ? 30.f : Reach * .7f,
                State.Surface, bAllowDirectArenaMovement);
        }
        else
        {
            Controller->StopMovement();
        }
    }
}

int32 AEnemyEncounter::GetAutoAttackTargetLimit() const
{
    return PlayerLimbs.IsValid() ? FMath::Max(1, PlayerLimbs->GetFormLevel()) : 1;
}

float AEnemyEncounter::GetPlayerAttackRange() const
{
    const float Bonus = PlayerLimbs.IsValid() ? PlayerLimbs->GetLimbModifiers().AttackRange : 0.f;
    return FMath::Max(50.f, PlayerBaseAttackRange + Bonus);
}

void AEnemyEncounter::ShowArenaWarningCircle(FVector Center, float Radius, float Seconds)
{
    ArenaVision->ShowCircle(Center, Radius, Seconds);
}

void AEnemyEncounter::ShowArenaWarningLine(FVector Start, FVector End, float Seconds)
{
    ArenaVision->ShowLine(Start, End, Seconds);
}

void AEnemyEncounter::AutoAttack(ACharacter& Target, double Now)
{
    AController* PC = Target.GetController();
    if (!IsValid(PC))
    {
        return;
    }

    struct FAutoAttackCandidate
    {
        TWeakObjectPtr<ACharacter> Enemy;
        double DistanceSquared;
    };

    const FLimbStats Bonus = PlayerLimbs.IsValid() ? PlayerLimbs->GetLimbModifiers() : FLimbStats();
    const double RangeSquared = FMath::Square(GetPlayerAttackRange());
    const FVector Origin = Target.GetActorLocation();
    TArray<FAutoAttackCandidate, TInlineAllocator<24>> Candidates;
    for (const auto& Pair : Enemies)
    {
        if (ACharacter* Enemy = Pair.Value.Character.Get())
        {
            const double Distance = FVector::DistSquared(Enemy->GetActorLocation(), Origin);
            if (Distance <= RangeSquared)
            {
                Candidates.Add({ Enemy, Distance });
            }
        }
    }
    Candidates.Sort([](const FAutoAttackCandidate& A, const FAutoAttackCandidate& B)
    {
        return A.DistanceSquared < B.DistanceSquared;
    });

    int32 TargetsLeft = GetAutoAttackTargetLimit();
    const ELimbLifeForm Form = PlayerLimbs.IsValid()
        ? PlayerLimbs->ActiveLifeForm : ELimbLifeForm::Axolotl;
    bool bFacingAttackTarget = false;
    for (const FAutoAttackCandidate& Candidate : Candidates)
    {
        ACharacter* Enemy = Candidate.Enemy.Get();
        if (!Enemy || !Enemies.Contains(FObjectKey(Enemy)) || !PC->LineOfSightTo(Enemy))
        {
            continue;
        }
        const FVector Direction = (Enemy->GetActorLocation() - Origin).GetSafeNormal2D();
        const bool bDragon = Form == ELimbLifeForm::WaterDragon;
        const bool bBubble = Form == ELimbLifeForm::ShoreCrab;
        const float ProjectileSpeed = bBubble ? 720.f : 1000.f;
        const float Delay = Form == ELimbLifeForm::TreeFrog ? .17f
            : FVector::Dist2D(Origin, Enemy->GetActorLocation()) / ProjectileSpeed;
        if (!bFacingAttackTarget)
        {
            BeginAttackFacing(Target, Direction, bDragon ? 1.2f : .55f);
            bFacingAttackTarget = true;
        }
        TWeakObjectPtr<APondAttackVisual> AttackVisual;
        if (APondAttackVisual* Visual = GetWorld()->SpawnActor<APondAttackVisual>(
            Origin, FRotator::ZeroRotator))
        {
            const EPondAttackVisual Mode = bDragon ? EPondAttackVisual::DragonSpray
                : Form == ELimbLifeForm::TreeFrog ? EPondAttackVisual::ShortSpray
                : Form == ELimbLifeForm::ShoreCrab ? EPondAttackVisual::Bubble
                : EPondAttackVisual::Spit;
            Visual->Start(&Target, Direction, Mode, Delay, Enemy->GetActorLocation());
            AttackVisual = Visual;
        }
        if (bDragon)
        {
            DragonBreathDirection = Direction;
            DragonBreathEndAt = Now + 1.2;
            NextDragonBreathDamageAt = Now;
            NextPlayerAttackAt = Now + 1.55;
            break;
        }
        NextPlayerAttackAt = Now + 1.f / FMath::Max(.25f, 1.4f + Bonus.AttackSpeed);
        const float Damage = FMath::Max(1.f, 30.f + Bonus.Damage);
        TWeakObjectPtr<ACharacter> WeakEnemy(Enemy);
        TWeakObjectPtr<ACharacter> WeakTarget(&Target);
        TWeakObjectPtr<AController> WeakController(PC);
        FTimerHandle ImpactHandle;
        GetWorldTimerManager().SetTimer(ImpactHandle, [WeakEnemy, WeakTarget, WeakController, AttackVisual, Damage]
        {
            if (WeakEnemy.IsValid() && WeakTarget.IsValid() && WeakController.IsValid())
            {
                if (AttackVisual.IsValid())
                {
                    AttackVisual->BurstAt(WeakEnemy->GetActorLocation());
                }
                UGameplayStatics::ApplyDamage(WeakEnemy.Get(), Damage, WeakController.Get(),
                    WeakTarget.Get(), nullptr);
            }
        }, FMath::Max(.05f, Delay), false);
        if (--TargetsLeft == 0 || !IsValid(PC) || !IsValid(&Target))
        {
            break;
        }
    }
}

void AEnemyEncounter::BeginAttackFacing(ACharacter& Target, const FVector& Direction, float HoldSeconds)
{
    if (Direction.IsNearlyZero())
    {
        return;
    }
    UCharacterMovementComponent* Movement = Target.GetCharacterMovement();
    if (!Movement)
    {
        return;
    }
    if (!GetWorldTimerManager().IsTimerActive(AttackFacingTimer))
    {
        bPreviousOrientRotationToMovement = Movement->bOrientRotationToMovement;
    }
    Movement->bOrientRotationToMovement = false;
    bReturningToMovementFacing = false;
    AttackFacingRotation = Direction.Rotation();
    GetWorldTimerManager().SetTimer(AttackFacingTimer, this, &ThisClass::UpdateAttackFacing, 1.f / 30.f, true);
    GetWorldTimerManager().SetTimer(AttackFacingEndTimer, this, &ThisClass::FinishAttackFacing, HoldSeconds, false);
    UpdateAttackFacing();
}

void AEnemyEncounter::UpdateAttackFacing()
{
    ACharacter* Character = Player.Get();
    if (!Character)
    {
        CompleteAttackFacing();
        return;
    }
    float DesiredYaw = AttackFacingRotation.Yaw;
    if (bReturningToMovementFacing)
    {
        const FVector Velocity = Character->GetVelocity().GetSafeNormal2D();
        if (Velocity.IsNearlyZero())
        {
            CompleteAttackFacing();
            return;
        }
        DesiredYaw = Velocity.Rotation().Yaw;
    }
    constexpr float TurnDegreesPerSecond = 360.f;
    const float NewYaw = FMath::FixedTurn(Character->GetActorRotation().Yaw,
        DesiredYaw, TurnDegreesPerSecond / 30.f);
    Character->SetActorRotation(FRotator(0.f, NewYaw, 0.f));
    if (bReturningToMovementFacing && FMath::Abs(FMath::FindDeltaAngleDegrees(NewYaw, DesiredYaw)) < 2.f)
    {
        CompleteAttackFacing();
    }
}

void AEnemyEncounter::FinishAttackFacing()
{
    if (!GetWorldTimerManager().IsTimerActive(AttackFacingTimer))
    {
        return;
    }
    GetWorldTimerManager().ClearTimer(AttackFacingEndTimer);
    bReturningToMovementFacing = true;
    UpdateAttackFacing();
}

void AEnemyEncounter::CompleteAttackFacing()
{
    if (!GetWorldTimerManager().IsTimerActive(AttackFacingTimer))
    {
        return;
    }
    GetWorldTimerManager().ClearTimer(AttackFacingTimer);
    GetWorldTimerManager().ClearTimer(AttackFacingEndTimer);
    bReturningToMovementFacing = false;
    if (ACharacter* Character = Player.Get())
    {
        if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
        {
            Movement->bOrientRotationToMovement = bPreviousOrientRotationToMovement;
        }
    }
}

void AEnemyEncounter::UpdateDragonBreath(ACharacter& Target, double Now)
{
    AController* Controller = Target.GetController();
    if (!IsValid(Controller) || Now < NextDragonBreathDamageAt)
    {
        return;
    }
    NextDragonBreathDamageAt = Now + .15;
    const FVector Origin = Target.GetActorLocation();
    const float RangeSq = FMath::Square(GetPlayerAttackRange());
    const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(33.f));
    TArray<TWeakObjectPtr<ACharacter>> HitEnemies;
    for (const auto& Pair : Enemies)
    {
        ACharacter* Enemy = Pair.Value.Character.Get();
        if (!IsValid(Enemy))
        {
            continue;
        }
        const FVector Offset = Enemy->GetActorLocation() - Origin;
        const FVector Horizontal = Offset.GetSafeNormal2D();
        if (Offset.SizeSquared2D() <= RangeSq
            && FVector::DotProduct(Horizontal, DragonBreathDirection) >= CosHalfAngle
            && Controller->LineOfSightTo(Enemy))
        {
            HitEnemies.Add(Enemy);
        }
    }
    for (const TWeakObjectPtr<ACharacter>& Enemy : HitEnemies)
    {
        if (Enemy.IsValid())
        {
            UGameplayStatics::ApplyDamage(Enemy.Get(), 8.f, Controller, &Target, nullptr);
        }
    }
}

bool AEnemyEncounter::RemoveEnemy(const AActor* Enemy)
{
    FEnemyState State;
    if (!Enemies.RemoveAndCopyValue(FObjectKey(Enemy), State))
    {
        return false;
    }
    SpawnDirector->Release(State.ThreatId);
    return true;
}

void AEnemyEncounter::HandleDamageApplied(AActor* Target, AController* DamageInstigator, float Damage)
{
    const ACharacter* Character = Player.Get();
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!Target || !Character || !PC || !PC->IsLocalController() || PC->GetPawn() != Character)
    {
        return;
    }

    const bool bPlayerHit = Target == Character;
    if (!bPlayerHit && DamageInstigator != PC)
    {
        return;
    }
    if (!CombatFeedback)
    {
        CombatFeedback = CreateWidget<UPondCombatFeedbackWidget>(PC);
        if (!CombatFeedback || !CombatFeedback->AddToPlayerScreen(45))
        {
            CombatFeedback = nullptr;
            return;
        }
    }
    CombatFeedback->ShowDamage(*Target, Damage, bPlayerHit);
}

void AEnemyEncounter::HandleEnemyEndPlay(AActor* Enemy, EEndPlayReason::Type)
{
    RemoveEnemy(Enemy);
}

void AEnemyEncounter::HandleEnemyDeath(AActor* Enemy, AController* DamageInstigator, ACharacter* Character)
{
    if (!RemoveEnemy(Enemy))
    {
        return;
    }
    if (AController* Controller = Character->GetController())
    {
        Controller->StopMovement();
    }
    Character->GetCharacterMovement()->DisableMovement();
    Character->SetActorEnableCollision(false);
    Character->SetLifeSpan(.35f);
    if (EnemyDeathEffect && GetNetMode() != NM_DedicatedServer)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, EnemyDeathEffect, Character->GetActorLocation());
    }

    const int32 Award = Player.IsValid() && DamageInstigator && DamageInstigator == Player->GetController()
        ? FMath::Max(0, ExperiencePerKill) : 0;
    const int32 LevelBeforeAward = Level;
    Experience += Award;
    while (Experience >= RequiredExperience())
    {
        Experience -= RequiredExperience();
        ++Level;
        ++PendingUpgrades;
    }
    if (Level > LevelBeforeAward && PlayerLevelUpEffect && Player.IsValid() && GetNetMode() != NM_DedicatedServer)
    {
        const FVector Feet = Player->GetActorLocation() - FVector::UpVector * Player->GetSimpleCollisionHalfHeight();
        if (UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
            this, PlayerLevelUpEffect, Feet, FRotator::ZeroRotator, FVector(1.f), true, false))
        {
            Effect->SetForceSolo(true);
            Effect->SetTickableWhenPaused(true);
            Effect->Activate(true);
        }
    }
    OnEnemyDefeated.Broadcast(Enemy, Award);
    if (Award > 0)
    {
        OnProgressChanged.Broadcast(Level, Experience, RequiredExperience());
#if ENABLE_DRAW_DEBUG
        if (bPrototypeAutoAttack && GEngine)
        {
            GEngine->AddOnScreenDebugMessage(88713, 3.f, FColor::Green,
                FString::Printf(TEXT("+%d XP  |  Lv.%d  |  %d/%d XP"), Award, Level, Experience, RequiredExperience()));
        }
#endif
    }
}

void AEnemyEncounter::HandlePlayerDeath(AActor* Actor, AController*)
{
    ACharacter* Defeated = Player.Get();
    if (Actor != Defeated || !IsValid(Defeated) || bPlayerDefeated || bEncounterWon)
    {
        return;
    }
    bPlayerDefeated = true;
    SpawnDirector->Stop();
    ArenaVision->Stop();
    GetWorldTimerManager().ClearTimer(PulseHandle);
    if (ULimbManagerComponent* Limbs = PlayerLimbs.Get())
    {
        Limbs->CancelPlacement();
    }
    Defeated->GetCharacterMovement()->StopMovementImmediately();
    Defeated->GetCharacterMovement()->DisableMovement();
    Defeated->SetActorEnableCollision(false);
    Defeated->SetCanBeDamaged(false);
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (PC && PC->GetCharacter() != Defeated)
    {
        PC = nullptr;
    }
    if (PC)
    {
        PC->StopMovement();
        PC->SetIgnoreMoveInput(true);
        PC->SetIgnoreLookInput(true);
    }
    for (const auto& Pair : Enemies)
    {
        const ACharacter* Enemy = Pair.Value.Character.Get();
        if (AController* Controller = Enemy ? Enemy->GetController() : nullptr)
        {
            Controller->StopMovement();
        }
    }
    if (bShowDefeatScreen && PC && PC->IsLocalController())
    {
        ShowDefeatScreen(PC);
    }
    OnPlayerDefeated.Broadcast();
}

void AEnemyEncounter::ShowDefeatScreen(APlayerController* Controller, bool bVictory)
{
    UEnemyDefeatWidget* Screen = CreateWidget<UEnemyDefeatWidget>(Controller);
    if (Screen && bVictory)
    {
        Screen->SetVictory();
    }
    if (Screen && Screen->AddToPlayerScreen(100))
    {
        DefeatWidget = Screen;
        Screen->ActivateDefeatInput();
    }
}

bool AEnemyEncounter::IsDefeatScreenVisible() const
{
    return IsValid(DefeatWidget) && DefeatWidget->IsInViewport();
}

int32 AEnemyEncounter::RequiredExperience() const
{
    return FMath::Max(1, StartingExperienceRequired + (Level - 1) * ExperienceGrowth);
}

// Development shortcut: queue the same upgrade consumed by Pulse after a normal level-up.
bool AEnemyEncounter::DebugAdvanceLevel()
{
#if !UE_BUILD_SHIPPING
    if (!HasAuthority() || bPlayerDefeated || UGameplayStatics::IsGamePaused(this) ||
        (!Player.IsValid() && !ConnectPlayer()) || !PlayerLimbs.IsValid() || PlayerLimbs->IsUpgradeOpen())
        return false;
    ++Level;
    ++PendingUpgrades;
    OnProgressChanged.Broadcast(Level, Experience, RequiredExperience());
    return true;
#else
    return false;
#endif
}
