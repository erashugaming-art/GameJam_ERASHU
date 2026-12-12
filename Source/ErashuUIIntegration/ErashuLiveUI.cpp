#include "ErashuLiveUI.h"
#include "ErashuLimbWheel.h"
#include "Fonts/FontMeasure.h"
#include "Modules/ModuleManager.h"
#include "Limbs/LimbManagerComponent.h"
#include "Limbs/LimbSlotComponent.h"
#include "Enemies/EnemyEncounter.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/Font.h"
#include "Components/TextBlock.h"
#include "Components/RichTextBlock.h"
#include "Components/Image.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "UObject/UnrealType.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateUser.h"
#include "Components/SkeletalMeshComponent.h"
#include "InputModifiers.h"
#include "InputAction.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Engine/Texture2D.h"
#include "EnhancedPlayerInput.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/LocalPlayer.h"
#include "UObject/UObjectIterator.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
IMPLEMENT_MODULE(FDefaultModuleImpl, ErashuUIIntegration)
namespace Live
{
TMap<FName, FAttachedLimb> Attached(ULimbManagerComponent *M)
{
    if (!M)
        return {};
    if (auto *P = FindFProperty<FMapProperty>(M->GetClass(), "AttachedLimbs"))
        if (auto *Value = CastField<FStructProperty>(P->ValueProp))
            if (CastField<FNameProperty>(P->KeyProp) && Value->Struct->GetFName() == "AttachedLimb" &&
                Value->GetSize() == sizeof(FAttachedLimb))
                return *P->ContainerPtrToValuePtr<TMap<FName, FAttachedLimb>>(M);
    return {};
}
FString TypeName(ELimbType T)
{
    switch (T)
    {
    case ELimbType::Arm:
        return TEXT("Kol");
    case ELimbType::Leg:
        return TEXT("Bacak");
    case ELimbType::Head:
        return TEXT("Kafa");
    case ELimbType::Wing:
        return TEXT("Kanat");
    case ELimbType::DragonWing:
        return TEXT("Ejder Kanadı");
    default:
        return TEXT("Gövde");
    }
}
FText SlotName(FName Id)
{
    FString S = Id.ToString();
    return FText::FromString(S.Contains("Shoulder_L")   ? TEXT("Sol omuz")
                             : S.Contains("Shoulder_R") ? TEXT("Sağ omuz")
                             : S.Contains("Bottom_L")   ? TEXT("Sol alt")
                             : S.Contains("Bottom_R")   ? TEXT("Sağ alt")
                             : S.Contains("Top")        ? TEXT("Üst bağlantı")
                                                        : S);
}
FErashuLimbDefinition Definition(const FLimbData &D, bool Selectable)
{
    FErashuLimbDefinition L;
    L.Id = D.Id;
    L.Name = D.DisplayName.IsEmpty() ? FText::FromString(TypeName(D.Type)) : D.DisplayName;
    L.Description = FText::FromString(D.Description.ToString() +
                                      FString::Printf(TEXT("\nHasar +%.0f · Hız +%.0f · Can +%.0f"), D.Modifiers.Damage,
                                                      D.Modifiers.MovementSpeed, D.Modifiers.Health));
    const FText Range = D.GetAttackRangeText();
    if (!Range.IsEmpty())
    {
        L.Description = FText::Format(NSLOCTEXT("ErashuLiveUI", "WithAttackRange", "{0}\n{1}"), L.Description, Range);
    }
    L.Kind = FName(*TypeName(D.Type));
    L.SkeletalMesh = D.SkeletalMesh;
    L.StaticMesh = D.SkeletalMesh ? nullptr : D.StaticMesh.Get();
    L.RelativeTransform = D.AttachmentTransform;
    L.bSelectable = Selectable;
    return L;
}
void Number(UObject *O, FName N, double V)
{
    if (O)
        if (auto *P = FindFProperty<FDoubleProperty>(O->GetClass(), N))
            P->SetPropertyValue_InContainer(O, V);
}
double Number(UObject *O, FName N)
{
    if (O)
        if (auto *P = FindFProperty<FNumericProperty>(O->GetClass(), N))
            return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(O))
                                        : P->GetSignedIntPropertyValue(P->ContainerPtrToValuePtr<void>(O));
    return 0;
}
void Text(UUserWidget *W, FName N, const FString &Value)
{
    if (!W)
        return;
    auto *T = W->GetWidgetFromName(N);
    if (auto *R = Cast<URichTextBlock>(T))
        R->SetText(FText::FromString(Value));
    else if (auto *B = Cast<UTextBlock>(T))
        B->SetText(FText::FromString(Value));
}
} // namespace Live
UErashuLiveLimbWidget::UErashuLiveLimbWidget(const FObjectInitializer &I) : Super(I)
{
    bUseNativeLayout = false;
    bSupportsActivationFocus = true;
}
TSharedRef<SWidget> UErashuLiveLimbWidget::RebuildWidget()
{
    if (!Assembly && Manager)
    {
        Assembly = CreateWidget<UErashuAssemblyPanel>(GetOwningPlayer());
        Assembly->bLiveSession = true;
        Assembly->SourceActor = Manager->GetOwner();
        auto *Data = NewObject<UErashuAnatomyDefinition>(Assembly);
        Data->HiddenBodyBones.Empty();
        Data->NewPartsPerVisit = 1;
        auto Mounted = Live::Attached(Manager);
        for (auto &P : Mounted)
        {
            Assembly->InitialLoadout.Add(P.Key, P.Value.Data.Id);
            Data->Limbs.Add(Live::Definition(P.Value.Data, false));
        }
        for (const auto &D : Manager->GetCurrentOptions())
        {
            auto L = Live::Definition(D, true);
            for (auto *S : Manager->GetUpgradeSlots(D))
                L.AllowedSlots.Add(S->GetRuntimeId());
            Data->Limbs.RemoveAll([&](const auto &Old) { return Old.Id == L.Id; });
            Data->Limbs.Add(L);
        }
        for (auto *S : Manager->GetSlots())
        {
            FErashuMountDefinition M;
            M.Id = S->GetRuntimeId();
            M.Label = FText::FromString(
                FString::Printf(TEXT("%d · %s"), Data->Mounts.Num() + 1, *Live::SlotName(M.Id).ToString()));
            auto T = S->GetComponentTransform().GetRelativeTransform(Manager->GetOwner()->GetActorTransform());
            M.LocalPosition = T.GetLocation() + FVector(0, 0, 100);
            M.Rotation = T.Rotator();
            Data->Mounts.Add(M);
        }
        Assembly->SessionDefinition = Data;
        Assembly->OnSelection = [this](FName Id) {
            if (Manager)
            {
                auto Options = Manager->GetCurrentOptions();
                int32 I = Options.IndexOfByPredicate([Id](const auto &D) { return D.Id == Id; });
                if (I != INDEX_NONE)
                    Manager->SelectLimb(I);
            }
        };
        Assembly->ValidateSession = [this](FName Id, FName Mount, FText &Error) {
            if (!Manager)
            {
                Error = FText::FromString(TEXT("Oyuncu bağlantısı kayboldu."));
                return false;
            }
            for (auto &D : Manager->GetCurrentOptions())
                if (D.Id == Id && Manager->CanPlaceUpgradeAt(D, Mount))
                    return true;
            Error = FText::FromString(TEXT("Bu bağlantı dolu veya bu uzva uygun değil."));
            return false;
        };
        Assembly->CommitSession = [this](const auto &Draft, FText &Error) { return Commit(Draft, Error); };
        Assembly->OnExit = [this]() {
            if (Manager)
                Manager->CancelPlacement();
        };
        auto Fusion = Manager->GetAvailableFusion();
        if (Fusion != ELimbFusion::None)
        {
            Assembly->FusionLabel =
                Fusion == ELimbFusion::Wing ? TEXT("5 kol: Kanat birleşimi") : TEXT("2 kanat: Ejder Kanadı");
            Assembly->OnFusion = [this]() {
                if (Manager)
                    ConfirmFusion();
            };
        }
    }
    if (!Assembly)
        return Super::RebuildWidget();
    Assembly->TakeWidget(); // Initialize the read-only 3D scene and validated session.
    RadialIcons.Empty();
    for (const auto &Option : Manager->GetCurrentOptions())
    {
        UTexture2D *Icon = Option.Icon;
        if (!Icon)
        {
            const TCHAR *Path = Option.Type == ELimbType::Arm   ? TEXT("/Game/UIUX/Revision2/Art/T_Arm.T_Arm")
                                : Option.Type == ELimbType::Leg ? TEXT("/Game/UIUX/Revision2/Art/T_Leg.T_Leg")
                                                                : TEXT("/Game/UIUX/Revision2/Art/T_Shell.T_Shell");
            Icon = LoadObject<UTexture2D>(nullptr, Path);
        }
        RadialIcons.Add(Icon);
    }
    if (Assembly->Preview)
        Assembly->Preview->Zoom(3);
    // One clockwise presentation order from the actual camera projection, shared by labels,
    // pointer hit regions, keyboard numbers and placement. Gameplay slot order stays untouched.
    auto ScreenAngle = [this](const FErashuMountDefinition &Mount) {
        bool Visible = false;
        FVector2D Direction = Assembly->Preview->ProjectMount(Mount.Id, FVector2D(1), Visible) - FVector2D(.5);
        return FMath::Fmod(FMath::Atan2(Direction.Y, Direction.X) + PI * .5f + 2 * PI, 2 * PI);
    };
    if (Assembly->Preview && Assembly->SessionDefinition) {
        auto &Mounts = Assembly->SessionDefinition->Mounts;
        Mounts.Sort([&](const auto &A, const auto &B) { return ScreenAngle(A) < ScreenAngle(B); });
        SocketAngles.Empty();
        for (int32 I=0; I<Mounts.Num(); ++I) {
            SocketAngles.Add(ScreenAngle(Mounts[I]) - PI*.5f);
            Mounts[I].Label = FText::FromString(FString::Printf(TEXT("%d · %s"),I+1,*Live::SlotName(Mounts[I].Id).ToString()));
        }
    }
    SAssignNew(Wheel, SErashuLimbWheel).Owner(this);
    return Wheel.ToSharedRef();
}
bool UErashuLiveLimbWidget::Commit(const TMap<FName, FName> &Draft, FText &Error)
{
    if (!Manager || bCommitting)
        return false;
    auto Existing = Live::Attached(Manager);
    int32 Added = 0;
    FName TargetSlot, Id;
    for (auto &P : Existing)
        if (Draft.FindRef(P.Key) != P.Value.Data.Id)
        {
            Error = FText::FromString(TEXT("Takılı uzuvlar bu geliştirme sırasında değiştirilemez."));
            return false;
        }
    for (auto &P : Draft)
        if (!Existing.Contains(P.Key))
        {
            ++Added;
            TargetSlot = P.Key;
            Id = P.Value;
        }
    if (Added != 1)
    {
        Error = FText::FromString(TEXT("Bir yeni uzuv ve boş bağlantı seç."));
        return false;
    }
    auto Options = Manager->GetCurrentOptions();
    int32 I = Options.IndexOfByPredicate([Id](const auto &D) { return D.Id == Id; });
    if (I == INDEX_NONE || !Manager->CanPlaceUpgradeAt(Options[I], TargetSlot))
    {
        Error = FText::FromString(TEXT("Geliştirme seçeneği artık geçerli değil."));
        return false;
    }
    TGuardValue<bool> Guard(bCommitting, true);
    if (!Manager->SelectLimb(I) || !Manager->PreviewLimb(TargetSlot) || !Manager->ConfirmPlacement())
    {
        Error = FText::FromString(TEXT("Uzuv takılamadı. Seçimin korunuyor."));
        return false;
    }
    return true;
}
bool UErashuLiveLimbWidget::ConfirmFusion()
{
    if (!Manager || Manager->GetAvailableFusion() == ELimbFusion::None)
        return false;
    Manager->BackToOptions();
    return Manager->ConfirmFusion();
}
class FLiveSlotShortcuts : public IInputProcessor
{
    TWeakObjectPtr<UErashuLiveLimbWidget> Widget;

