#if WITH_DEV_AUTOMATION_TESTS

#include "LimbManagerComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "LimbSlotComponent.h"
#include "LimbUpgradeWidget.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Widgets/SWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAxolotlCombinationsTest, "ErashuJam.Limbs.AxolotlCombinations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAxolotlCombinationsTest::RunTest(const FString& Parameters)
{
    const TCHAR* Parts[] = {TEXT("Head"), TEXT("FrontLeft"), TEXT("FrontRight"), TEXT("RearLeft"), TEXT("RearRight")};
    TArray<ULimbDataAsset*> Assets;
    for (const TCHAR* Part : Parts)
    {
        const FString Name = FString::Printf(TEXT("DA_Axolotl_%s"), Part);
        ULimbDataAsset* Asset = LoadObject<ULimbDataAsset>(nullptr,
            *FString::Printf(TEXT("/Game/Axolotl/Playable/%s.%s"), *Name, *Name));
        if (!TestNotNull(Name, Asset))
        {
            return false;
        }
        if (!TestNotNull(Name + TEXT(" skeletal mesh"), Asset->Data.SkeletalMesh.Get())
            || !TestTrue(Name + TEXT(" mounted animation"), Asset->Data.MountedAnimation != nullptr))
        {
            return false;
        }
        Assets.Add(Asset);
    }

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Axolotl test world"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    ACharacter* Character = World->SpawnActor<ACharacter>();
    ULimbManagerComponent* Manager = NewObject<ULimbManagerComponent>(Character);
    Manager->MaxLimbs = 5;
    // The authored axolotl uses pickup mode; arena mode consumes five parts through evolution.
    Manager->bEnablePrototypePickup = true;
    Manager->RegisterComponent();
    TArray<FName> SlotIds;
    for (const TCHAR* Part : Parts)
    {
        ULimbSlotComponent* Slot = NewObject<ULimbSlotComponent>(Character);
        Slot->SlotId = Part;
        Slot->SlotType = ELimbSlotType::Universal;
        Slot->SetupAttachment(Character->GetRootComponent());
        Slot->RegisterComponent();
        if (!TestTrue(TEXT("Register universal slot"), Manager->RegisterSlot(Slot)))
        {
            return false;
        }
        SlotIds.Add(Slot->SlotId);
    }

    int32 Checked = 0;
    auto CheckCombinations = [&](auto&& Recurse, int32 SlotIndex) -> bool
    {
        if (!SlotIds.IsValidIndex(SlotIndex))
        {
            ++Checked;
            return true;
        }
        if (!Recurse(Recurse, SlotIndex + 1))
        {
            return false;
        }
        const FName SlotId = SlotIds[SlotIndex];
        for (const ULimbDataAsset* Asset : Assets)
        {
            if (!TestTrue(TEXT("Mount in any slot"), Manager->AttachLimb(Asset->Data, SlotId))
                || !Recurse(Recurse, SlotIndex + 1)
                || !TestTrue(TEXT("Remove and free slot"), Manager->RemoveLimb(SlotId)))
            {
                return false;
            }
        }
        return true;
    };
    return CheckCombinations(CheckCombinations, 0) && TestEqual(TEXT("Six choices in five slots"), Checked, 7776);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLimbSingleTorsoTest, "ErashuJam.Limbs.SingleTorsoPlacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLimbSingleTorsoTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient world"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    ACharacter* Character = World->SpawnActor<ACharacter>();
    if (!TestNotNull(TEXT("Character"), Character))
    {
        return false;
    }
    ULimbManagerComponent* Manager = NewObject<ULimbManagerComponent>(Character);
    Manager->RegisterComponent();
    ULimbSlotComponent* Root = NewObject<ULimbSlotComponent>(Character);
    Root->SlotId = TEXT("TestRoot");
    Root->SlotType = ELimbSlotType::Shoulder;
    Root->SetupAttachment(Character->GetRootComponent());
    Root->RegisterComponent();
    TestTrue(TEXT("Register authored slot"), Manager->RegisterSlot(Root));
    TestFalse(TEXT("Reject duplicate registration"), Manager->RegisterSlot(Root));
    TestEqual(TEXT("Three viable offers"), Manager->GenerateLimbOptions().Num(), 3);

    const auto FindLimb = [Manager](ELimbType Type) -> const FLimbData*
    {
        for (const ULimbDataAsset* Asset : Manager->Catalog)
        {
            if (IsValid(Asset) && Asset->Data.Type == Type)
            {
                return &Asset->Data;
            }
        }
        return nullptr;
    };
    const FLimbData* Leg = FindLimb(ELimbType::Leg);
    if (!TestNotNull(TEXT("Prototype leg"), Leg))
    {
        return false;
    }
    TestTrue(TEXT("Leg data asset defines a movement bonus"), Leg->Modifiers.MovementSpeed > 0.f);
    FLimbData ExtraTorso = *Leg;
    ExtraTorso.Id = TEXT("ExtraTorso");
    ExtraTorso.Type = ELimbType::Torso;
    ULimbDataAsset* ExtraTorsoAsset = NewObject<ULimbDataAsset>(Manager);
    ExtraTorsoAsset->Data = ExtraTorso;
    Manager->Catalog = { ExtraTorsoAsset };
    TestTrue(TEXT("Torso cannot be offered even when in the catalog"), Manager->GenerateLimbOptions().IsEmpty());
    TestFalse(TEXT("Direct mounting also rejects a second torso"), Manager->AttachLimb(ExtraTorso, Root->SlotId));
    FLimbData IncompatibleLeg = *Leg;
    IncompatibleLeg.CompatibleSlotTypes = { ELimbSlotType::Bottom };
    TestFalse(TEXT("Reject incompatible type"), Manager->CanAttachLimb(IncompatibleLeg, Root->SlotId));

    const float BaseSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;
    const double BaseZ = Character->GetActorLocation().Z;
    UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
    const float BaseHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    FLimbData LowLeg = *Leg;
    LowLeg.AttachmentTransform.AddToTranslation(FVector(0, 0, -2.0 * BaseHalfHeight));
    TestTrue(TEXT("A leg can mount on a shoulder"), Manager->AttachLimb(LowLeg, Root->SlotId));
    const double RaisedZ = Character->GetActorLocation().Z;
    TestTrue(TEXT("A leg below the capsule raises the character"), RaisedZ > BaseZ);
    TestTrue(TEXT("Raising the character preserves the capsule bottom"),
        FMath::IsNearlyEqual(RaisedZ - Capsule->GetScaledCapsuleHalfHeight(), BaseZ - BaseHalfHeight, 0.01));
    TestFalse(TEXT("Reject occupied slot"), Manager->AttachLimb(*Leg, Root->SlotId));
    TestEqual(TEXT("Mounted limb creates no slots"), Manager->GetSlots().Num(), 1);
    TestEqual(TEXT("Movement bonus applies"), Character->GetCharacterMovement()->MaxWalkSpeed,
        BaseSpeed + Leg->Modifiers.MovementSpeed);
    Manager->RecalculateCharacterStats();
    TestEqual(TEXT("Recalculation does not raise the character again"), Character->GetActorLocation().Z, RaisedZ);
    TestEqual(TEXT("Recalculation is idempotent"), Character->GetCharacterMovement()->MaxWalkSpeed,
        BaseSpeed + Leg->Modifiers.MovementSpeed);
    TestTrue(TEXT("Remove the mounted limb"), Manager->RemoveLimb(Root->SlotId));
    TestTrue(TEXT("Removing the leg restores the character height"), FMath::IsNearlyEqual(Character->GetActorLocation().Z, BaseZ, 0.01));
    TestEqual(TEXT("Removing the leg restores the capsule"), Capsule->GetScaledCapsuleHalfHeight(), BaseHalfHeight);
    TestEqual(TEXT("Only the root slot remains"), Manager->GetSlots().Num(), 1);
    TestEqual(TEXT("Movement baseline restored"), Character->GetCharacterMovement()->MaxWalkSpeed, BaseSpeed);
    TestTrue(TEXT("Root accepts limbs again"), Manager->CanAttachLimb(*Leg, Root->SlotId));
    TestTrue(TEXT("Remount the leg"), Manager->AttachLimb(*Leg, Root->SlotId));
    Root->DestroyComponent();
    TestTrue(TEXT("Destroying an occupied slot unregisters it"), Manager->GetSlots().IsEmpty());
    TestTrue(TEXT("Offer list is empty without slots"), Manager->GenerateLimbOptions().IsEmpty());
    TestEqual(TEXT("Destroyed slot clears movement bonus"), Manager->GetLimbModifiers().MovementSpeed, 0.f);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLimbJamUpgradeTest, "ErashuJam.Limbs.JamUpgradeFlow",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLimbJamUpgradeTest::RunTest(const FString& Parameters)
{
    UWorld* World = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game)
        {
            World = Context.World();
            break;
        }
    }
    APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    ULimbManagerComponent* Manager = Pawn ? Pawn->FindComponentByClass<ULimbManagerComponent>() : nullptr;
    if (!TestNotNull(TEXT("Prototype manager on the possessed Jam pawn"), Manager))
    {
        return false;
    }
    TestEqual(TEXT("Starting torso has five slots"), Manager->GetSlots().Num(), 5);
    // The arena can earn its first XP reward before the automation test starts.
    Manager->CancelPlacement();
    if (!TestTrue(TEXT("External level up opens the upgrade"), Manager->BeginLimbUpgrade()))
    {
        return false;
    }
    ON_SCOPE_EXIT { Manager->CancelPlacement(); };
    TestTrue(TEXT("Upgrade pauses gameplay"), UGameplayStatics::IsGamePaused(World));
    TestFalse(TEXT("Reject opening a second upgrade"), Manager->BeginLimbUpgrade());
    const TArray<FLimbData> Options = Manager->GetCurrentOptions();
    if (!TestEqual(TEXT("Upgrade offers three limbs"), Options.Num(), 3))
    {
        return false;
    }
    const TArray<ULimbSlotComponent*> Slots = Manager->GetAvailableSlots(Options[0]);
    for (const FLimbData& Option : Options)
    {
        TestTrue(TEXT("Offer is a head, arm or leg"), Option.Type != ELimbType::Torso);
        TestEqual(TEXT("Any offered limb fits any empty default slot"), Manager->GetAvailableSlots(Option).Num(), 5);
    }
    if (Slots.Num() < 5)
    {
        AddError(TEXT("The first option has fewer than five compatible slots"));
        return false;
    }
    const auto PressUpgradeKey = [](const FKey& Key)
    {
        const FKeyEvent Event(Key, FModifierKeysState(), 0u, false, 0, 0);
        return FSlateApplication::Get().ProcessKeyDownEvent(Event);
    };
    const auto DoubleClickUpgradeButton = [World](TFunctionRef<bool(ULimbUpgradeButton*)> Match)
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, ULimbUpgradeWidget::StaticClass());
        if (Widgets.Num() != 1 || !Widgets[0]->WidgetTree)
        {
            return false;
        }
        TArray<UWidget*> Children;
        Widgets[0]->WidgetTree->GetAllWidgets(Children);
        for (UWidget* Child : Children)
        {
            if (ULimbUpgradeButton* Button = Cast<ULimbUpgradeButton>(Child); Button && Match(Button))
            {
                const FPointerEvent Event(0u, FVector2D::ZeroVector, FVector2D::ZeroVector,
                    { EKeys::LeftMouseButton }, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
                return Button->TakeWidget()->OnMouseButtonDoubleClick(FGeometry(), Event).IsEventHandled();
            }
        }
        return false;
    };
    const FName SlotId = Slots[0]->GetRuntimeId();
    const FName FifthSlotId = Slots[4]->GetRuntimeId();
    TestTrue(TEXT("Double-clicking a limb card opens placement"), DoubleClickUpgradeButton([](ULimbUpgradeButton* Button)
    {
        return Cast<UBorder>(Button->GetChildAt(0)) != nullptr;
    }));
    TestTrue(TEXT("Mouse placement can still open a preview"), Manager->PreviewLimb(SlotId));
    TestFalse(TEXT("Preview leaves the slot empty"), Manager->IsSlotOccupied(SlotId));
    Manager->CancelPlacement();
    TestFalse(TEXT("Cancellation restores gameplay"), UGameplayStatics::IsGamePaused(World));
    TestFalse(TEXT("Cancellation leaves the slot empty"), Manager->IsSlotOccupied(SlotId));
    TestTrue(TEXT("Open an upgrade to test mouse confirmation"), Manager->BeginLimbUpgrade());
    TestTrue(TEXT("Select a card for mouse placement"), Manager->SelectLimb(0));
    TestTrue(TEXT("The first click previews the target slot"), Manager->PreviewLimb(SlotId));
    TestTrue(TEXT("Double-clicking the previewed slot confirms it"), DoubleClickUpgradeButton([SlotId](ULimbUpgradeButton* Button)
    {
        const UTextBlock* Label = Cast<UTextBlock>(Button->GetChildAt(0));
        return Label && Label->GetText().ToString().Contains(SlotId.ToString());
    }));
    TestTrue(TEXT("Mouse confirmation equips the limb"), Manager->IsSlotOccupied(SlotId));
    TestTrue(TEXT("Clear the mouse placement fixture"), Manager->RemoveLimb(SlotId));
    TestTrue(TEXT("Fill the fifth slot before trying its shortcut"), Manager->AttachLimb(Options[0], FifthSlotId));

    if (!TestTrue(TEXT("Open another upgrade"), Manager->BeginLimbUpgrade()))
    {
        return false;
    }
    TestTrue(TEXT("Select a new card"), Manager->SelectLimb(0));
    FSlateApplication::Get().SetUserFocusToGameViewport(0, EFocusCause::SetDirectly);
    TestTrue(TEXT("Number five is recognized while paused"), PressUpgradeKey(EKeys::Five));
    TestTrue(TEXT("The occupied fifth slot leaves the upgrade open"), UGameplayStatics::IsGamePaused(World));
    TestTrue(TEXT("Numpad one is recognized without widget focus"), PressUpgradeKey(EKeys::NumPadOne));
    TestTrue(TEXT("The shortcut mounts the limb without Enter"), Manager->IsSlotOccupied(SlotId));
    TestEqual(TEXT("Commit keeps all slots on the starting torso"), Manager->GetSlots().Num(), 5);
    TestFalse(TEXT("Commit restores gameplay"), UGameplayStatics::IsGamePaused(World));
    TestTrue(TEXT("Remove the fifth slot fixture"), Manager->RemoveLimb(FifthSlotId));

    TestTrue(TEXT("Pause gameplay independently of the upgrade"), Controller->SetPause(true));
    TestTrue(TEXT("An external level up can open while already paused"), Manager->BeginLimbUpgrade());
    Manager->CancelPlacement();
    TestTrue(TEXT("The pre-existing pause survives cancellation"), UGameplayStatics::IsGamePaused(World));
    Controller->SetPause(false);

    if (Manager->bEnablePrototypeInput)
    {
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::L, IE_Pressed, 1.f));
        Controller->PlayerTick(1.f / 60.f);
        TestEqual(TEXT("L opens the prototype upgrade through player input"), Manager->GetCurrentOptions().Num(), 3);
        Manager->CancelPlacement();
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::L, IE_Released, 0.f));
    }

    const auto FindAsset = [Manager](ELimbType Type) -> const ULimbDataAsset*
    {
        for (const ULimbDataAsset* Asset : Manager->Catalog)
        {
            if (IsValid(Asset) && Asset->Data.Type == Type)
            {
                return Asset;
            }
        }
        return nullptr;
    };
    const ULimbDataAsset* ArmAsset = FindAsset(ELimbType::Arm);
    const ULimbDataAsset* LegAsset = FindAsset(ELimbType::Leg);
    const ULimbDataAsset* HeadAsset = FindAsset(ELimbType::Head);
    if (!TestNotNull(TEXT("An arm is available for evolution"), ArmAsset)
        || !TestNotNull(TEXT("A leg is available for evolution"), LegAsset)
        || !TestNotNull(TEXT("A head is available for evolution"), HeadAsset))
    {
        return false;
    }
    Manager->RemoveLimb(SlotId);
    const int32 ArmsBefore = Manager->GetCollectedLimbCount(ELimbType::Arm);
    const int32 LegsBefore = Manager->GetCollectedLimbCount(ELimbType::Leg);
    const int32 HeadsBefore = Manager->GetCollectedLimbCount(ELimbType::Head);
    UStaticMeshComponent* OriginalBodyMesh = NewObject<UStaticMeshComponent>(Pawn);
    OriginalBodyMesh->SetStaticMesh(Manager->PrototypeTorsoMesh);
    OriginalBodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    OriginalBodyMesh->SetupAttachment(Pawn->GetRootComponent());
    OriginalBodyMesh->RegisterComponent();
    const ULimbDataAsset* MixedParts[] = { ArmAsset, ArmAsset, ArmAsset, LegAsset, HeadAsset };
    for (int32 Index = 0; Index < 5; ++Index)
    {
        TestTrue(TEXT("Equip a limb for the first evolution"),
            Manager->AttachLimb(MixedParts[Index]->Data, Slots[Index]->GetRuntimeId()));
    }
    TestEqual(TEXT("Five mixed limbs evolve the form"), Manager->GetFormLevel(), 2);
    TestEqual(TEXT("Evolution frees all five slots"), Manager->GetAvailableSlots(ArmAsset->Data).Num(), 5);
    TestEqual(TEXT("Arm total survives evolution"), Manager->GetCollectedLimbCount(ELimbType::Arm), ArmsBefore + 3);
    TestEqual(TEXT("Leg total survives evolution"), Manager->GetCollectedLimbCount(ELimbType::Leg), LegsBefore + 1);
    TestEqual(TEXT("Head total survives evolution"), Manager->GetCollectedLimbCount(ELimbType::Head), HeadsBefore + 1);
    TestEqual(TEXT("Absorbed legs no longer grant movement stats"), Manager->GetLimbModifiers().MovementSpeed, 0.f);
    TestFalse(TEXT("Evolution hides the original static body mesh"), OriginalBodyMesh->IsVisible());
    TArray<UUserWidget*> CollectionWidgets;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, CollectionWidgets, ULimbCollectionWidget::StaticClass());
    if (TestEqual(TEXT("The collected-limb HUD remains visible in gameplay"), CollectionWidgets.Num(), 1))
    {
        UTextBlock* Counter = Cast<UTextBlock>(CollectionWidgets[0]->GetWidgetFromName(TEXT("LimbCounter")));
        if (TestNotNull(TEXT("The HUD contains the limb counter"), Counter))
        {
            const FString Label = Counter->GetText().ToString();
            TestTrue(TEXT("The HUD shows separate collected arm, leg and head totals"),
                Label.Contains(FString::Printf(TEXT("Kol %d"), ArmsBefore + 3))
                && Label.Contains(FString::Printf(TEXT("Bacak %d"), LegsBefore + 1))
                && Label.Contains(FString::Printf(TEXT("Kafa %d"), HeadsBefore + 1)));
        }
    }
    TInlineComponentArray<UStaticMeshComponent*> Visuals(Pawn);
    TestTrue(TEXT("The new form has a visible torso mesh"), Visuals.ContainsByPredicate([&](const UStaticMeshComponent* Mesh)
    {
        return Mesh->GetStaticMesh() == Manager->EvolvedTorsoMesh && Mesh->IsVisible();
    }));

    const auto FillWithArms = [&]
    {
        for (const ULimbSlotComponent* Slot : Manager->GetSlots())
        {
            if (!Manager->IsSlotOccupied(Slot->GetRuntimeId()))
            {
                TestTrue(TEXT("Equip an arm"), Manager->AttachLimb(ArmAsset->Data, Slot->GetRuntimeId()));
            }
        }
    };
    FillWithArms();
    TestEqual(TEXT("The next five limbs trigger a second evolution"), Manager->GetFormLevel(), 3);
    TestEqual(TEXT("Stored arms unlock wing fusion"), Manager->GetAvailableFusion(), ELimbFusion::Wing);
    TestTrue(TEXT("Open the upgrade for stored-arm fusion"), Manager->BeginLimbUpgrade());
    TestTrue(TEXT("Confirm the first wing"), Manager->ConfirmFusion());
    TestEqual(TEXT("Fusion keeps the lifetime arm count"), Manager->GetCollectedLimbCount(ELimbType::Arm), ArmsBefore + 8);
    TestEqual(TEXT("First wing occupies a single slot"), Manager->CountMountedType(ELimbType::Wing), 1);
    TestEqual(TEXT("The owned wing count includes an equipped wing"), Manager->CountOwnedType(ELimbType::Wing), 1);

    FillWithArms();
    TestEqual(TEXT("The third evolution clears the equipped wing"), Manager->CountMountedType(ELimbType::Wing), 0);
    TestEqual(TEXT("The owned wing count keeps an absorbed wing"), Manager->CountOwnedType(ELimbType::Wing), 1);
    TestTrue(TEXT("Open an upgrade for the second wing"), Manager->BeginLimbUpgrade());
    TestTrue(TEXT("Fuse the second wing from stored arms"), Manager->ConfirmFusion());
    TestTrue(TEXT("Open an upgrade for the dragon-wing fusion"), Manager->BeginLimbUpgrade());
    TestEqual(TEXT("Two wings unlock dragon-wing fusion"), Manager->GetAvailableFusion(), ELimbFusion::DragonWing);
    TestTrue(TEXT("Confirm the dragon wing"), Manager->ConfirmFusion());
    TestEqual(TEXT("Dragon wing replaces both wings"), Manager->CountMountedType(ELimbType::DragonWing), 1);
    TestEqual(TEXT("Both regular wings were consumed"), Manager->CountMountedType(ELimbType::Wing), 0);
    TestEqual(TEXT("Consumed regular wings no longer count as owned"), Manager->CountOwnedType(ELimbType::Wing), 0);
    TestEqual(TEXT("The resulting dragon wing counts as owned"), Manager->CountOwnedType(ELimbType::DragonWing), 1);
    TestTrue(TEXT("Dragon wing activates the aerial move"), Manager->ActivateWingAbility());
    TestFalse(TEXT("Aerial move respects cooldown"), Manager->ActivateWingAbility());
    return true;
}

#endif
