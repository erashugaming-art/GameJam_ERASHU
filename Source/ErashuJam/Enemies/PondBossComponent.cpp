#include "PondBossComponent.h"

#include "EnemyEncounter.h"
#include "EnemyEncounterSubsystem.h"
#include "EnemyHealthLink.h"
#include "PondBossHealthWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float RegisterRetrySeconds = .25f;
constexpr float FillUpdateSeconds = 1.f / 30.f;
// The engine cylinder is 100 units wide and 100 units tall.
constexpr float DiscMeshRadius = 50.f;
constexpr float DiscThickness = .02f;
}

UPondBossComponent::UPondBossComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    BossName = NSLOCTEXT("Pond", "DefaultBossName", "Gölet Hükümdarı");
    static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Material(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    DiscMesh = Cylinder.Get();
    DefaultMaterial = Material.Get();
}

const FEncounterEnemyVariant& UPondBossComponent::GetBossVariant() const
{
    Variant.Id = TEXT("Boss");
    Variant.Tier = EPondEnemyTier::Three;
    Variant.HealthScale = HealthScale;
    Variant.DamageScale = DamageScale;
    Variant.SpeedScale = SpeedScale;
    Variant.AttackSpeedScale = AttackSpeedScale;
    Variant.MarkerMesh = nullptr;
    return Variant;
}

void UPondBossComponent::BeginPlay()
{
    Super::BeginPlay();
    ACharacter* Owner = Cast<ACharacter>(GetOwner());
    if (!Owner)
    {
        UE_LOG(LogTemp, Warning, TEXT("Pond Boss on %s needs a Character owner"), *GetNameSafe(GetOwner()));
        return;
    }
    // Grow upwards so the larger capsule does not sink into the floor.
    const float HalfHeightBefore = Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    Owner->SetActorScale3D(Owner->GetActorScale3D() * FMath::Max(.1f, BodyScale));
    Owner->AddActorWorldOffset(FVector(0, 0, Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - HalfHeightBefore));
    if (GetNetMode() != NM_DedicatedServer)
    {
        AreaOuter = MakeDisc(TEXT("BossAreaOuter"), AreaOuterColor);
        AreaFill = MakeDisc(TEXT("BossAreaFill"), AreaFillColor);
    }
    if (Owner->HasAuthority())
    {
        // The encounter may begin play after this actor, so keep trying until it accepts the boss.
        GetWorld()->GetTimerManager().SetTimer(RegisterTimer, this, &ThisClass::TryRegister, RegisterRetrySeconds, true, 0.f);
    }
}

void UPondBossComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Shutdown();
    if (UEnemyHealthLink* Link = Health.Get())
    {
        Link->OnDamageApplied.RemoveAll(this);
        Link->OnDied.RemoveAll(this);
    }
    if (AEnemyEncounter* Active = Encounter.Get())
    {
        Active->OnPlayerDefeated.RemoveDynamic(this, &ThisClass::HandlePlayerDefeated);
    }
    Super::EndPlay(Reason);
}

UStaticMeshComponent* UPondBossComponent::MakeDisc(const TCHAR* Name, const FLinearColor& Color)
{
    UMaterialInterface* Base = AreaMaterial ? AreaMaterial.Get() : DefaultMaterial.Get();
    if (!DiscMesh || !Base)
    {
        return nullptr;
    }
    AActor* Owner = GetOwner();
    UStaticMeshComponent* Disc = NewObject<UStaticMeshComponent>(Owner, Name);
    Disc->SetupAttachment(Owner->GetRootComponent());
    Disc->SetUsingAbsoluteLocation(true);
    Disc->SetUsingAbsoluteRotation(true);
    Disc->SetUsingAbsoluteScale(true);
    Disc->SetStaticMesh(DiscMesh);
    Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Disc->SetGenerateOverlapEvents(false);
    Disc->SetCanEverAffectNavigation(false);
    Disc->SetCastShadow(false);
    Disc->SetHiddenInGame(true);
    Owner->AddInstanceComponent(Disc);
    Disc->RegisterComponent();
    if (UMaterialInstanceDynamic* Tint = Disc->CreateDynamicMaterialInstance(0, Base))
    {
        Tint->SetVectorParameterValue(TEXT("Color"), Color);
    }
    return Disc;
}

