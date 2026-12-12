#include "PondSpawnLocations.h"

#include "Components/CapsuleComponent.h"
#include "EnemyEncounterSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "NavigationSystem.h"
#include "PondSpawnPoint.h"

FPondSpawnLocations::FPondSpawnLocations(UWorld& InWorld, const ACharacter& InPlayer, float InMinDistance,
    float InMaxDistance, bool bInCompatibility)
    : World(InWorld), Player(InPlayer),
      PlayerFeet(Player.GetActorLocation() - FVector::UpVector * Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
      MinDistance(FMath::Max(1.f, InMinDistance)), MaxDistance(FMath::Max(MinDistance, InMaxDistance)),
      bCompatibility(bInCompatibility)
{
}

TArray<FPondEntry> FPondSpawnLocations::MakeEntries() const
{
    TArray<FPondEntry> Entries;
    const UEnemyEncounterSubsystem* Subsystem = World.GetSubsystem<UEnemyEncounterSubsystem>();
    if (Subsystem && Subsystem->UsesAuthoredPoints())
    {
        for (const TWeakObjectPtr<APondSpawnPoint>& Ref : Subsystem->GetPoints())
        {
            if (const APondSpawnPoint* Point = Ref.Get(); Point && !Point->Route.IsNone())
            {
                Entries.Add({Ref, Point->GetActorLocation(), FVector::ZeroVector, Point->Route, true});
            }
        }
        return Entries;
    }

    if (bCompatibility)
    {
        constexpr int32 Directions = 8;
        for (int32 Direction = 0; Direction < Directions; ++Direction)
        {
            const FName Route(TEXT("LegacyEntry"), Direction + 1);
            for (float LaneOffset : {-.32f, 0.f, .32f})
            {
                const float Angle = 2.f * PI * (Direction + LaneOffset) / Directions;
                const FVector Heading(FMath::Cos(Angle), FMath::Sin(Angle), 0);
                for (float Fraction : {.02f, .17f, .41f, .72f})
                {
                    const FVector Origin = PlayerFeet + Heading * FMath::Lerp(MinDistance, MaxDistance, Fraction);
                    Entries.Add({{}, Origin, FVector::ZeroVector, Route, false});
                }
            }
        }
    }
    return Entries;
}

bool FPondSpawnLocations::FindFloor(const FVector& Origin, FVector& Floor) const
{
    FHitResult Hit;
    if (!World.LineTraceSingleByObjectType(Hit, Origin + FVector(0, 0, 120), Origin - FVector(0, 0, 180),
        FCollisionObjectQueryParams(ECC_WorldStatic)) || Hit.ImpactNormal.Z < .65)
    {
        return false;
    }
    Floor = Hit.ImpactPoint;
    return true;
}

bool FPondSpawnLocations::GetNavFloor(const FVector& Origin, const ACharacter& Agent, FVector& Floor, bool bLeaving) const
{
    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
    const FNavAgentProperties& Props = Agent.GetNavAgentPropertiesRef();
    const ANavigationData* Data = Navigation ? Navigation->GetNavDataForProps(Props) : nullptr;
    FNavLocation NavPoint, NavPlayer;
    const FVector Extent(60, 60, 180);
    if (!Data || !Navigation->ProjectPointToNavigation(Origin, NavPoint, Extent, Data)
        || !Navigation->ProjectPointToNavigation(PlayerFeet, NavPlayer, Extent, Data))
    {
        return false;
    }

    FPathFindingQuery Query(&Player, *Data, bLeaving ? NavPlayer.Location : NavPoint.Location,
        bLeaving ? NavPoint.Location : NavPlayer.Location);
    Query.SetAllowPartialPaths(false);
    if (!Navigation->TestPathSync(Query))
    {
        return false;
    }
    // The navmesh may sit above geometry. Place the capsule on the actual floor.
    return FindFloor(NavPoint.Location, Floor);
}

bool FPondSpawnLocations::Resolve(FPondEntry& Entry, const FEncounterEnemyVariant& Variant,
    const ACharacter& Defaults) const
{
    const APondSpawnPoint* Point = Entry.Point.Get();
    if ((Entry.bAuthored && !Point) || (!Point && !Variant.RequiredRegion.IsNone()))
    {
        return false;
    }
    if (Point)
    {
        if (!Point->bAllowSpawn || Point->Route != Entry.Route
            || (!Point->Families.IsEmpty() && !Point->Families.Contains(Variant.Family))
            || (!Point->Surfaces.IsEmpty() && !Point->Surfaces.Contains(Variant.Surface))
            || (!Variant.RequiredRegion.IsNone() && Point->Region != Variant.RequiredRegion))
        {
            return false;
        }
        Entry.Origin = Point->GetActorLocation();
    }

    const double OriginDistance = FVector::Dist2D(PlayerFeet, Entry.Origin);
    const float ProjectionTolerance = Variant.Surface == EPondSpawnSurface::Navigation ? 85.f : 0.f;
    if (OriginDistance < MinDistance - ProjectionTolerance || OriginDistance > MaxDistance + ProjectionTolerance)
    {
        return false;
    }

    const UCapsuleComponent* Capsule = Defaults.GetCapsuleComponent();
    const FNavAgentProperties& Props = Defaults.GetNavAgentPropertiesRef();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
    FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);
    const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(PondSpawnSpace), false);
    FVector Floor;
    switch (Variant.Surface)
    {
        case EPondSpawnSurface::Navigation:
            if (!GetNavFloor(Entry.Origin, Defaults, Floor, false)
                && (Entry.bAuthored || !bCompatibility || !FindFloor(Entry.Origin, Floor)))
            {
                return false;
            }
            break;
        case EPondSpawnSurface::Ground:
            if (!FindFloor(Entry.Origin, Floor))
            {
                return false;
            }
            break;
        case EPondSpawnSurface::Water:
            if (!Props.bCanSwim || !Point || !Point->WaterVolume || !Point->WaterVolume->bWaterVolume
                || !Point->WaterVolume->EncompassesPoint(Entry.Origin, 0.f))
            {
                return false;
            }
            Entry.Location = Entry.Origin;
            break;
        case EPondSpawnSurface::Air:
            if (!Point || !Props.bCanFly)
            {
                return false;
            }
            Entry.Location = Entry.Origin;
            break;
    }

    if (Variant.Surface == EPondSpawnSurface::Navigation || Variant.Surface == EPondSpawnSurface::Ground)
    {
        const UCharacterMovementComponent* Movement = Defaults.GetCharacterMovement();
        const FVector Center = Floor + FVector(0, 0, HalfHeight);
        const FVector Step(0, 0, FMath::Max(4.f, Movement->MaxStepHeight));
        FHitResult Contact;
        if (!World.SweepSingleByChannel(Contact, Center + Step, Center - FVector(0, 0, 6), FQuat::Identity,
            Channel, Shape, Params, Responses) || Contact.bStartPenetrating || !Movement->IsWalkable(Contact))
        {
            return false;
        }
        Entry.Location = Contact.Location + FVector(0, 0, 3);
    }

    const double Distance = FVector::DistSquared2D(PlayerFeet, Entry.Location);
    return Distance >= FMath::Square(MinDistance) && Distance <= FMath::Square(MaxDistance)
        && !World.OverlapBlockingTestByChannel(Entry.Location, FQuat::Identity, Channel, Shape, Params, Responses);
}

