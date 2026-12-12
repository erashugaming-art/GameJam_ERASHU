#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Blueprint/UserWidget.h"
#include "Input/UIActionBindingHandle.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "ErashuUIUX.generated.h"
class UMaterialInstanceDynamic;
class USkeletalMesh;
class UStaticMesh;
class UInputMappingContext;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class USceneComponent;
class USoundClass;
class USoundMix;
class UAudioComponent;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct ERASHUUIUX_API FErashuPreferences
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Master = 0.8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Music = 0.7f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Effects = 0.8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Interface = 0.7f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Sensitivity = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float HudScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float HudOpacity = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool ReducedMotion = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool DamageFlash = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool InvertY = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool VSync = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 FrameLimit = 120;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Quality = 2;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 WindowMode = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FIntPoint Resolution = FIntPoint(1280, 720);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Difficulty = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TMap<FName, FKey> Keys;
    void Defaults();
    bool Same(const FErashuPreferences &Other) const;
    void ClampValues();
};
UCLASS()
class ERASHUUIUX_API UErashuPreferencesSave : public USaveGame
{
    GENERATED_BODY()
  public:
    UPROPERTY() int32 SchemaVersion = 1;
    UPROPERTY() FErashuPreferences Preferences;
};
USTRUCT(BlueprintType)
struct ERASHUUIUX_API FErashuLimbDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Name;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Kind;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSelectable = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UStaticMesh> StaticMesh = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<USkeletalMesh> SkeletalMesh = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<class UAnimSequence> PreviewAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FTransform RelativeTransform;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> AllowedSlots;
};
USTRUCT(BlueprintType)
struct ERASHUUIUX_API FErashuMountDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Label;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector LocalPosition = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName BoneName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector BoneOffset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Scale = FVector::OneVector;
};
UCLASS(BlueprintType)
class ERASHUUIUX_API UErashuAnatomyDefinition : public UDataAsset
{
    GENERATED_BODY()
  public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USkeletalMesh> BodyMesh = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FErashuMountDefinition> Mounts;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FErashuLimbDefinition> Limbs;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 NewPartsPerVisit = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FName> HiddenBodyBones = {"upperarm_l", "upperarm_r", "thigh_l", "thigh_r"};
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FErashuSettingsChanged, const FErashuPreferences &, Preferences);
USTRUCT(BlueprintType)
struct FErashuEquipmentState
{
    GENERATED_BODY() UPROPERTY(BlueprintReadOnly) TMap<FName, FName> Slots;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FErashuEquipmentChanged, const FErashuEquipmentState &, Equipment);
UCLASS()
class ERASHUUIUX_API UErashuUISubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
  public:
    virtual void Initialize(FSubsystemCollectionBase &Collection) override;
    UPROPERTY(BlueprintReadOnly) FErashuPreferences Committed;
    UPROPERTY(BlueprintReadOnly) TMap<FName, FName> Equipment;
    UPROPERTY(BlueprintAssignable) FErashuSettingsChanged OnSettingsApplied;
    UPROPERTY(BlueprintAssignable) FErashuEquipmentChanged OnEquipmentCommitted;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<UErashuAnatomyDefinition> Anatomy;
    UFUNCTION(BlueprintCallable) bool CommitSettings(FErashuPreferences Value);
    UFUNCTION(BlueprintCallable) void PreviewAudio(const FErashuPreferences &Value);
    UFUNCTION(BlueprintCallable) void TestAudio(FName Channel);
    UFUNCTION(BlueprintPure) USoundClass *GetAudioClass(FName Channel) const;
    UFUNCTION(BlueprintCallable) UInputMappingContext *BuildRemappedContext(UInputMappingContext *Source);
    UFUNCTION(BlueprintPure) float GetDamageMultiplier() const;
    UFUNCTION(BlueprintCallable) void StartNewRun();
    UFUNCTION(BlueprintCallable) bool CommitEquipment(const TMap<FName, FName> &Loadout, FText &Error);
    UFUNCTION(BlueprintPure) bool CanAttach(FName Limb, FName Mount, FText &Reason) const;
    UFUNCTION(BlueprintPure) FName FindKeyConflict(const FErashuPreferences &Draft, FName Action, FKey Key) const;
    const FErashuLimbDefinition *FindLimb(FName Id) const;
    const FErashuMountDefinition *FindMount(FName Id) const;
    int32 RunDifficulty = 1;
    bool bResumeAfterTravel = false;
    bool bLiveControls = false;
    TSet<FName> LiveActions;

  private:
    bool bMixPushed = false;
    UPROPERTY() TObjectPtr<USoundMix> Mix;
    UPROPERTY() TObjectPtr<USoundClass> MasterClass;
    UPROPERTY() TObjectPtr<USoundClass> MusicClass;
    UPROPERTY() TObjectPtr<USoundClass> EffectsClass;
    UPROPERTY() TObjectPtr<USoundClass> InterfaceClass;
    UPROPERTY() TArray<TObjectPtr<UInputMappingContext>> RuntimeContexts;
};

