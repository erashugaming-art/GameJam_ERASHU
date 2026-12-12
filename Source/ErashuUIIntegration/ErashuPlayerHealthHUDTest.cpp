#if WITH_DEV_AUTOMATION_TESTS

#include "ErashuLiveUI.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Enemies/EnemyEncounter.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FErashuPlayerHealthHUDTest, "Erashu.UIUX.Live.PlayerHealthHUD",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FErashuPlayerHealthHUDTest::RunTest(const FString &)
{
    UWorld *World = nullptr;
    for (const FWorldContext &Context : GEngine->GetWorldContexts())
        if (Context.WorldType == EWorldType::Game)
        {
            World = Context.World();
            break;
        }
    if (!TestNotNull(TEXT("Play world"), World))
        return false;

    TActorIterator<AErashuLiveUI> UI(World);
    TActorIterator<AEnemyEncounter> Encounters(World);
    if (!TestTrue(TEXT("The live overlay and encounter exist"), bool(UI) && bool(Encounters) && UI->GetOverlay()))
        return false;

    AEnemyEncounter *Encounter = *Encounters;
    Encounter->EnemyDamage = 0.f;
    UErashuWorkbenchOverlay *Overlay = UI->GetOverlay();
    auto *HUD = Cast<UUserWidget>(Overlay->Legacy->GetWidgetFromName("HUD"));
    if (!TestNotNull(TEXT("The live HUD exists"), HUD))
        return false;
    auto *Fill = Cast<UProgressBar>(HUD->GetWidgetFromName("PlayerHealthFill"));
    auto *Status = Cast<UTextBlock>(HUD->GetWidgetFromName("PlayerHealthStatus"));
    auto *Value = Cast<UTextBlock>(HUD->GetWidgetFromName("PlayerHealthValue"));
    APlayerController *Controller = World->GetFirstPlayerController();
    APawn *Pawn = Controller ? Controller->GetPawn() : nullptr;
    UActorComponent *Source = Pawn ? Pawn->GetComponentByClass(Encounter->HealthClass.Get()) : nullptr;
    const auto *Current = Source ? FindFProperty<FNumericProperty>(Source->GetClass(), "CurrentHealth") : nullptr;
    const auto *Max = Source ? FindFProperty<FNumericProperty>(Source->GetClass(), "MaxHealth") : nullptr;
    if (!TestTrue(TEXT("The bar and Blueprint properties are present"),
        Fill && Status && Value && Current && Max && Current->IsFloatingPoint() && Max->IsFloatingPoint()))
        return false;

    TestEqual(TEXT("The live bar starts full"), Fill->GetPercent(), 1.f);
    TestEqual(TEXT("Prototype health fill is hidden"), HUD->GetWidgetFromName("HealthFill")->GetVisibility(),
        ESlateVisibility::Collapsed);

    UI->StartRun();
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.25f));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Pawn, Controller, Encounter, Source, Max]
    {
        Encounter->EnemyDamage = 0.f;
        const double MaxHP = Max->GetFloatingPointPropertyValue(Max->ContainerPtrToValuePtr<void>(Source));
        UGameplayStatics::ApplyDamage(Pawn, .75 * MaxHP, Controller, Encounter, nullptr);
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.2f));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Fill, Status, Source, Max, Current]
    {
        TestEqual(TEXT("Real damage updates the fill"), Fill->GetPercent(), .25f);
        TestEqual(TEXT("The critical threshold has a text label"), Status->GetText().ToString(), FString(TEXT("KRİTİK CAN")));
        Max->SetFloatingPointPropertyValue(Max->ContainerPtrToValuePtr<void>(Source), 160.);
        Current->SetFloatingPointPropertyValue(Current->ContainerPtrToValuePtr<void>(Source), 80.);
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.2f));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Fill, Status, Value, Pawn, Controller, Encounter]
    {
        TestEqual(TEXT("Healing and maximum health update the fill"), Fill->GetPercent(), .5f);
        TestEqual(TEXT("Both health values are displayed"), Value->GetText().ToString(), FString(TEXT("80 / 160")));
        TestEqual(TEXT("The critical label clears after healing"), Status->GetText().ToString(), FString(TEXT("CAN")));
        UGameplayStatics::ApplyDamage(Pawn, 160.f, Controller, Encounter, nullptr);
        TestEqual(TEXT("Lethal damage empties the bar before the game pauses"), Fill->GetPercent(), 0.f);
        return true;
    }));
    return true;
}

#endif