bool FPondSpawnLocations::HasGroundExit(const FVector& Exit) const
{
    FVector Previous = PlayerFeet;
    const UCapsuleComponent* Capsule = Player.GetCapsuleComponent();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FVector Height(0, 0, HalfHeight + 5.f);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(PondEscape), false, &Player);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(PlayerFeet, Exit) / 160.f), 1, 16);
    const double StepFraction = 1. / Steps;
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        FVector Floor;
        if (!FindFloor(FMath::Lerp(PlayerFeet, Exit, Step * StepFraction), Floor)
            || FMath::Abs(Floor.Z - Previous.Z) > Player.GetCharacterMovement()->MaxStepHeight
            || World.SweepTestByChannel(Previous + Height, Floor + Height, FQuat::Identity,
                Capsule->GetCollisionObjectType(), Shape, Params, Responses))
        {
            return false;
        }
        Previous = Floor;
    }
    return true;
}

bool FPondSpawnLocations::HasEscape(const TArray<FPondEntry>& Entries, const TSet<FName>& Occupied) const
{
    for (const FPondEntry& Entry : Entries)
    {
        if (Occupied.Contains(Entry.Route))
        {
            continue;
        }
        if (const bool* Cached = EscapeReachability.Find(Entry.Route))
        {
            if (*Cached)
            {
                return true;
            }
            continue;
        }

        bool bReachable = false;
        for (const FPondEntry& Anchor : Entries)
        {
            if (Anchor.Route != Entry.Route)
            {
                continue;
            }
            const APondSpawnPoint* Point = Anchor.Point.Get();
            if (Anchor.bAuthored && (!Point || !Point->bEscapeAnchor))
            {
                continue;
            }
            const FVector Exit = Point ? Point->GetActorLocation() : Anchor.Origin;
            FVector Floor;
            const float EscapeDistance = Point
                ? FMath::Max(125.f, 2.f * Player.GetCapsuleComponent()->GetScaledCapsuleRadius()) : MinDistance;
            if (FVector::DistSquared2D(PlayerFeet, Exit) >= FMath::Square(EscapeDistance)
                && (GetNavFloor(Exit, Player, Floor, true) || ((!Point || Point->bAllowGroundEscape) && HasGroundExit(Exit))))
            {
                bReachable = true;
                break;
            }
        }
        EscapeReachability.Add(Entry.Route, bReachable);
        if (bReachable)
        {
            return true;
        }
    }
    return false;
}
