#if WITH_EDITOR

#include "Blueprint/UserWidget.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampInteractable.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Camp/GirlSaviorLivingShelterSite.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Slate/SceneViewport.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

#include <algorithm>
#include <initializer_list>

namespace GirlSavior::CampPIE
{
DEFINE_LOG_CATEGORY_STATIC(LogCampPIE, Log, All);

enum class EConstructionCase : uint8
{
    None, Table, Shelter, OwnedTable, OwnedShelter, Fresh
};

class FProbe
{
public:
    // Work on the current play world only, and look up the saved interactables by their stable IDs.
    explicit FProbe(UWorld& PlayWorld, FIntPoint ViewportSize, EConstructionCase InConstructionCase)
        : World(&PlayWorld), ConstructionCase(InConstructionCase), ExpectedViewportSize(ViewportSize)
    {
        Controller = Cast<AGirlSaviorCampPlayerController>(PlayWorld.GetFirstPlayerController());
        Hero = Controller.IsValid() ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
        Camera = Controller.IsValid() ? Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr;
        for (TActorIterator<AGirlSaviorCampInteractable> It(&PlayWorld); It; ++It)
        {
            Targets.Add(It->GetInteractionId(), *It);
        }

        if (!Controller.IsValid() || !Hero.IsValid() || !Camera.IsValid() || !FindTarget(TEXT("ExpeditionTable"))
            || !FindTarget(TEXT("Liora")) || !FindTarget(TEXT("Ida")) || !FindTarget(TEXT("Saira")))
        {
            UE_LOG(LogCampPIE, Error, TEXT("Camp PIE probe requires its local pawn, camera, table and three heroines."));
            return;
        }

        if (ViewportSize.X > 0 && ViewportSize.Y > 0)
        {
            Controller->SetAllowBackgroundViewportInputForTest(true);
            bBackgroundInputEnabled = true;
            const auto* Player = Controller->GetLocalPlayer();
            if (auto* Scene = Player && Player->ViewportClient ? Player->ViewportClient->GetGameViewport() : nullptr)
            {
                Scene->SetFixedViewportSize(ViewportSize.X, ViewportSize.Y);
            }
        }
        if (ConstructionCase != EConstructionCase::None)
        {
            BuildConstructionSteps();
        }
        else if (ViewportSize.X > 0 && ViewportSize.Y > 0)
        {
            BuildGatheringSteps();
        }
        else { BuildSteps(); }
        FocusPlayViewport();
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FProbe::Tick);
        CleanupHandle = FWorldDelegates::OnWorldCleanup.AddRaw(this, &FProbe::CleanupWorld);
    }

    ~FProbe() { Stop(); }

private:
    using FStep = TFunction<void()>;

    // Explicit console runs focus the PIE viewport before exercising the real input gate.
    void FocusPlayViewport() const
    {
        const ULocalPlayer* Player = Controller->GetLocalPlayer();
        const auto Viewport = Player && Player->ViewportClient ? Player->ViewportClient->GetGameViewportWidget() : nullptr;
        if (Viewport)
        {
            auto& Slate = FSlateApplication::Get();
            if (const auto Window = Slate.FindWidgetWindow(Viewport.ToSharedRef()))
            {
                Window->BringToFront(true);
            }
            Slate.SetUserFocus(Slate.GetUserIndexForKeyboard(), Viewport, EFocusCause::SetDirectly);
        }
    }

    // Use short holds with separate release frames, as Enhanced Input samples keys on tick.
    void Later(FStep Step, float Wait = 0.20f)
    {
        Steps.Add(MoveTemp(Step));
        Waits.Add(Wait);
    }

    void PressE()
    {
        Later([this] { Send(EKeys::E, IE_Pressed); });
        Later([this] { Send(EKeys::E, IE_Released); });
    }

    // Route Escape through Slate to exercise the preview handler on the modal's focused widget.
    void Escape() const
    {
        TapSlateKey(EKeys::Escape);
    }

    void TapSlateKey(const FKey& Key) const
    {
        FSlateApplication& Slate = FSlateApplication::Get();
        const FKeyEvent Event(Key, Slate.GetModifierKeys(), Slate.GetUserIndexForKeyboard(), false, 0, 0);
        Slate.ProcessKeyDownEvent(Event);
        Slate.ProcessKeyUpEvent(Event);
    }

    // Send game keys with the actual owning viewport, as physical fire admission also checks it.
    void Send(const FKey& Key, EInputEvent Event) const
    {
        if (Controller.IsValid())
        {
            const ULocalPlayer* Player = Controller->GetLocalPlayer();
            FViewport* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
            Controller->InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
        }
    }

    AGirlSaviorCampInteractable* FindTarget(FName Id) const
    {
        const auto* Target = Targets.Find(Id);
        return Target ? Target->Get() : nullptr;
    }

    FName PromptId() const
    {
        const auto* Target = Controller->GetDisplayedTarget();
        return Target ? Target->GetInteractionId() : NAME_None;
    }

    UWidget* Widget(FName Name) const
    {
        const UUserWidget* Modal = Controller->GetModalWidget();
        return Modal ? Modal->GetWidgetFromName(Name) : nullptr;
    }

    // Check the visible button binding and eligibility together.
    void Click(FName Name)
    {
        auto* Button = Cast<UButton>(Widget(Name));
        if (Check(Button && Button->GetIsEnabled(), FString::Printf(TEXT("Button %s is available"), *Name.ToString())))
        {
            Button->OnClicked.Broadcast();
        }
    }

    // Exercise Slate hit-testing on a real button in the PIE viewport.
    void ClickWithPointer(FName Name)
    {
        ClickWithPointer(Cast<UButton>(Widget(Name)));
    }