void UPondBossComponent::TryRegister()
{
    UEnemyEncounterSubsystem* Subsystem = GetWorld()->GetSubsystem<UEnemyEncounterSubsystem>();
    AEnemyEncounter* Active = Subsystem ? Subsystem->GetActiveEncounter() : nullptr;
    ACharacter* Boss = Cast<ACharacter>(GetOwner());
    if (!Active || !Active->RegisterExistingEnemy(Boss))
    {
        return;
    }
    UEnemyHealthLink* Link = Boss->FindComponentByClass<UEnemyHealthLink>();
    if (!Link || Link->IsDead())
    {
        return;
    }
    GetWorld()->GetTimerManager().ClearTimer(RegisterTimer);
    Encounter = Active;
    Health = Link;
    bActive = true;
    Link->OnDamageApplied.AddUObject(this, &ThisClass::HandleDamageApplied);
    Link->OnDied.AddUObject(this, &ThisClass::HandleDied);
    Active->OnPlayerDefeated.AddUniqueDynamic(this, &ThisClass::HandlePlayerDefeated);

    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (bShowHealthBar && PC && PC->IsLocalController())
    {
        HealthBar = CreateWidget<UPondBossHealthWidget>(PC);
        if (HealthBar && HealthBar->AddToPlayerScreen(30))
        {
            HealthBar->SetBossName(BossName);
            RefreshHealthBar();
        }
        else
        {
            HealthBar = nullptr;
        }
    }
    ScheduleAreaAttack(FirstAreaAttackDelay);
}

void UPondBossComponent::ScheduleAreaAttack(float Delay)
{
    if (!bActive)
    {
        return;
    }
    if (Delay <= 0.f)
    {
        BeginAreaAttack();
        return;
    }
    GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &ThisClass::BeginAreaAttack, Delay);
}

void UPondBossComponent::TriggerAreaAttack()
{
    if (bActive && !GetWorld()->GetTimerManager().IsTimerActive(ImpactTimer))
    {
        GetWorld()->GetTimerManager().ClearTimer(AttackTimer);
        BeginAreaAttack();
    }
}

FVector UPondBossComponent::FindGround(const ACharacter& Target) const
{
    const float HalfHeight = Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Start = Target.GetActorLocation();
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PondBossArea), false);
    Params.AddIgnoredActor(&Target);
    Params.AddIgnoredActor(GetOwner());
    if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Start - FVector(0, 0, HalfHeight + 400.f), ECC_Visibility, Params))
    {
        return Hit.ImpactPoint;
    }
    return Start - FVector(0, 0, HalfHeight);
}

void UPondBossComponent::BeginAreaAttack()
{
    AEnemyEncounter* Active = Encounter.Get();
    const ACharacter* Boss = Cast<ACharacter>(GetOwner());
    ACharacter* Target = Active ? Active->GetPlayerCharacter() : nullptr;
    if (!bActive || !Active || !Boss)
    {
        return;
    }
    if (!Target || Active->IsPlayerDefeated()
        || FVector::DistSquared2D(Boss->GetActorLocation(), Target->GetActorLocation()) > FMath::Square(AreaCastDistance))
    {
        StrikesLeft = 0;
        ScheduleAreaAttack(1.f);
        return;
    }
    if (StrikesLeft <= 0)
    {
        StrikesLeft = FMath::Max(1, AreaStrikesPerAttack);
    }

    AreaCenter = FindGround(*Target);
    const FVector Lead = (Target->GetVelocity() * AreaLeadSeconds).GetClampedToMaxSize2D(AreaRadius * .5f);
    AreaCenter += FVector(Lead.X, Lead.Y, 0.f);
    AreaStartedAt = GetWorld()->GetTimeSeconds();
    const float Scale = AreaRadius / DiscMeshRadius;
    if (AreaOuter)
    {
        AreaOuter->SetWorldLocationAndRotation(AreaCenter + FVector(0, 0, 1.f), FRotator::ZeroRotator);
        AreaOuter->SetWorldScale3D(FVector(Scale, Scale, DiscThickness));
    }
    if (AreaFill)
    {
        AreaFill->SetWorldLocationAndRotation(AreaCenter + FVector(0, 0, 2.5f), FRotator::ZeroRotator);
    }
    UpdateAreaFill();
    SetAreaVisible(true);

    FTimerManager& Timers = GetWorld()->GetTimerManager();
    Timers.SetTimer(FillTimer, this, &ThisClass::UpdateAreaFill, FillUpdateSeconds, true);
    Timers.SetTimer(ImpactTimer, this, &ThisClass::ResolveAreaAttack, AreaWarningSeconds);
    // Keeps the strike readable through the arena fog.
    Active->ShowArenaWarningCircle(AreaCenter, AreaRadius, AreaWarningSeconds);
    OnAreaAttackWarning.Broadcast(AreaCenter, AreaRadius, AreaWarningSeconds);
}

