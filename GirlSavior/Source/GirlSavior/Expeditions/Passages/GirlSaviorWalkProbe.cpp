#include "Expeditions/Passages/GirlSaviorWalkProbe.h"

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#include "Slate/SceneViewport.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogPassage56, Log, All);

namespace GirlSavior::SeamlessWalk
{
struct FWalk
{
    enum class ELeg { TableApproach, TableActions, TablePrepare, TableReturn, Entrance, Out, Back, Done };

    const bool bPrepared = FParse::Param(FCommandLine::Get(), TEXT("Passage56Prepared"));
    ELeg Leg = bPrepared ? ELeg::TableApproach : ELeg::Entrance;
    const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Passage56"));
    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorCampPlayerController> Player;
    TWeakObjectPtr<APlayerCameraManager> Camera;
    TSet<FString> Captured;
    FGuid CampaignId;
    int64 CampaignGeneration = 0;
    FVector Previous = FVector::ZeroVector;
    double Age = 0.;
    double LegStartedAt = 0.;
    double NextSampleAt = 0.;
    int32 TripsDone = 0;
    bool bFinished = false;
    bool bDashPressed = false;
    bool bDashObserved = false;
    bool bDashReleased = false;
    bool bBaselineTaken = false;
    bool bPauseChecked = false;
    bool bHoldingActions = false;

    void Finish(bool bPass, const TCHAR* Reason)
    {
        if (bFinished) { return; }
        bFinished = true;
        UE_LOG(LogPassage56, Display, TEXT("PASSAGE56 RESULT %s %s prepared=%d trips=%d dash=%d generation=%lld"),
            bPass ? TEXT("PASS") : TEXT("FAIL"), Reason, bPrepared, TripsDone, bDashObserved, CampaignGeneration);
        FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("Passage56Walk"));
    }

    void Change(ELeg Next)
    {
        Leg = Next;
        LegStartedAt = Age;
    }

    void SendKey(AGirlSaviorCampPlayerController& Controller, const FKey& Key, EInputEvent Event) const
    {
        auto* Client = Controller.GetWorld()->GetGameViewport();
        Controller.InputKey(FInputKeyEventArgs(Client ? Client->Viewport : nullptr, INPUTDEVICEID_NONE,
            Key, Event, FPlatformTime::Cycles64()));
    }

