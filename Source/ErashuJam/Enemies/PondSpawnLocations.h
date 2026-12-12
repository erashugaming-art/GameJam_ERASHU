#pragma once

#include "CoreMinimal.h"
#include "PondSpawnData.h"

class APondSpawnPoint;
class UWorld;
class ACharacter;

struct FPondEntry
{
    TWeakObjectPtr<APondSpawnPoint> Point;
    FVector Origin = FVector::ZeroVector;
    FVector Location = FVector::ZeroVector;
    FName Route;
    bool bAuthored = false;
};

class FPondSpawnLocations
{
public:
    FPondSpawnLocations(UWorld& InWorld, const ACharacter& InPlayer, float InMinDistance,
        float InMaxDistance, bool bInCompatibility);
    TArray<FPondEntry> MakeEntries() const;
    bool Resolve(FPondEntry& Entry, const FEncounterEnemyVariant& Variant, const ACharacter& Defaults) const;
    bool HasEscape(const TArray<FPondEntry>& Entries, const TSet<FName>& Occupied) const;

private:
    UWorld& World;
    const ACharacter& Player;
    const FVector PlayerFeet;
    const float MinDistance;
    const float MaxDistance;
    const bool bCompatibility;
    mutable TMap<FName, bool> EscapeReachability;

    bool FindFloor(const FVector& Origin, FVector& Floor) const;
    bool HasGroundExit(const FVector& Exit) const;
    bool GetNavFloor(const FVector& Origin, const ACharacter& Agent, FVector& Floor, bool bLeaving) const;
};
