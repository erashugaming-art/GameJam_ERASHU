#include "PondSpawnData.h"

#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

FPondSpawnSettings::FPondSpawnSettings()
{
    using Tier = EPondEnemyTier;
    using Role = EPondEnemyRole;
    Waves = {{5, Tier::One}, {6, Tier::Two}, {7, Tier::Two}, {8, Tier::Three}};
    const FPondSpawnSlot Pursuer{Tier::One, Role::Pursuer, {}};
    const FPondSpawnSlot Guard{Tier::One, Role::RouteHolder, {}};
    const FPondSpawnSlot Runner{Tier::Two, Role::Pursuer, {}};
    const FPondSpawnSlot Bruiser{Tier::Two, Role::RouteHolder, {}};
    Phases = {
        {4.f, .75f, 1.1f, {{1, {Pursuer, Guard, Pursuer}}, {1, {Pursuer, Guard}}, {1, {Pursuer}}}},
        {14.f, 1.f, 1.45f, {{2, {Runner, Guard}}, {1, {Pursuer, Guard}}, {1, {Pursuer, Pursuer}},
            {1, {Pursuer}}}, true},
        {12.f, 1.7f, 2.2f, {{4, {{Tier::Three, Role::Pursuer, {}}}}, {2, {Runner, Bruiser}},
            {1, {Pursuer, Pursuer}}, {1, {Guard}}}},
        {4.f, 0.f, 0.f, {}}
    };
}

int32 FPondSpawnSettings::GetCost(EPondEnemyTier Tier) const
{
    switch (Tier)
    {
        case EPondEnemyTier::Two: return FMath::Max(1, TierTwoCost);
        case EPondEnemyTier::Three: return FMath::Max(1, TierThreeCost);
        default: return FMath::Max(1, TierOneCost);
    }
}

TArray<FEncounterEnemyVariant> MakeDefaultPondVariants()
{
    using Family = EPondEnemyFamily;
    using Tier = EPondEnemyTier;
    using Role = EPondEnemyRole;
    using Surface = EPondSpawnSurface;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    return {
        {TEXT("Chaser"), 1, 1.f, 1.f, 1.f, Family::Fish, Tier::One, Role::Pursuer,
            Surface::Navigation, {}, {}, Sphere.Object},
        {TEXT("ShoreGuard"), 1, 1.f, .85f, 1.f, Family::Crayfish, Tier::One, Role::RouteHolder,
            Surface::Navigation, {}, {}, Cube.Object},
        {TEXT("Runner"), 2, .75f, 1.55f, .75f, Family::WaterInsect, Tier::Two, Role::Pursuer,
            Surface::Navigation, {}, {}, Cone.Object, FRotator(70, 25, 0), FVector(.45f, .45f, .6f)},
        {TEXT("Bruiser"), 2, 1.6f, .75f, 1.25f, Family::Crayfish, Tier::Two, Role::RouteHolder,
            Surface::Navigation, {}, {}, Cylinder.Object, FRotator(90, -25, 0), FVector(.32f, .32f, .62f)},
        {TEXT("Heron"), 4, 2.2f, .9f, 1.5f, Family::Heron, Tier::Three, Role::Pursuer,
            Surface::Navigation, {}, {}, Cube.Object, FRotator(30, 45, 30), FVector(.52f)}
    };
}

UPondSpawnData::UPondSpawnData()
    : Variants(MakeDefaultPondVariants())
{
}
