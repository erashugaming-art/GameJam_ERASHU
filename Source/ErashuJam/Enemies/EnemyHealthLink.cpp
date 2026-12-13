#include "EnemyHealthLink.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
const FName DamageFunction(TEXT("ApplyDamage"));
const FName DeathEvent(TEXT("OnDeath"));
const FName DeadFlag(TEXT("IsDead"));

const FNumericProperty* FindDamageParameter(UFunction* Function)
{
    if (!Function || Function->NumParms != 1)
    {
        return nullptr;
    }
    const FNumericProperty* Parameter = FindFProperty<FNumericProperty>(Function, TEXT("DamageAmount"));
    return Parameter && Parameter->IsFloatingPoint() && Parameter->HasAnyPropertyFlags(CPF_Parm)
        && !Parameter->HasAnyPropertyFlags(CPF_OutParm | CPF_ReturnParm) ? Parameter : nullptr;
}
}

bool UEnemyHealthLink::Connect(TSubclassOf<UActorComponent> HealthClass, float MissingHealthOverride)
{
    if (IsValid(Health))
    {
        return true;
    }
    if (!HealthClass)
    {
        return false;
    }
    UActorComponent* Component = GetOwner()->GetComponentByClass(HealthClass);
    const bool bAdded = !Component;
    if (bAdded)
    {
        Component = NewObject<UActorComponent>(GetOwner(), HealthClass);
    }
    const FMulticastDelegateProperty* Death = Component
        ? FindFProperty<FMulticastDelegateProperty>(Component->GetClass(), DeathEvent) : nullptr;
    if (!Death || !Death->SignatureFunction || Death->SignatureFunction->NumParms != 0
        || !FindDamageParameter(Component->FindFunction(DamageFunction)))
    {
        if (bAdded)
        {
            Component->DestroyComponent();
        }
        return false;
    }

    Health = Component;
    if (bAdded)
    {
        const FNumericProperty* Max = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("MaxHealth"));
        const FNumericProperty* Current = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("CurrentHealth"));
        if (Max && Current && Max->IsFloatingPoint() && Current->IsFloatingPoint())
        {
            void* MaxValue = Max->ContainerPtrToValuePtr<void>(Health);
            const double StartingHealth = MissingHealthOverride > 0.f
                ? MissingHealthOverride : FMath::Max(1.0, Max->GetFloatingPointPropertyValue(MaxValue));
            Max->SetFloatingPointPropertyValue(MaxValue, StartingHealth);
            Current->SetFloatingPointPropertyValue(Current->ContainerPtrToValuePtr<void>(Health), StartingHealth);
        }
        GetOwner()->AddInstanceComponent(Health);
        Health->RegisterComponent();
    }
    FScriptDelegate Callback;
    Callback.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UEnemyHealthLink, HandleDeath));
    Death->AddDelegate(Callback, Health);
    GetOwner()->OnTakeAnyDamage.AddUniqueDynamic(this, &ThisClass::HandleDamage);
    return true;
}

void UEnemyHealthLink::EndPlay(const EEndPlayReason::Type Reason)
{
    GetOwner()->OnTakeAnyDamage.RemoveDynamic(this, &ThisClass::HandleDamage);
    if (IsValid(Health))
    {
        if (const FMulticastDelegateProperty* Death = FindFProperty<FMulticastDelegateProperty>(Health->GetClass(), DeathEvent))
        {
            FScriptDelegate Callback;
            Callback.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UEnemyHealthLink, HandleDeath));
            Death->RemoveDelegate(Callback, Health);
        }
    }
    Super::EndPlay(Reason);
}

void UEnemyHealthLink::ScaleStartingHealth(float Scale)
{
    if (!IsValid(Health) || bDead || !FMath::IsFinite(Scale) || Scale <= 0.f)
    {
        return;
    }
    const FNumericProperty* Max = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("MaxHealth"));
    const FNumericProperty* Current = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("CurrentHealth"));
    if (Max && Current && Max->IsFloatingPoint() && Current->IsFloatingPoint())
    {
        void* MaxValue = Max->ContainerPtrToValuePtr<void>(Health);
        void* CurrentValue = Current->ContainerPtrToValuePtr<void>(Health);
        Max->SetFloatingPointPropertyValue(MaxValue, Max->GetFloatingPointPropertyValue(MaxValue) * Scale);
        Current->SetFloatingPointPropertyValue(CurrentValue, Current->GetFloatingPointPropertyValue(CurrentValue) * Scale);
    }
}