  public:
    explicit FLiveSlotShortcuts(UErashuLiveLimbWidget *W) : Widget(W) {}
    virtual void Tick(float, FSlateApplication &, TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication &, const FKeyEvent &E) override
    {
        return Widget.IsValid() && Widget->HandleSlotShortcut(E);
    }
};
int32 UErashuLiveLimbWidget::GetRadialCount() const
{
    if (!Manager || !Assembly)
        return 0;
    if (RadialStage == 0)
        return Manager->GetCurrentOptions().Num() + (Assembly->OnFusion ? 1 : 0);
    if (RadialChoice == Manager->GetCurrentOptions().Num())
        return 1;
    return Assembly->SessionDefinition ? Assembly->SessionDefinition->Mounts.Num() : 0;
}
FName UErashuLiveLimbWidget::GetRadialSocket(int32 I) const
{
    return Assembly && Assembly->SessionDefinition && Assembly->SessionDefinition->Mounts.IsValidIndex(I)
        ? Assembly->SessionDefinition->Mounts[I].Id : NAME_None;
}
float UErashuLiveLimbWidget::GetRadialAngle(int32 I) const
{
    if (RadialStage == 1 && GetRadialCount() == SocketAngles.Num() && SocketAngles.IsValidIndex(I)) return SocketAngles[I];
    return -PI*.5f + I*2*PI/FMath::Max(1,GetRadialCount());
}
bool UErashuLiveLimbWidget::CanChooseRadial(int32 I) const
{
    if (!Manager || !Assembly || I < 0 || I >= GetRadialCount())
        return false;
    if (RadialStage == 0)
        return true;
    auto O = Manager->GetCurrentOptions();
    if (RadialChoice == O.Num())
        return Manager->GetAvailableFusion() != ELimbFusion::None;
    return O.IsValidIndex(RadialChoice) &&
           Manager->CanPlaceUpgradeAt(O[RadialChoice], Assembly->SessionDefinition->Mounts[I].Id);
}
bool UErashuLiveLimbWidget::RadialReducedMotion() const
{
    auto *GI = GetGameInstance();
    auto *Model = GI ? GI->GetSubsystem<UErashuUISubsystem>() : nullptr;
    return Model && Model->Committed.ReducedMotion;
}
UObject *UErashuLiveLimbWidget::GetRadialIcon(int32 I) const
{
    int32 Index = RadialStage == 0 ? I : RadialChoice;
    return RadialIcons.IsValidIndex(Index) ? RadialIcons[Index].Get() : nullptr;
}
FString UErashuLiveLimbWidget::GetRadialLabel(int32 I) const
{
    if (!Manager || I < 0 || I >= GetRadialCount())
        return FString();
    auto O = Manager->GetCurrentOptions();
    if (RadialStage == 0)
        return O.IsValidIndex(I)
                   ? (O[I].DisplayName.IsEmpty() ? Live::TypeName(O[I].Type) : O[I].DisplayName.ToString())
                   : TEXT("Birleşim");
    if (RadialChoice == O.Num())
        return TEXT("Birleştir");
    return Live::SlotName(Assembly->SessionDefinition->Mounts[I].Id).ToString();
}
FString UErashuLiveLimbWidget::GetRadialStatus() const
{
    if (!RadialError.IsEmpty())
        return RadialError;
    if (!Manager)
        return TEXT("Oyuncu bağlantısı bekleniyor");
    auto O = Manager->GetCurrentOptions();
    if (RadialStage == 0)
    {
        if (O.IsValidIndex(RadialHover))
            return O[RadialHover].Description.ToString();
        return TEXT("Oyun duraklatıldı · Bir uzuv seç");
    }
    if (RadialChoice == O.Num())
        return Assembly->FusionLabel + TEXT(" · İkinci seçimde uygulanır");
    return O.IsValidIndex(RadialChoice) ? GetRadialLabel(RadialHover) + TEXT(" · ") +
                                              Live::TypeName(O[RadialChoice].Type) + TEXT(" için bağlantı seç")
                                        : FString();
}
void UErashuLiveLimbWidget::HoverRadial(int32 I)
{
    RadialHover = I;
    if (!Assembly || !Assembly->Preview || RadialStage != 1)
        return;
    auto Loadout = Assembly->InitialLoadout;
    auto O = Manager ? Manager->GetCurrentOptions() : TArray<FLimbData>();
    if (O.IsValidIndex(RadialChoice) && CanChooseRadial(I))
        Loadout.Add(Assembly->SessionDefinition->Mounts[I].Id, O[RadialChoice].Id);
    Assembly->Preview->SetLoadout(Loadout);
}
bool UErashuLiveLimbWidget::ChooseRadial(int32 I)
{
    if (!IsActivated() || !Manager || !Assembly || Assembly->HasOpenDialog())
        return false;
    if (!CanChooseRadial(I))
    {
        RadialError = TEXT("Bu bağlantı dolu veya seçilen uzva uygun değil.");
        return false;
    }
    RadialError.Empty();
    if (RadialStage == 0)
    {
        RadialChoice = I;
        auto O = Manager->GetCurrentOptions();
        if (O.IsValidIndex(I) && !Manager->SelectLimb(I))
            return false;
        RadialStage = 1;
        RadialHover = INDEX_NONE;
        return true;
    }
    if (RadialChoice == Manager->GetCurrentOptions().Num())
        return ConfirmFusion();
    auto Draft = Assembly->InitialLoadout;
    Draft.Add(Assembly->SessionDefinition->Mounts[I].Id, Manager->GetCurrentOptions()[RadialChoice].Id);
    FText Error;
    bool Result = Commit(Draft, Error);
    if (!Result)
        RadialError = Error.ToString();
    return Result;
}
bool UErashuLiveLimbWidget::QuickAttach(int32 I)
{
    if (!Manager || !Assembly || Assembly->HasOpenDialog() || !IsActivated())
        return false;
    if (Manager->GetSelectedOption() == INDEX_NONE)
    {
        auto O = Manager->GetCurrentOptions();
        FName Id = Assembly->GetSelectedPart();
        int32 Choice = O.IndexOfByPredicate([Id](const auto &D) { return D.Id == Id; });
        if (Choice == INDEX_NONE || !Manager->SelectLimb(Choice))
            return false;
    }
    auto Slots = Manager->GetSlots();
    return Slots.IsValidIndex(I) && Manager->PlaceSelectedLimbInEmptySlot(Slots[I]->GetRuntimeId());
}
bool UErashuLiveLimbWidget::HandleSlotShortcut(const FKeyEvent &E)
{
    if (!IsActivated() || !IsInViewport() || !Manager || !Assembly || Assembly->HasOpenDialog())
        return false;
    auto User = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSlateUser() : nullptr;
    if (!User || uint32(User->GetUserIndex()) != E.GetUserIndex())
        return false;
    const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
    const FKey Numpad[] = {EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
                           EKeys::NumPadFive};
    for (int32 I = 0; I < 5; ++I)
        if (E.GetKey() == Keys[I] || E.GetKey() == Numpad[I])
        {
            if (!E.IsRepeat())
                ChooseRadial(I);
            return true;
        }
    return false;
}
void UErashuLiveLimbWidget::RemoveShortcuts()
{
    if (ShortcutInput && FSlateApplication::IsInitialized())
        FSlateApplication::Get().UnregisterInputPreProcessor(ShortcutInput);
    ShortcutInput.Reset();
}
void UErashuLiveLimbWidget::NativeOnActivated()
{
    // Custom layout owns its modal-aware shortcuts; gameplay's native layout stays untouched.
    UCommonActivatableWidget::NativeOnActivated();
    if (!ShortcutInput && FSlateApplication::IsInitialized())
    {
        ShortcutInput = MakeShared<FLiveSlotShortcuts>(this);
        FSlateApplication::Get().RegisterInputPreProcessor(ShortcutInput);
    }

    if (Assembly)
    {
        Assembly->BeginEditing();
        if (Wheel)
            FSlateApplication::Get().SetKeyboardFocus(Wheel);
    }
}
void UErashuLiveLimbWidget::NativeTick(const FGeometry &G, float D)
{
    Super::NativeTick(G, D);
    if (FocusDelay > 0)
    {
        FocusDelay -= D;
        if (FocusDelay <= 0 && Assembly)
            if (Wheel)
                FSlateApplication::Get().SetKeyboardFocus(Wheel);
    }
}
void UErashuLiveLimbWidget::NativeOnDeactivated()
{
    if (Assembly && Assembly->Preview)
        Assembly->Preview->SetActive(false);
    RemoveShortcuts();
    UCommonActivatableWidget::NativeOnDeactivated();
}
TOptional<FUIInputConfig> UErashuLiveLimbWidget::GetDesiredInputConfig() const
{
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}
FReply UErashuLiveLimbWidget::NativeOnPreviewKeyDown(const FGeometry &G, const FKeyEvent &E)
{
    if (E.GetKey() == EKeys::Escape && Assembly)
    {
        RequestBack();
        return FReply::Handled();
    }
    return FReply::Unhandled();
}
bool UErashuLiveLimbWidget::RequestBack()
{
    if (RadialStage == 1)
    {
        RadialStage = 0;
        RadialChoice = INDEX_NONE;
        RadialHover = INDEX_NONE;
        RadialError.Empty();
        if (Assembly) {
            Assembly->UndoSession();
            if (Assembly->Preview) Assembly->Preview->SetLoadout(Assembly->InitialLoadout);
        }
        if (Manager)
            Manager->BackToOptions();
        return true;
    }
    if (Manager)
    {
        Manager->CancelPlacement();
        return true;
    }
    return false;
}
void UErashuLiveLimbWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    if (Wheel) Wheel->Portrait.SetResourceObject(nullptr);
    Wheel.Reset();
    if (Assembly) static_cast<UVisual *>(Assembly.Get())->ReleaseSlateResources(true);
    Super::ReleaseSlateResources(bReleaseChildren);
}
void UErashuLiveLimbWidget::NativeDestruct()
{
    if (Wheel) Wheel->Portrait.SetResourceObject(nullptr);
    RemoveShortcuts();
    if (Assembly && Assembly->Preview)
        Assembly->Preview->Destroy();
    // This session is not a visible UMG child; release its cached text layouts before ICU shutdown.
    if (Assembly) static_cast<UVisual *>(Assembly.Get())->ReleaseSlateResources(true);
    Super::NativeDestruct();
}
AErashuLiveUI::AErashuLiveUI()
{
    CookDependencies = GetDefault<AErashuUIHost>()->CookDependencies;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
}
void AErashuLiveUI::BeginPlay()
{
    Super::BeginPlay();
    Connect();
}
void AErashuLiveUI::Connect()
{
    auto *PC = UGameplayStatics::GetPlayerController(this, 0);
    if (!PC || !PC->IsLocalController() || !PC->GetPawn())
        return;
    TActorIterator<AEnemyEncounter> It(GetWorld());
    AEnemyEncounter *E = It ? *It : nullptr;
    if (!E)
        return;
    auto *L = PC->GetPawn()->FindComponentByClass<ULimbManagerComponent>();
    if (!L)
        return;
    Controller = PC;
    Pawn = PC->GetPawn();
    Limbs = L;
    Encounter = E;
    PreviousUpgradeClass = L->UpgradeWidgetClass;
    L->UpgradeWidgetClass = UErashuLiveLimbWidget::StaticClass();
    OriginalDamage = E->EnemyDamage;
    L->OnUpgradeFinished.AddDynamic(this, &ThisClass::UpgradeFinished);
    E->OnProgressChanged.AddDynamic(this, &ThisClass::Progress);
    E->OnPlayerDefeated.AddDynamic(this, &ThisClass::Defeated);
    auto *Preferences = GetGameInstance()->GetSubsystem<UErashuUISubsystem>();
    Preferences->OnSettingsApplied.AddDynamic(this, &ThisClass::SettingsApplied);
    Overlay = CreateWidget<UErashuWorkbenchOverlay>(PC);
    Overlay->bLiveSession = true;
    Overlay->OnLiveAction = [this](FName A) {
        if (A == "Upgrade")
            OpenUpgrade();
        else if (A == "Retry")
            StartRun();
    };
    Overlay->AddToPlayerScreen(20);
    BuildPlayerHealthHUD();
    UpdatePlayerHealth();
    if (PlayerHealthPanel)
        GetWorldTimerManager().SetTimer(HealthTimer, this, &ThisClass::UpdatePlayerHealth, .05f, true);
    for (FName Name : {"ArenaPreview", "PreviewBody", "PlayerHalo", "DebugPanel"})
        if (auto *W = Overlay->Legacy->GetWidgetFromName(Name))
            W->SetVisibility(ESlateVisibility::Collapsed);
    // The sandbox key handler must defer live-gameplay keys to the bridge and player controller.
    if (auto *Flag = FindFProperty<FBoolProperty>(Overlay->Legacy->GetClass(), "LiveSession"))
        Flag->SetPropertyValue_InContainer(Overlay->Legacy, true);
    Live::Text(Overlay->Legacy, "Version", TEXT("GAME JAM  /  CANLI OYUN"));
    UIInput = NewObject<UInputComponent>(this);
    UIInput->Priority = 100;
    UIInput->RegisterComponent();
    PC->PushInputComponent(UIInput);
    ApplyInput();
    SetMenuMode(true);
    LastPage = 0;
    UpdateHUD();
    if (Preferences->bResumeAfterTravel)
    {
        Preferences->bResumeAfterTravel = false;
        Overlay->ShowScreen(1);
    }
}
void AErashuLiveUI::SetMenuMode(bool Menu)
{
    auto *PC = Controller.Get();
    if (!PC || !Overlay)
        return;
    if (auto *Router = ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(PC->GetLocalPlayer()))
        Router->SetActiveUIInputConfig(
            FUIInputConfig(Menu ? ECommonInputMode::Menu : ECommonInputMode::All,
                           Menu ? EMouseCaptureMode::NoCapture : EMouseCaptureMode::CaptureDuringMouseDown,
                           EMouseLockMode::DoNotLock, false),
            this);
    if (Menu)
    {
        if (!UGameplayStatics::IsGamePaused(this))
            bOwnsPause = PC->SetPause(true);
        FInputModeUIOnly M;
        M.SetWidgetToFocus(Overlay->TakeWidget());
        PC->SetInputMode(M);
        PC->bShowMouseCursor = true;
    }
    else
    {
        if (bOwnsPause)
        {
            PC->SetPause(false);
            bOwnsPause = false;
        }
        FInputModeGameAndUI M;
        M.SetHideCursorDuringCapture(false);
        M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(M);
        PC->bShowMouseCursor = true;
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    }
}
void AErashuLiveUI::StartRun()
{
    if (!Overlay)
        return;
    Overlay->ShowScreen(1);
}
void AErashuLiveUI::OpenPause()
{
    if (Overlay && Overlay->GetScreen() == 1 && !UGameplayStatics::IsGamePaused(this))
        Overlay->ShowScreen(2);
    else if (Overlay && Overlay->GetScreen() == 2)
        Overlay->ShowScreen(1);
}
void AErashuLiveUI::OpenUpgrade()
{
#if !UE_BUILD_SHIPPING
    if (Overlay && Overlay->GetScreen() == 1 && Limbs.IsValid() && !UGameplayStatics::IsGamePaused(this))
        Limbs->BeginLimbUpgrade();
#endif
}
void AErashuLiveUI::Progress(int32 Level, int32 XP, int32 Required)
{
    if (!Overlay)
        return;
    auto *H = Cast<UUserWidget>(Overlay->Legacy->GetWidgetFromName("HUD"));
    Live::Text(H, "LevelText", FString::Printf(TEXT("SEVİYE %02d"), Level));
    Live::Text(H, "XPLabel", FString::Printf(TEXT("%d / %d XP"), XP, Required));
    Live::Number(H, "XPGoal", Required > 0 ? double(XP) / Required : 0);
}
void AErashuLiveUI::Defeated()
{
    if (!Overlay)
        return;
    UpdatePlayerHealth();
    // Retain the gameplay-owned defeat widget and its public visibility/restart contract.
    // Its presentation is replaced by our CommonUI screen; no gameplay class is edited.
    if (Encounter.IsValid())
        if (auto *P = FindFProperty<FObjectPropertyBase>(Encounter->GetClass(), "DefeatWidget"))
            if (auto *W = Cast<UUserWidget>(P->GetObjectPropertyValue_InContainer(Encounter.Get())))
            {
                DefeatShell = W;
                ShellOpacity = W->GetRenderOpacity();
                ShellVisibility = W->GetVisibility();
                W->SetRenderOpacity(0);
                W->SetVisibility(ESlateVisibility::HitTestInvisible);
            }
    GetGameInstance()->GetSubsystem<UErashuUISubsystem>()->bResumeAfterTravel = true;
    Overlay->ShowScreen(4);
    Live::Text(Overlay->Legacy, "EndCaption",
               FString::Printf(TEXT("SEVİYE %d · FORM %d"), Encounter.IsValid() ? Encounter->GetEncounterLevel() : 1,
                               Limbs.IsValid() ? Limbs->GetFormLevel() : 1));
    SetMenuMode(true);
}
void AErashuLiveUI::UpgradeFinished(bool Placed, FName Id)
{
    if (Overlay)
        SetMenuMode(Overlay->GetScreen() != 1);
    if (Placed && Overlay)
    {
        auto *H = Cast<UUserWidget>(Overlay->Legacy->GetWidgetFromName("HUD"));
        Live::Text(H, "ToastText", TEXT("BEDENİN DEĞİŞTİ"));
        Live::Number(H, "ToastRemaining", 2.6);
        Live::Number(H, "AcquirePulse", 1);
        GetGameInstance()->GetSubsystem<UErashuUISubsystem>()->TestAudio("Interface");
    }
    UpdateHUD();
}
void AErashuLiveUI::Tick(float D)
{
    Super::Tick(D);
    double Now = FPlatformTime::Seconds();
    if (Now < NextPoll)
        return;
    NextPoll = Now + .06;
    if (!Overlay)
    {
        Connect();
        return;
    }
    int32 Page = Overlay->GetScreen();
    if (Page != LastPage)
    {
        if (Page == 1)
        {
            if (LastPage == 4 || (LastPage == 0 && bHasRun))
            {
                GetGameInstance()->GetSubsystem<UErashuUISubsystem>()->bResumeAfterTravel = true;
                SetMenuMode(false);
                UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
                return;
            }
            if (!bHasRun)
            {
                bHasRun = true;
                auto *P = GetGameInstance()->GetSubsystem<UErashuUISubsystem>();
                P->StartNewRun();
                if (Encounter.IsValid())
                    Encounter->EnemyDamage = OriginalDamage * P->GetDamageMultiplier();
            }
            SetMenuMode(false);
        }
        else if (Page != 3)
            SetMenuMode(true);
        LastPage = Page;
    }
    if (Page == 1)
        if (auto *Focus = FindFProperty<FBoolProperty>(Overlay->Legacy->GetClass(), "NeedFocus"))
            Focus->SetPropertyValue_InContainer(Overlay->Legacy, false);
    // Keep the old prototype counter hidden only while our live HUD exists.
    for (TObjectIterator<UUserWidget> It; It; ++It)
        if (It->GetWorld() == GetWorld() && It->GetClass()->GetFName() == "LimbCollectionWidget")
        {
            if (!HiddenCounters.Contains(*It))
                HiddenCounters.Add(*It, It->GetVisibility());
            It->SetVisibility(ESlateVisibility::Collapsed);
        }
    UpdateHUD();
}
void AErashuLiveUI::BuildPlayerHealthHUD()
{
    auto *HUD = Cast<UUserWidget>(Overlay->Legacy->GetWidgetFromName("HUD"));
    auto *HealthBack = HUD ? HUD->GetWidgetFromName("HealthBack") : nullptr;
    auto *Canvas = HealthBack ? Cast<UCanvasPanel>(HealthBack->GetParent()) : nullptr;
    if (!Canvas)
        return;

    UWidgetTree *Tree = HUD->WidgetTree;
    PlayerHealthPanel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), "PlayerHealthPanel");
    PlayerHealthPanel->SetBrush(FSlateRoundedBoxBrush(FLinearColor(FColor(15, 22, 23, 246)), 8.f,
                                                    FLinearColor(FColor(112, 91, 65)), 1.f));
    PlayerHealthPanel->SetPadding(FMargin(14.f, 9.f));
    PlayerHealthPanel->SetVisibility(ESlateVisibility::Collapsed);
    PlayerHealthPanel->SetRenderTransformPivot(FVector2D::ZeroVector);
    auto *Preferences = GetGameInstance()->GetSubsystem<UErashuUISubsystem>();
    PlayerHealthPanel->SetRenderScale(FVector2D(Preferences->Committed.HudScale));

    auto *Position = Canvas->AddChildToCanvas(PlayerHealthPanel);
    Position->SetPosition(FVector2D(72, 56));
    Position->SetSize(FVector2D(312, 70));
    Position->SetZOrder(5);

    auto *Column = Tree->ConstructWidget<UVerticalBox>();
    PlayerHealthPanel->SetContent(Column);
    auto *Header = Tree->ConstructWidget<UHorizontalBox>();
    Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

    PlayerHealthStatus = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), "PlayerHealthStatus");
    PlayerHealthStatus->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 17));
    Header->AddChildToHorizontalBox(PlayerHealthStatus)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    PlayerHealthValue = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), "PlayerHealthValue");
    PlayerHealthValue->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 19));
    PlayerHealthValue->SetColorAndOpacity(FSlateColor(FLinearColor(FColor(255, 246, 224))));
    Header->AddChildToHorizontalBox(PlayerHealthValue);

    auto *Track = Tree->ConstructWidget<USizeBox>();
    Track->SetHeightOverride(12.f);
    Column->AddChildToVerticalBox(Track);
    PlayerHealthFill = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), "PlayerHealthFill");
    FProgressBarStyle Style;
    Style.SetBackgroundImage(FSlateColorBrush(FLinearColor(FColor(59, 43, 49))));
    Style.SetFillImage(FSlateColorBrush(FLinearColor::White));
    PlayerHealthFill->SetWidgetStyle(Style);
    PlayerHealthFill->SetBorderPadding(FVector2D::ZeroVector);
    Track->SetContent(PlayerHealthFill);

    for (FName Name : {"HealthBack", "HealthCaption", "HealthChip", "HealthEmblem", "HealthFill", "HealthTrail", "HealthValue"})
        if (auto *Widget = HUD->GetWidgetFromName(Name))
            Widget->SetVisibility(ESlateVisibility::Collapsed);
}

