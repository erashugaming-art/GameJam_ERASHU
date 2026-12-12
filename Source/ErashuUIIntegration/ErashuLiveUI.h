#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/Actor.h"
#include "Limbs/LimbUpgradeWidget.h"
#include "ErashuUIUX.h"
#include "ErashuLiveUI.generated.h"
class ULimbManagerComponent;
class AEnemyEncounter;
class UInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class UBorder;
class UProgressBar;
class UTextBlock;
class UGameViewportClient;
class SWidget;
class SErashuLimbWheel;
UCLASS()
class ERASHUUIINTEGRATION_API UErashuLiveLimbWidget : public ULimbUpgradeWidget
{
    GENERATED_BODY()
  public:
    UErashuLiveLimbWidget(const FObjectInitializer &I);
    UPROPERTY(Transient) TObjectPtr<UErashuAssemblyPanel> Assembly;
    UFUNCTION(BlueprintCallable) bool ConfirmFusion();
    UFUNCTION(BlueprintCallable) bool QuickAttach(int32 SlotIndex);
    UFUNCTION(BlueprintCallable) bool RequestBack();
    UFUNCTION(BlueprintCallable) bool ChooseRadial(int32 Index);
    UFUNCTION(BlueprintPure) int32 GetRadialStage() const
    {
        return RadialStage;
    }
    UFUNCTION(BlueprintPure) int32 GetRadialCount() const;
    UFUNCTION(BlueprintPure) bool CanChooseRadial(int32 Index) const;
    UFUNCTION(BlueprintPure) FName GetRadialSocket(int32 Index) const;
    UFUNCTION(BlueprintPure) float GetRadialAngle(int32 Index) const;
    FSimpleDelegate OnSelectionPresentationChanged;
    FString GetLimbCardDescription(int32 Index) const;
    FString GetLimbCardStats(int32 Index) const;
    FString GetCharacterStatsDisplay(int32 HoverIndex) const;
    int32 GetHoveredCardIndex() const { return RadialHover; }
    int32 GetFusionChoiceIndex() const;
    FString GetLimbCardType(int32 Index) const;
    FString GetSocketStatus(int32 Index) const;
    FString GetSelectedLimbName() const;
    bool IsRearSocketView() const { return bRearSocketView; }
    FString GetRadialLabel(int32 Index) const;
    UObject *GetRadialIcon(int32 Index) const;
    bool RadialReducedMotion() const;
    FString GetRadialStatus() const;
    void HoverRadial(int32 Index);
    bool HandleSlotShortcut(const FKeyEvent &Event);
    UFUNCTION(BlueprintPure) UErashuAssemblyPanel *GetAssembly() const
    {
        return Assembly;
    }

  protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;
    virtual void NativeTick(const FGeometry &, float) override;
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry &, const FKeyEvent &) override;
    virtual void NativeDestruct() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;

  private:
    UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> RadialIcons;
    TSharedPtr<SErashuLimbWheel> Wheel;
    TArray<float> SocketAngles;
    bool bRearSocketView=false;
    int32 RadialStage = 0;
    int32 RadialChoice = INDEX_NONE;
    int32 RadialHover = INDEX_NONE;
    FString RadialError;
    TSharedPtr<IInputProcessor> ShortcutInput;
    void RemoveShortcuts();
    bool bCommitting = false;
    float FocusDelay = .15f;
    bool Commit(const TMap<FName, FName> &Draft, FText &Error);
};
UCLASS()
class ERASHUUIINTEGRATION_API UErashuFormEvolutionWidget : public UUserWidget
{
    GENERATED_BODY()
};

