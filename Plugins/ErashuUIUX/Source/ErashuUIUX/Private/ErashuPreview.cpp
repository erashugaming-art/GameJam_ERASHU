#include "ErashuUIUX.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Kismet/KismetMathLibrary.h"
AErashuAnatomyPreview::AErashuAnatomyPreview()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    auto *Root = CreateDefaultSubobject<USceneComponent>(TEXT("Stage"));
    SetRootComponent(Root);
    DisplayRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
    DisplayRoot->SetupAttachment(Root);
    Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ReadOnlyBodyInstance"));
    Body->SetupAttachment(DisplayRoot);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetRelativeRotation(FRotator(0, -90, 0));
    Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("InspectionCapture"));
    Capture->SetupAttachment(Root);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->FOVAngle = 35;
    Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowFlags.SetMotionBlur(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->ShowFlags.SetBloom(false);
    auto *Key = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeyLight"));
    Key->SetupAttachment(Root);
    Key->SetRelativeLocation(FVector(150, -140, 220));
    Key->SetIntensity(16000);
    Key->SetAttenuationRadius(650);
    Key->SetLightColor(FLinearColor(1, .88, .68));
    Key->SetCastShadows(false);
    auto *Rim = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
    Rim->SetupAttachment(Root);
    Rim->SetRelativeLocation(FVector(-100, 140, 190));
    Rim->SetIntensity(24000);
    Rim->SetAttenuationRadius(650);
    Rim->SetLightColor(FLinearColor(.38, .8, .75));
    Rim->SetCastShadows(false);
}
void AErashuAnatomyPreview::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsHidden() || bSocketInspection)
        return;
    const double Now = FPlatformTime::Seconds();
    const double Elapsed = Now - LastPreviewFrame;
    if (Elapsed < 1.0 / 30.0)
        return;
    LastPreviewFrame = Now;
    bool bUpdated = false;
    const auto Advance = [&](const auto& Components)
    {
        for (const auto& Component : Components)
        {
            auto* Mesh = Cast<USkeletalMeshComponent>(Component.Get());
            if (Mesh && Mesh->IsVisible() && Mesh->GetSingleNodeInstance())
            {
                Mesh->TickAnimation(FMath::Min(static_cast<float>(Elapsed), .1f), false);
                Mesh->RefreshBoneTransforms();
                bUpdated = true;
            }
        }
    };
    Advance(SnapshotComponents);
    Advance(GeneratedComponents);
    if (bUpdated)
        Render();
}