void AErashuLiveUI::UpdatePlayerHealth()
{
    if (!PlayerHealthPanel)
        return;

    // BPC_Health exposes OnDeath only. Use a timer to also pick up healing and maximum health changes.
    APawn *CurrentPawn = Controller.IsValid() ? Controller->GetPawn() : nullptr;
    UClass *HealthClass = Encounter.IsValid() ? Encounter->HealthClass.Get() : nullptr;
    UActorComponent *Source = CurrentPawn && HealthClass ? CurrentPawn->GetComponentByClass(HealthClass) : nullptr;
    const double Max = Live::Number(Source, "MaxHealth");
    const double Current = Live::Number(Source, "CurrentHealth");
    if (!Source || !FMath::IsFinite(Max) || Max <= 0. || !FMath::IsFinite(Current))
    {
        PlayerHealthPanel->SetVisibility(ESlateVisibility::Collapsed);
        DisplayedHealthSource.Reset();
        return;
    }

    const double HP = FMath::Clamp(Current, 0., Max);
    const bool bSameSource = Source == DisplayedHealthSource.Get();
    if (bSameSource && HP == DisplayedHealth && Max == DisplayedMaxHealth)
        return;

    if (bSameSource && HP < DisplayedHealth && Current < DisplayedHealth &&
        GetGameInstance()->GetSubsystem<UErashuUISubsystem>()->Committed.DamageFlash)
    {
        Live::Number(Overlay->Legacy->GetWidgetFromName("HUD"), "DamagePulse", 1.);
    }
    DisplayedHealthSource = Source;
    DisplayedHealth = HP;
    DisplayedMaxHealth = Max;

    const float Fraction = HP / Max;
    const bool bCritical = HP > 0. && Fraction <= .25f;
    const FColor Fill = bCritical ? FColor(255, 149, 101) : FColor(220, 102, 111);
    const FColor Label = bCritical ? FColor(255, 181, 140) : FColor(230, 207, 171);
    PlayerHealthPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
    PlayerHealthFill->SetPercent(Fraction);
    PlayerHealthFill->SetFillColorAndOpacity(FLinearColor(Fill));
    PlayerHealthStatus->SetText(bCritical ? NSLOCTEXT("ErashuHUD", "CriticalHealth", "KRİTİK CAN")
                                         : NSLOCTEXT("ErashuHUD", "Health", "CAN"));
    PlayerHealthStatus->SetColorAndOpacity(FSlateColor(FLinearColor(Label)));
    PlayerHealthValue->SetText(FText::Format(NSLOCTEXT("ErashuHUD", "HealthValue", "{0} / {1}"),
                                             FText::AsNumber(FMath::CeilToDouble(HP)),
                                             FText::AsNumber(FMath::CeilToDouble(Max))));
}

