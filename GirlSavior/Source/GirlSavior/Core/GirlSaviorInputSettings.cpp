#include "Core/GirlSaviorGameUserSettings.h"

#include "InputAction.h"
#include "InputMappingContext.h"

#define LOCTEXT_NAMESPACE "GirlSaviorInputSettings"

namespace
{
struct FBindingDefinition
{
    FName Id;
    FText Label;
    FKey DefaultKey;
    FName Action;
};

const TArray<FBindingDefinition>& GetBindingDefinitions()
{
    static const TArray<FBindingDefinition> Definitions = {
        {TEXT("MoveForward"), LOCTEXT("Forward", "Движение вперёд"), EKeys::W, TEXT("IA_Move")},
        {TEXT("MoveBackward"), LOCTEXT("Backward", "Движение назад"), EKeys::S, TEXT("IA_Move")},
        {TEXT("MoveLeft"), LOCTEXT("Left", "Движение влево"), EKeys::A, TEXT("IA_Move")},
        {TEXT("MoveRight"), LOCTEXT("Right", "Движение вправо"), EKeys::D, TEXT("IA_Move")},
        {TEXT("Fire"), LOCTEXT("Fire", "Стрельба"), EKeys::LeftMouseButton, NAME_None},
        {TEXT("Dash"), LOCTEXT("Dash", "Рывок"), EKeys::LeftShift, NAME_None},
        {TEXT("Interact"), LOCTEXT("Interact", "Взаимодействие"), EKeys::E, TEXT("IA_CampInteract")},
        {TEXT("Bag"), LOCTEXT("Bag", "Сумка вылазки"), EKeys::Tab, TEXT("IA_ShowExpeditionBag")},
        {TEXT("Upgrades"), LOCTEXT("Upgrades", "Действующие усиления"), EKeys::U, TEXT("IA_ShowExpeditionUpgrades")}
    };
    return Definitions;
}

const FBindingDefinition* FindBinding(const FEnhancedActionKeyMapping& Mapping)
{
    return Mapping.Action ? GetBindingDefinitions().FindByPredicate([&Mapping](const auto& Definition)
    {
        return Mapping.Action->GetFName() == Definition.Action && Mapping.Key == Definition.DefaultKey;
    }) : nullptr;
}

bool IsSupportedBindingKey(const FKey& Key)
{
    // Escape opens/closes menus, F11 toggles fullscreen, and Tilde opens the console.
    return Key.IsValid() && Key.IsBindableToActions() && !Key.IsGamepadKey() && !Key.IsTouch()
        && !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D()
        && Key != EKeys::Escape && Key != EKeys::F11 && Key != EKeys::Tilde;
}

FKey ResolveKey(const TMap<FName, FKey>& Overrides, const FName Id, const FKey& DefaultKey)
{
    const FKey* Override = Overrides.Find(Id);
    return Override && IsSupportedBindingKey(*Override) ? *Override : DefaultKey;
}
}

TArray<FGirlSaviorEditableBinding> UGirlSaviorGameUserSettings::GetEditableBindings() const
{
    TArray<FGirlSaviorEditableBinding> Bindings;
    for (const auto& Definition : GetBindingDefinitions())
    {
        Bindings.Add({Definition.Id, Definition.Label,
            ResolveKey(BindingOverrides, Definition.Id, Definition.DefaultKey), Definition.DefaultKey});
    }
    return Bindings;
}

bool UGirlSaviorGameUserSettings::ApplyBindings(const TMap<FName, FKey>& Bindings, FText& Error)
{
    Error = FText::GetEmpty();
    TMap<FName, FKey> Candidate = BindingOverrides;
    for (const auto& [Id, Key] : Bindings)
    {
        const auto* Definition = GetBindingDefinitions().FindByPredicate([Id](const auto& Entry) { return Entry.Id == Id; });
        if (!Definition || !IsSupportedBindingKey(Key))
        {
            Error = FText::Format(LOCTEXT("InvalidKey", "Клавиша «{0}» недоступна для назначения."), Key.GetDisplayName());
            return false;
        }
        if (Key == Definition->DefaultKey)
        {
            Candidate.Remove(Id);
        }
        else
        {
            Candidate.Add(Id, Key);
        }
    }

    TMap<FKey, FText> UsedKeys;
    for (const auto& Definition : GetBindingDefinitions())
    {
        const FKey Key = ResolveKey(Candidate, Definition.Id, Definition.DefaultKey);
        if (const FText* Other = UsedKeys.Find(Key))
        {
            Error = FText::Format(LOCTEXT("ConflictingBindings", "«{0}» уже назначена для действия «{1}»."),
                Key.GetDisplayName(), *Other);
            return false;
        }
        UsedKeys.Add(Key, Definition.Label);
    }

    for (const TCHAR* ContextPath : {
        TEXT("/Game/Input/IMC_Gameplay.IMC_Gameplay"),
        TEXT("/Game/Input/IMC_Camp.IMC_Camp"),
        TEXT("/Game/Input/IMC_ExpeditionInteraction.IMC_ExpeditionInteraction"),
        TEXT("/Game/Input/IMC_ExpeditionWeapons.IMC_ExpeditionWeapons")})
    {
        const auto* Context = LoadObject<UInputMappingContext>(nullptr, ContextPath);
        if (!Context)
        {
            Error = LOCTEXT("InputContextUnavailable", "Не удалось загрузить назначения клавиш.");
            return false;
        }
        for (const auto& Mapping : Context->GetMappings())
        {
            if (!Mapping.Action || FindBinding(Mapping))
            {
                continue;
            }
            if (const auto* Label = UsedKeys.Find(Mapping.Key))
            {
                Error = FText::Format(LOCTEXT("FixedKeyConflict", "Клавиша «{0}» для действия «{1}» уже используется."),
                    Mapping.Key.GetDisplayName(), *Label);
                return false;
            }
        }
    }

    BindingOverrides = MoveTemp(Candidate);
    SaveSettings();
    OnBindingsChanged.Broadcast();
    return true;
}

FKey UGirlSaviorGameUserSettings::GetFireKey(const FKey& DefaultKey) const
{
    return ResolveKey(BindingOverrides, TEXT("Fire"), DefaultKey);
}

FKey UGirlSaviorGameUserSettings::GetDashKey() const
{
    return ResolveKey(BindingOverrides, TEXT("Dash"), EKeys::LeftShift);
}

UInputMappingContext* UGirlSaviorGameUserSettings::CreateEffectiveMappingContext(UInputMappingContext& Source, UObject& Owner) const
{
    UInputMappingContext* Result = &Source;
    for (int32 Index = 0; Index < Source.GetMappings().Num(); ++Index)
    {
        const auto& Mapping = Source.GetMappings()[Index];
        const auto* Definition = FindBinding(Mapping);
        const FKey Key = Definition ? ResolveKey(BindingOverrides, Definition->Id, Mapping.Key) : Mapping.Key;
        if (Key != Mapping.Key)
        {
            if (Result == &Source)
            {
                Result = DuplicateObject<UInputMappingContext>(&Source, &Owner);
            }
            Result->GetMapping(Index).Key = Key;
        }
    }
    return Result;
}

#undef LOCTEXT_NAMESPACE
