#include "ErashuLiveUI.h"
#include "ErashuPondStyle.h"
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
#include "Components/Button.h"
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
#include "Engine/SkeletalMesh.h"
#include "Components/TextBlock.h"
#include "Components/RichTextBlock.h"
#include "Components/Image.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Layout/WidgetPath.h"
#include "Widgets/SViewport.h"
#include "Slate/SGameLayerManager.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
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
#include "Engine/GameViewportClient.h"
#include "Widgets/Colors/SColorBlock.h"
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
    case ELimbType::Claw:
        return TEXT("Kıskaç");
    case ELimbType::Tail:
        return TEXT("Kuyruk");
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
    if (S == "Tail")
        return FText::FromString(TEXT("Kuyruk"));
    if (S == "Head")
        return FText::FromString(TEXT("Baş"));
    if (S == "FrontLeft")
        return FText::FromString(TEXT("Sol ön"));
    if (S == "FrontRight")
        return FText::FromString(TEXT("Sağ ön"));
    if (S == "RearLeft")
        return FText::FromString(TEXT("Sol arka"));
    if (S == "RearRight")
        return FText::FromString(TEXT("Sağ arka"));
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
                                                      D.Modifiers.MovementSpeed * LimbMovementSpeedBonusScale, D.Modifiers.Health));
    const FText Range = D.GetAttackRangeText();
    if (!Range.IsEmpty())
    {
        L.Description = FText::Format(NSLOCTEXT("ErashuLiveUI", "WithAttackRange", "{0}\n{1}"), L.Description, Range);
    }
    L.Kind = FName(*TypeName(D.Type));
    L.SkeletalMesh = D.SkeletalMesh;
    L.StaticMesh = D.SkeletalMesh ? nullptr : D.StaticMesh.Get();
    L.RelativeTransform = D.AttachmentTransform;
    if (D.SkeletalMesh && !D.AttachmentBone.IsNone())
    {
        const auto &Skeleton = D.SkeletalMesh->GetRefSkeleton();
        int32 Index = Skeleton.FindBoneIndex(D.AttachmentBone);
        if (Index != INDEX_NONE)
        {
            FTransform Anchor = FTransform::Identity;
            while (Index != INDEX_NONE)
            {
                Anchor *= Skeleton.GetRefBonePose()[Index];
                Index = Skeleton.GetParentIndex(Index);
            }
            L.RelativeTransform = Anchor.Inverse() * D.AttachmentTransform;
        }
    }
    L.PreviewAnimation = D.MountedAnimation;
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
        for (UMeshComponent* Mesh : Manager->GetActiveFormPreviewMeshes())
            Assembly->SourceMeshes.Add(Mesh);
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
            M.Scale = T.GetScale3D();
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
        if (!Icon && Manager->ActiveLifeForm == ELimbLifeForm::Axolotl)
        {
            const TCHAR *Path = Option.Type == ELimbType::Arm ? TEXT("/Game/UIUX/PondTheme/Art/T_Arm.T_Arm")
                                : Option.Type == ELimbType::Leg
                                    ? TEXT("/Game/UIUX/PondTheme/Art/T_Leg.T_Leg")
                                    : TEXT("/Game/UIUX/PondTheme/Art/T_AxolotlHead.T_AxolotlHead");
            Icon = LoadObject<UTexture2D>(nullptr, Path);
        }
        RadialIcons.Add(Icon);
    }
    if(Assembly->Preview){
        FBox Layout(ForceInit);for(const auto& Mount:Assembly->SessionDefinition->Mounts)Layout+=Mount.LocalPosition;
        const FVector Span=Layout.IsValid?Layout.GetSize():FVector::ZeroVector;
        bRearSocketView=Manager->ActiveLifeForm==ELimbLifeForm::WaterDragon || Span.Z>FMath::Max(Span.X,Span.Y)*1.2f;
        Assembly->Preview->SetSocketInspectionView(bRearSocketView);
    }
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
FString UErashuLiveLimbWidget::GetLimbCardDescription(int32 I) const
{
    if(!Manager)return {};
    const auto Options=Manager->GetCurrentOptions();
    return Options.IsValidIndex(I)?Options[I].Description.ToString():Assembly?Assembly->FusionLabel:FString();
}
FString UErashuLiveLimbWidget::GetLimbCardType(int32 I) const
{
    if(!Manager)return {};
    const auto Options=Manager->GetCurrentOptions();
    return Options.IsValidIndex(I)?Live::TypeName(Options[I].Type):TEXT("Birleşim");
}
int32 UErashuLiveLimbWidget::GetFusionChoiceIndex() const
{
    return Manager ? Manager->GetCurrentOptions().Num() : 0;
}
FString UErashuLiveLimbWidget::GetLimbCardStats(int32 I) const
{
    if (!Manager) return {};
    const auto Options = Manager->GetCurrentOptions();
    const FLimbData* Data = Options.IsValidIndex(I) ? &Options[I] : nullptr;
    if (!Data)
    {
        const auto Fusion = Manager->GetAvailableFusion();
        if (Fusion == ELimbFusion::None) return {};
        Data = Fusion == ELimbFusion::Wing ? &Manager->WingResult : &Manager->DragonWingResult;
    }
    const auto& M = Data->Modifiers;
    return FString::Printf(TEXT("HASAR  %+.0f     HIZ  %+.0f\nCAN  %+.0f     MENZİL  %+.0f\nSALDIRI HIZI  %+.2f"),
                           M.Damage, M.MovementSpeed * LimbMovementSpeedBonusScale, M.Health, M.AttackRange, M.AttackSpeed);
}
FString UErashuLiveLimbWidget::GetCharacterStatsDisplay(int32 HoverIndex) const
{
    if (!Manager) return {};
    const FLimbStats Current = Manager->GetLimbModifiers();
    FLimbStats Predicted = Current;
    const auto Options = Manager->GetCurrentOptions();
    FString Heading = TEXT("KARAKTER · MEVCUT TOPLAM");
    bool bPreview = false;
    if (Options.IsValidIndex(HoverIndex))
    {
        const FLimbData& Choice = Options[HoverIndex];
        const auto Possible = Manager->GetUpgradeSlots(Choice);
        if (!Possible.IsEmpty())
        {
            // The final slot is chosen on the next screen; show the first eligible slot here.
            const FName SlotId = Possible[0]->GetRuntimeId();
            const auto Mounted = Live::Attached(Manager);
            if (const auto* Old = Mounted.Find(SlotId))
            {
                Predicted.Damage -= Old->Data.Modifiers.Damage;
                Predicted.MovementSpeed -= Old->Data.Modifiers.MovementSpeed * LimbMovementSpeedBonusScale;
                Predicted.Health -= Old->Data.Modifiers.Health;
                Predicted.AttackRange -= Old->Data.Modifiers.AttackRange;
                Predicted.AttackSpeed -= Old->Data.Modifiers.AttackSpeed;
            }
            FLimbStats EffectiveChoice = Choice.Modifiers;
            EffectiveChoice.MovementSpeed *= LimbMovementSpeedBonusScale;
            Predicted += EffectiveChoice;
            Heading = TEXT("KARAKTER · TAKILIRSA (İLK UYGUN SOKET)");
            bPreview = true;
        }
    }
    auto* Character = Cast<ACharacter>(Manager->GetOwner());
    const float CurrentSpeed = Character && Character->GetCharacterMovement()
        ? Character->GetCharacterMovement()->MaxWalkSpeed : Current.MovementSpeed;
    const float BaseSpeed = CurrentSpeed - (Manager->bApplyCharacterMovementSpeed ? Current.MovementSpeed : 0.f);
    AEnemyEncounter* Encounter = nullptr;
    if (UWorld* World = Manager->GetWorld())
    {
        TActorIterator<AEnemyEncounter> It(World);
        Encounter = It ? *It : nullptr;
    }
    float CurrentMaxHealth = Current.Health;
    if (Character && Encounter && Encounter->HealthClass)
        if (auto* Health = Character->GetComponentByClass(Encounter->HealthClass.Get()))
            CurrentMaxHealth = Live::Number(Health, "MaxHealth");
    const float BaseHealth = CurrentMaxHealth - Current.Health;
    const float BaseRange = Encounter ? Encounter->PlayerBaseAttackRange : 0.f;
    const float BaseDamage = Encounter ? 30.f : 0.f;
    const float BaseRate = Encounter ? 1.4f : 0.f;
    const FLimbStats& Shown = bPreview ? Predicted : Current;
    return Heading + FString::Printf(
        TEXT("\nHasar  %.0f     Hız  %.0f     Can  %.0f\nMenzil  %.0f     Saldırı/s  %.2f"),
        BaseDamage + Shown.Damage, FMath::Max(0.f, BaseSpeed + (Manager->bApplyCharacterMovementSpeed ? Shown.MovementSpeed : 0.f)),
        BaseHealth + Shown.Health, FMath::Max(50.f, BaseRange + Shown.AttackRange),
        FMath::Max(.25f, BaseRate + Shown.AttackSpeed));
}

