#pragma once

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

// Enter gameplay through the same action used by the optional live UI bridge.
// The gameplay module also runs by itself, where there is no front menu.
inline void StartEnemyAutomationArena(UWorld& World)
{
    const FName Action(TEXT("StartRun"));
    for (TActorIterator<AActor> Actor(&World); Actor; ++Actor)
    {
        if (UFunction* Start = Actor->FindFunction(Action); Start && Start->NumParms == 0)
        {
            Actor->ProcessEvent(Start, nullptr);
            return;
        }
    }
}