void UPondBossComponent::UpdateAreaFill()
{
    if (!AreaFill)
    {
        return;
    }
    const float Alpha = FMath::Clamp(float(GetWorld()->GetTimeSeconds() - AreaStartedAt) / AreaWarningSeconds, .05f, 1.f);
    const float Scale = AreaRadius * Alpha / DiscMeshRadius;
    AreaFill->SetWorldScale3D(FVector(Scale, Scale, DiscThickness));
}

void UPondBossComponent::ResolveAreaAttack()
{
    GetWorld()->GetTimerManager().ClearTimer(FillTimer);
    SetAreaVisible(false);
    AEnemyEncounter* Active = Encounter.Get();
    ACharacter* Boss = Cast<ACharacter>(GetOwner());
    ACharacter* Target = Active ? Active->GetPlayerCharacter() : nullptr;
    if (!bActive || !Active || !Boss)
    {
        return;
    }

    bool bHit = false;
    if (Target && !Active->IsPlayerDefeated())
    {
        const UCapsuleComponent* Capsule = Target->GetCapsuleComponent();
        const FVector Feet = Target->GetActorLocation() - FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight());
        bHit = FVector::DistSquared2D(Feet, AreaCenter) <= FMath::Square(AreaRadius + Capsule->GetScaledCapsuleRadius())
            && FMath::Abs(Feet.Z - AreaCenter.Z) <= Capsule->GetScaledCapsuleHalfHeight() + 60.f;
        if (bHit && AreaDamage > 0.f)
        {
            UGameplayStatics::ApplyDamage(Target, AreaDamage, Boss->GetController(), Boss, nullptr);
        }
    }
    OnAreaAttackImpact.Broadcast(AreaCenter, AreaRadius, bHit);
    --StrikesLeft;
    ScheduleAreaAttack(StrikesLeft > 0 ? AreaFollowUpDelay : AreaAttackInterval);
}

void UPondBossComponent::SetAreaVisible(bool bVisible)
{
    if (AreaOuter)
    {
        AreaOuter->SetHiddenInGame(!bVisible);
    }
    if (AreaFill)
    {
        AreaFill->SetHiddenInGame(!bVisible);
    }
}

void UPondBossComponent::RefreshHealthBar()
{
    float Current = 0.f;
    float Max = 0.f;
    if (HealthBar && Health.IsValid() && Health->GetHealth(Current, Max))
    {
        HealthBar->SetHealth(Current, Max);
    }
}

void UPondBossComponent::Shutdown()
{
    bActive = false;
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearAllTimersForObject(this);
    }
    SetAreaVisible(false);
    if (HealthBar)
    {
        HealthBar->RemoveFromParent();
        HealthBar = nullptr;
    }
}

void UPondBossComponent::HandleDamageApplied(AActor*, AController*, float)
{
    RefreshHealthBar();
}

void UPondBossComponent::HandleDied(AActor*, AController*)
{
    Shutdown();
    OnBossDefeated.Broadcast();
}

void UPondBossComponent::HandlePlayerDefeated()
{
    Shutdown();
}