UCLASS()
class ERASHUUIUX_API AErashuAnatomyPreview : public AActor
{
    GENERATED_BODY()
  public:
    AErashuAnatomyPreview();
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> DisplayRoot;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneCaptureComponent2D> Capture;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Target;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CaptureMaterial;
    UPROPERTY(Transient) TObjectPtr<UErashuAnatomyDefinition> Definition;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<USceneComponent>> Modules;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> BoneMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> MetalMaterial;
    virtual void Tick(float DeltaSeconds) override;
    void InitializePreview(UErashuAnatomyDefinition *Data);
    void SetLoadout(const TMap<FName, FName> &Loadout);
    void SnapshotActor(AActor *Source, const TArray<TWeakObjectPtr<UMeshComponent>>& OnlyMeshes = {});
    void ResetSnapshotVisibility();
    void HideSnapshotPart(FName SourceComponent);
    void Orbit(float DeltaYaw, float DeltaPitch);
    void Zoom(float Amount);
    void ResetView();
    void SetSocketInspectionView(bool bRear);
    FVector2D ProjectMount(FName Id, FVector2D Size, bool &bVisible) const;
    FVector GetMountPosition(FName Id) const;
    void Render();
    void SetActive(bool Value);
    float Yaw = 0, Pitch = 0, Distance = 340;

  private:
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> GeneratedComponents;
    UPROPERTY() TArray<TObjectPtr<UActorComponent>> SnapshotComponents;
    UPROPERTY() TMap<FName, TObjectPtr<USceneComponent>> SnapshotByName;
    void AddPart(USceneComponent *Parent, FVector Start, FVector End, float Radius, bool bMetal = false);
    void ClearModules();
    double LastPreviewFrame = 0.;
    float MinimumFitDistance = 210.f;
    void FitVisibleMeshes();
    bool bSocketInspection = false;
};
class SErashuSettingsPanel;
class SErashuAssemblyPanel;
class SErashuPondMenu;
class UNativeWidgetHost;
UCLASS()
class ERASHUUIUX_API UErashuSettingsPanel : public UUserWidget
{
    GENERATED_BODY()
  public:
    TFunction<void()> OnExit;
    TSharedPtr<SErashuSettingsPanel> Panel;
    void BeginEditing();
    bool HandleBack();
    bool IsCapturingKey() const;

  protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
};
UCLASS()
class ERASHUUIUX_API UErashuAssemblyPanel : public UUserWidget
{
    GENERATED_BODY()
  public:
    TFunction<void()> OnExit;
    TFunction<void(int32)> OnApplied;
    bool bLiveSession = false;
    UPROPERTY(Transient) TObjectPtr<UErashuAnatomyDefinition> SessionDefinition;
    TWeakObjectPtr<AActor> SourceActor;
    TArray<TWeakObjectPtr<UMeshComponent>> SourceMeshes;
    TMap<FName, FName> InitialLoadout;
    TFunction<bool(FName, FName, FText &)> ValidateSession;
    TFunction<bool(const TMap<FName, FName> &, FText &)> CommitSession;
    FString FusionLabel;
    TFunction<void()> OnFusion;
    TFunction<void(FName)> OnSelection;
    bool HasOpenDialog() const;
    FName GetSelectedPart() const;
    UFUNCTION(BlueprintCallable) bool StagePart(FName Limb, FName Mount);
    UFUNCTION(BlueprintCallable) bool ConfirmSession();
    UFUNCTION(BlueprintPure) TMap<FName, FName> GetDraftLoadout() const;
    UFUNCTION(BlueprintCallable) void UndoSession();
    void FocusInspection();
    UPROPERTY(Transient) TObjectPtr<AErashuAnatomyPreview> Preview;
    TSharedPtr<SErashuAssemblyPanel> Panel;
    void BeginEditing();
    bool HandleBack();

  protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
};
UCLASS()
class ERASHUUIUX_API UErashuWorkbenchOverlay : public UUserWidget
{
    GENERATED_BODY()
  public:
    bool bLiveSession = false;
    TFunction<void(FName)> OnLiveAction;
    UFUNCTION(BlueprintPure) static FUIInputConfig InputConfiguration(UUserWidget *Root);
    UFUNCTION(BlueprintCallable) void ShowScreen(int32 Screen);
    UFUNCTION(BlueprintPure) int32 GetScreen() const;
    UPROPERTY(Transient) TObjectPtr<UUserWidget> Legacy;
    UPROPERTY(Transient) TObjectPtr<UErashuSettingsPanel> SettingsPanel;
    UPROPERTY(Transient) TObjectPtr<UErashuAssemblyPanel> AssemblyPanel;
    UFUNCTION(BlueprintPure) UErashuSettingsPanel *GetSettingsPanel() const
    {
        return SettingsPanel;
    }
    UFUNCTION(BlueprintPure) UErashuAssemblyPanel *GetAssemblyPanel() const
    {
        return AssemblyPanel;
    }

  protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry &Geometry, float Delta) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry &Geometry, const FKeyEvent &Event) override;
    virtual void NativeDestruct() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;

  private:
    UPROPERTY(Transient) TObjectPtr<UNativeWidgetHost> PondMenuHost;
    TSharedPtr<SErashuPondMenu> PondMenu;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> MenuMusic;
    int32 LastScreen = -1;
    float FocusDelay = 0;
    void UpdateMenuMusic(int32 Screen);
    void Back();
    void Navigate(int32 Screen);
    void ApplyVisualPreferences();
    void SyncEquipmentHUD();
};
UCLASS()
class ERASHUUIUX_API AErashuUIHost : public AActor
{
    GENERATED_BODY()
  public:
    AErashuUIHost();
    UPROPERTY() TArray<TObjectPtr<UObject>> CookDependencies;
    virtual void BeginPlay() override;
    UPROPERTY(Transient) TObjectPtr<UErashuWorkbenchOverlay> Interface;
};
