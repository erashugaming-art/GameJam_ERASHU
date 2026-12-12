#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PondSpawnData.h"
#include "PondSpawnWarningWidget.generated.h"

UCLASS()
class UPondSpawnWarningWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void AddWarning(const FPondSpawnWarning& Warning);
    void RemoveWarning(int32 Id);

protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    TMap<int32, FPondSpawnWarning> Warnings;
};