FString UErashuLiveLimbWidget::GetSocketStatus(int32 I) const
{
    if(!Manager)return {};
    if(!CanChooseRadial(I))return TEXT("Bu uzva uygun değil");
    return Manager->IsSlotOccupied(GetRadialSocket(I))?TEXT("Takılı parçayı değiştir"):TEXT("Boş bağlantı");
}
FString UErashuLiveLimbWidget::GetSelectedLimbName() const
{
    if(!Manager)return {};
    const auto Options=Manager->GetCurrentOptions();
    return Options.IsValidIndex(RadialChoice)?(Options[RadialChoice].DisplayName.IsEmpty()?Live::TypeName(Options[RadialChoice].Type):Options[RadialChoice].DisplayName.ToString()):TEXT("Birleşim");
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
    if (RadialHover == I)
        return;
    RadialHover = I;
    if (!Assembly || !Assembly->Preview || RadialStage != 1)
        return;
    Assembly->Preview->ResetSnapshotVisibility();
    TMap<FName, FName> Draft;
    auto Options = Manager ? Manager->GetCurrentOptions() : TArray<FLimbData>();
    if (Options.IsValidIndex(RadialChoice) && CanChooseRadial(I))
    {
        FName SocketId = GetRadialSocket(I);
        const auto Existing = Live::Attached(Manager);
        if (const auto *Old = Existing.Find(SocketId); Old && Old->Mesh)
            Assembly->Preview->HideSnapshotPart(Old->Mesh->GetFName());
        Draft.Add(SocketId, Options[RadialChoice].Id);
    }
    Assembly->Preview->SetLoadout(Draft);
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
        RadialStage = O.IsValidIndex(I) ? 1 : 2;
        RadialHover = INDEX_NONE;
        OnSelectionPresentationChanged.ExecuteIfBound();
        return true;
    }
    if (RadialChoice == Manager->GetCurrentOptions().Num())
        return ConfirmFusion();
    if (Manager->bEnablePrototypePickup)
    {
        TGuardValue<bool> Guard(bCommitting, true);
        FName SlotId = GetRadialSocket(I);
        return Manager->SelectLimb(RadialChoice) && Manager->PreviewLimb(SlotId) && Manager->ConfirmPlacement();
    }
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
    const FKey Keys[] = {EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
    const FKey Numpad[] = {EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine,EKeys::NumPadZero};
    for (int32 I = 0; I < 10; ++I)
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
    if (RadialStage == 1 || RadialStage == 2)
    {
        RadialStage = 0;
        RadialChoice = INDEX_NONE;
        RadialHover = INDEX_NONE;
        RadialError.Empty();
        if (Assembly) {
            Assembly->UndoSession();
            if (Assembly->Preview)
            {
                Assembly->Preview->ResetSnapshotVisibility();
                Assembly->Preview->SetLoadout({});
            }
        }
        if (Manager)
            Manager->BackToOptions();
        OnSelectionPresentationChanged.ExecuteIfBound();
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
    if (Wheel) Wheel->Portrait->SetResourceObject(nullptr);
    OnSelectionPresentationChanged.Unbind();
    Wheel.Reset();
    if (Assembly) static_cast<UVisual *>(Assembly.Get())->ReleaseSlateResources(true);
    Super::ReleaseSlateResources(bReleaseChildren);
}
void UErashuLiveLimbWidget::NativeDestruct()
{
    if (Wheel) Wheel->Portrait->SetResourceObject(nullptr);
    RemoveShortcuts();
    if (Assembly && Assembly->Preview)
        Assembly->Preview->Destroy();
    // This session is not a visible UMG child; release its cached text layouts before ICU shutdown.
    if (Assembly) static_cast<UVisual *>(Assembly.Get())->ReleaseSlateResources(true);
    Super::NativeDestruct();
}
// Route live shortcuts before UI-only pause screens consume keyboard input.
class FLiveGameShortcuts : public IInputProcessor
{
    TWeakObjectPtr<AErashuLiveUI> Owner;
public:
    explicit FLiveGameShortcuts(AErashuLiveUI* InOwner) : Owner(InOwner) {}
    virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        return Owner.IsValid() && Owner->HandleLiveShortcut(Event);
    }
};

