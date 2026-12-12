#pragma once

#include "CoreMinimal.h"
#include "PondSpawnData.h"

class FPondThreatLedger
{
public:
    bool CanReserve(int64 Cost, int32 Count, int32 Elites, int32 Budget, int32 MaxCount) const
    {
        return Cost <= Budget - ActivePoints - ReservedPoints
            && Count <= MaxCount - Entries.Num() && Elites <= 1 - EliteCount;
    }

    int32 Reserve(int32 Cost, bool bElite, FName Route)
    {
        const int32 Id = ++LastId;
        Entries.Add(Id, {Cost, Route, bElite, false});
        ReservedPoints += Cost;
        EliteCount += bElite;
        return Id;
    }

    void Activate(int32 Id)
    {
        if (FEntry* Entry = Entries.Find(Id); Entry && !Entry->bActive)
        {
            Entry->bActive = true;
            ReservedPoints -= Entry->Cost;
            ActivePoints += Entry->Cost;
        }
    }

    void Release(int32 Id)
    {
        FEntry Entry;
        if (Entries.RemoveAndCopyValue(Id, Entry))
        {
            (Entry.bActive ? ActivePoints : ReservedPoints) -= Entry.Cost;
            EliteCount -= Entry.bElite;
        }
    }

    void GetOccupiedRoutes(TSet<FName>& Routes) const
    {
        for (const auto& Pair : Entries)
        {
            if (!Pair.Value.Route.IsNone())
            {
                Routes.Add(Pair.Value.Route);
            }
        }
    }

    int32 GetActivePoints() const { return ActivePoints; }
    int32 GetReservedPoints() const { return ReservedPoints; }

private:
    struct FEntry
    {
        int32 Cost = 0;
        FName Route;
        bool bElite = false;
        bool bActive = false;
    };

    TMap<int32, FEntry> Entries;
    int32 LastId = 0;
    int32 ReservedPoints = 0;
    int32 ActivePoints = 0;
    int32 EliteCount = 0;
};
