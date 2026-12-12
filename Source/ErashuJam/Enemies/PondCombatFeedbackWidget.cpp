#include "PondCombatFeedbackWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWaveProcedural.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float NumberSeconds = .7f;
constexpr float DamagePulseSeconds = .29f;
constexpr int32 MaxNumbers = 14;
constexpr int32 SampleRate = 24000;

TArray<int16> MakeHitSamples(float Duration, float Frequency, float PitchDrop, float Volume)
{
    TArray<int16> Samples;
    Samples.SetNumUninitialized(FMath::RoundToInt(Duration * SampleRate));
    FRandomStream Random(71);
    for (int32 Index = 0; Index < Samples.Num(); ++Index)
    {
        const float Time = float(Index) / SampleRate;
        const float Envelope = FMath::Min(Time / .004f, 1.f) * FMath::Square(1.f - Time / Duration);
        const float Phase = Time * (Frequency - PitchDrop * Time);
        const float Body = FMath::Sin(2.f * PI * Phase);
        const float Attack = Random.FRandRange(-1.f, 1.f) * FMath::Exp(-Time * 53.f);
        Samples[Index] = int16(Envelope * (Body * Volume + 2400.f * Attack));
    }
    return Samples;
}
}

UPondCombatFeedbackWidget::UPondCombatFeedbackWidget(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    static ConstructorHelpers::FObjectFinder<USoundClass> Effects(
        TEXT("/Game/UIUX/Revision3/Audio/SC_Effects.SC_Effects"));
    EffectsClass = Effects.Object;
    static ConstructorHelpers::FObjectFinderOptional<USoundBase> WaterDrop(
        TEXT("/Game/MainJam/Audio/SFX_WaterDropHit.SFX_WaterDropHit"));
    EnemyHitSound = WaterDrop.Get();
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UPondCombatFeedbackWidget::ShowDamage(const AActor& Target, float Damage, bool bPlayerHit)
{
    const double Now = GetWorld()->GetTimeSeconds();
    Numbers.RemoveAll([Now](const FDamageNumber& Number) { return Now - Number.StartedAt >= NumberSeconds; });
    const FObjectKey Key(&Target);
    const FVector Location = Target.GetActorLocation() + FVector(0, 0, Target.GetSimpleCollisionHalfHeight() + 22.f);
    if (FDamageNumber* Recent = Numbers.FindByPredicate([&](const FDamageNumber& Number)
        { return Number.Target == Key && Now - Number.StartedAt < .13; }))
    {
        Recent->Damage += Damage;
        Recent->Location = Location;
    }
    else
    {
        if (Numbers.Num() == MaxNumbers)
        {
            Numbers.RemoveAt(0);
        }
        Numbers.Add({Key, Location, Damage, Now, bPlayerHit});
    }

    if (bPlayerHit)
    {
        RecentPlayerHit = Now;
    }
    PlayHitSound(bPlayerHit, Now);
    ForceVolatile(true);
    GetWorld()->GetTimerManager().SetTimer(ClearTimer, this, &ThisClass::ClearFeedback, NumberSeconds);
}

void UPondCombatFeedbackWidget::PlayHitSound(bool bPlayerHit, double Now)
{
    double& NextSoundAt = bPlayerHit ? NextPlayerSoundAt : NextEnemySoundAt;
    if (Now < NextSoundAt)
    {
        return;
    }
    NextSoundAt = Now + .11;

    if (!bPlayerHit && EnemyHitSound)
    {
        // Small pitch changes keep repeated hits from sounding identical.
        UGameplayStatics::PlaySound2D(this, EnemyHitSound, 1.f, FMath::FRandRange(.93f, 1.08f));
        return;
    }

    static const TArray<int16> PlayerSamples = MakeHitSamples(.17f, 156.f, 245.f, 4900.f);
    static const TArray<int16> EnemySamples = MakeHitSamples(.105f, 345.f, 620.f, 3700.f);
    const TArray<int16>& Samples = bPlayerHit ? PlayerSamples : EnemySamples;
    USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(SampleRate);
    Wave->NumChannels = 1;
    Wave->Duration = float(Samples.Num()) / SampleRate;
    Wave->SoundClassObject = EffectsClass;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
    if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(this, Wave))
    {
        Audio->StopDelayed(Wave->Duration + .03f);
    }
}

void UPondCombatFeedbackWidget::ClearFeedback()
{
    Numbers.Reset();
    ForceVolatile(false);
    InvalidateLayoutAndVolatility();
}

void UPondCombatFeedbackWidget::NativeDestruct()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ClearTimer);
    }
    ClearFeedback();
    Super::NativeDestruct();
}

int32 UPondCombatFeedbackWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style,
    bool bEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
    if (Numbers.IsEmpty() || UGameplayStatics::IsGamePaused(this))
    {
        return Layer;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    const FVector2D Size = Geometry.GetLocalSize();
    const float Pulse = 1.f - FMath::Clamp(float(Now - RecentPlayerHit) / DamagePulseSeconds, 0.f, 1.f);
    if (Pulse > 0.f)
    {
        const float Height = Size.Y * .18f;
        const FLinearColor Red(1.f, .055f, .075f, .52f * Pulse * Pulse);
        const FLinearColor Clear = Red.CopyWithNewOpacity(0.f);
        const FVector2D Strip(Size.X, Height);
        const FVector2f End(0.f, Height);
        FSlateDrawElement::MakeGradient(Elements, Layer + 1, Geometry.ToPaintGeometry(Strip, FSlateLayoutTransform()),
            {{FVector2f::ZeroVector, Red}, {End, Clear}}, Orient_Horizontal);
        FSlateDrawElement::MakeGradient(Elements, Layer + 1,
            Geometry.ToPaintGeometry(Strip, FSlateLayoutTransform(FVector2D(0., Size.Y - Height))),
            {{FVector2f::ZeroVector, Clear}, {End, Red}}, Orient_Horizontal);
    }

    FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 24);
    Font.OutlineSettings.OutlineSize = 2;
    Font.OutlineSettings.OutlineColor = FLinearColor(.04f, .035f, .04f);
    const auto FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    for (const FDamageNumber& Number : Numbers)
    {
        const float Age = float(Now - Number.StartedAt) / NumberSeconds;
        FVector2D Position;
        if (Age >= 1.f || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
            GetOwningPlayer(), Number.Location, Position, true))
        {
            continue;
        }
        const FString Value = FString::Printf(TEXT("-%d"), FMath::Max(1, FMath::RoundToInt(Number.Damage)));
        const FVector2D TextSize = FontMeasure->Measure(Value, Font);
        Position -= FVector2D(TextSize.X * .5, TextSize.Y + 32.f * Age);
        const FLinearColor Color = Number.bPlayerHit ? FLinearColor(1.f, .29f, .33f) : FLinearColor(1.f, .89f, .56f);
        const float Alpha = FMath::Clamp((1.f - Age) * 2.5f, 0.f, 1.f);
        FSlateDrawElement::MakeText(Elements, Layer + 2, Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Position)),
            Value, Font, ESlateDrawEffect::None, Color.CopyWithNewOpacity(Alpha));
    }
    return Layer + 2;
}