bool AErashuLiveUI::HandleLiveShortcut(const FKeyEvent& Event)
{
    bool IsLevelKey = false;
#if !UE_BUILD_SHIPPING
    IsLevelKey = Event.GetKey() == EKeys::L;
#endif
    if ((!IsLevelKey && Event.GetKey() != EKeys::Period) || Event.IsControlDown() || Event.IsAltDown() || Event.IsCommandDown())
        return false;
    auto* PC = Controller.Get();
    auto* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
    auto User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
    if (!Overlay || !User || uint32(User->GetUserIndex()) != Event.GetUserIndex() ||
        !LocalPlayer->ViewportClient || (Limbs.IsValid() && Limbs->IsUpgradeOpen()) ||
        (Overlay->GetScreen() != 1 && Overlay->GetScreen() != 2))
        return false;
    auto Viewport = LocalPlayer->ViewportClient->GetGameViewportWidget();
    auto Focused = User->GetFocusedWidget();
    if (!Viewport || !Focused)
        return false;
    FWidgetPath Path;
    FSlateApplication::Get().GeneratePathToWidgetUnchecked(Focused.ToSharedRef(), Path);
    auto LayerManager = LocalPlayer->ViewportClient->GetGameLayerManager();
    if (!Path.ContainsWidget(Viewport.Get()) &&
        (!LayerManager || !Path.ContainsWidget(&LayerManager->AsWidget().Get())))
        return false;
    if (IsLevelKey)
    {
        if (Overlay->GetScreen() != 1 || UGameplayStatics::IsGamePaused(this))
            return false;
        if (!Event.IsRepeat())
            QuickLevelUp();
        return true;
    }
    if (!Event.IsRepeat())
    {
        OpenPause();
        SetMenuMode(Overlay->GetScreen() != 1);
    }
    return true;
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
    ShowStartupCover();
    Connect();
}
void AErashuLiveUI::ShowStartupCover()
{
    auto *Viewport = GetWorld()->GetGameViewport();
    if (!Viewport || !Viewport->GetGameLayerManager())
        return;

    StartupViewport = Viewport;
    StartupCover = SNew(SColorBlock)
        .Color(ErashuPond::Forest())
        .Visibility(EVisibility::HitTestInvisible);
    Viewport->AddViewportWidgetContent(StartupCover.ToSharedRef(), 100);

    // The cover is temporary even if this map cannot connect a live overlay.
    GetWorldTimerManager().SetTimer(StartupCoverTimer, this, &ThisClass::RemoveStartupCover, 5.f);
}
void AErashuLiveUI::RemoveStartupCover()
{
    GetWorldTimerManager().ClearTimer(StartupCoverTimer);
    if (StartupViewport.IsValid() && StartupCover)
        StartupViewport->RemoveViewportWidgetContent(StartupCover.ToSharedRef());
    StartupCover.Reset();
    StartupViewport.Reset();
}
void AErashuLiveUI::Connect()
{
    auto *PC = UGameplayStatics::GetPlayerController(this, 0);
    if (!PC || !PC->IsLocalController() || !PC->GetPawn())
        return;
    TActorIterator<AEnemyEncounter> It(GetWorld());
    AEnemyEncounter *E = It ? *It : nullptr;
    auto *L = PC->GetPawn()->FindComponentByClass<ULimbManagerComponent>();
    if (!L)
        return;
    Controller = PC;
    Pawn = PC->GetPawn();
    Limbs = L;
    Encounter = E;
    PreviousUpgradeClass = L->UpgradeWidgetClass;
    L->UpgradeWidgetClass = UErashuLiveLimbWidget::StaticClass();
    OriginalDamage = E ? E->EnemyDamage : 0;
    L->OnUpgradeFinished.AddDynamic(this, &ThisClass::UpgradeFinished);
    L->OnFormEvolved.AddDynamic(this, &ThisClass::FormEvolved);
    if (E)
    {
        E->OnProgressChanged.AddDynamic(this, &ThisClass::Progress);
        E->OnPlayerDefeated.AddDynamic(this, &ThisClass::Defeated);
    }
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
    LiveShortcutInput = MakeShared<FLiveGameShortcuts>(this);
    FSlateApplication::Get().RegisterInputPreProcessor(LiveShortcutInput);
    SetMenuMode(true);
    LastPage = 0;
    UpdateHUD();
    if (!E)
        if (auto *HUD = Cast<UUserWidget>(Overlay->Legacy->GetWidgetFromName("HUD")))
            for (FName Name : {"LevelText", "XPFill", "XPLabel", "PondXPTrack"})
                if (auto *Item = HUD->GetWidgetFromName(Name))
                    Item->SetVisibility(ESlateVisibility::Collapsed);
    if (Preferences->bResumeAfterTravel)
    {
        Preferences->bResumeAfterTravel = false;
        Overlay->ShowScreen(1);
    }
    RemoveStartupCover();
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
bool AErashuLiveUI::QuickLevelUp()
{
#if !UE_BUILD_SHIPPING
    if (!Overlay || Overlay->GetScreen() != 1 || UGameplayStatics::IsGamePaused(this) ||
        !Limbs.IsValid() || Limbs->IsUpgradeOpen())
        return false;
    if (Encounter.IsValid())
        return Encounter->DebugAdvanceLevel();
    if (auto* HUD = Cast<UUserWidget>(Overlay->Legacy->GetWidgetFromName("HUD")))
    {
        Live::Text(HUD, "ToastText", TEXT("Bu bölümde seviye sistemi bulunmuyor."));
        Live::Number(HUD, "ToastRemaining", 2.6);
    }
#endif
    return false;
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
    Live::Text(H, "LevelText", FString::Printf(TEXT("Seviye %d"), Level));
    Live::Text(H, "XPLabel", FString::Printf(TEXT("%d / %d XP"), XP, Required));
    Live::Number(H, "XPGoal", Required > 0 ? double(XP) / Required : 0);
    if (auto *Bar = Cast<UProgressBar>(H->GetWidgetFromName("PondXPFill")))
        Bar->SetPercent(Required > 0 ? FMath::Clamp(float(XP) / Required, 0.f, 1.f) : 0);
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
    if (bEvolutionPending) ShowFormEvolution();
}
void AErashuLiveUI::FormEvolved(int32 Level)
{
    bEvolutionPending = true;
    if (Limbs.IsValid() && !Limbs->IsUpgradeOpen()) ShowFormEvolution();
}
void AErashuLiveUI::ShowFormEvolution()
{
    if (!bEvolutionPending || EvolutionPopup || !Limbs.IsValid() || Limbs->IsUpgradeOpen() ||
        !Controller.IsValid() || !Overlay || Overlay->GetScreen()!=1) return;
    bEvolutionPending = false;
    auto* PC = Controller.Get();
    EvolutionPopup = CreateWidget<UErashuFormEvolutionWidget>(PC, UErashuFormEvolutionWidget::StaticClass());
    if (!EvolutionPopup) return;
    UWidgetTree* Tree = EvolutionPopup->WidgetTree.Get();
    auto* Canvas = Tree->ConstructWidget<UCanvasPanel>();
    Tree->RootWidget = Canvas;
    auto* Panel = Tree->ConstructWidget<UBorder>();
    Panel->SetBrush(FSlateRoundedBoxBrush(ErashuPond::Forest().CopyWithNewOpacity(.97f), 22.f,
                                         ErashuPond::Coral(), 2.f));
    Panel->SetPadding(FMargin(28, 24));
    auto* Slot = Canvas->AddChildToCanvas(Panel);
    Slot->SetAnchors(FAnchors(.5f,.5f)); Slot->SetAlignment(FVector2D(.5f,.5f));
    Slot->SetPosition(FVector2D::ZeroVector); Slot->SetSize(FVector2D(610,410));
    auto* Column = Tree->ConstructWidget<UVerticalBox>(); Panel->SetContent(Column);
    auto AddText=[&](const FString& Value,int Size,FLinearColor Color)
    {
        auto* Text=Tree->ConstructWidget<UTextBlock>();
        Text->SetText(FText::FromString(Value)); Text->SetFont(ErashuPond::Font(Size,true));
        Text->SetColorAndOpacity(Color); Text->SetAutoWrapText(true);
        Column->AddChildToVerticalBox(Text)->SetPadding(FMargin(0,0,0,12));
    };
    AddText(TEXT("BEDEN EVRİMLEŞTİ"),27,ErashuPond::Cream());
    AddText(Limbs->GetLifeFormDisplayName().ToString()+FString::Printf(TEXT("  ·  Form %d"),Limbs->GetFormLevel()),20,ErashuPond::Coral());
    AddText(TEXT("Beş uzuv tamamlandı. Yeni bedenin hazır."),14,ErashuPond::Mint());
    const FLimbStats M=Limbs->GetLimbModifiers();
    const auto* Character=Cast<ACharacter>(PC->GetPawn());
    const float Speed=Character && Character->GetCharacterMovement()?Character->GetCharacterMovement()->MaxWalkSpeed:M.MovementSpeed;
    float MaxHealth=M.Health;
    if (Character && Encounter.IsValid() && Encounter->HealthClass)
        if(auto* Health=Character->GetComponentByClass(Encounter->HealthClass.Get()))MaxHealth=Live::Number(Health,"MaxHealth");
    const float Range=Encounter.IsValid()?Encounter->GetPlayerAttackRange():M.AttackRange;
    AddText(FString::Printf(TEXT("GÜNCEL TOPLAM STATLAR\nHasar %.0f   ·   Hız %.0f   ·   Can %.0f\nMenzil %.0f   ·   Saldırı/s %.2f"),
        (Encounter.IsValid()?30.f:0.f)+M.Damage,Speed,MaxHealth,Range,(Encounter.IsValid()?1.4f:0.f)+M.AttackSpeed),15,ErashuPond::Cream());
    auto* Button=Tree->ConstructWidget<UButton>();
    Button->SetStyle(FButtonStyle().SetNormal(FSlateRoundedBoxBrush(ErashuPond::Coral(),14.f))
                 .SetHovered(FSlateRoundedBoxBrush(ErashuPond::Cream(),14.f))
                 .SetPressed(FSlateRoundedBoxBrush(ErashuPond::Mint(),14.f)));
    auto* ButtonText=Tree->ConstructWidget<UTextBlock>();
    ButtonText->SetText(FText::FromString(TEXT("Devam et")));
    ButtonText->SetFont(ErashuPond::Font(19,true));
    ButtonText->SetColorAndOpacity(FSlateColor(ErashuPond::Forest()));
    Button->SetContent(ButtonText); Column->AddChildToVerticalBox(Button);
    Button->OnClicked.AddDynamic(this,&ThisClass::DismissFormEvolution);
    EvolutionPopup->AddToPlayerScreen(90);
    bEvolutionHadCursor=PC->bShowMouseCursor;
    bEvolutionOwnsPause=!UGameplayStatics::IsGamePaused(this) && PC->SetPause(true);
    FInputModeGameAndUI Input; Input.SetWidgetToFocus(Button->TakeWidget());
    Input.SetHideCursorDuringCapture(false); PC->SetInputMode(Input); PC->bShowMouseCursor=true;
}
void AErashuLiveUI::DismissFormEvolution()
{
    if(EvolutionPopup){EvolutionPopup->RemoveFromParent();EvolutionPopup=nullptr;}
    if(auto* PC=Controller.Get())
    {
        if(bEvolutionOwnsPause)PC->SetPause(false);
        PC->bShowMouseCursor=bEvolutionHadCursor;
        if(Overlay && Overlay->GetScreen()==1)SetMenuMode(false);
    }
    bEvolutionOwnsPause=false;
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
    PlayerHealthPanel->SetBrush(FSlateRoundedBoxBrush(ErashuPond::Forest().CopyWithNewOpacity(.95), 22.f,
                                                      ErashuPond::Mint().CopyWithNewOpacity(.55), 2.f));
    PlayerHealthPanel->SetPadding(FMargin(14.f, 9.f));
    PlayerHealthPanel->SetVisibility(ESlateVisibility::Collapsed);
    PlayerHealthPanel->SetRenderTransformPivot(FVector2D::ZeroVector);
    auto *Preferences = GetGameInstance()->GetSubsystem<UErashuUISubsystem>();
    PlayerHealthPanel->SetRenderScale(FVector2D(Preferences->Committed.HudScale));

    auto *Position = Canvas->AddChildToCanvas(PlayerHealthPanel);
    Position->SetPosition(FVector2D(32, 32));
    Position->SetSize(FVector2D(455, 98));
    Position->SetZOrder(5);

    auto *Column = Tree->ConstructWidget<UVerticalBox>();
    auto *Row = Tree->ConstructWidget<UHorizontalBox>();
    PlayerHealthPanel->SetContent(Row);
    auto *Icon = Tree->ConstructWidget<UImage>();
    Icon->SetBrushFromTexture(
        LoadObject<UTexture2D>(nullptr, TEXT("/Game/UIUX/PondTheme/Art/T_AxolotlHead.T_AxolotlHead")));
    auto *Portrait = Tree->ConstructWidget<USizeBox>();
    Portrait->SetWidthOverride(85);
    Portrait->SetHeightOverride(64);
    Portrait->SetContent(Icon);
    Row->AddChildToHorizontalBox(Portrait)->SetPadding(FMargin(0, 0, 12, 0));
    auto *ColumnSlot = Row->AddChildToHorizontalBox(Column);
    ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    ColumnSlot->SetVerticalAlignment(VAlign_Center);
    auto *Header = Tree->ConstructWidget<UHorizontalBox>();
    Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

    PlayerHealthStatus = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), "PlayerHealthStatus");
    PlayerHealthStatus->SetFont(ErashuPond::Font(20, true));
    Header->AddChildToHorizontalBox(PlayerHealthStatus)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    PlayerHealthValue = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), "PlayerHealthValue");
    PlayerHealthValue->SetFont(ErashuPond::Font(20, true));
    PlayerHealthValue->SetColorAndOpacity(FSlateColor(FLinearColor(FColor(255, 246, 224))));
    Header->AddChildToHorizontalBox(PlayerHealthValue)->SetPadding(FMargin(12, 0, 0, 0));

    auto *Track = Tree->ConstructWidget<USizeBox>();
    Track->SetHeightOverride(19.f);
    Column->AddChildToVerticalBox(Track);
    PlayerHealthFill = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), "PlayerHealthFill");
    FProgressBarStyle Style;
    Style.SetBackgroundImage(FSlateRoundedBoxBrush(ErashuPond::Color(TEXT("396467")), 10.f));
    Style.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 10.f));
    PlayerHealthFill->SetWidgetStyle(Style);
    PlayerHealthFill->SetBorderPadding(FVector2D::ZeroVector);
    Track->SetContent(PlayerHealthFill);

    auto *XPTrack = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), "PondXPTrack");
    XPTrack->SetBrush(
        FSlateRoundedBoxBrush(ErashuPond::Forest(), 11.f, ErashuPond::Mint().CopyWithNewOpacity(.6), 1.f));
    XPTrack->SetPadding(2);
    auto *XPSlot = Canvas->AddChildToCanvas(XPTrack);
    XPSlot->SetPosition(FVector2D(795, 108));
    XPSlot->SetSize(FVector2D(330, 22));
    auto *XP = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), "PondXPFill");
    FProgressBarStyle XPStyle;
    XPStyle.SetBackgroundImage(FSlateColorBrush(FLinearColor::Transparent));
    XPStyle.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 9.f));
    XP->SetWidgetStyle(XPStyle);
    XP->SetFillColorAndOpacity(ErashuPond::Mint());
    XP->SetBorderPadding(FVector2D::ZeroVector);
    XPTrack->SetContent(XP);
    if (auto *Old = HUD->GetWidgetFromName("XPFill"))
        Old->SetVisibility(ESlateVisibility::Collapsed);
    if(auto* Label=HUD->GetWidgetFromName("XPLabel")){
        if(auto* Slot=Cast<UCanvasPanelSlot>(Label->Slot)){Slot->SetAutoSize(false);Slot->SetPosition(FVector2D(795,142));Slot->SetSize(FVector2D(330,30));}
        if(auto* Text=Cast<UTextBlock>(Label))Text->SetJustification(ETextJustify::Center);
        if(auto* Text=Cast<URichTextBlock>(Label))Text->SetJustification(ETextJustify::Center);
    }
    auto *LimbPanel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), "PondLimbPanel");
    LimbPanel->SetBrush(FSlateRoundedBoxBrush(ErashuPond::Forest().CopyWithNewOpacity(.78), 16.f,
                                              ErashuPond::Mint().CopyWithNewOpacity(.4), 1.f));
    auto *LimbPanelSlot = Canvas->AddChildToCanvas(LimbPanel);
    LimbPanelSlot->SetPosition(FVector2D(1530, 974));
    LimbPanelSlot->SetSize(FVector2D(350, 86));
    LimbPanelSlot->SetZOrder(-1);
    if (auto *Old = HUD->GetWidgetFromName("LimbBack"))
        Old->SetVisibility(ESlateVisibility::Collapsed);
    TArray<UWidget *> ThemeWidgets;
    Tree->GetAllWidgets(ThemeWidgets);
    for (auto *W : ThemeWidgets)
    {
        if (auto *Text = Cast<UTextBlock>(W))
        {
            auto Info = Text->GetFont();
            Text->SetFont(ErashuPond::Font(Info.Size, true));
            Text->SetColorAndOpacity(ErashuPond::Cream());
        }
        if (auto *Rich = Cast<URichTextBlock>(W))
        {
            Rich->SetDefaultFont(ErashuPond::Font(Rich->GetName() == "LevelText" ? 34 : 20, true));
            Rich->SetDefaultColorAndOpacity(ErashuPond::Cream());
        }
        if (auto *Image = Cast<UImage>(W))
        {
            FString Name = Image->GetName();
            if (Name == "XPFill")
                Image->SetColorAndOpacity(ErashuPond::Mint());
            if (Name == "Slot0")
                Image->SetBrushFromTexture(
                    LoadObject<UTexture2D>(nullptr, TEXT("/Game/UIUX/PondTheme/Art/T_AxolotlHead.T_AxolotlHead")));
            if (Name == "LimbBack")
            {
                Image->SetBrush(FSlateRoundedBoxBrush(ErashuPond::Forest().CopyWithNewOpacity(.92), 20.f,
                                                      ErashuPond::Mint().CopyWithNewOpacity(.35), 1.f));
            }
        }
    }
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
    const FColor Fill = bCritical ? FColor(255, 149, 101) : FColor(241, 142, 121);
    const FColor Label = bCritical ? FColor(255, 181, 140) : FColor(255, 231, 188);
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
        // Keep the existing slot widgets, but present only real mount slots in a compact strip.
        if (auto *Counts = H->GetWidgetFromName("BodyCaptionCounts"))
            Counts->SetVisibility(ESlateVisibility::Collapsed);
        if (auto *Back = H->GetWidgetFromName("LimbBack"))
            Back->SetVisibility(ESlateVisibility::Collapsed);
        const bool HasMountedLimbs = !Owned.IsEmpty();
        if (auto *Panel = H->GetWidgetFromName("PondLimbPanel"))
        {
            Panel->SetVisibility(ESlateVisibility::HitTestInvisible);
            if (auto *S = Cast<UCanvasPanelSlot>(Panel->Slot))
            {
                S->SetPosition(HasMountedLimbs ? FVector2D(1602, 991) : FVector2D(1744, 1016));
                S->SetSize(HasMountedLimbs ? FVector2D(278, 69) : FVector2D(136, 44));
            }
        }
        if (auto *Caption = H->GetWidgetFromName("BodyCaption"))
        {
            Caption->SetVisibility(ESlateVisibility::HitTestInvisible);
            if (auto *S = Cast<UCanvasPanelSlot>(Caption->Slot))
            {
                S->SetPosition(HasMountedLimbs ? FVector2D(1615, 998) : FVector2D(1754, 1025));
                S->SetSize(HasMountedLimbs ? FVector2D(250, 20) : FVector2D(116, 18));
            }
        }
        const int32 VisibleSlots = FMath::Min(Slots.Num(), 6);
        const float Step = VisibleSlots > 1 ? FMath::Min(39.f, 225.f / (VisibleSlots - 1)) : 0.f;
        const float RowX = 1602.f + (278.f - ((VisibleSlots - 1) * Step + 34.f)) * .5f;
        for (int32 I = 0; I <= 5; ++I)
        {
            auto *Image = Cast<UImage>(H->GetWidgetFromName(FName(*FString::Printf(TEXT("Slot%d"), I))));
            if (!Image)
                continue;
            const bool bOccupied = I >= 1 && I <= VisibleSlots && Owned.Contains(Slots[I - 1]->GetRuntimeId());
            Image->SetVisibility(bOccupied ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
            if (auto *S = Cast<UCanvasPanelSlot>(Image->Slot))
            {
                S->SetPosition(FVector2D(RowX + (I - 1) * Step, 1021));
                S->SetSize(FVector2D(34, 34));
            }
            if (I == 0 || I > VisibleSlots)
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
                Provided ? Provided
                         : LoadObject<UTexture2D>(nullptr, *(FString(Icon == "T_Arm" || Icon == "T_Leg"
                                                                         ? TEXT("/Game/UIUX/PondTheme/Art/")
                                                                         : TEXT("/Game/UIUX/Revision2/Art/")) +
                                                             Icon)),
                false);
        }
        Live::Text(H, "BodyCaption",
                   FString::Printf(TEXT("UZUV  %d / %d"), Owned.Num(), Slots.Num()));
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
    if (LiveShortcutInput && FSlateApplication::IsInitialized())
        FSlateApplication::Get().UnregisterInputPreProcessor(LiveShortcutInput);
    LiveShortcutInput.Reset();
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
    RemoveStartupCover();
    if (EvolutionPopup) DismissFormEvolution();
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
        Limbs->OnFormEvolved.RemoveDynamic(this, &ThisClass::FormEvolved);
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
    if (N != "L_NPC" && N != "Lvl_TopDown" && N != "Level_TP_Beyza" && N != "L_UIUX_LiveIntegration" &&
        N != "L_Semender")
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