UCLASS()
class ERASHUUIINTEGRATION_API AErashuLiveUI : public AActor
{
    GENERATED_BODY()
  public:
    AErashuLiveUI();
    virtual void BeginPlay() override;
    virtual void Tick(float D) override;
    virtual void EndPlay(const EEndPlayReason::Type R) override;
    UPROPERTY(Transient) TObjectPtr<UErashuWorkbenchOverlay> Overlay;
    UFUNCTION(BlueprintPure) UErashuWorkbenchOverlay *GetOverlay() const
    {
        return Overlay;
    }
    bool HandleLiveShortcut(const FKeyEvent &Event);
    UFUNCTION(BlueprintCallable) void OpenPause();
    UFUNCTION(BlueprintCallable) void OpenUpgrade();
    UFUNCTION(BlueprintCallable, meta=(DevelopmentOnly)) bool QuickLevelUp();
    UFUNCTION(BlueprintCallable) void StartRun();
    UFUNCTION(BlueprintPure) bool HasRuntimeRemap(FKey Original, FKey Remapped) const;
    UFUNCTION(BlueprintPure) bool IsConnected() const
    {
        return Limbs.IsValid() && Overlay != nullptr;
    }
    UPROPERTY(Transient) TArray<TObjectPtr<UObject>> CookDependencies;

  private:
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<APawn> Pawn;
    TWeakObjectPtr<ULimbManagerComponent> Limbs;
    TWeakObjectPtr<AEnemyEncounter> Encounter;
    TSharedPtr<IInputProcessor> LiveShortcutInput;
    UPROPERTY() TObjectPtr<UInputComponent> UIInput;
    UPROPERTY(Transient) TObjectPtr<UBorder> PlayerHealthPanel;
    UPROPERTY(Transient) TObjectPtr<UProgressBar> PlayerHealthFill;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PlayerHealthStatus;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PlayerHealthValue;
    UPROPERTY(Transient) TObjectPtr<UErashuFormEvolutionWidget> EvolutionPopup;
    bool bEvolutionPending = false, bEvolutionOwnsPause = false, bEvolutionHadCursor = false;
    TWeakObjectPtr<UActorComponent> DisplayedHealthSource;
    FTimerHandle HealthTimer;
    FTimerHandle StartupCoverTimer;
    TWeakObjectPtr<UGameViewportClient> StartupViewport;
    TSharedPtr<SWidget> StartupCover;
    UPROPERTY() TArray<TObjectPtr<UInputMappingContext>> SourceContexts;
    UPROPERTY() TArray<TObjectPtr<UInputMappingContext>> RuntimeContexts;
    TMap<TWeakObjectPtr<UUserWidget>, ESlateVisibility> HiddenCounters;
    TArray<int32> Priorities;
    TWeakObjectPtr<UInputComponent> ManagedInput;
    TArray<FKey> OriginalLimbKeys;
    UPROPERTY() TSubclassOf<ULimbUpgradeWidget> PreviousUpgradeClass;
    TWeakObjectPtr<UUserWidget> DefeatShell;
    float ShellOpacity = 1;
    ESlateVisibility ShellVisibility = ESlateVisibility::Visible;
    bool bOwnsPause = false, bHasRun = false;
    int32 LastPage = -1;
    double DisplayedHealth = -1., DisplayedMaxHealth = -1.;
    float OriginalDamage = 10;
    double NextPoll = 0;
    UFUNCTION() void SettingsApplied(const FErashuPreferences &P);
    UFUNCTION() void Progress(int32 Level, int32 XP, int32 Required);
    UFUNCTION() void Defeated();
    UFUNCTION() void UpgradeFinished(bool Placed, FName Id);
    UFUNCTION() void FormEvolved(int32 Level);
    UFUNCTION(BlueprintCallable) void DismissFormEvolution();
    void ShowFormEvolution();
    void Connect();
    void ShowStartupCover();
    void RemoveStartupCover();
    void BuildPlayerHealthHUD();
    void UpdatePlayerHealth();
    void UpdateHUD();
    void ApplyInput();
    void SetMenuMode(bool Menu);
    void RestoreInput();
};
UCLASS()
class ERASHUUIINTEGRATION_API UErashuLiveUISubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
  public:
    virtual bool DoesSupportWorldType(EWorldType::Type T) const override;
    virtual void OnWorldBeginPlay(UWorld &World) override;
};
