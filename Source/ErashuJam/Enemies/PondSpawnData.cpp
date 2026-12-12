#include "PondSpawnData.h"

#include "Animation/AnimationAsset.h"
#include "Engine/SkeletalMesh.h"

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
    TArray<FEncounterEnemyVariant> Result = {
        {TEXT("Chaser"), 1, 1.f, 1.f, 1.f, Family::Fish, Tier::One, Role::Pursuer,
            Surface::Navigation},
        {TEXT("ShoreGuard"), 1, 1.f, .85f, 1.f, Family::Crayfish, Tier::One, Role::RouteHolder,
            Surface::Navigation},
        {TEXT("Runner"), 2, .75f, 1.55f, .75f, Family::WaterInsect, Tier::Two, Role::Pursuer,
            Surface::Navigation},
        {TEXT("Bruiser"), 2, 1.6f, .75f, 1.25f, Family::Crayfish, Tier::Two, Role::RouteHolder,
            Surface::Navigation},
        {TEXT("Heron"), 4, 2.2f, .9f, 1.5f, Family::Heron, Tier::Three, Role::Pursuer,
            Surface::Navigation},
        {TEXT("RingBeetle"), 2, .85f, 1.3f, .85f, Family::WaterInsect, Tier::Two, Role::Pursuer,
            Surface::Navigation},
        {TEXT("LogCrayfish"), 2, 1.4f, .8f, 1.2f, Family::Crayfish, Tier::Two, Role::RouteHolder,
            Surface::Navigation}
    };
    const auto SetVisual = [&Result](int32 Index, const TCHAR* Mesh, const TCHAR* Animation,
        const TCHAR* Attack = nullptr)
    {
        Result[Index].VisualMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Mesh));
        Result[Index].LoopAnimation = TSoftObjectPtr<UAnimationAsset>(FSoftObjectPath(Animation));
        if (Attack)
        {
            Result[Index].AttackAnimation = TSoftObjectPtr<UAnimationAsset>(FSoftObjectPath(Attack));
        }
    };
    SetVisual(0,
        TEXT("/Game/Developers/Caner/Enemies/Boceks/1-SuBoceği-animated/SkeletalMeshes/1-SuBoceği-animated.1-SuBoceği-animated"),
        TEXT("/Game/Developers/Caner/Enemies/Boceks/1-SuBoceği-animated/SkeletalMeshes/1-SuBoceği-animatedWalk.1-SuBoceği-animatedWalk"),
        TEXT("/Game/Developers/Caner/Enemies/Boceks/1-SuBoceği-animated/SkeletalMeshes/1-SuBoceği-animatedBite.1-SuBoceği-animatedBite"));
    SetVisual(1,
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/1__Kızıl_Kerevit-animated/SkeletalMeshes/1__Kızıl_Kerevit-animated.1__Kızıl_Kerevit-animated"),
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/1__Kızıl_Kerevit-animated/SkeletalMeshes/1__Kızıl_Kerevit-animatedSneak.1__Kızıl_Kerevit-animatedSneak"),
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/1__Kızıl_Kerevit-animated/SkeletalMeshes/1__Kızıl_Kerevit-animatedAttack.1__Kızıl_Kerevit-animatedAttack"));
    SetVisual(2,
        TEXT("/Game/Developers/Caner/Enemies/Boceks/2-DalgıcBocek-animated/SkeletalMeshes/2-DalgıcBocek-animated.2-DalgıcBocek-animated"),
        TEXT("/Game/Developers/Caner/Enemies/Boceks/2-DalgıcBocek-animated/SkeletalMeshes/2-DalgıcBocek-animated_Anim.2-DalgıcBocek-animated_Anim"));
    SetVisual(3,
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/2__Kaya_Kereviti-animated/SkeletalMeshes/2__Kaya_Kereviti-animated.2__Kaya_Kereviti-animated"),
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/2__Kaya_Kereviti-animated/SkeletalMeshes/2__Kaya_Kereviti-animatedRun.2__Kaya_Kereviti-animatedRun"),
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/2__Kaya_Kereviti-animated/SkeletalMeshes/2__Kaya_Kereviti-animatedAttack.2__Kaya_Kereviti-animatedAttack"));
    SetVisual(4,
        TEXT("/Game/Developers/Caner/Enemies/Balikcils/1__Küçük_Balıkçıl_Animated/SkeletalMeshes/1__Küçük_Balıkçıl_Animated.1__Küçük_Balıkçıl_Animated"),
        TEXT("/Game/Developers/Caner/Enemies/Balikcils/1__Küçük_Balıkçıl_Animated/SkeletalMeshes/1__Küçük_Balıkçıl_AnimatedWalk.1__Küçük_Balıkçıl_AnimatedWalk"),
        TEXT("/Game/Developers/Caner/Enemies/Balikcils/1__Küçük_Balıkçıl_Animated/SkeletalMeshes/1__Küçük_Balıkçıl_AnimatedHop.1__Küçük_Balıkçıl_AnimatedHop"));
    SetVisual(5,
        TEXT("/Game/Developers/Caner/Enemies/Boceks/3-HalkaBocegi-animated/SkeletalMeshes/3-HalkaBocegi-animated.3-HalkaBocegi-animated"),
        TEXT("/Game/Developers/Caner/Enemies/Boceks/3-HalkaBocegi-animated/SkeletalMeshes/3-HalkaBocegi-animated_Anim.3-HalkaBocegi-animated_Anim"));
    SetVisual(6,
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/3__Kütük_Kereviti-animated/SkeletalMeshes/3__Kütük_Kereviti-animated.3__Kütük_Kereviti-animated"),
        TEXT("/Game/Developers/Caner/Enemies/Kerevits/Anim/3__Kütük_Kereviti-animated/SkeletalMeshes/3__Kütük_Kereviti-animated_Anim.3__Kütük_Kereviti-animated_Anim"));
    return Result;
}

UPondSpawnData::UPondSpawnData()
    : Variants(MakeDefaultPondVariants())
{
}