    void ClickWithPointer(UButton* Button)
    {
        const auto WidgetSlate = Button ? Button->GetCachedWidget() : nullptr;
        auto& Slate = FSlateApplication::Get();
        const auto Window = WidgetSlate ? Slate.FindWidgetWindow(WidgetSlate.ToSharedRef()) : nullptr;
        const FString ButtonName = GetNameSafe(Button);
        if (Check(Button && Button->GetIsEnabled() && Window, FString::Printf(TEXT("%s is rendered and enabled"), *ButtonName)))
        {
            const FGeometry& Geometry = Button->GetCachedGeometry();
            const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * 0.5f);
            const FVector2D InitialCursor = Slate.GetCursorPos();
            Slate.SetCursorPos(Center);
            const uint32 UserIndex = Slate.GetUserIndexForKeyboard();
            const uint32 PointerIndex = FSlateApplication::CursorPointerIndex;
            const FModifierKeysState Modifiers = Slate.GetModifierKeys();
            // Slate buttons require a hovered pointer on release. A programmatic move needs its own event.
            Slate.ProcessMouseMoveEvent(FPointerEvent(UserIndex, PointerIndex,
                Center, InitialCursor, {}, EKeys::Invalid, 0.f, Modifiers));
            Check(WidgetSlate->IsHovered(), FString::Printf(TEXT("PIE pointer hits %s"), *ButtonName));
            Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), FPointerEvent(UserIndex, PointerIndex,
                Center, Center, {EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0.f, Modifiers));
            Slate.ProcessMouseButtonUpEvent(FPointerEvent(UserIndex, PointerIndex,
                Center, Center, {}, EKeys::LeftMouseButton, 0.f, Modifiers));
        }
    }

    UGirlSaviorExpeditionCardWidget* FindGatheringCard() const
    {
        const auto* Modal = Cast<UGirlSaviorCampPreparationWidget>(Controller->GetModalWidget());
        return Modal ? Modal->GetExpeditionCard(TEXT("ResourceGathering.Weapon")) : nullptr;
    }

    static inline const FName TableOfferButton = TEXT("ExpeditionTableOfferButton");
    static inline const FName ShelterOfferButton = TEXT("LivingShelterOfferButton");
    static inline const FName ConstructionConfirmButton = TEXT("ConfirmConstructionButton");

    bool IsTableCase() const
    {
        return ConstructionCase == EConstructionCase::Table || ConstructionCase == EConstructionCase::OwnedTable;
    }

    bool IsPurchaseCase() const
    {
        return ConstructionCase == EConstructionCase::Table || ConstructionCase == EConstructionCase::Shelter;
    }

    UGirlSaviorCampaignSaveSubsystem* GetCampaign() const
    {
        auto* GameInstance = World->GetGameInstance();
        return GameInstance ? GameInstance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
    }

    FName SelectedConstructionButton() const
    {
        return IsTableCase() ? TableOfferButton : ShelterOfferButton;
    }

    void CaptureConstruction(const TCHAR* Screen) const
    {
        const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
            / TEXT("CampConstruction/19C/PIE"));
        IFileManager::Get().MakeDirectory(*Directory, true);
        const TCHAR* Case = ConstructionCase == EConstructionCase::Fresh ? TEXT("Fresh")
            : ConstructionCase == EConstructionCase::OwnedTable ? TEXT("OwnedTable")
            : ConstructionCase == EConstructionCase::OwnedShelter ? TEXT("OwnedShelter")
            : IsTableCase() ? TEXT("Table") : TEXT("Shelter");
        const FString FileName = FString::Printf(TEXT("%s-%dx%d-%s.png"), Case,
            ExpectedViewportSize.X, ExpectedViewportSize.Y, Screen);
        FScreenshotRequest::RequestScreenshot(Directory / FileName, true, false);
    }

    bool ConfirmEnabled() const
    {
        const auto* Button = Cast<UButton>(Widget(ConstructionConfirmButton));
        return Button && Button->IsVisible() && Button->GetIsEnabled();
    }

    void SetConstructionWriteFailure(bool bFail)
    {
#if WITH_DEV_AUTOMATION_TESTS || UE_BUILD_DEVELOPMENT
        if (auto* Campaign = World.IsValid() ? GetCampaign() : nullptr)
        {
            const bool bConfigured = Campaign->SetBankWriteFailureForTests(Campaign->GetCampaignId(), bFail);
            if (Check(bConfigured, TEXT("Set write failure only on the isolated Camp test profile")))
            {
                bConstructionWriteFailure = bFail;
            }
        }
#endif
    }

    bool ButtonHasFocus(FName Name) const
    {
        const auto* Button = Cast<UButton>(Widget(Name));
        return Button && Button->IsVisible() && Button->HasUserFocus(Controller.Get());
    }

    void CheckMaterialLine(FName Label, const TCHAR* Material, const TCHAR* Price, const TCHAR* Outcome)
    {
        Check(TextContains(Label, Material) && TextContains(Label, Price) && TextContains(Label, Outcome),
            FString::Printf(TEXT("Rendered %s line contains %s and %s"), Material, Price, Outcome));
    }

    void ActivateWithKeyboard(FName Name)
    {
        for (int32 Move = 0; Move < 12 && !ButtonHasFocus(Name); ++Move)
        {
            TapSlateKey(EKeys::Tab);
        }
        if (Check(ButtonHasFocus(Name), FString::Printf(TEXT("Tab can reach %s"), *Name.ToString())))
        {
            TapSlateKey(EKeys::Enter);
        }
    }

    bool CheckConstructionState(bool bBuilt)
    {
        const auto* Campaign = GetCampaign();
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        const auto* Table = Cast<AGirlSaviorExpeditionTable>(FindTarget(TEXT("ExpeditionTable")));
        const auto* Shelter = Table ? Table->GetLivingShelterSite() : nullptr;
        const uint8 TableLevel = bBuilt && IsTableCase() ? 2 : 1;
        const uint8 ShelterLevel = bBuilt && !IsTableCase() ? 1 : 0;
        const bool bFresh = ConstructionCase == EConstructionCase::Fresh;
        const int32 Materials = bBuilt || bFresh ? 0 : 6;
        const int32 Assemblies = bFresh || (bBuilt && IsTableCase()) ? 0 : 1;
        const int64 Generation = Campaign ? Campaign->GetGeneration() : 0;
        const int32 ReceiptCount = State ? State->CampConstructionPurchaseReceipts.Num() : 0;
        UE_LOG(LogCampPIE, Display, TEXT("Construction readback: generation=%lld materials=%d assemblies=%d receipts=%d table=%d shelter=%d"),
            Generation, State ? State->Warehouse.FindRef(TEXT("BuildingMaterials")) : -1,
            State ? State->Warehouse.FindRef(TEXT("MountingAssembly")) : -1, ReceiptCount,
            Table ? Table->GetPresentedTableLevel() : -1, Shelter ? Shelter->GetPresentedShelterLevel() : -1);
        const bool bStateMatches = Check(State && State->CampBuildings.ExpeditionTableLevel == TableLevel
            && State->CampBuildings.LivingShelterLevel == ShelterLevel
            && State->Warehouse.FindRef(TEXT("BuildingMaterials")) == Materials
            && State->Warehouse.FindRef(TEXT("MountingAssembly")) == Assemblies && ReceiptCount == (bBuilt ? 1 : 0)
            && Generation == StartingConstructionGeneration + (bBuilt && IsPurchaseCase() ? 1 : 0),
            TEXT("Committed levels, warehouse, construction receipt count and generation match"));
        const bool bSiteMatches = Check(Table && Table->HasConstructionPresentation() && Shelter
            && Table->GetPresentedTableLevel() == TableLevel && Shelter->GetPresentedShelterLevel() == ShelterLevel,
            TEXT("Saved Table and Shelter actors present the committed levels"));
        const AStaticMeshActor* TableRail = nullptr;
        const AStaticMeshActor* ShelterTent = nullptr;
        for (TActorIterator<AStaticMeshActor> Mesh(World.Get()); Mesh; ++Mesh)
        {
            if (Mesh->GetAttachParentActor() == Table && Mesh->GetActorLabel() == TEXT("Table_SurveyRail"))
            {
                TableRail = *Mesh;
            }
            if (Mesh->GetAttachParentActor() == Shelter && Mesh->GetActorLabel() == TEXT("Shelter_Tent"))
            {
                ShelterTent = *Mesh;
            }
        }
        const bool bVisibilityMatches = Check(TableRail && ShelterTent
            && TableRail->IsHidden() == (TableLevel == 1) && ShelterTent->IsHidden() == (ShelterLevel == 0),
            TEXT("The bound survey rail and shelter tent have the expected in-game visibility"));
        if (bBuilt && State && ReceiptCount == 1)
        {
            const auto& Receipt = State->CampConstructionPurchaseReceipts[0];
            const TArray<FGirlSaviorMaterialAward> TableCost = {{TEXT("BuildingMaterials"), 6}, {TEXT("MountingAssembly"), 1}};
            const TArray<FGirlSaviorMaterialAward> ShelterCost = {{TEXT("BuildingMaterials"), 6}};
            Check(Receipt.CampaignId == Campaign->GetCampaignId() && Receipt.OperationId.IsValid()
                && Receipt.Building == (IsTableCase() ? EGirlSaviorCampBuilding::ExpeditionTable : EGirlSaviorCampBuilding::LivingShelter)
                && Receipt.ExpectedCurrentLevel == (IsTableCase() ? 1 : 0) && Receipt.TargetLevel == (IsTableCase() ? 2 : 1)
                && Receipt.ShownCost == (IsTableCase() ? TableCost : ShelterCost),
                TEXT("The one purchase receipt records the exact offer and shown cost"));
        }
        return bStateMatches && bSiteMatches && bVisibilityMatches;
    }

    void BuildConstructionSteps()
    {
        const bool bFresh = ConstructionCase == EConstructionCase::Fresh;
        const bool bOwned = !bFresh && !IsPurchaseCase();
        Later([this, bFresh, bOwned]
        {
            const auto* Campaign = GetCampaign();
            const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
            const auto* Player = Controller->GetLocalPlayer();
            const auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
            if (!Check(World->GetMapName().Contains(TEXT("CampPrototype")) && Viewport
                && Viewport->GetSizeXY() == ExpectedViewportSize && PageIs(EGirlSaviorCampPage::Walking)
                && Controller->CanUseGameplayInput(), TEXT("Fresh saved Camp PIE accepts gameplay input at the requested size"))
                || !Check(State && Campaign->UsesIsolatedCampaignStorage() && !State->PendingExpeditionResultRunId.IsValid()
                    && !State->GetActiveExpeditionCheckpoint()
                    && (State->RescuedHeroineIds.Contains(TEXT("Liora")) != bFresh),
                    TEXT("The matching isolated Camp fixture is loaded with no pending result or checkpoint")))
            {
                Finish();
                return;
            }
            StartingConstructionGeneration = Campaign->GetGeneration();
            if (!CheckConstructionState(bOwned))
            {
                Finish();
                return;
            }
            WalkTo(FindTarget(TEXT("ExpeditionTable"))->GetInteractionLocation(), TEXT("ExpeditionTable"));
        }, 0.5f);
        Later([this, bOwned]
        {
            Check(PromptId() == TEXT("ExpeditionTable"), TEXT("WASD reaches the saved Table prompt"));
            CaptureConstruction(bOwned ? TEXT("ColdCamp") : TEXT("StartingCamp"));
        });
        PressE();
        Later([this, bFresh]
        {
            const auto* Modal = Controller->GetModalWidget();
            if (!Check(PageIs(EGirlSaviorCampPage::Missions) && Modal
                && Modal->GetClass()->GetName().Contains(TEXT("WBP_CampPreparation")),
                TEXT("E opens Missions on the saved Camp preparation widget")))
            {
                Finish();
                return;
            }
            if (!bFresh && IsPurchaseCase())
            {
                auto* Card = FindGatheringCard();
                if (!Check(Card != nullptr, TEXT("The saved Table lists Resource Gathering")))
                {
                    Finish();
                    return;
                }
                for (UWidget* Parent = Card->GetParent(); Parent; Parent = Parent->GetParent())
                {
                    if (auto* Scroll = Cast<UScrollBox>(Parent))
                    {
                        Scroll->ScrollWidgetIntoView(Card, false);
                        break;
                    }
                }
            }
        });
        if (IsPurchaseCase())
        {
            Later([this]
            {
                auto* Card = FindGatheringCard();
                ClickWithPointer(Card ? Card->GetActivationButton() : nullptr);
            });
            Later([this] { ClickWithPointer(TEXT("MissionConfigureButton")); });
            Later([this]
            {
                Check(PageIs(EGirlSaviorCampPage::Preparation), TEXT("The chosen mission enters Preparation"));
                ClickWithPointer(TEXT("CampAbilityButton0"));
            });
            Later([this] { ClickWithPointer(TEXT("CampSupportSlot1")); });
            Later([this]
            {
                Check(HasDraft({NAME_None, TEXT("StaticTrace")}), TEXT("A Liora support draft is in the second slot"));
                Escape();
            });
        }
        Later([this] { ClickWithPointer(TEXT("BuildingsTabButton")); });
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Buildings) && ButtonHasFocus(TableOfferButton)
                && Widget(ShelterOfferButton), TEXT("Buildings opens with both offers and focuses the Table offer"));
            if (IsPurchaseCase())
            {
                Check(ConfirmEnabled(), TEXT("The exact stock can buy Table II"));
                CheckMaterialLine(TEXT("ConstructionMaterial0"), TEXT("Стройматериалы"), TEXT("Цена 6"), TEXT("Останется 0"));
                CheckMaterialLine(TEXT("ConstructionMaterial1"), TEXT("Монтажный узел"), TEXT("Цена 1"), TEXT("Останется 0"));
                Check(TextContains(TEXT("ConstructionDetails"), TEXT("Уровень 1 → 2")), TEXT("The Table quote shows the upgrade from I to II"));
            }
            else if (IsTableCase() || ConstructionCase == EConstructionCase::Fresh)
            {
                Check(!ConfirmEnabled(), TEXT("A built or rescue-locked Table cannot be purchased"));
            }
            Check(TextContains(TEXT("ConstructionDetails"), TEXT("Разведк")), TEXT("The Table details explain its effect on reconnaissance"));
            if (ConstructionCase == EConstructionCase::Fresh)
            {
                Check(TextContains(TEXT("ExpeditionTableOfferLabel"), TEXT("Спасите")), TEXT("The locked Table identifies the rescue condition"));
            }
            CaptureConstruction(TEXT("TableQuote"));
        });
        Later([this] { ClickWithPointer(ShelterOfferButton); });
        Later([this, bOwned]
        {
            const bool bShelterAvailable = IsPurchaseCase();
            Check(ConfirmEnabled() == bShelterAvailable, TEXT("The selected Shelter offer shows the expected purchase eligibility"));
            Check(TextContains(TEXT("ConstructionDetails"), TEXT("личных сцен")), TEXT("The Shelter details explain its effect on personal scenes"));
            if (bShelterAvailable)
            {
                CheckMaterialLine(TEXT("ConstructionMaterial0"), TEXT("Стройматериалы"), TEXT("Цена 6"), TEXT("Останется 0"));
                Check(TextContains(TEXT("ConstructionDetails"), TEXT("Уровень 0 → 1")), TEXT("The Shelter quote shows the first construction level"));
            }
            if (ConstructionCase == EConstructionCase::Fresh)
            {
                Check(TextContains(TEXT("LivingShelterOfferLabel"), TEXT("Спасите")), TEXT("The locked Shelter identifies the rescue condition"));
            }
            CaptureConstruction(TEXT("ShelterQuote"));
            CheckConstructionState(bOwned);
        });
        if (IsPurchaseCase())
        {
            Later([this] { ClickWithPointer(TEXT("MissionsTabButton")); });
            Later([this]
            {
                const auto* Card = FindGatheringCard();
                const auto* CardButton = Card ? Card->GetActivationButton() : nullptr;
                Check(PageIs(EGirlSaviorCampPage::Missions) && CardButton && CardButton->HasUserFocus(Controller.Get())
                    && TextContains(TEXT("CampMissionName"), TEXT("Сбор ресурсов"))
                    && Controller->GetDraft().GetMissionId() == TEXT("ResourceGathering.Weapon")
                    && HasDraft({NAME_None, TEXT("StaticTrace")}), TEXT("Missions restores the inspected card, focus and support draft"));
                CheckConstructionState(false);
                ClickWithPointer(TEXT("BuildingsTabButton"));
            });
        }
        if (!bFresh)
        {
            Later([this] { ClickWithPointer(SelectedConstructionButton()); });
        }
        if (IsPurchaseCase())
        {
            if (IsTableCase())
            {
                Later([this]
                {
                    SetConstructionWriteFailure(true);
                    ClickWithPointer(ConstructionConfirmButton);
                });
                Later([this]
                {
                    CheckConstructionState(false);
                    Check(ConfirmEnabled() && TextContains(TEXT("ConstructionStatus"), TEXT("Не удалось записать кампанию")),
                        TEXT("Failed confirmation retains the old card and site with a visible retry"));
                    CaptureConstruction(TEXT("Retry"));
                    ClickWithPointer(TEXT("MissionsTabButton"));
                });
                Later([this] { ClickWithPointer(TEXT("MissionConfigureButton")); });
                Later([this]
                {
                    Check(PageIs(EGirlSaviorCampPage::Preparation) && !LaunchEnabled(),
                        TEXT("Preparation stays available and launch waits for the pending purchase"));
                    Escape();
                });
                Later([this]
                {
                    ClickWithPointer(TEXT("BuildingsTabButton"));
                    SetConstructionWriteFailure(false);
                });
                Later([this] { Check(ConfirmEnabled(), TEXT("Returning to Buildings keeps the same purchase retry available")); });
            }
            Later([this]
            {
                if (IsTableCase())
                {
                    ClickWithPointer(ConstructionConfirmButton);
                }
                else
                {
                    ActivateWithKeyboard(ConstructionConfirmButton);
                }
            });
            Later([this]
            {
                CheckConstructionState(true);
                Check(!ConfirmEnabled() && ButtonHasFocus(SelectedConstructionButton()),
                    TEXT("Built offer disables confirmation and restores focus to its card"));
                Check(TextContains(IsTableCase() ? TEXT("ExpeditionTableOfferLabel") : TEXT("LivingShelterOfferLabel"), TEXT("Построено"))
                    && TextContains(TEXT("ConstructionStatus"), TEXT("Постройка завершена")),
                    TEXT("Built card and success message visibly confirm the purchase"));
                CaptureConstruction(TEXT("BuiltQuote"));
            });
            Later([this]
            {
                TapSlateKey(EKeys::Enter);
                TapSlateKey(EKeys::Enter);
                CheckConstructionState(true);
            });
            Later([this] { ClickWithPointer(IsTableCase() ? ShelterOfferButton : TableOfferButton); });
            Later([this]
            {
                Check(!ConfirmEnabled(), TEXT("The other construction offer is now short of materials"));
                CheckMaterialLine(TEXT("ConstructionMaterial0"), TEXT("Стройматериалы"), TEXT("Цена 6"), TEXT("Не хватает 6"));
                if (!IsTableCase())
                {
                    CheckMaterialLine(TEXT("ConstructionMaterial1"), TEXT("Монтажный узел"), TEXT("Цена 1"), TEXT("Останется 0"));
                }
                CaptureConstruction(TEXT("Shortfall"));
            });
        }
        else if (bOwned)
        {
            Later([this]
            {
                Check(!ConfirmEnabled() && TextContains(IsTableCase() ? TEXT("ExpeditionTableOfferLabel") : TEXT("LivingShelterOfferLabel"),
                    TEXT("Построено")), TEXT("Cold reopen shows the built card with confirmation unavailable"));
                TapSlateKey(EKeys::Enter);
                CaptureConstruction(TEXT("ColdBuiltQuote"));
            });
        }
        Later([this] { Escape(); });
        Later([this, bFresh]
        {
            Check(PageIs(EGirlSaviorCampPage::Walking) && Controller->CanUseGameplayInput(),
                TEXT("Escape closes Buildings and restores gameplay focus"));
            CheckConstructionState(!bFresh);
            if (IsPurchaseCase())
            {
                CaptureConstruction(TEXT("BuiltCamp"));
            }
        });
    }

    void BuildGatheringSteps()
    {
        Later([this]
        {
            const auto* Player = Controller->GetLocalPlayer();
            const auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
            const FIntPoint View = Viewport ? Viewport->GetSizeXY() : FIntPoint::ZeroValue;
            UE_LOG(LogCampPIE, Display, TEXT("Gathering viewport %dx%d."), View.X, View.Y);
            if (!Check(Controller->CanUseGameplayInput(), TEXT("Camp PIE viewport accepts gameplay input")))
            {
                Finish();
                return;
            }
            WalkTo(FindTarget(TEXT("ExpeditionTable"))->GetInteractionLocation(), TEXT("ExpeditionTable"));
        });
        PressE();
        Later([this]
        {
            auto* Card = FindGatheringCard();
            if (!Check(PageIs(EGirlSaviorCampPage::Missions) && Card, TEXT("E opens the saved gathering card")))
            {
                Finish();
                return;
            }
            const auto& View = Card->GetCardView();
            Check(View.Status == EGirlSaviorExpeditionCardStatus::Available
                && View.Description.ToString().Contains(TEXT("Материалы для оружия"))
                && View.RewardName.ToString().Contains(TEXT("Стройматериалы за цель"))
                && View.RewardName.ToString().Contains(TEXT("уникальный материал")), TEXT("Available card shows profile and separate awards"));
            for (UWidget* Parent = Card->GetParent(); Parent; Parent = Parent->GetParent())
            {
                if (auto* Scroll = Cast<UScrollBox>(Parent))
                {
                    Scroll->ScrollWidgetIntoView(Card, false);
                    break;
                }
            }
        });
        Later([this] { ClickWithPointer(FindGatheringCard() ? FindGatheringCard()->GetActivationButton() : nullptr); });
        Later([this]
        {
            Check(TextContains(TEXT("CampMissionName"), TEXT("Сбор ресурсов")), TEXT("Pointer selects Resource Gathering"));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("CampGatheringCard.png")), true, false);
        });
        Later([this] { ClickWithPointer(TEXT("MissionConfigureButton")); });
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Preparation) && LaunchEnabled(), TEXT("Prepare with the starter loadout"));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("CampGatheringPrep.png")), true, false);
        });
        Later([this] { Escape(); });
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Missions) && TextContains(TEXT("CampMissionName"), TEXT("Сбор ресурсов")),
                TEXT("Escape returns to the selected gathering card"));
            Finish();
        });
    }

    bool LaunchEnabled() const
    {
        const auto* Launch = Cast<UButton>(Widget(TEXT("LaunchButton")));
        return Launch && Launch->GetIsEnabled();
    }

    bool PageIs(EGirlSaviorCampPage Page) const
    {
        return Controller->GetCurrentPage() == Page;
    }

    bool HasDraft(std::initializer_list<FName> Ids) const
    {
        const TConstArrayView<FName> Actual = Controller->GetDraft().GetAbilityIds();
        return Actual.Num() == static_cast<int32>(Ids.size()) &&
            std::equal(Actual.begin(), Actual.end(), Ids.begin());
    }

    bool TextContains(FName Name, const TCHAR* Text) const
    {
        const auto* Label = Cast<UTextBlock>(Widget(Name));
        return Label && Label->GetText().ToString().Contains(Text);
    }

    // Move the hero without saving any fixture changes for the controlled interaction cases.
    void Place(const FVector& Position) const
    {
        Hero->GetCharacterMovement()->StopMovementImmediately();
        Hero->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
        Camera->RequestFollowSnap();
    }

    // Drive the normal screen-relative mappings, slowing near waypoints by releasing keys.
    void WalkTo(const FVector& Destination, FName WantedPrompt = NAME_None, bool bTestCombatKeys = false)
    {
        WalkDestination = Destination;
        WalkPrompt = WantedPrompt;
        bWalking = true;
        bCombatKeysHeld = bTestCombatKeys;
        WalkElapsed = 0.f;
        UpdateWalkKeys();
        if (bCombatKeysHeld)
        {
            Send(EKeys::LeftShift, IE_Pressed);
            Send(EKeys::LeftMouseButton, IE_Pressed);
        }
    }

    void UpdateWalkKeys()
    {
        const FVector Direction = (WalkDestination - Hero->GetActorLocation()).GetSafeNormal2D();
        const double Across = FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0)));
        const double Along = FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1)));
        TArray<FKey> NewKeys;
        if (FMath::Abs(Across) > 0.38)
        {
            NewKeys.Add(Across > 0 ? EKeys::D : EKeys::A);
        }
        if (FMath::Abs(Along) > 0.38)
        {
            NewKeys.Add(Along > 0 ? EKeys::W : EKeys::S);
        }
        for (const auto& Key : WalkKeys)
        {
            if (!NewKeys.Contains(Key))
            {
                Send(Key, IE_Released);
            }
        }
        for (const auto& Key : NewKeys)
        {
            if (!WalkKeys.Contains(Key))
            {
                Send(Key, IE_Pressed);
            }
        }
        WalkKeys = MoveTemp(NewKeys);
    }

    void EndWalk()
    {
        for (const auto& Key : WalkKeys)
        {
            Send(Key, IE_Released);
        }
        WalkKeys.Reset();
        if (bCombatKeysHeld)
        {
            Send(EKeys::LeftShift, IE_Released);
            Send(EKeys::LeftMouseButton, IE_Released);
            bCombatKeysHeld = false;
        }
        bWalking = false;
    }

    // A query-only box tests chest-to-anchor visibility independently of overlap and movement.
    void AddVisibilityBlocker()
    {
        Blocker = World->SpawnActor<AActor>();
        if (!Blocker.IsValid())
        {
            return;
        }
        auto* Box = NewObject<UBoxComponent>(Blocker.Get());
        Blocker->SetRootComponent(Box);
        const FVector Anchor = FindTarget(TEXT("ExpeditionTable"))->GetInteractionLocation();
        Box->SetWorldLocation((Hero->GetActorLocation() + Anchor) * 0.5 + FVector(0, 0, 18));
        Box->SetBoxExtent(FVector(25, 25, 60));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        Box->RegisterComponent();
    }

    void RemoveVisibilityBlocker()
    {
        if (Blocker.IsValid())
        {
            Blocker->Destroy();
        }
        Blocker.Reset();
    }

    // Walk into each heroine's prompt and verify the profile matches the nearby target.
    void AddHeroineSteps(FName Id, const TCHAR* LocalName)
    {
        Later([this, Id]
        {
            const FVector Anchor = FindTarget(Id)->GetInteractionLocation();
            WalkTo(Anchor, Id);
        });
        Later([this, Id]
        {
            Check(PromptId() == Id, FString::Printf(TEXT("WASD reaches the heroine prompt: %s"), *Id.ToString()));
        });
        PressE();
        Later([this, Id, LocalName]
        {
            Check(PageIs(EGirlSaviorCampPage::Heroine) && TextContains(TEXT("CampHeroineName"), LocalName),
                FString::Printf(TEXT("E opens the corresponding heroine profile: %s"), *Id.ToString()));
            Check(PromptId().IsNone() && !Controller->GetGameplayInputAvailable(), TEXT("Heroine profile owns focus"));
            Click(TEXT("HeroineBackButton"));
        });
        Later([this] { Check(PageIs(EGirlSaviorCampPage::Walking), TEXT("Heroine Back returns to walking")); });
    }

    // Use the actual save's spawn and UI bindings before any isolated positioning cases.
    void BuildSteps()
    {
        Later([this]
        {
            SpawnPosition = Hero->GetActorLocation();
            Check(World->GetMapName().Contains(TEXT("CampPrototype"))
                && Controller->GetClass()->GetName().Contains(TEXT("BP_CampPlayerController"))
                && Hero->GetClass()->GetName().Contains(TEXT("BP_Character"))
                && Camera->GetClass()->GetName().Contains(TEXT("BP_CameraManager")),
                TEXT("Camp uses its controller and the shared pawn and camera"));
            Check(FMath::IsNearlyEqual(FVector::Dist2D(SpawnPosition,
                FindTarget(TEXT("ExpeditionTable"))->GetInteractionLocation()), 300.0, 30.0),
                TEXT("Spawn is about 300 cm from the expedition table"));
            if (!Check(Controller->CanUseGameplayInput(), TEXT("PIE game viewport has gameplay focus")))
            {
                Finish();
                return;
            }
            Check(PromptId().IsNone(), TEXT("Spawn is outside interaction range"));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
                FPaths::ProjectSavedDir() / TEXT("Camp2/CampWalk.png")), true, false);
        }, 0.5f);
        PressE();
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Walking), TEXT("E away from interactables does nothing"));
            WalkTo(FindTarget(TEXT("ExpeditionTable"))->GetInteractionLocation(), TEXT("ExpeditionTable"), true);
        });
        Later([this]
        {
            const auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
            Check(!Movement->IsDashing() && Movement->GetDashCooldownRemaining() == 0,
                TEXT("Left Shift while walking does not start or spend a dash"));
            Check(!Controller->IsFireAllowed() && !TActorIterator<AGirlSaviorTestProjectile>(World.Get()),
                TEXT("LMB is blocked and spawns no projectile"));
            Check(FVector::Dist2D(SpawnPosition, Hero->GetActorLocation()) > 60 && PromptId() == TEXT("ExpeditionTable"),
                TEXT("WASD walks from spawn into the table prompt"));
        });
        PressE();
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Missions) && TextContains(TEXT("CampMissionName"), TEXT("Боевой маршрут")),
                TEXT("E opens the table mission list"));
            Check(PromptId().IsNone() && !Controller->GetGameplayInputAvailable() && !Controller->IsPaused(),
                TEXT("Modal hides prompt and suspends gameplay without pausing"));
            ClickWithPointer(TEXT("MissionConfigureButton"));
            const auto* Switcher = Cast<UWidgetSwitcher>(Widget(TEXT("CampPageSwitcher")));
            if (!Check(PageIs(EGirlSaviorCampPage::Preparation) && Switcher && Switcher->GetActiveWidgetIndex() == 1,
                TEXT("PIE mouse click switches to the separate preparation page")))
            {
                Finish();
                return;
            }
            Check(HasDraft({}) && LaunchEnabled(), TEXT("Empty support can launch"));
            ModalPosition = Hero->GetActorLocation();
            Send(EKeys::W, IE_Pressed);
        });
        Later([this]
        {
            Send(EKeys::W, IE_Released);
            Check(FVector::Dist2D(ModalPosition, Hero->GetActorLocation()) <= 1.0
                && Hero->GetVelocity().IsNearlyZero(), TEXT("WASD cannot move the hero while the modal is open"));
            Click(TEXT("CampAbilityButton0"));
            Click(TEXT("CampSupportSlot1"));
            Check(HasDraft({NAME_None, TEXT("StaticTrace")}) && LaunchEnabled(),
                TEXT("One heroine in the second slot can launch"));
            Click(TEXT("CampAbilityButton1"));
            Click(TEXT("CampSupportSlot0"));
            Check(HasDraft({TEXT("MechanismOverdrive"), TEXT("StaticTrace")}) && LaunchEnabled(),
                TEXT("Two distinct heroines can launch"));
            Click(TEXT("CampAbilityButton2"));
            Click(TEXT("CampSupportSlot1"));
            Check(HasDraft({TEXT("MechanismOverdrive"), TEXT("TravelersBarrier")}) && LaunchEnabled(),
                TEXT("Replacing the second slot preserves the first slot"));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
                FPaths::ProjectSavedDir() / TEXT("Camp2/CampPreparation.png")), true, false);
        });
        Later([this]
        {
            Check(LaunchEnabled(), TEXT("A complete draft is ready for the separate travel acceptance test"));
            FSlateApplication& Slate = FSlateApplication::Get();
            Slate.ProcessKeyDownEvent(FKeyEvent(EKeys::Escape, Slate.GetModifierKeys(), 0, false, 0, 0));
            Slate.ProcessKeyDownEvent(FKeyEvent(EKeys::Escape, Slate.GetModifierKeys(), 0, true, 0, 0));
            Slate.ProcessKeyUpEvent(FKeyEvent(EKeys::Escape, Slate.GetModifierKeys(), 0, false, 0, 0));
        });
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Missions)
                && HasDraft({TEXT("MechanismOverdrive"), TEXT("TravelersBarrier")}), TEXT("Escape returns to missions and repeats preserve the draft"));
            Click(TEXT("MissionConfigureButton"));
            Check(HasDraft({TEXT("MechanismOverdrive"), TEXT("TravelersBarrier")}) && LaunchEnabled(),
                TEXT("Re-entering preparation shows the same draft"));
            Click(TEXT("PreparationBackButton"));
            Escape();
        });
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Walking) && Controller->CanUseGameplayInput(),
                TEXT("Escape closes the table and restores gameplay focus"));
            RestoredPosition = Hero->GetActorLocation();
            Send(EKeys::S, IE_Pressed);
        });
        Later([this]
        {
            Send(EKeys::S, IE_Released);
            Check(FVector::Dist2D(RestoredPosition, Hero->GetActorLocation()) > 5.0,
                TEXT("Movement resumes with a fresh key press"));
            Place(FindTarget(TEXT("ExpeditionTable"))->GetInteractionLocation() + FVector(-115, -65, 0));
        });
        PressE();
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Missions) && HasDraft({}), TEXT("Reopening the table starts a fresh draft"));
            Click(TEXT("MissionBackButton"));
        });
        Later([this] { AddVisibilityBlocker(); });
        PressE();
        Later([this]
        {
            Check(Blocker.IsValid() && PromptId().IsNone() && PageIs(EGirlSaviorCampPage::Walking),
                TEXT("An overlap behind visibility cover shows no prompt and does not interact"));
            RemoveVisibilityBlocker();

            auto* Liora = FindTarget(TEXT("Liora"));
            SavedLioraPosition = Liora->GetActorLocation();
            Liora->SetActorLocation(Hero->GetActorLocation() + FVector(0, 100, 0), false, nullptr, ETeleportType::TeleportPhysics);
            bMovedLiora = true;
        });
        Later([this]
        {
            Check(PromptId() == TEXT("Liora"), TEXT("The closer of two overlapping targets has the prompt"));
        });
        PressE();
        Later([this]
        {
            Check(PageIs(EGirlSaviorCampPage::Heroine) && TextContains(TEXT("CampHeroineName"), TEXT("Лиора")),
                TEXT("E opens the same competing target shown in the prompt"));
            Escape();
            RestoreLiora();
        });
        AddHeroineSteps(TEXT("Liora"), TEXT("Лиора"));
        // Pass along the west side to clear the table's blocking footprint.
        Later([this] { WalkTo(FVector(-650, -610, 90)); });
        Later([this] { WalkTo(FVector(-640, 190, 90)); });
        AddHeroineSteps(TEXT("Ida"), TEXT("Ида"));
        AddHeroineSteps(TEXT("Saira"), TEXT("Сайра"));
    }

    // Advance one action per delay so input, Slate and the 10 Hz poll have time to settle.
    void Tick(UWorld* TickWorld, ELevelTick, float DeltaSeconds)
    {
        if (TickWorld != World.Get())
        {
            return;
        }
        if (!Hero.IsValid() || !Controller.IsValid())
        {
            Check(false, TEXT("Probe lost its possessed Camp hero"));
            Finish();
            return;
        }
        if (bWalking)
        {
            WalkElapsed += DeltaSeconds;
            if ((!WalkPrompt.IsNone() && WalkElapsed > 0.12f && PromptId() == WalkPrompt)
                || (WalkPrompt.IsNone() && FVector::DistSquared2D(WalkDestination, Hero->GetActorLocation()) < FMath::Square(40.0))
                || WalkElapsed > 4.0f)
            {
                EndWalk();
            }
            else
            {
                UpdateWalkKeys();
            }
            return;
        }
        StepElapsed += DeltaSeconds;
        if (StepElapsed < Waits[StepIndex])
        {
            return;
        }
        StepElapsed = 0.0f;
        Steps[StepIndex++]();
        if (StepIndex == Steps.Num())
        {
            Finish();
        }
    }

    bool Check(bool bPassed, const FString& Message)
    {
        ++CheckCount;
        if (bPassed)
        {
            UE_LOG(LogCampPIE, Display, TEXT("PASS %s"), *Message);
        }
        else
        {
            ++FailureCount;
            UE_LOG(LogCampPIE, Error, TEXT("FAIL %s"), *Message);
        }
        return bPassed;
    }

    void Finish()
    {
        UE_LOG(LogCampPIE, Display, TEXT("Camp PIE completed: %d checks, %d failures."), CheckCount, FailureCount);
        Stop();
    }

    void RestoreLiora()
    {
        if (bMovedLiora)
        {
            if (auto* Liora = FindTarget(TEXT("Liora")))
            {
                Liora->SetActorLocation(SavedLioraPosition, false, nullptr, ETeleportType::TeleportPhysics);
            }
            bMovedLiora = false;
        }
    }

    // Restore the temporary competing actor and remove the test collider from the play world.
    void Stop()
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
        if (bConstructionWriteFailure)
        {
            SetConstructionWriteFailure(false);
        }
        if (bWalking)
        {
            EndWalk();
        }
        RestoreLiora();
        RemoveVisibilityBlocker();
        if (bBackgroundInputEnabled && Controller.IsValid())
        {
            Controller->SetAllowBackgroundViewportInputForTest(false);
            bBackgroundInputEnabled = false;
        }
    }

    void CleanupWorld(UWorld* Cleanup, bool, bool)
    {
        if (Cleanup == World.Get())
        {
            Stop();
        }
    }

    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AGirlSaviorCampPlayerController> Controller;
    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorPlayerCameraManager> Camera;
    TWeakObjectPtr<AActor> Blocker;
    TMap<FName, TWeakObjectPtr<AGirlSaviorCampInteractable>> Targets;
    TArray<FStep> Steps;
    TArray<float> Waits;
    TArray<FKey> WalkKeys;
    FVector SpawnPosition = FVector::ZeroVector;
    FVector ModalPosition = FVector::ZeroVector;
    FVector RestoredPosition = FVector::ZeroVector;
    FVector SavedLioraPosition = FVector::ZeroVector;
    FVector WalkDestination = FVector::ZeroVector;
    FName WalkPrompt;
    FDelegateHandle TickHandle;
    FDelegateHandle CleanupHandle;
    EConstructionCase ConstructionCase = EConstructionCase::None;
    FIntPoint ExpectedViewportSize = FIntPoint::ZeroValue;
    int64 StartingConstructionGeneration = 0;
    int32 StepIndex = 0;
    int32 CheckCount = 0;
    int32 FailureCount = 0;
    float StepElapsed = 0.f;
    float WalkElapsed = 0.f;
    bool bWalking = false;
    bool bBackgroundInputEnabled = false;
    bool bCombatKeysHeld = false;
    bool bMovedLiora = false;
    bool bConstructionWriteFailure = false;
};