void AErashuAnatomyPreview::InitializePreview(UErashuAnatomyDefinition *Data)
{
    Definition = Data;
    LastPreviewFrame = FPlatformTime::Seconds();
    SetActorTickEnabled(true);
    BoneMaterial =
        LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UIUX/Revision3/Art/M_PreviewBone.M_PreviewBone"));
    MetalMaterial =
        LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UIUX/Revision3/Art/M_PreviewMetal.M_PreviewMetal"));
    if (!BoneMaterial)
        BoneMaterial =
            LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (!MetalMaterial)
        MetalMaterial = BoneMaterial;
    if (Data && Data->BodyMesh)
    {
        Body->SetSkeletalMesh(Data->BodyMesh);
        for (FName Bone : Data->HiddenBodyBones)
            Body->HideBoneByName(Bone, EPhysBodyOp::PBO_None);
        Body->RefreshBoneTransforms();
    }
    Target = NewObject<UTextureRenderTarget2D>(this);
    Target->RenderTargetFormat = RTF_RGBA16f;
    Target->ClearColor = FLinearColor(.009f, .018f, .021f, 1);
    Target->TargetGamma = 2.2;
    Target->InitAutoFormat(1024, 1024);
    Target->UpdateResourceImmediate(true);
    Capture->TextureTarget = Target;
    if (auto *Base =
            LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UIUX/Revision3/Art/M_UIInspection.M_UIInspection")))
    {
        CaptureMaterial = UMaterialInstanceDynamic::Create(Base, this);
        CaptureMaterial->SetTextureParameterValue("Inspection", Target);
    }
    ResetView();
    Capture->ShowOnlyActorComponents(this);
    Render();
}
void AErashuAnatomyPreview::ClearModules()
{
    for (auto &C : GeneratedComponents)
        if (C)
            C->DestroyComponent();
    GeneratedComponents.Empty();
    Modules.Empty();
}
void AErashuAnatomyPreview::AddPart(USceneComponent *Parent, FVector A, FVector B, float Radius, bool Metal)
{
    auto *M = NewObject<UStaticMeshComponent>(this);
    AddInstanceComponent(M);
    M->SetupAttachment(Parent);
    M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetMaterial(0, Metal ? MetalMaterial : BoneMaterial);
    M->SetRelativeLocation((A + B) * .5f);
    M->SetRelativeRotation(FRotationMatrix::MakeFromZ(B - A).Rotator());
    M->SetRelativeScale3D(FVector(Radius / 50.f, Radius / 50.f, (B - A).Size() / 100.f));
    M->RegisterComponent();
    GeneratedComponents.Add(M);
    for (FVector P : {A, B})
    {
        auto *J = NewObject<UStaticMeshComponent>(this);
        AddInstanceComponent(J);
        J->SetupAttachment(Parent);
        J->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        J->SetMaterial(0, MetalMaterial);
        J->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        J->SetRelativeLocation(P);
        J->SetRelativeScale3D(FVector((Radius + 1.4f) / 50.f));
        J->RegisterComponent();
        GeneratedComponents.Add(J);
    }
}
FVector AErashuAnatomyPreview::GetMountPosition(FName Id) const
{
    if (!Definition)
        return DisplayRoot->GetComponentLocation();
    auto *M = Definition->Mounts.FindByPredicate([Id](const auto &X) { return X.Id == Id; });
    if (!M)
        return DisplayRoot->GetComponentLocation();
    if (!M->BoneName.IsNone() && Body->GetBoneIndex(M->BoneName) != INDEX_NONE)
        return Body->GetSocketLocation(M->BoneName) + DisplayRoot->GetComponentQuat().RotateVector(M->BoneOffset);
    return DisplayRoot->GetComponentTransform().TransformPosition(M->LocalPosition);
}
void AErashuAnatomyPreview::SetLoadout(const TMap<FName, FName> &Loadout)
{
    ClearModules();
    if (!Definition)
        return;
    for (auto &Pair : Loadout)
    {
        auto *Limb = Definition->Limbs.FindByPredicate([&](const auto &L) { return L.Id == Pair.Value; });
        auto *Mount = Definition->Mounts.FindByPredicate([&](const auto &M) { return M.Id == Pair.Key; });
        if (!Limb || !Mount)
            continue;
        auto *Pivot = NewObject<USceneComponent>(this);
        AddInstanceComponent(Pivot);
        Pivot->SetupAttachment(DisplayRoot);
        Pivot->RegisterComponent();
        Pivot->SetWorldLocation(GetMountPosition(Pair.Key));
        Pivot->SetRelativeScale3D(Mount->Scale);
        Pivot->SetWorldRotation(DisplayRoot->GetComponentQuat() * Mount->Rotation.Quaternion());
        Modules.Add(Pair.Key, Pivot);
        GeneratedComponents.Add(Pivot);
        if (Limb->StaticMesh && !Limb->SkeletalMesh)
        {
            auto *Mesh = NewObject<UStaticMeshComponent>(this);
            AddInstanceComponent(Mesh);
            Mesh->SetupAttachment(Pivot);
            Mesh->SetStaticMesh(Limb->StaticMesh);
            Mesh->SetRelativeTransform(Limb->RelativeTransform);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->RegisterComponent();
            GeneratedComponents.Add(Mesh);
        }
        else if (Limb->SkeletalMesh)
        {
            auto *Mesh = NewObject<USkeletalMeshComponent>(this);
            AddInstanceComponent(Mesh);
            Mesh->SetupAttachment(Pivot);
            Mesh->SetSkeletalMesh(Limb->SkeletalMesh);
            Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Mesh->SetRelativeTransform(Limb->RelativeTransform);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->RegisterComponent();
            if (Limb->PreviewAnimation)
            {
                Mesh->PlayAnimation(Limb->PreviewAnimation, true);
                Mesh->SetComponentTickEnabled(false);
            }
            GeneratedComponents.Add(Mesh);
        }
        else if (Limb->Kind == "Arm")
        {
            float Side = Pair.Key.ToString().EndsWith("L") ? -1.f : 1.f;
            AddPart(Pivot, FVector(0, 0, 0), FVector(1, Side * 11, -29), 5.2f);
            AddPart(Pivot, FVector(1, Side * 11, -29), FVector(13, Side * 13, -57), 4.f);
            for (int32 I = 0; I < 3; ++I)
                AddPart(Pivot, FVector(13, Side * 13 + (I - 1) * 3, -57), FVector(17, Side * 13 + (I - 1) * 4, -67),
                        1.1f);
        }
        else if (Limb->Kind == "Leg")
        {
            AddPart(Pivot, FVector::ZeroVector, FVector(10, 0, -38), 6.5f);
            AddPart(Pivot, FVector(10, 0, -38), FVector(-3, 0, -78), 4.5f);
            AddPart(Pivot, FVector(-3, 0, -78), FVector(22, 0, -81), 5.f, true);
        }
        else
        {
            for (int32 I = -1; I <= 1; ++I)
                AddPart(Pivot, FVector(0, I * 9, 12), FVector(4, I * 7, -23), 7, true);
        }
    }
    Capture->ClearShowOnlyComponents();
    Capture->ShowOnlyActorComponents(this);
    FitVisibleMeshes();
    Render();
}

void AErashuAnatomyPreview::FitVisibleMeshes()
{
    const FVector Center = GetActorTransform().TransformPosition(FVector(0, 0, 100));
    double Radius = 0.;
    TInlineComponentArray<UMeshComponent*> Meshes(this);
    for (const UMeshComponent* Mesh : Meshes)
    {
        if (Mesh->IsVisible() && !Mesh->bHiddenInGame)
        {
            const FBoxSphereBounds Bounds = Mesh->CalcBounds(Mesh->GetComponentTransform());
            Radius = FMath::Max(Radius, FVector::Distance(Bounds.Origin, Center) + Bounds.SphereRadius);
        }
    }
    MinimumFitDistance = FMath::Max(210.f, static_cast<float>(Radius / FMath::Sin(
        FMath::DegreesToRadians(Capture->FOVAngle * .5f)) * 1.08));
    if (Distance < MinimumFitDistance)
    {
        Distance = MinimumFitDistance;
        Orbit(0, 0);
    }
}

void AErashuAnatomyPreview::Orbit(float DeltaYaw, float DeltaPitch)
{
    Yaw = FMath::UnwindDegrees(Yaw + DeltaYaw);
    Pitch = FMath::Clamp(Pitch + DeltaPitch, -20.f, 20.f);
    DisplayRoot->SetRelativeRotation(FRotator(0, Yaw, 0));
    FVector Center(0, 0, 100);
    FVector Position = Center + FVector(Distance, 0, Pitch * 2.f);
    Capture->SetRelativeLocation(Position);
    Capture->SetRelativeRotation((Center - Position).Rotation());
    Render();
}
void AErashuAnatomyPreview::Zoom(float Amount)
{
    Distance = FMath::Clamp(Distance - Amount * 22.f, MinimumFitDistance, FMath::Max(520.f, MinimumFitDistance * 1.5f));
    Orbit(0, 0);
}
void AErashuAnatomyPreview::ResetView()
{
    Yaw = 0;
    Pitch = 0;
    Distance = FMath::Max(340.f, MinimumFitDistance);
    Orbit(0, 0);
}
FVector2D AErashuAnatomyPreview::ProjectMount(FName Id, FVector2D Size, bool &Visible) const
{
    FVector P = Capture->GetComponentTransform().InverseTransformPosition(GetMountPosition(Id));
    Visible = P.X > 1;
    if(Capture->ProjectionType==ECameraProjectionMode::Orthographic)
        return FVector2D((.5f+P.Y/Capture->OrthoWidth)*Size.X,(.5f-P.Z/Capture->OrthoWidth)*Size.Y);
    float T = FMath::Tan(FMath::DegreesToRadians(Capture->FOVAngle * .5f));
    return FVector2D((.5f + P.Y / (2 * FMath::Max(P.X, 1.) * T)) * Size.X,
                     (.5f - P.Z / (2 * FMath::Max(P.X, 1.) * T)) * Size.Y);
}
void AErashuAnatomyPreview::Render()
{
    if (Capture && Target && !IsHidden() && !IsActorBeingDestroyed())
        Capture->CaptureScene();
}
void AErashuAnatomyPreview::SetActive(bool Value)
{
    SetActorHiddenInGame(!Value);
    SetActorTickEnabled(Value);
    LastPreviewFrame = FPlatformTime::Seconds();
    Capture->bCaptureEveryFrame = false;
    if (Value)
        Render();
}

void AErashuAnatomyPreview::SnapshotActor(AActor *Source, const TArray<TWeakObjectPtr<UMeshComponent>>& OnlyMeshes)
{
    if (!Source)
        return;
    Body->SetVisibility(false);
    for (auto &C : SnapshotComponents)
        if (C)
            C->DestroyComponent();
    SnapshotComponents.Empty();
    SnapshotByName.Empty();
    TInlineComponentArray<UMeshComponent *> Meshes(Source);
    for (auto *Original : Meshes)
    {
        if ((!OnlyMeshes.IsEmpty() && !OnlyMeshes.Contains(Original)) || !Original->IsVisible() || Original->bHiddenInGame || Original->ComponentHasTag(TEXT("ExcludeFromLimbPreview")))
            continue;
        UMeshComponent *Copy = nullptr;
        if (auto *Static = Cast<UStaticMeshComponent>(Original))
        {
            auto *C = NewObject<UStaticMeshComponent>(this);
            C->SetStaticMesh(Static->GetStaticMesh());
            Copy = C;
        }
        else if (auto *Skel = Cast<USkeletalMeshComponent>(Original))
        {
            auto *C = NewObject<USkeletalMeshComponent>(this);
            C->SetSkeletalMesh(Skel->GetSkeletalMeshAsset());
            if (!Skel->GetSingleNodeInstance())
                C->SetLeaderPoseComponent(Skel);
            C->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Copy = C;
        }
        if (!Copy)
            continue;
        AddInstanceComponent(Copy);
        Copy->SetupAttachment(DisplayRoot);
        auto Transform = Original->GetComponentTransform().GetRelativeTransform(Source->GetActorTransform());
        Transform.AddToTranslation(FVector(0, 0, 100));
        Copy->SetRelativeTransform(Transform);
        for (int32 I = 0; I < Original->GetNumMaterials(); ++I)
        {
            auto *Mat = Original->GetMaterial(I);
            Copy->SetMaterial(I, Mat && Mat->GetPathName().Contains("WorldGridMaterial") ? BoneMaterial.Get() : Mat);
        }
        Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Copy->RegisterComponent();
        if (auto* Animated = Cast<USkeletalMeshComponent>(Copy))
        {
            auto* SourceMesh = CastChecked<USkeletalMeshComponent>(Original);
            if (auto* Instance = SourceMesh->GetSingleNodeInstance(); Instance && Instance->GetCurrentAsset())
            {
                Animated->PlayAnimation(Instance->GetCurrentAsset(), true);
                Animated->SetPosition(SourceMesh->GetPosition(), false);
                Animated->SetComponentTickEnabled(false);
            }
        }
        SnapshotComponents.Add(Copy);
        SnapshotByName.Add(Original->GetFName(), Copy);
    }
    FBox Bounds(ForceInit);
    for(auto& Item:SnapshotComponents)if(auto* Mesh=Cast<UMeshComponent>(Item.Get()))Bounds+=Mesh->CalcBounds(Mesh->GetComponentTransform()).GetBox();
    if(Bounds.IsValid){
        FVector Offset=FVector(0,0,100)-(Bounds.GetCenter()-GetActorLocation());
        for(auto& Item:SnapshotComponents)if(auto* Mesh=Cast<UMeshComponent>(Item.Get()))Mesh->AddRelativeLocation(Offset);
        if(Definition){Definition=DuplicateObject<UErashuAnatomyDefinition>(Definition,this);Definition->SetFlags(RF_Transient);for(auto& Mount:Definition->Mounts)Mount.LocalPosition+=Offset;}
        const FVector Extent=Bounds.GetExtent();
        const float Fit=FMath::Max(float(Extent.Y),float(Extent.Z))/FMath::Tan(FMath::DegreesToRadians(Capture->FOVAngle*.5f))*1.15f+float(Extent.X);
        Distance=FMath::Max(276.f,Fit+66.f);Orbit(0,0);
    }
    Capture->ClearShowOnlyComponents();
    Capture->ShowOnlyActorComponents(this);
    FitVisibleMeshes();
    Render();
}

void AErashuAnatomyPreview::ResetSnapshotVisibility()
{
    for (auto &Pair : SnapshotByName)
        if (Pair.Value)
            Pair.Value->SetVisibility(true);
}
void AErashuAnatomyPreview::HideSnapshotPart(FName SourceComponent)
{
    if (auto *Part = SnapshotByName.Find(SourceComponent))
        if (*Part)
            (*Part)->SetVisibility(false);
}

void AErashuAnatomyPreview::SetSocketInspectionView(bool bRear)
{
    bSocketInspection=true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    DisplayRoot->SetRelativeRotation(FRotator::ZeroRotator);
    FBox Bounds(ForceInit);
    for(const auto& Item:SnapshotComponents)if(const auto* Mesh=Cast<UMeshComponent>(Item.Get()))Bounds+=Mesh->CalcBounds(Mesh->GetComponentTransform()).GetBox();
    if(Definition)for(const auto& Mount:Definition->Mounts)Bounds+=GetMountPosition(Mount.Id);
    if(!Bounds.IsValid)Bounds=FBox(GetActorLocation()+FVector(-50,-50,50),GetActorLocation()+FVector(50,50,150));
    const FVector Center=Bounds.GetCenter(),Extent=Bounds.GetExtent();
    Capture->ProjectionType=ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth=FMath::Max(140.f,float(bRear?FMath::Max(Extent.Y,Extent.Z):FMath::Max(Extent.X,Extent.Y))*2.8f);
    Capture->SetWorldLocation(Center+(bRear?FVector(-Extent.X-600,0,0):FVector(0,0,Extent.Z+600)));
    Capture->SetWorldRotation(bRear?FRotator::ZeroRotator:FRotator(-90,0,0));
    Render();
}
