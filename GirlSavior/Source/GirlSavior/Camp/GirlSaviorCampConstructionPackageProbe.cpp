#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Camp/GirlSaviorLivingShelterSite.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogCampConstructionPackageProbe, Log, All);

namespace
{
const FName BuildingMaterials(TEXT("BuildingMaterials"));
const FName MountingAssembly(TEXT("MountingAssembly"));
using EBuilding = EGirlSaviorCampBuilding;
using FWarehouse = TMap<FName, int32>;

struct FProbeArguments
{
    FString Action;
    int32 Materials = -1;
    int32 Assembly = -1;
    int32 TableLevel = 0;
    int32 ShelterLevel = -1;
    int64 Generation = 0;
    FGuid CampaignId;
    bool bFresh = false;
};

bool Finish(const FString& Action, bool bPassed, const FString& Details)
{
    UE_LOG(LogCampConstructionPackageProbe, Display, TEXT("19D CONSTRUCTION RESULT %s action=%s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Action, *Details);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("CampConstructionPackageProbe"));
    return false;
}

FString Describe(const UGirlSaviorCampaignSaveSubsystem& Save, const FGirlSaviorCampaignState& State)
{
    return FString::Printf(TEXT("campaign=%s generation=%lld materials=%d assembly=%d table=%d shelter=%d receipts=%d expeditions=%d"),
        *Save.GetCampaignId().ToString(EGuidFormats::Digits), Save.GetGeneration(),
        State.Warehouse.FindRef(BuildingMaterials), State.Warehouse.FindRef(MountingAssembly),
        State.CampBuildings.ExpeditionTableLevel, State.CampBuildings.LivingShelterLevel,
        State.CampConstructionPurchaseReceipts.Num(), State.ExpeditionReceipts.Num());
}

UButton* FindButton(const UUserWidget& Widget, FName Name)
{
    return Cast<UButton>(Widget.GetWidgetFromName(Name));
}

bool Activate(const UUserWidget& Widget, FName Name)
{
    auto* Button = FindButton(Widget, Name);
    if (!Button || !Button->GetIsEnabled() || !Button->IsVisible() || !Button->OnClicked.IsBound())
    {
        return false;
    }
    Button->OnClicked.Broadcast();
    return true;
}

bool HasText(const UUserWidget& Widget, FName Name, const FString& Expected)
{
    const auto* Label = Cast<UTextBlock>(Widget.GetWidgetFromName(Name));
    return Label && Label->GetText().ToString().Contains(Expected);
}

bool VerifySite(const AActor& Owner, FName PiecesName, FName SignName, bool bBuilt, const FString& SignText)
{
    const auto* Pieces = FindFProperty<FArrayProperty>(Owner.GetClass(), PiecesName);
    const auto* Sign = FindFProperty<FObjectPropertyBase>(Owner.GetClass(), SignName);
    const auto* PieceProperty = Pieces ? CastField<FObjectPropertyBase>(Pieces->Inner) : nullptr;
    const auto* SignActor = Sign ? Cast<ATextRenderActor>(Sign->GetObjectPropertyValue_InContainer(&Owner)) : nullptr;
    if (!PieceProperty || !SignActor || SignActor->IsHidden() || SignActor->GetTextRender()->Text.ToString() != SignText)
    {
        return false;
    }
    FScriptArrayHelper Array(Pieces, Pieces->ContainerPtrToValuePtr<void>(&Owner));
    for (int32 Index = 0; Index < Array.Num(); ++Index)
    {
        const auto* Piece = Cast<AStaticMeshActor>(PieceProperty->GetObjectPropertyValue(Array.GetRawPtr(Index)));
        if (!Piece || Piece->IsHidden() == bBuilt || Piece->GetActorEnableCollision()
            || !Piece->GetStaticMeshComponent()->GetStaticMesh())
        {
            return false;
        }
    }
    return Array.Num() > 0;
}

bool VerifySites(const AGirlSaviorExpeditionTable& Table, int32 TableLevel, int32 ShelterLevel)
{
    const auto* Shelter = Table.GetLivingShelterSite();
    return Table.HasConstructionPresentation() && Shelter && Table.GetPresentedTableLevel() == TableLevel
        && Shelter->GetPresentedShelterLevel() == ShelterLevel
        && VerifySite(Table, TEXT("SurveyDetails"), TEXT("ConstructionSign"), TableLevel == 2,
            TableLevel == 2 ? TEXT("TABLE II") : TEXT("TABLE I"))
        && VerifySite(*Shelter, TEXT("BuiltPieces"), TEXT("SiteSign"), ShelterLevel == 1,
            ShelterLevel == 1 ? TEXT("SHELTER I") : TEXT("SHELTER SITE"));
}

bool VerifyOffer(const UUserWidget& Widget, EBuilding Building, int32 Level, int32 Materials, int32 Assembly, bool bFresh)
{
    const bool bTable = Building == EBuilding::ExpeditionTable;
    const bool bBuilt = Level == (bTable ? 2 : 1);
    const bool bAffordable = Materials >= 6 && (!bTable || Assembly >= 1);
    const FName Card = bTable ? TEXT("ExpeditionTableOfferLabel") : TEXT("LivingShelterOfferLabel");
    const auto* Confirm = FindButton(Widget, TEXT("ConfirmConstructionButton"));
    const auto* Next = FindButton(Widget, TEXT("ConstructionNextActionButton"));
    const TCHAR* CardStatus = bBuilt ? TEXT("Построено")
        : bFresh ? (bTable ? TEXT("Спасите Лиору") : TEXT("Спасите героиню"))
        : bAffordable ? TEXT("Можно построить") : TEXT("Не хватает материалов");
    const TCHAR* NextAction = bBuilt ? (bTable ? TEXT("Выбрать вылазку") : TEXT("Осмотреть навес в лагере"))
        : bFresh ? TEXT("К вылазке спасения") : TEXT("К пути за оружием и ресурсами");
    if (!HasText(Widget, Card, TEXT("✓")) || !HasText(Widget, Card, CardStatus)
        || !HasText(Widget, Card, FString::Printf(TEXT("Уровень %d"), Level))
        || !Confirm || Confirm->IsVisible() == bBuilt || Confirm->GetIsEnabled() != (!bBuilt && !bFresh && bAffordable)
        || !Next || Next->IsVisible() != (bBuilt || bFresh || !bAffordable))
    {
        return false;
    }
    if (Next->IsVisible())
    {
        const auto* Inset = Cast<UBorder>(Next->GetContent());
        const auto* Label = Inset ? Cast<UTextBlock>(Inset->GetContent()) : nullptr;
        if (!Label || !Label->GetText().ToString().Contains(NextAction))
        {
            return false;
        }
    }
    if (bBuilt)
    {
        return true;
    }
    const auto VerifyMaterial = [&Widget](FName Name, int32 Stock, int32 Cost)
    {
        const FString Balance = Stock < Cost ? FString::Printf(TEXT("Не хватает %d"), Cost - Stock)
            : FString::Printf(TEXT("Останется %d"), Stock - Cost);
        return HasText(Widget, Name, FString::Printf(TEXT("Цена %d"), Cost))
            && HasText(Widget, Name, FString::Printf(TEXT("На складе %d"), Stock))
            && HasText(Widget, Name, Balance);
    };
    return VerifyMaterial(TEXT("ConstructionMaterial0"), Materials, 6)
        && (!bTable || VerifyMaterial(TEXT("ConstructionMaterial1"), Assembly, 1));
}

bool VerifyBothOffers(const UUserWidget& Widget, int32 Table, int32 Shelter, int32 Materials, int32 Assembly, bool bFresh)
{
    return Activate(Widget, TEXT("ExpeditionTableOfferButton"))
        && VerifyOffer(Widget, EBuilding::ExpeditionTable, Table, Materials, Assembly, bFresh)
        && Activate(Widget, TEXT("LivingShelterOfferButton"))
        && VerifyOffer(Widget, EBuilding::LivingShelter, Shelter, Materials, Assembly, bFresh);
}

bool SendEnter()
{
    if (!FSlateApplication::IsInitialized())
    {
        return false;
    }
    const FKeyEvent Event(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
    FSlateApplication::Get().ProcessKeyDownEvent(Event);
    FSlateApplication::Get().ProcessKeyUpEvent(Event);
    return true;
}

class FCampConstructionPackageProbe
{
public:
    explicit FCampConstructionPackageProbe(FProbeArguments InArguments) : Arguments(MoveTemp(InArguments)) {}

    bool Tick()
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            return Fail(TEXT("CAMP_OR_INPUT_TIMEOUT"));
        }
        for (const auto& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (!World || World->WorldType != EWorldType::Game || !World->HasBegunPlay() || World->bIsTearingDown)
            {
                continue;
            }
            auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            auto* Instance = World->GetGameInstance();
            auto* Save = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            if (Camp && Camp->GetPawn() && Save && Save->GetCommittedCampaignState())
            {
                return TickCamp(*World, *Camp, *Save);
            }
        }
        return true;
    }

private:
    bool Fail(const FString& Detail) const { return Finish(Arguments.Action, false, Detail); }

    bool TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp, UGirlSaviorCampaignSaveSubsystem& Save)
    {
        if (World.GetPackage()->GetName() != TEXT("/Game/Maps/TestMaps/CampPrototype"))
        {
            return Fail(TEXT("UNEXPECTED_CAMP_MAP"));
        }
        if (Camp.GetCurrentPage() == EGirlSaviorCampPage::CampEntryStatus)
        {
            return SendEnter() || Fail(TEXT("CAMP_ENTRY_STATUS_KEY_FAILED"));
        }
        if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Walking)
        {
            return Fail(TEXT("CAMP_NOT_WALKING_CHECK_PENDING_REPORT_OR_CHECKPOINT"));
        }
        const auto& State = *Save.GetCommittedCampaignState();
        UE_LOG(LogCampConstructionPackageProbe, Display, TEXT("19D CONSTRUCTION BEFORE %s"), *Describe(Save, State));
        const auto* Rescue = State.ExpeditionReceipts.FindByPredicate([](const FGirlSaviorExpeditionReceipt& Receipt)
        {
            return Receipt.bHasFullReport && Receipt.Outcome == EGirlSaviorExpeditionOutcome::Extracted
                && Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue
                && Receipt.Report.Request.Objective.bCompleted;
        });
        if (!Save.UsesIsolatedCampaignStorage() || !Save.GetCampaignId().IsValid()
            || (Arguments.CampaignId.IsValid() && Save.GetCampaignId() != Arguments.CampaignId)
            || (Arguments.Generation > 0 && Save.GetGeneration() != Arguments.Generation)
            || State.Warehouse.FindRef(BuildingMaterials) != Arguments.Materials
            || State.Warehouse.FindRef(MountingAssembly) != Arguments.Assembly
            || State.CampBuildings.ExpeditionTableLevel != Arguments.TableLevel
            || State.CampBuildings.LivingShelterLevel != Arguments.ShelterLevel
            || State.GetActiveExpeditionCheckpoint() || Save.GetPendingExpeditionResult()
            || State.ResumeDestination != EGirlSaviorResumeDestination::Camp || Save.HasUncertainWrite()
            || (Arguments.bFresh ? Rescue || !State.RescuedHeroineIds.IsEmpty() || !State.ExpeditionReceipts.IsEmpty()
                : !Rescue || !State.RescuedHeroineIds.Contains(TEXT("Liora"))))
        {
            return Fail(TEXT("COMMITTED_CAMP_BASELINE_MISMATCH"));
        }
        TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
        if (!Table || !Table->GetCatalog() || !VerifySites(**Table, Arguments.TableLevel, Arguments.ShelterLevel))
        {
            return Fail(TEXT("SAVED_SITE_BASELINE_MISMATCH"));
        }
        if (Arguments.Action == TEXT("ZeroSeed"))
        {
            return ExportZeroStockFixture(Save, State);
        }
        Camp.SetAllowBackgroundViewportInputForTest(true);
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!Camp.CanUseGameplayInput())
        {
            return true;
        }