    void Capture(UWorld& World, const FString& Label)
    {
        if (Captured.Contains(Label) || FScreenshotRequest::IsScreenshotRequested()) { return; }
        if (!FApp::CanEverRender()) { return; }
        Captured.Add(Label);
        const FString File = Output / (Label + TEXT(".png"));
#if WITH_EDITOR
        if (World.WorldType == EWorldType::PIE)
        {
            const auto View = World.GetGameViewport()->GetGameViewportWidget();
            TArray<FColor> Pixels;
            FIntVector Size = FIntVector::ZeroValue;
            if (!View || !FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)
                || Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
            {
                Finish(false, TEXT("PIE viewport"));
                return;
            }
            for (auto& Pixel : Pixels) { Pixel.A = 255; }
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Encoded);
            if (Encoded.IsEmpty() || !FFileHelper::SaveArrayToFile(Encoded, *File)) { Finish(false, TEXT("Capture")); }
            return;
        }
#endif
        FScreenshotRequest::RequestScreenshot(File, true, false);
    }


    bool Prepare(AGirlSaviorCampPlayerController& Controller, UGirlSaviorWeaponProfileSubsystem& Profile,
        UGirlSaviorCampaignSaveSubsystem& Save)
    {
        const int64 Before = Save.GetGeneration();
        FText Error;
        if (!Controller.TrySelectExpeditionRegion(TEXT("Abyss.Start"))
            || !Controller.TrySelectExpeditionMission(TEXT("ResourceGathering.Weapon"), Error))
        {
            UE_LOG(LogPassage56, Error, TEXT("Table mission: %s"), *Error.ToString());
            return false;
        }
        Controller.OpenPreparationPage();
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation) { return false; }
        Controller.OpenWeaponLoadout();
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Weapons) { return false; }

        const FName Starter = Weapons::GetStarterWeaponId();
        Controller.SelectWeaponCard(Starter);
        Controller.PlaceSelectedWeapon(1);
        Controller.ConfirmWeapons();
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation
            || Profile.GetConfirmedLoadout().Slot2 != Starter || Save.GetGeneration() <= Before)
        {
            return false;
        }

        const auto SupportDraft = Controller.GetDraft().GetAbilityIds();
        TArray<FName> ExpectedSupports;
        ExpectedSupports.Append(SupportDraft.GetData(), SupportDraft.Num());
        Controller.RequestLaunch();
        const auto* Committed = Save.GetCommittedCampaignState();
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation || !Committed
            || Committed->ConfirmedSupportIds != ExpectedSupports)
        {
            return false;
        }
        UE_LOG(LogPassage56, Display, TEXT("Table equipment slot2=%s supportSlots=%d generation=%lld"),
            *Starter.ToString(), ExpectedSupports.Num(), Save.GetGeneration());
        Controller.RequestBack();
        Controller.RequestBack();
        return Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking
            && Controller.GetModalWidget() == nullptr && Controller.bShowMouseCursor;
    }

    void Tick(UWorld& World, float Delta)
    {
        if (bFinished || World.bIsTearingDown) { return; }
        Age += Delta;
        if (Age > 150. || Age - LegStartedAt > 45.) { Finish(false, TEXT("Walk timeout")); return; }
        auto* Controller = Cast<AGirlSaviorCampPlayerController>(World.GetFirstPlayerController());
        auto* Pawn = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
        auto* Transition = World.GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        auto* Profile = UGameInstance::GetSubsystem<UGirlSaviorWeaponProfileSubsystem>(World.GetGameInstance());
        auto* Save = Profile ? Profile->GetCampaignSave() : nullptr;
        if (Hero.IsExplicitlyNull())
        {
            if (!Pawn || !Controller->PlayerCameraManager || !Transition || !Transition->IsCampReady()
                || !Save || !Save->GetCampaignId().IsValid() || Age < 1.) { return; }
#if WITH_EDITOR
            if (World.WorldType == EWorldType::PIE)
            {
                if (auto* Scene = World.GetGameViewport()->GetGameViewport()) Scene->SetFixedViewportSize(1280, 720);
            }
#endif
            Hero = Pawn;
            Player = Controller;
            Camera = Controller->PlayerCameraManager;
            Controller->SetAllowBackgroundViewportInputForTest(true);
            Previous = Pawn->GetActorLocation();
            IFileManager::Get().MakeDirectory(*Output, true);
            return;
        }
        if (!Pawn || Player.Get() != Controller || Hero.Get() != Pawn || !Camera.IsValid()
            || Camera.Get() != Controller->PlayerCameraManager || Controller->GetViewTarget() != Pawn
            || !Transition || !Save)
        {
            Finish(false, TEXT("Lost world, controller, view target or pawn identity"));
            return;
        }

        int32 PawnCount = 0;
        for (TActorIterator<AGirlSaviorCharacter> It(&World); It; ++It) { ++PawnCount; }
        const FVector Position = Pawn->GetActorLocation();
        const auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn->GetCharacterMovement());
        if (PawnCount != 1 || Movement->IsFalling()
            || FVector::Dist(Position, Previous) > 2500. * Delta + 25.)
        {
            Finish(false, TEXT("Pawn count, floor or position continuity"));
            return;
        }
        Previous = Position;
        if (Age < 1.5) return;
        Capture(World, TEXT("01Camp"));
        const double X = Position.X;
        const double Y = Position.Y;
        const int32 TargetTrips = bPrepared ? 1 : 3;
        const bool bFullTrip = TripsDone == TargetTrips - 1;
        if (Age >= NextSampleAt)
        {
            UE_LOG(LogPassage56, Display, TEXT("Sample world=%u player=%u pawn=%u camera=%u cameraPos=%s leg=%d pos=%s speed=%.1f camp=%d mock=%d requests=%d returns=%d"),
                World.GetUniqueID(), Controller->GetUniqueID(), Pawn->GetUniqueID(), Camera->GetUniqueID(),
                *Camera->GetCameraLocation().ToCompactString(), int32(Leg), *Position.ToCompactString(),
                Pawn->GetVelocity().Size2D(), Transition->IsCampReady(), Transition->IsMockReady(),
                Transition->GetRequestCount(), Transition->GetReturnCount());
            NextSampleAt = Age + 0.2;
        }
        if (bBaselineTaken && (CampaignId != Save->GetCampaignId() || CampaignGeneration != Save->GetGeneration()))
        {
            Finish(false, TEXT("Passage changed campaign"));
            return;
        }

        FVector Direction = FVector::ZeroVector;
        switch (Leg)
        {
        case ELeg::TableApproach:
            if (Cast<AGirlSaviorExpeditionTable>(Controller->GetDisplayedTarget()))
            {
                SendKey(*Controller, EKeys::E, IE_Pressed);
                Change(ELeg::TableActions);
            }
            else if (Y > -420.)
            {
                Direction = -FVector::RightVector;
            }
            break;
        case ELeg::TableActions:
            if (Age - LegStartedAt > 0.65)
            {
                SendKey(*Controller, EKeys::E, IE_Released);
                const UUserWidget* Widget = Controller->GetModalWidget();
                if (Controller->GetCurrentPage() != EGirlSaviorCampPage::Missions || !Widget
                    || !Widget->IsInViewport() || !Controller->bShowMouseCursor || !Profile
                    || Transition->GetRequestCount() != 0)
                {
                    Finish(false, TEXT("Normal Table interaction failed"));
                    return;
                }
                Capture(World, TEXT("02Table"));
                Change(ELeg::TablePrepare);
            }
            break;
        case ELeg::TablePrepare:
            if (Age - LegStartedAt > 0.25 && !FScreenshotRequest::IsScreenshotRequested())
            {
                if (!Profile || !Prepare(*Controller, *Profile, *Save) || Transition->GetRequestCount() != 0)
                {
                    Finish(false, TEXT("Table preparation failed"));
                    return;
                }
                Change(ELeg::TableReturn);
            }
            break;
        case ELeg::TableReturn:
            if (Y < 244.) { Direction = FVector::RightVector; }
            else { Change(ELeg::Entrance); }
            break;
        case ELeg::Entrance:
            if (!bBaselineTaken)
            {
                CampaignId = Save->GetCampaignId();
                CampaignGeneration = Save->GetGeneration();
                bBaselineTaken = true;
            }
            if (X > 650. && !bHoldingActions)
            {
                SendKey(*Controller, EKeys::LeftMouseButton, IE_Pressed);
                SendKey(*Controller, EKeys::E, IE_Pressed);
                SendKey(*Controller, EKeys::LeftShift, IE_Pressed);
                bHoldingActions = true;
            }
            if (X < 1010.) { Direction = FVector::ForwardVector; }
            else
            {
                Capture(World, TEXT("03Entrance"));
                Change(ELeg::Out);
            }
            break;
        case ELeg::Out:
            Direction = FVector::ForwardVector;
            if (X > 1320. && bHoldingActions)
            {
                if (Controller->IsFireAllowed() || Controller->GetModalWidget() || Movement->IsDashing()
                    || Controller->bShowMouseCursor) { Finish(false, TEXT("Held input leaked into passage")); return; }
                SendKey(*Controller, EKeys::LeftMouseButton, IE_Released);
                SendKey(*Controller, EKeys::E, IE_Released);
                SendKey(*Controller, EKeys::LeftShift, IE_Released);
                bHoldingActions = false;
            }
            if (X > 1550. && !bDashPressed)
            {
                SendKey(*Controller, EKeys::LeftShift, IE_Pressed);
                bDashPressed = true;
            }
            if (Movement->IsDashing()) { bDashObserved = true; }
            if (bDashPressed && !bDashReleased && bDashObserved && !Movement->IsDashing())
            {
                SendKey(*Controller, EKeys::LeftShift, IE_Released);
                bDashReleased = true;
            }
            if (bFullTrip && !bPauseChecked && X > 2210.)
            {
                SendKey(*Controller, EKeys::Escape, IE_Pressed);
                if (Controller->GetCurrentPage() != EGirlSaviorCampPage::ResultsPause || !Controller->bShowMouseCursor)
                {
                    Finish(false, TEXT("Pause did not take focus")); return;
                }
                Controller->RequestBack();
                SendKey(*Controller, EKeys::Escape, IE_Released);
                if (Controller->GetCurrentPage() != EGirlSaviorCampPage::Walking || Controller->bShowMouseCursor)
                {
                    Finish(false, TEXT("Pause did not release focus")); return;
                }
                bPauseChecked = true;
                UE_LOG(LogPassage56, Display, TEXT("Pause and held input verified"));
            }
            if (TripsDone == 1 && X > 3270.) Capture(World, TEXT("13Gate"));
            if (bFullTrip)
            {
                if (X > 2420.) { Capture(World, TEXT("11MidpointClosed")); }
                if (X > 3210.) { Capture(World, TEXT("04MidpointOut")); }
                if (X > 6320.) { Capture(World, TEXT("05GatewayOut")); }
                if (X > 7660.)
                {
                    if (!Transition->IsMockReady()) { Finish(false, TEXT("Mock reached before ready")); return; }
                    Capture(World, TEXT("06Mock"));
                    Change(ELeg::Back);
                }
            }
            else if (X > (TripsDone == 0 ? 2050. : 4850.))
            {
                Capture(World, TripsDone == 0 ? TEXT("09ReverseA") : TEXT("10ReverseB"));
                Change(ELeg::Back);
            }
            break;
        case ELeg::Back:
            Direction = -FVector::ForwardVector;
            if (bFullTrip && X < 6620.) { Capture(World, TEXT("07GatewayBack")); }
            if (bFullTrip && X < 3750.) { Capture(World, TEXT("12MidpointBack")); }
            if (X < 430. && Transition->IsCampReady() && Transition->GetReturnCount() > TripsDone)
            {
                ++TripsDone;
                if (Transition->GetRequestCount() != TripsDone || Transition->GetReturnCount() != TripsDone)
                {
                    Finish(false, TEXT("Expected one request and one return per trip"));
                    return;
                }
                if (TripsDone == TargetTrips)
                {
                    Capture(World, TEXT("08Returned"));
                    Change(ELeg::Done);
                }
                else { Change(ELeg::Entrance); }
            }
            break;
        case ELeg::Done:
            if (Age - LegStartedAt > 0.5 && !FScreenshotRequest::IsScreenshotRequested())
            {
                Finish(bDashObserved && bPauseChecked && Controller->bShowMouseCursor
                    && World.GetStreamingLevels().Num() == 1 && !Controller->GetModalWidget()
                    && Controller->GetCurrentPage() == EGirlSaviorCampPage::Walking
                    && Transition->GetRequestCount() == TargetTrips
                    && Transition->GetReturnCount() == TargetTrips, TEXT("Returned to Camp"));
            }
            break;
        }

        if (bFinished || !Controller->CanUseGameplayInput())
        {
            if (!bFinished && Controller->GetCurrentPage() == EGirlSaviorCampPage::Walking)
            {
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
            }
            return;
        }
        const auto* PlayerCamera = Cast<AGirlSaviorPlayerCameraManager>(Camera.Get());
        auto* Input = Cast<UEnhancedPlayerInput>(Controller->PlayerInput);
        const auto* Move = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        if (!PlayerCamera || !Input || !Move) { Finish(false, TEXT("Movement binding")); return; }
        const FVector2D Intent(FVector::DotProduct(Direction, PlayerCamera->ToWorldMoveIntent(FVector2D(1, 0))),
            FVector::DotProduct(Direction, PlayerCamera->ToWorldMoveIntent(FVector2D(0, 1))));
        Input->InjectInputForAction(Move, FInputActionValue(Intent));
    }
};
}
#endif

bool UGirlSaviorWalkProbe::ShouldCreateSubsystem(UObject* Outer) const
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    const auto* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld() && World->GetName().EndsWith(TEXT("SeamlessWorld"))
        && FParse::Param(FCommandLine::Get(), TEXT("Passage56Walk")) && Super::ShouldCreateSubsystem(Outer);
#else
    return false;
#endif
}

void UGirlSaviorWalkProbe::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    FString Namespace;
    FGuid ProfileId;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Namespace)
        || !FGuid::ParseExact(Namespace, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid())
    {
        UE_LOG(LogPassage56, Error, TEXT("PASSAGE56 RESULT FAIL isolated profile GUID required"));
        FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("Passage56Walk"));
        return;
    }
    Walk = MakeShared<GirlSavior::SeamlessWalk::FWalk>();
#endif
}

void UGirlSaviorWalkProbe::Deinitialize()
{
    Walk.Reset();
    Super::Deinitialize();
}

void UGirlSaviorWalkProbe::Tick(float DeltaSeconds)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (Walk) { Walk->Tick(GetWorldRef(), DeltaSeconds); }
#endif
}

TStatId UGirlSaviorWalkProbe::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UGirlSaviorWalkProbe, STATGROUP_Tickables);
}