TUniquePtr<FProbe> ActiveCampProbe;
FAutoConsoleCommandWithWorldAndArgs TestCampCommand(TEXT("GirlSavior.TestCamp"),
    TEXT("Verify Camp in fresh focused PIE. Optional: ResourceGathering width height or CampConstruction Table|Shelter|OwnedTable|OwnedShelter|Fresh width height."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (World && World->WorldType == EWorldType::PIE)
        {
            ActiveCampProbe.Reset();
            FIntPoint ViewportSize = FIntPoint::ZeroValue;
            EConstructionCase ConstructionCase = EConstructionCase::None;
            if (Args.Num() == 3 && Args[0] == TEXT("ResourceGathering"))
            {
                ViewportSize = FIntPoint(FCString::Atoi(*Args[1]), FCString::Atoi(*Args[2]));
            }
            else if (!Args.IsEmpty() && Args[0] == TEXT("CampConstruction"))
            {
                const TMap<FString, EConstructionCase> Cases = {
                    {TEXT("Table"), EConstructionCase::Table}, {TEXT("Shelter"), EConstructionCase::Shelter},
                    {TEXT("OwnedTable"), EConstructionCase::OwnedTable}, {TEXT("OwnedShelter"), EConstructionCase::OwnedShelter},
                    {TEXT("Fresh"), EConstructionCase::Fresh}};
                if (Args.Num() == 4)
                {
                    ConstructionCase = Cases.FindRef(Args[1]);
                    ViewportSize = FIntPoint(FCString::Atoi(*Args[2]), FCString::Atoi(*Args[3]));
                }
                if (ConstructionCase == EConstructionCase::None || ViewportSize.X <= 0 || ViewportSize.Y <= 0)
                {
                    UE_LOG(LogCampPIE, Error, TEXT("Use GirlSavior.TestCamp CampConstruction Table|Shelter|OwnedTable|OwnedShelter|Fresh width height."));
                    return;
                }
            }
            ActiveCampProbe = MakeUnique<FProbe>(*World, ViewportSize, ConstructionCase);
        }
    }));
}
#endif