        APawn* Pawn = Camp.GetPawn();
        FVector Approach = Table->GetInteractionLocation();
        Approach.Z = Pawn->GetActorLocation().Z;
        if (!Pawn->SetActorLocation(Approach, false, nullptr, ETeleportType::TeleportPhysics)
            || FVector::DistSquared(Pawn->GetActorLocation(), Table->GetInteractionLocation())
                > FMath::Square(AGirlSaviorCampInteractable::InteractionRange))
        {
            return Fail(TEXT("SAVED_TABLE_REACH_FAILED"));
        }
        // Stage the pawn and dispatch the saved interactive actor. Exercise UMG's bound handlers below.
        Table->Interact(Camp);
        const auto* Widget = Camp.GetModalWidget();
        const int64 Generation = Save.GetGeneration();
        const FGuid CampaignId = Save.GetCampaignId();
        if (!Widget || !Widget->IsInViewport() || Camp.GetCurrentPage() != EGirlSaviorCampPage::Missions
            || !Activate(*Widget, TEXT("BuildingsTabButton")) || Camp.GetCurrentPage() != EGirlSaviorCampPage::Buildings
            || !VerifyBothOffers(*Widget, Arguments.TableLevel, Arguments.ShelterLevel, Arguments.Materials,
                Arguments.Assembly, Arguments.bFresh))
        {
            return Fail(TEXT("TABLE_TAB_OR_OFFER_BASELINE_MISMATCH"));
        }
        if (Arguments.Action == TEXT("Read"))
        {
            if ((Arguments.TableLevel == 2 && !RejectRepeatedPurchase(*Widget, EBuilding::ExpeditionTable))
                || (Arguments.ShelterLevel == 1 && !RejectRepeatedPurchase(*Widget, EBuilding::LivingShelter))
                || Save.GetGeneration() != Generation || Save.GetCampaignId() != CampaignId)
            {
                return Fail(TEXT("READ_OR_DUPLICATE_CHANGED_COMMITTED_STATE"));
            }
            return Finish(Arguments.Action, true, Describe(Save, *Save.GetCommittedCampaignState()));
        }