bool UEnemyHealthLink::GetHealth(float& OutCurrent, float& OutMax) const
{
    if (!IsValid(Health))
    {
        return false;
    }
    const FNumericProperty* Max = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("MaxHealth"));
    const FNumericProperty* Current = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("CurrentHealth"));
    if (!Max || !Current || !Max->IsFloatingPoint() || !Current->IsFloatingPoint())
    {
        return false;
    }
    OutMax = static_cast<float>(Max->GetFloatingPointPropertyValue(Max->ContainerPtrToValuePtr<void>(Health)));
    OutCurrent = static_cast<float>(FMath::Max(0.,
        Current->GetFloatingPointPropertyValue(Current->ContainerPtrToValuePtr<void>(Health))));
    return true;
}

void UEnemyHealthLink::SetLimbHealthBonus(float Bonus)
{
    if (!IsValid(Health) || bDead || !FMath::IsFinite(Bonus))
    {
        return;
    }
    const FNumericProperty* Max = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("MaxHealth"));
    const FNumericProperty* Current = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("CurrentHealth"));
    if (!Max || !Current || !Max->IsFloatingPoint() || !Current->IsFloatingPoint())
    {
        return;
    }
    void* MaxValue = Max->ContainerPtrToValuePtr<void>(Health);
    void* CurrentValue = Current->ContainerPtrToValuePtr<void>(Health);
    const double OldMax = Max->GetFloatingPointPropertyValue(MaxValue);
    const double NewMax = FMath::Max(1.0, OldMax + Bonus - AppliedLimbHealthBonus);
    const double AppliedDelta = NewMax - OldMax;
    Max->SetFloatingPointPropertyValue(MaxValue, NewMax);
    Current->SetFloatingPointPropertyValue(CurrentValue, FMath::Clamp(
        Current->GetFloatingPointPropertyValue(CurrentValue) + AppliedDelta, 1.0, NewMax));
    AppliedLimbHealthBonus = Bonus;
}

void UEnemyHealthLink::HandleDamage(AActor*, float Damage, const UDamageType*, AController* Instigator, AActor*)
{
    if (bDead || !IsValid(Health) || !FMath::IsFinite(Damage) || Damage <= 0.f)
    {
        return;
    }
    UFunction* Function = Health->FindFunction(DamageFunction);
    if (const FNumericProperty* Parameter = FindDamageParameter(Function))
    {
        LastDamageInstigator = Instigator;
        FStructOnScope Params(Function);
        Parameter->SetFloatingPointPropertyValue(Parameter->ContainerPtrToValuePtr<void>(Params.GetStructMemory()), Damage);

        const FNumericProperty* Current = FindFProperty<FNumericProperty>(Health->GetClass(), TEXT("CurrentHealth"));
        const void* HealthValue = Current && Current->IsFloatingPoint()
            ? Current->ContainerPtrToValuePtr<void>(Health) : nullptr;
        const double Before = HealthValue ? Current->GetFloatingPointPropertyValue(HealthValue) : 0.;
        Health->ProcessEvent(Function, Params.GetStructMemory());
        const float Applied = HealthValue
            ? static_cast<float>(Before - FMath::Max(0., Current->GetFloatingPointPropertyValue(HealthValue)))
            : Damage;
        if (FMath::IsFinite(Applied) && Applied > 0.f)
        {
            OnDamageApplied.Broadcast(GetOwner(), Instigator, Applied);
        }
    }
}

void UEnemyHealthLink::HandleDeath()
{
    if (bDead)
    {
        return;
    }
    bDead = true;
    if (const FBoolProperty* Flag = FindFProperty<FBoolProperty>(Health->GetClass(), DeadFlag))
    {
        Flag->SetPropertyValue_InContainer(Health, true);
    }
    OnDied.Broadcast(GetOwner(), LastDamageInstigator.Get());
}