void AErashuLiveUI::UpdateHUD()
{
    if (!Overlay || !Pawn.IsValid())
        return;
    auto *H = Cast<UUserWidget>(Overlay->Legacy->GetWidgetFromName("HUD"));
    if (!H)
        return;
    if (Encounter.IsValid())
    {
        int32 Level = Encounter->GetEncounterLevel(),
              Required = Encounter->StartingExperienceRequired + FMath::Max(0, Level - 1) * Encounter->ExperienceGrowth;
        Progress(Level, Encounter->GetExperience(), Required);
    }
    if (Limbs.IsValid())
    {
        auto Owned = Live::Attached(Limbs.Get());
        auto Slots = Limbs->GetSlots();
        auto *Zero = H->GetWidgetFromName("Slot0");
        auto *Canvas = Zero ? Cast<UCanvasPanel>(Zero->GetParent()) : nullptr;
        if (Canvas && !H->GetWidgetFromName("Slot5"))
        {
            auto *Image = H->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), "Slot5");
            Image->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto *S = Canvas->AddChildToCanvas(Image);
            S->SetPosition(FVector2D(1750, 949));
            S->SetSize(FVector2D(62, 62));
        }
        if (Canvas && !H->GetWidgetFromName("BodyCaptionCounts"))
        {
            auto *T = H->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), "BodyCaptionCounts");
            T->SetFont(FSlateFontInfo(
                LoadObject<UFont>(nullptr, TEXT("/Game/UIUX/Revision2/Fonts/BodySans_Font.BodySans_Font")), 16));
            T->SetColorAndOpacity(FSlateColor(FLinearColor(.6, .7, .66)));
            T->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto *S = Canvas->AddChildToCanvas(T);
            if (auto *Back = H->GetWidgetFromName("LimbBack"))
                if (auto *BS = Cast<UCanvasPanelSlot>(Back->Slot))
                    BS->SetSize(FVector2D(BS->GetSize().X, 142));
            S->SetPosition(FVector2D(1350, 1018));
            S->SetSize(FVector2D(480, 26));
        }
        for (int32 I = 0; I <= 5; ++I)
        {
            auto *Image = Cast<UImage>(H->GetWidgetFromName(FName(*FString::Printf(TEXT("Slot%d"), I))));
            if (!Image)
                continue;
            if (auto *S = Cast<UCanvasPanelSlot>(Image->Slot))
                S->SetPosition(FVector2D(1350 + I * 80, 949));
            if (I == 0)
                continue;
            FString Icon = "T_Empty";
            UTexture2D *Provided = nullptr;
            if (Slots.IsValidIndex(I - 1))
                if (auto *A = Owned.Find(Slots[I - 1]->GetRuntimeId()))
                {
                    Provided = A->Data.Icon;
                    Icon = A->Data.Type == ELimbType::Leg   ? "T_Leg"
                           : A->Data.Type == ELimbType::Arm ? "T_Arm"
                                                            : "T_Torso";
                }
            Image->SetBrushFromTexture(
                Provided ? Provided : LoadObject<UTexture2D>(nullptr, *(TEXT("/Game/UIUX/Revision2/Art/") + Icon)),
                false);
        }
        Live::Text(H, "BodyCaption",
                   FString::Printf(TEXT("FORM %d · %d/%d UZUV"), Limbs->GetFormLevel(), Owned.Num(), Slots.Num()));
        Live::Text(
            H, "BodyCaptionCounts",
            FString::Printf(TEXT("Kol %d · Bacak %d · Kafa %d · Kanat %d · Ejder %d"),
                            Limbs->GetCollectedLimbCount(ELimbType::Arm), Limbs->GetCollectedLimbCount(ELimbType::Leg),
                            Limbs->GetCollectedLimbCount(ELimbType::Head), Limbs->CountOwnedType(ELimbType::Wing),
                            Limbs->CountOwnedType(ELimbType::DragonWing)));
    }

    auto *P = GetGameInstance()->GetSubsystem<UErashuUISubsystem>();
    if (!P->Committed.DamageFlash)
        Live::Number(H, "DamagePulse", 0);
}
void AErashuLiveUI::SettingsApplied(const FErashuPreferences &Preferences)
{
    if (PlayerHealthPanel)
        PlayerHealthPanel->SetRenderScale(FVector2D(Preferences.HudScale));
    ApplyInput();
}
void AErashuLiveUI::ApplyInput()
{
    auto *PC = Controller.Get();
    if (!PC || !UIInput)
        return;
    auto *Pref = GetGameInstance()->GetSubsystem<UErashuUISubsystem>();
    UIInput->KeyBindings.Empty();
    auto &K = Pref->Committed.Keys;
    UIInput->BindKey(K.FindRef("Pause"), IE_Pressed, this, &ThisClass::OpenPause).bExecuteWhenPaused = true;
#if !UE_BUILD_SHIPPING
    UIInput->BindKey(K.FindRef("Assembly"), IE_Pressed, this, &ThisClass::OpenUpgrade);
#endif
    auto *Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    if (!Sub || !Sub->GetPlayerInput())
        return;
    if (SourceContexts.IsEmpty())
    {
        for (TObjectIterator<UInputMappingContext> It; It; ++It)
        {
            int32 Priority = 0;
            if (It->GetPathName().StartsWith("/Game/") && Sub->HasMappingContext(*It, Priority))
            {
                SourceContexts.Add(*It);
                Priorities.Add(Priority);
            }
        }
    }
    for (auto &C : RuntimeContexts)
        Sub->RemoveMappingContext(C);
    RuntimeContexts.Empty();
    for (int32 I = 0; I < SourceContexts.Num(); ++I)
    {
        Sub->RemoveMappingContext(SourceContexts[I]);
        auto *Copy = Pref->BuildRemappedContext(SourceContexts[I]);
        RuntimeContexts.Add(Copy);
        Sub->AddMappingContext(Copy, Priorities[I]);
    }
    Pref->bLiveControls = true;
    Pref->LiveActions = {"Pause", "WingAbility"};
#if !UE_BUILD_SHIPPING
    Pref->LiveActions.Add("Assembly");
#endif
    for (auto &Context : SourceContexts)
        for (const auto &M : Context->GetMappings())
        {
            if (!M.Action)
                continue;
            FName Action = M.Action->GetFName();
            if (Action == "IA_SetDestination_Click")
                Pref->LiveActions.Add("MoveTo");
            if (Action == "IA_Jump")
                Pref->LiveActions.Add("Jump");
            if (Action == "IA_Move")
            {
                for (auto Name : {"MoveUp", "MoveDown", "MoveLeft", "MoveRight", "MoveUpSecondary", "MoveDownSecondary",
                                  "MoveLeftSecondary", "MoveRightSecondary"})
                    Pref->LiveActions.Add(Name);
            }
        }
    // Update only this manager's runtime legacy shortcuts; never edit its Blueprint or input assets.
    if (Limbs.IsValid())
        if (auto *Prop = FindFProperty<FObjectPropertyBase>(Limbs->GetClass(), "LimbInput"))
            if (auto *Input = Cast<UInputComponent>(Prop->GetObjectPropertyValue_InContainer(Limbs.Get())))
            {
                if (ManagedInput.Get() != Input)
                {
                    ManagedInput = Input;
                    OriginalLimbKeys.Empty();
                    for (auto &B : Input->KeyBindings)
                        OriginalLimbKeys.Add(B.Chord.Key);
                }
                for (int32 I = 0; I < Input->KeyBindings.Num() && I < OriginalLimbKeys.Num(); ++I)
                {
                    auto &B = Input->KeyBindings[I];
                    if (B.KeyDelegate.GetUObject() != Limbs.Get())
                        continue;
                    if (OriginalLimbKeys[I] == EKeys::Q)
                        B.Chord.Key = K.FindRef("WingAbility");
                    else if (OriginalLimbKeys[I] == EKeys::L)
                        B.Chord.Key = K.FindRef("Assembly");
                }
            }
}
void AErashuLiveUI::RestoreInput()
{
    if (ManagedInput.IsValid())
        for (int32 I = 0; I < OriginalLimbKeys.Num() && I < ManagedInput->KeyBindings.Num(); ++I)
            ManagedInput->KeyBindings[I].Chord.Key = OriginalLimbKeys[I];
    if (auto *PC = Controller.Get())
    {
        if (UIInput)
            PC->PopInputComponent(UIInput);
        if (auto *S = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
        {
            for (auto &C : RuntimeContexts)
                S->RemoveMappingContext(C);
            for (int32 I = 0; I < SourceContexts.Num(); ++I)
                S->AddMappingContext(SourceContexts[I], Priorities[I]);
        }
    }
}
void AErashuLiveUI::EndPlay(const EEndPlayReason::Type R)
{
    GetWorldTimerManager().ClearTimer(HealthTimer);
    for (auto &Pair : HiddenCounters)
        if (Pair.Key.IsValid() && Pair.Key->GetVisibility() == ESlateVisibility::Collapsed)
            Pair.Key->SetVisibility(Pair.Value);
    if (DefeatShell.IsValid())
    {
        DefeatShell->SetRenderOpacity(ShellOpacity);
        DefeatShell->SetVisibility(ShellVisibility);
    }
    RestoreInput();
    if (auto *P = GetGameInstance() ? GetGameInstance()->GetSubsystem<UErashuUISubsystem>() : nullptr)
    {
        P->OnSettingsApplied.RemoveDynamic(this, &ThisClass::SettingsApplied);
        P->bLiveControls = false;
        P->LiveActions.Empty();
    }
    if (Limbs.IsValid())
    {
        Limbs->OnUpgradeFinished.RemoveDynamic(this, &ThisClass::UpgradeFinished);
        if (Limbs->UpgradeWidgetClass == UErashuLiveLimbWidget::StaticClass())
            Limbs->UpgradeWidgetClass = PreviousUpgradeClass;
    }
    if (Encounter.IsValid())
    {
        Encounter->EnemyDamage = OriginalDamage;
        Encounter->OnProgressChanged.RemoveDynamic(this, &ThisClass::Progress);
        Encounter->OnPlayerDefeated.RemoveDynamic(this, &ThisClass::Defeated);
    }
    if (Overlay)
        Overlay->RemoveFromParent();
    if (bOwnsPause && Controller.IsValid())
        Controller->SetPause(false);
    Super::EndPlay(R);
}
bool UErashuLiveUISubsystem::DoesSupportWorldType(EWorldType::Type T) const
{
    return T == EWorldType::Game || T == EWorldType::PIE;
}
void UErashuLiveUISubsystem::OnWorldBeginPlay(UWorld &W)
{
    Super::OnWorldBeginPlay(W);
    if (W.GetNetMode() == NM_DedicatedServer || W.GetNetMode() == NM_Client)
        return;
    FString N = UGameplayStatics::GetCurrentLevelName(&W);
    if (N != "L_NPC" && N != "Lvl_TopDown" && N != "Level_TP_Beyza" && N != "L_UIUX_LiveIntegration")
        return;
    if (TActorIterator<AErashuLiveUI>(&W))
        return;
    FActorSpawnParameters P;
    P.ObjectFlags |= RF_Transient;
    W.SpawnActor<AErashuLiveUI>(AErashuLiveUI::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
}

bool AErashuLiveUI::HasRuntimeRemap(FKey Original, FKey Remapped) const
{
    bool Found = false;
    for (int32 I = 0; I < SourceContexts.Num() && I < RuntimeContexts.Num(); ++I)
    {
        const auto &A = SourceContexts[I]->GetMappings();
        const auto &B = RuntimeContexts[I]->GetMappings();
        if (A.Num() != B.Num())
            return false;
        for (int32 J = 0; J < A.Num(); ++J)
            if (A[J].Key == Original)
            {
                Found = true;
                if (B[J].Key != Remapped)
                    return false;
            }
    }
    return Found;
}