        const bool bTable = Arguments.Action == TEXT("Table");
        const auto Building = bTable ? EBuilding::ExpeditionTable : EBuilding::LivingShelter;
        const int32 TableAfter = bTable ? 2 : Arguments.TableLevel;
        const int32 ShelterAfter = bTable ? Arguments.ShelterLevel : 1;
        const int32 AssemblyAfter = Arguments.Assembly - (bTable ? 1 : 0);
        const int32 MaterialsAfter = Arguments.Materials - 6;
        FWarehouse WarehouseAfter = State.Warehouse;
        SetWarehouseBalance(WarehouseAfter, BuildingMaterials, MaterialsAfter);
        if (bTable)
        {
            SetWarehouseBalance(WarehouseAfter, MountingAssembly, AssemblyAfter);
        }
        const int32 ReceiptsBefore = State.CampConstructionPurchaseReceipts.Num();
        const int32 ExpeditionsBefore = State.ExpeditionReceipts.Num();
        if (!Activate(*Widget, OfferButton(Building)) || !Activate(*Widget, TEXT("MissionsTabButton"))
            || Camp.GetCurrentPage() != EGirlSaviorCampPage::Missions || Save.GetGeneration() != Generation
            || !Activate(*Widget, TEXT("BuildingsTabButton")) || !Activate(*Widget, OfferButton(Building))
            || !Activate(*Widget, TEXT("ConfirmConstructionButton")))
        {
            return Fail(TEXT("CANCEL_OR_CONFIRM_BINDING_FAILED"));
        }
        if (!RejectRepeatedPurchase(*Widget, Building))
        {
            return Fail(TEXT("BUILT_CONFIRMATION_STILL_ENABLED"));
        }
        const auto& After = *Save.GetCommittedCampaignState();
        UE_LOG(LogCampConstructionPackageProbe, Display, TEXT("19D CONSTRUCTION AFTER %s"), *Describe(Save, After));
        const auto* Receipt = After.CampConstructionPurchaseReceipts.FindByPredicate([Building](const auto& Entry)
        {
            return Entry.Building == Building;
        });
        if (Save.GetGeneration() != Generation + 1 || Save.GetCampaignId() != CampaignId || Save.HasUncertainWrite()
            || After.CampConstructionPurchaseReceipts.Num() != ReceiptsBefore + 1
            || After.ExpeditionReceipts.Num() != ExpeditionsBefore || !Receipt || !Receipt->IsValid()
            || Receipt->CampaignId != CampaignId || !After.Warehouse.OrderIndependentCompareEqual(WarehouseAfter)
            || After.CampBuildings.ExpeditionTableLevel != TableAfter || After.CampBuildings.LivingShelterLevel != ShelterAfter
            || !VerifySites(**Table, TableAfter, ShelterAfter)
            || !VerifyBothOffers(*Widget, TableAfter, ShelterAfter, MaterialsAfter, AssemblyAfter, false))
        {
            return Fail(TEXT("PURCHASE_DEBIT_RECEIPT_OR_PRESENTATION_MISMATCH"));
        }
        return Finish(Arguments.Action, true, Describe(Save, After));
    }

    static FName OfferButton(EBuilding Building)
    {
        return Building == EBuilding::ExpeditionTable ? TEXT("ExpeditionTableOfferButton") : TEXT("LivingShelterOfferButton");
    }

    static bool RejectRepeatedPurchase(const UUserWidget& Widget, EBuilding Building)
    {
        if (!Activate(Widget, OfferButton(Building)))
        {
            return false;
        }
        auto* Confirm = FindButton(Widget, TEXT("ConfirmConstructionButton"));
        if (!Confirm || Confirm->IsVisible() || Confirm->GetIsEnabled() || !Confirm->OnClicked.IsBound())
        {
            return false;
        }
        // Replay the stale confirmation binding even though the built offer hides its button.
        Confirm->OnClicked.Broadcast();
        return true;
    }

    bool ExportZeroStockFixture(const UGirlSaviorCampaignSaveSubsystem& Save, const FGirlSaviorCampaignState& State) const
    {
        const FString Output = FPaths::Combine(FPaths::ProjectUserDir(), TEXT("ConstructionZeroFixture.sav"));
        if (State.CampBuildings.ExpeditionTableLevel != 1 || State.CampBuildings.LivingShelterLevel != 0
            || !State.CampConstructionPurchaseReceipts.IsEmpty() || IFileManager::Get().FileExists(*Output))
        {
            return Fail(TEXT("EXPECTED_A_RESCUED_UNBUILT_PROFILE_AND_NEW_FIXTURE_PATH"));
        }
        GirlSavior::CampaignStorage::FBank Fixture;
        Fixture.CampaignId = Save.GetCampaignId();
        Fixture.Generation = Save.GetGeneration();
        Fixture.State = State;
        Fixture.State.Warehouse.Remove(BuildingMaterials);
        Fixture.State.Warehouse.Remove(MountingAssembly);
        if (!GirlSavior::CampaignStorage::EncodeCampaignBank(Fixture)
            || !FFileHelper::SaveArrayToFile(Fixture.Bytes, *Output, &IFileManager::Get(), FILEWRITE_NoReplaceExisting))
        {
            return Fail(TEXT("ZERO_STOCK_FIXTURE_WRITE_FAILED"));
        }
        return Finish(Arguments.Action, true, Describe(Save, Fixture.State));
    }

    static void SetWarehouseBalance(FWarehouse& Warehouse, FName Material, int32 Balance)
    {
        if (Balance > 0)
        {
            Warehouse.Add(Material, Balance);
        }
        else
        {
            Warehouse.Remove(Material);
        }
    }

    const FProbeArguments Arguments;
    const double Deadline = FPlatformTime::Seconds() + 40.0;
};

