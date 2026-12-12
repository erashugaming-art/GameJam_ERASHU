#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../Limbs/LimbTypes.h"
#include "SemenderMechanics.generated.h"

class APlayerController;
class UBoxComponent;
class UStaticMeshComponent;
class ULimbManagerComponent;
class ULimbSlotComponent;
class STextBlock;
class SVerticalBox;

UCLASS()
class ERASHUJAM_API ASemenderPuzzleDoor : public AActor
{
    GENERATED_BODY()
public:
    ASemenderPuzzleDoor();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Panel;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Clearance;
    UPROPERTY(EditAnywhere, Category="Door") FVector OpenOffset = FVector(0,0,230);
    UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="0.05")) float TravelSeconds = 1.f;
    void SetOpen(bool bOpen);
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    FVector ClosedPosition;
    bool bTargetOpen = false;
};

UCLASS()
class ERASHUJAM_API ASemenderPressurePlate : public AActor
{
    GENERATED_BODY()
public:
    ASemenderPressurePlate();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Plate;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Sensor;
    UPROPERTY(EditInstanceOnly, Category="Puzzle") TObjectPtr<ASemenderPuzzleDoor> Door;
    UPROPERTY(EditAnywhere, Category="Puzzle", meta=(ClampMin="0.1")) float RequiredMass = 1.f;
protected:
    virtual void BeginPlay() override;
private:
    FTimerHandle SampleTimer;
    FVector RestLocation;
    void Sample();
};

UCLASS()
class ERASHUJAM_API ASemenderNarrowPassage : public AActor
{
    GENERATED_BODY()
public:
    ASemenderNarrowPassage();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Barrier;
    UPROPERTY(EditAnywhere, Category="Passage", meta=(ClampMin="1")) float OpeningWidth = 100.f;
    UPROPERTY(EditAnywhere, Category="Passage", meta=(ClampMin="1")) float OpeningHeight = 120.f;
    bool Blocks(const APawn& Pawn, const ULimbManagerComponent& Manager) const;
protected:
    virtual void BeginPlay() override;
};

UCLASS()
class ERASHUJAM_API ASemenderLimbPuzzleSocket : public AActor
{
    GENERATED_BODY()
public:
    ASemenderLimbPuzzleSocket();
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Anchor;
    UPROPERTY(EditAnywhere, Category="Puzzle") TArray<ELimbType> AcceptedTypes;
    UPROPERTY(EditInstanceOnly, Category="Puzzle") TObjectPtr<ASemenderPuzzleDoor> Door;
    bool Accepts(ELimbType Type) const;
    bool Place(AActor& Dropped);
private:
    UPROPERTY() TObjectPtr<UMeshComponent> MountedVisual;
};

UCLASS()
class ERASHUJAM_API ASemenderSacrificeGate : public ASemenderPuzzleDoor
{
    GENERATED_BODY()
public:
    bool IsUnlocked() const { return bUnlocked; }
    void Unlock();
private:
    bool bUnlocked = false;
};

UCLASS()
class ERASHUJAM_API ASemenderMechanicManager : public AActor
{
    GENERATED_BODY()
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY() TObjectPtr<UInputComponent> Controls;
    TWeakObjectPtr<APlayerController> Player;
    TArray<TWeakObjectPtr<ASemenderNarrowPassage>> Passages;
    TSharedPtr<STextBlock> Status;
    TSharedPtr<SWidget> Overlay;
    FTimerHandle PollTimer;
    FName SelectedSlot;
    FName StoredPart;
    void Poll();
    TSharedPtr<SVerticalBox> MenuRows;
    UPROPERTY() TArray<FLimbData> AuthoredLimbTypes;
    bool bMenuOpen = false;
    bool bConfirmDiscard = false;
    void ToggleMenu();
    void RebuildMenu();
    void Discard();
    void Store();
    void Drop();
    void Recover();
    void Remount();
    void FitMechanism();
    void Notify(const FText& Message) const;
    ULimbManagerComponent* GetLimbs() const;
    TArray<ULimbSlotComponent*> GetSlots(ULimbManagerComponent& Manager) const;
    AActor* DropSelected(ULimbManagerComponent& Manager);
};
