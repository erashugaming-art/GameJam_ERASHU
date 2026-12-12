#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "LimbTypes.h"
#include "LimbManagerComponent.generated.h"

class APlayerController;
class ACharacter;
class APawn;
class UInputComponent;
class ULocalPlayer;
class ULimbSlotComponent;
class ULimbUpgradeWidget;
class ULimbCollectionWidget;
class UMeshComponent;
class USceneComponent;
class USkeletalMeshComponent;
class UAnimSequence;
class SWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLimbStatsChanged, FLimbStats, Modifiers);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLimbUpgradeFinished, bool, bPlaced, FName, LimbId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLimbUpgradeChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLimbFormEvolved, int32, FormLevel);

UENUM(BlueprintType)
enum class ELimbFusion : uint8 { None, Wing, DragonWing };

USTRUCT()
struct FAttachedLimb
{
    GENERATED_BODY()

    UPROPERTY() FLimbData Data;
    UPROPERTY() TObjectPtr<UMeshComponent> Mesh;
};

UCLASS(ClassGroup=(Limb), meta=(BlueprintSpawnableComponent))
class ERASHUJAM_API ULimbManagerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    ULimbManagerComponent();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb", meta=(ClampMin="0"))
    int32 MaxLimbs = 24;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb")
    TArray<TObjectPtr<ULimbDataAsset>> Catalog;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    TObjectPtr<UStaticMesh> PrototypeTorsoMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    TObjectPtr<USkeletalMesh> PrototypeSkeletalTorso;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    TObjectPtr<UAnimSequence> PrototypeTorsoAnimation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Animation")
    TObjectPtr<UAnimSequence> TorsoWalkAnimation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Animation")
    TObjectPtr<UAnimSequence> TorsoCrawlAnimation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Animation", meta=(ClampMin="1"))
    float WalkAnimationSpeed = 60.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    TMap<FName, TObjectPtr<ULimbDataAsset>> StartingLimbs;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    FTransform PrototypeTorsoTransform;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    bool bEnablePrototypeInput = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    bool bUsePrototypeTorso = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    bool bEnablePrototypePickup = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    bool bEnableKeyboardMovement = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    TArray<TObjectPtr<ULimbDataAsset>> StartingPickups;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Prototype")
    TArray<FLimbSlotData> PrototypeRootSlots;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Stats")
    bool bApplyCharacterMovementSpeed = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|UI")
    TSubclassOf<ULimbUpgradeWidget> UpgradeWidgetClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    TObjectPtr<UStaticMesh> EvolvedTorsoMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    TObjectPtr<UStaticMesh> AdvancedTorsoMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    FLimbData WingResult;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    FLimbData DragonWingResult;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    bool bBindWingAbility = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    FVector2D GlideLaunch = FVector2D(560, 285);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    FVector2D WingLaunch = FVector2D(720, 420);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution")
    FVector2D DragonWingLaunch = FVector2D(920, 520);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb|Evolution", meta=(ClampMin="0"))
    float WingCooldown = 2.5f;

    UPROPERTY(BlueprintAssignable, Category="Limb") FLimbStatsChanged OnStatsChanged;
    UPROPERTY(BlueprintAssignable, Category="Limb") FLimbUpgradeFinished OnUpgradeFinished;
    UPROPERTY(BlueprintAssignable, Category="Limb") FLimbUpgradeChanged OnUpgradeChanged;
    UPROPERTY(BlueprintAssignable, Category="Limb|Evolution") FLimbFormEvolved OnFormEvolved;
    UPROPERTY(BlueprintAssignable, Category="Limb") FLimbUpgradeChanged OnAllSlotsFilled;

    UFUNCTION(BlueprintCallable, Category="Limb") bool BeginLimbUpgrade();
    UFUNCTION(BlueprintCallable, Category="Limb") TArray<FLimbData> GenerateLimbOptions() const;
    UFUNCTION(BlueprintCallable, Category="Limb") bool SelectLimb(int32 OptionIndex);
    UFUNCTION(BlueprintCallable, Category="Limb") bool PreviewLimb(FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Limb") bool ConfirmPlacement();
    UFUNCTION(BlueprintCallable, Category="Limb") bool PlaceSelectedLimbInEmptySlot(FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Limb") void CancelPlacement();
    UFUNCTION(BlueprintCallable, Category="Limb") void BackToOptions();
    UFUNCTION(BlueprintCallable, Category="Limb") bool AttachLimb(const FLimbData& Data, FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Limb") bool RemoveLimb(FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Limb") bool DropLimb(FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Limb") bool PickUpNearestLimb();
    UFUNCTION(BlueprintCallable, Category="Limb") bool RegisterSlot(ULimbSlotComponent* Slot);
    UFUNCTION(BlueprintCallable, Category="Limb") bool UnregisterSlot(FName SlotId);
    UFUNCTION(BlueprintCallable, Category="Limb") void RecalculateCharacterStats();
    UFUNCTION(BlueprintPure, Category="Limb") bool CanAttachLimb(const FLimbData& Data, FName SlotId) const;
    UFUNCTION(BlueprintPure, Category="Limb") bool CanPlaceUpgradeAt(const FLimbData& Data, FName SlotId) const;
    UFUNCTION(BlueprintPure, Category="Limb|Evolution") ELimbFusion GetAvailableFusion() const;
    UFUNCTION(BlueprintCallable, Category="Limb|Evolution") bool ConfirmFusion();
    UFUNCTION(BlueprintCallable, Category="Limb|Evolution") bool ActivateWingAbility();
    UFUNCTION(BlueprintPure, Category="Limb|Evolution") int32 GetFormLevel() const { return FormLevel; }
    UFUNCTION(BlueprintPure, Category="Limb|Evolution") int32 CountMountedType(ELimbType Type) const;
    UFUNCTION(BlueprintPure, Category="Limb|Evolution") int32 CountOwnedType(ELimbType Type) const;
    UFUNCTION(BlueprintPure, Category="Limb|Evolution") int32 GetCollectedLimbCount(ELimbType Type) const;
    UFUNCTION(BlueprintPure, Category="Limb") TArray<ULimbSlotComponent*> GetAvailableSlots(const FLimbData& Data) const;
    UFUNCTION(BlueprintPure, Category="Limb") TArray<ULimbSlotComponent*> GetUpgradeSlots(const FLimbData& Data) const;
    UFUNCTION(BlueprintPure, Category="Limb") TArray<ULimbSlotComponent*> GetSlots() const;
    UFUNCTION(BlueprintPure, Category="Limb") bool IsSlotOccupied(FName SlotId) const;
    UFUNCTION(BlueprintPure, Category="Limb") FLimbStats GetLimbModifiers() const { return CurrentModifiers; }
    UFUNCTION(BlueprintPure, Category="Limb") bool IsUpgradeOpen() const { return bUpgradeOpen; }
    UFUNCTION(BlueprintPure, Category="Limb") TArray<FLimbData> GetCurrentOptions() const { return Options; }
    UFUNCTION(BlueprintPure, Category="Limb") int32 GetSelectedOption() const { return SelectedOption; }
    UFUNCTION(BlueprintPure, Category="Limb") FName GetPreviewSlot() const { return PreviewSlot; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick) override;

private:
    friend class ULimbSlotComponent;
    UPROPERTY() TMap<FName, TObjectPtr<ULimbSlotComponent>> Slots;
    UPROPERTY() TMap<FName, FAttachedLimb> AttachedLimbs;
    UPROPERTY() TMap<TObjectPtr<AActor>, FLimbData> DroppedLimbs;
    UPROPERTY() TObjectPtr<AActor> PendingPickup;
    UPROPERTY() TArray<FLimbData> Options;
    UPROPERTY() TObjectPtr<UMeshComponent> PreviewMesh;
    UPROPERTY() TObjectPtr<ULimbUpgradeWidget> UpgradeWidget;
    UPROPERTY() TObjectPtr<ULimbCollectionWidget> CollectionWidget;
    UPROPERTY() TObjectPtr<UInputComponent> LimbInput;
    UPROPERTY() TObjectPtr<UMeshComponent> PrototypeTorso;
    UPROPERTY() TArray<TObjectPtr<ULimbSlotComponent>> PrototypeSlots;
    TArray<TWeakObjectPtr<UMeshComponent>> HiddenBodyMeshes;
    TWeakObjectPtr<APlayerController> UpgradeController;
    TWeakObjectPtr<APlayerController> InputController;
    TWeakPtr<SWidget> PreviousFocus;
    TSharedPtr<SWidget> LimbCountWidget;
    TWeakObjectPtr<ULocalPlayer> LimbCountPlayer;
    FLimbStats CurrentModifiers;
    float AppliedSpeedBonus = 0.f;
    float AppliedCapsuleHalfHeight = 0.f;
    int32 SelectedOption = INDEX_NONE;
    bool bAllSlotsWereFilled = false;
    bool bKeyboardMoving = false;
    FName PreviewSlot;
    TMap<ELimbType, int32> CollectedLimbs;
    TMap<ELimbType, int32> StoredLimbs;
    int32 FormLevel = 1;
    double WingAbilityReadyAt = 0.0;
    bool bOwnsPause = false;
    bool bUpgradeOpen = false;
    bool bHadMouseCursor = false;
    bool bViewportIgnoredInput = false;
    bool bViewportHidCursorDuringCapture = false;
    EMouseCaptureMode PreviousCaptureMode = EMouseCaptureMode::NoCapture;
    EMouseLockMode PreviousLockMode = EMouseLockMode::DoNotLock;

    UFUNCTION() void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);
    void TriggerPrototypeUpgrade();
    void SetInputController(APlayerController* Controller);
    void TriggerWingAbility();
    bool EvolveIfReady();
    FName FindFusionDestination(const FLimbData& Result, ELimbType Source, int32 MountedNeeded) const;
    bool IsCompatible(const FLimbData& Data, FName SlotId) const;
    void DropPrototypeSlot(int32 Index);
    void TriggerPrototypePickup();
    void MoveWithKeyboard();
    bool SpawnDroppedLimb(const FLimbData& Data, const FTransform& VisualTransform, FVector Center, float Radius);
    bool OpenUpgrade(TArray<FLimbData> NewOptions);
    void SetLimbCountPlayer(ULocalPlayer* Player);
    APlayerController* GetLocalController() const;
    void ClearPreview();
    void FinishUpgrade(bool bPlaced, FName LimbId, bool bNotify = true);
    void DestroyMountedLimb(FName SlotId);
    void UpdateLegClearance(ACharacter& Character);
    void HandleSlotDestroyed(FName SlotId);
    bool MountLimb(const FLimbData& Data, FName SlotId, UMeshComponent* ExistingVisual);
    void SetupPrototypeTorso(UStaticMesh* Mesh);
    void HideOriginalBodyMeshes();
    UMeshComponent* CreateVisual(const FLimbData& Data, USceneComponent* Parent, bool bPreview);
    TArray<TObjectPtr<ULimbSlotComponent>> RegisterPrototypeSlots(USceneComponent* Parent);
};