const FDelegateHandle StartCampConstructionPackageProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FProbeArguments Arguments;
    if (GIsEditor || IsRunningCommandlet() || !FParse::Value(CommandLine, TEXT("GirlSaviorCampConstructionPackageProbe="), Arguments.Action))
    {
        return;
    }
    FString UserDir;
    FString ProfileText;
    FString CampaignText;
    FGuid Profile;
    const bool bRead = Arguments.Action == TEXT("Read");
    Arguments.bFresh = FParse::Param(CommandLine, TEXT("GirlSaviorConstructionFresh"));
    const bool bValidCampaign = !FParse::Value(CommandLine, TEXT("GirlSaviorConstructionCampaign="), CampaignText)
        || (FGuid::Parse(CampaignText, Arguments.CampaignId) && Arguments.CampaignId.IsValid());
    FParse::Value(CommandLine, TEXT("GirlSaviorConstructionGeneration="), Arguments.Generation);
    if ((!bRead && Arguments.Action != TEXT("Table") && Arguments.Action != TEXT("Shelter")
        && Arguments.Action != TEXT("ZeroSeed"))
        || (Arguments.bFresh && !bRead) || !bValidCampaign || Arguments.Generation < 0
        || FParse::Param(CommandLine, TEXT("GirlSaviorWeaponPlaytest"))
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid()
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir)
        || !FParse::Value(CommandLine, TEXT("GirlSaviorConstructionMaterials="), Arguments.Materials) || Arguments.Materials < 0
        || !FParse::Value(CommandLine, TEXT("GirlSaviorConstructionAssembly="), Arguments.Assembly) || Arguments.Assembly < 0
        || !FParse::Value(CommandLine, TEXT("GirlSaviorConstructionTableLevel="), Arguments.TableLevel)
        || Arguments.TableLevel < 1 || Arguments.TableLevel > 2
        || !FParse::Value(CommandLine, TEXT("GirlSaviorConstructionShelterLevel="), Arguments.ShelterLevel)
        || Arguments.ShelterLevel < 0 || Arguments.ShelterLevel > 1)
    {
        Finish(Arguments.Action, false, TEXT("INVALID_ACTION_EXPECTATIONS_OR_ISOLATED_PROFILE"));
        return;
    }
    FString ResolvedUserDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    FString RequestedUserDir = FPaths::ConvertRelativePathToFull(UserDir);
    FPaths::NormalizeDirectoryName(ResolvedUserDir);
    FPaths::NormalizeDirectoryName(RequestedUserDir);
    if (!FPaths::IsSamePath(ResolvedUserDir, RequestedUserDir)
        || FPaths::IsSamePath(ResolvedUserDir, FPaths::ConvertRelativePathToFull(FPaths::ProjectDir())))
    {
        Finish(Arguments.Action, false, TEXT("USERDIR_NOT_ISOLATED"));
        return;
    }
    UE_LOG(LogCampConstructionPackageProbe, Display, TEXT("19D CONSTRUCTION START action=%s profile=%s saved=%s"),
        *Arguments.Action, *Profile.ToString(EGuidFormats::Digits), *FPaths::ProjectSavedDir());
    const auto Probe = MakeShared<FCampConstructionPackageProbe>(MoveTemp(Arguments));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
