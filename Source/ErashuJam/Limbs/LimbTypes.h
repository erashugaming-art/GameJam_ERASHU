#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LimbTypes.generated.h"

class UStaticMesh;
class USkeletalMesh;
class UTexture2D;
class UAnimSequence;

UENUM(BlueprintType)
enum class ELimbType : uint8 { Arm, Leg, Head, Torso, Wing, DragonWing, Tail };

UENUM(BlueprintType)
enum class ELimbRarity : uint8 { Common, Uncommon, Rare, Epic, Legendary };

UENUM(BlueprintType)
enum class ELimbSlotType : uint8 { Universal, Top, Shoulder, Side, Bottom, Front, Back };

USTRUCT(BlueprintType)
struct ERASHUJAM_API FLimbStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") float Damage = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") float MovementSpeed = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") float Health = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") float AttackSpeed = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") float AttackRange = 0.f;

    FLimbStats& operator+=(const FLimbStats& Other);
};

USTRUCT(BlueprintType)
struct ERASHUJAM_API FLimbSlotData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") ELimbSlotType Type = ELimbSlotType::Universal;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FName SocketName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FTransform RelativeTransform;
};

USTRUCT(BlueprintType)
struct ERASHUJAM_API FLimbData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") ELimbType Type = ELimbType::Arm;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") TObjectPtr<UStaticMesh> StaticMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") TObjectPtr<USkeletalMesh> SkeletalMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb|Animation") TObjectPtr<UAnimSequence> MountedAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb|Animation") TObjectPtr<UAnimSequence> MovingAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FName AttachmentBone;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") TObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FLimbStats Modifiers;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") ELimbRarity Rarity = ELimbRarity::Common;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb", meta=(ClampMin="0")) float SelectionWeight = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") FTransform AttachmentTransform;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Limb") TArray<ELimbSlotType> CompatibleSlotTypes;

    FText GetAttackRangeText() const;
};

UCLASS(BlueprintType)
class ERASHUJAM_API ULimbDataAsset : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Limb") FLimbData Data;
};
