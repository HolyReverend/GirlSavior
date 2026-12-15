#include "Expeditions/Puzzles/Presentation/GalleryDisplay.h"

#include "Components/WidgetComponent.h"
#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GirlSaviorGalleryDisplay"

namespace GirlSavior::Gallery
{
enum class ETrim { Lamps, Examples, Misses, Spark };

class SGalleryTrim final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SGalleryTrim) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, ETrim Kind, int32 Count = 0, int32 Mask = 0, int32 Pair = 0)
    {
        Trim = Kind;
        Value = Count;
        Marks = Mask;
        PairIndex = Pair;
        SetVisibility(EVisibility::HitTestInvisible);
    }

    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const FVector2D Origin = Geometry.GetLocalSize() * .5;
        const FLinearColor Gold(1.f,.55f,.08f), Light(1.f,.95f,.68f), Red(.65f,.042f,.012f), Dark(.035f,.008f,.002f);
        auto Stroke = [&](TArray<FVector2D> Points, float Width, FLinearColor Color)
        {
            for (FVector2D& Point : Points) { Point = Origin + Point * 3.; }
            FSlateDrawElement::MakeLines(Elements, ++Layer, Geometry.ToPaintGeometry(), MoveTemp(Points),
                ESlateDrawEffect::None, Color, true, Width * 3.f);
        };
        auto Ring = [&](double X, double Radius, float Width, FLinearColor Color)
        {
            TArray<FVector2D> Points;
            Points.Reserve(33);
            for (int32 I = 0; I <= 32; ++I)
            {
                const double Angle = I * UE_TWO_PI / 32.;
                Points.Emplace(X + Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle));
            }
            Stroke(MoveTemp(Points), Width, Color);
        };
        auto Cross = [&](double X, double R)
        {
            for (double Sign : {-1., 1.})
            {
                Stroke({{X-R,-R*Sign},{X+R,R*Sign}}, 8.f, Dark);
                Stroke({{X-R,-R*Sign},{X+R,R*Sign}}, 4.5f, Light);
            }
        };
        if (Trim == ETrim::Lamps)
        {
            for (int32 I = 0; I < 3; ++I)
            {
                const double X = (I-1)*43.;
                Ring(X,16.,3.f,Gold);
                Ring(X,8.,14.f,I < Value ? Gold : Dark);
                if (I < Value) { Ring(X,4.,8.f,Light); }
                else if (Marks & (1 << I)) { Cross(X,8.); }
            }
        }
        else if (Trim == ETrim::Examples)
        {
            Ring(-228.,12.,6.f,Red);
            Ring(-228.,7.,5.f,Light);
            Ring(-228.,2.5,5.f,Red);
            Stroke({{209.,0.},{247.,0.}},29.f,Red);
            Stroke({{210.,-14.},{246.,-14.},{246.,14.},{210.,14.},{210.,-14.}},2.f,Gold);
            Cross(228.,9.);
        }
        else if (Trim == ETrim::Misses)
        {
            for (int32 I = 0; I < TargetCount(Value); ++I)
            {
                if (Marks & (1 << I)) { Cross(TargetCenter(Value, PairIndex, I, 0.).Y, 11.); }
            }
        }
        else
        {
            const double X = -62. + 124. * Value / 8.;
            Stroke({{X-15.,0.},{X+15.,0.}},4.f,Gold);
            Stroke({{X,-9.},{X,9.}},4.f,Light);
            Ring(X,4.,8.f,Light);
        }
        return Layer;
    }

private:
    ETrim Trim = ETrim::Examples;
    int32 Value = 0;
    int32 Marks = 0;
    int32 PairIndex = 0;
};

static UWidgetComponent* MountPanel(AActor& Owner, FVector Center, FVector2D SizeCm)
{
    UWidgetComponent* Panel = NewObject<UWidgetComponent>(&Owner);
    Panel->SetupAttachment(Owner.GetRootComponent());
    Panel->SetRelativeLocationAndRotation(Center, FRotator(0, 180, 0));
    Panel->SetDrawSize(SizeCm * 3.);
    Panel->SetRelativeScale3D(FVector(1. / 3.));
    Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panel->SetCanEverAffectNavigation(false);
    Panel->SetCastShadow(false);
    Panel->SetWindowFocusable(false);
    Panel->SetManuallyRedraw(true);
    Panel->SetTickMode(ETickMode::Disabled);
    Panel->RegisterComponent();
    if (!Panel->IsRegistered())
    {
        Panel->DestroyComponent();
        return nullptr;
    }
    return Panel;
}

bool FDisplay::FSign::Mount(AActor& Owner, FVector Center, FVector2D SizeCm, FLinearColor Ink)
{
    UWidgetComponent* Panel = MountPanel(Owner, Center, SizeCm);
    if (!Panel) { return false; }
    TSharedPtr<STextBlock> Text;
    Panel->SetSlateWidget(
        SNew(SScaleBox)
        .Visibility(EVisibility::HitTestInvisible)
        .Stretch(EStretch::ScaleToFit)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            SAssignNew(Text, STextBlock)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(SizeCm.Y * 2.)))
            .ColorAndOpacity(Ink)
        ]);
    Surface = Panel;
    Label = Text;
    return true;
}

void FDisplay::FSign::Write(const FText& Text)
{
    const TSharedPtr<STextBlock> Block = Label.Pin();
    if (Block && Surface.IsValid())
    {
        Block->SetText(Text);
        Surface->RequestRenderUpdate();
    }
}

bool FDisplay::Install(AActor& Owner, int32 Tier)
{
    const FLinearColor Ivory(1.f, .82f, .49f);
    if (!FApp::CanEverRender())
    {
        return true;
    }
    if (!Owner.GetRootComponent()
        || !Clock.Mount(Owner, FVector(206, 0, 300), FVector2D(82, 62), FLinearColor(.028f, .009f, .004f))
        || !Progress.Mount(Owner, FVector(200, Tier == 3 ? -68 : 0, 232), FVector2D(Tier == 3 ? 126 : 190, 50), Ivory)
        || !Notice.Mount(Owner, FVector(123, 0, 23), FVector2D(382, 30), Ivory))
    {
        return false;
    }
    Apron = MountPanel(Owner, FVector(122,0,23), FVector2D(560,36));
    Glint = MountPanel(Owner, FVector(198,0,341), FVector2D(160,22));
    if (!Apron.IsValid() || !Glint.IsValid()) { return false; }
    Glint->SetVisibility(false);
    if (Tier == 3)
    {
        Lamps = MountPanel(Owner, FVector(199,66,232), FVector2D(132,44));
        if (!Lamps.IsValid()) { return false; }
        if (!ShutterLabel.Mount(Owner, TargetCenter(Tier, 0, 1, 0.), FVector2D(114, 26), Ivory))
        {
            return false;
        }
        ShutterLabel.Surface->SetVisibility(false);
        // Masked widget targets clear alpha to zero, which lets the brass rail show through the letters.
        ShutterLabel.Surface->SetBlendMode(EWidgetBlendMode::Opaque);
        ShutterLabel.Surface->SetBackgroundColor(FLinearColor(.045f, .016f, .009f, 1.f));
    }
    FView Initial;
    Initial.Tier = Tier;
    Initial.Seconds = Duration(Tier);
    Apply(Initial);
    return true;
}

static FText GalleryNotice(const FView& View)
{
    switch (View.Phase)
    {
    case EPhase::Countdown:
        return LOCTEXT("Prepare", "Приготовься!");
    case EPhase::Live:
        return View.Tier == 3
            ? FText::Format(LOCTEXT("Pair", "Заход {0} из 3"), View.Pair + 1)
            : FText::GetEmpty();
    case EPhase::Timeout:
        return View.Tier == 3
            ? FText::Format(LOCTEXT("RetryPair", "Повторить пару {0}"), View.Pair + 1)
            : LOCTEXT("Retry", "Время вышло");
    case EPhase::Left:
        return LOCTEXT("Left", "Выход за круг · Начать заново");
    case EPhase::Threat:
        return LOCTEXT("Threat", "Погоня · Тир остановлен");
    case EPhase::Solved:
        return LOCTEXT("Solved", "Все мишени сбиты");
    case EPhase::Ready:
        if (View.Tier == 3)
        {
            return FText::Format(LOCTEXT("Third", "III · 6 мишеней · 3 захода по {0} с"), Duration(View.Tier));
        }
        return FText::Format(View.Tier == 1
            ? LOCTEXT("First", "I · 3 мишени · {0} с")
            : LOCTEXT("Second", "II · 4 мишени · {0} с"), Duration(View.Tier));
    }
    return FText::GetEmpty();
}

void FDisplay::Apply(const FView& View)
{
    if (!Clock.Surface.IsValid()) { return; }
    const int32 SignalFrame = View.SignalAge >= 0. && View.SignalAge < SignalSeconds
        ? FMath::FloorToInt(View.SignalAge * 60.) : INDEX_NONE;
    if (SignalFrame != LastSignalFrame)
    {
        LastSignalFrame = SignalFrame;
        const double Alpha = SignalFrame < 0 ? 1. : SignalFrame / 8.;
        // Keep the masked panel stationary over the parchment. Only the ink rolls.
        if (const TSharedPtr<STextBlock> Digit = Clock.Label.Pin())
        {
            const float Roll = static_cast<float>(FMath::Square(1. - Alpha));
            Digit->SetRenderTransformPivot(FVector2D(.5, .5));
            const FSlateRenderTransform DrumTransform(
                FScale2f(1.f, 1.f - .58f * Roll), FVector2f(0.f, -36.f * Roll));
            Digit->SetRenderTransform(TOptional<FSlateRenderTransform>(DrumTransform));
            Clock.Surface->RequestRenderUpdate();
        }
        if (Glint.IsValid())
        {
            Glint->SetVisibility(SignalFrame >= 0);
            if (SignalFrame >= 0)
            {
                Glint->SetSlateWidget(SNew(SGalleryTrim, ETrim::Spark, SignalFrame));
                Glint->RequestRenderUpdate();
            }
        }
    }

    const bool bTimeout = View.Phase == EPhase::Timeout;
    const bool bChangedPhase = !LastPhase.IsSet() || LastPhase.GetValue() != View.Phase || LastPair != View.Pair;
    const int32 CompletedPairs = View.Score / 2;
    if (Lamps.IsValid() && (bChangedPhase || CompletedPairs != LastCompletedPairs))
    {
        LastCompletedPairs = CompletedPairs;
        Lamps->SetSlateWidget(SNew(SGalleryTrim, ETrim::Lamps, CompletedPairs, bTimeout ? 1 << View.Pair : 0));
        Lamps->RequestRenderUpdate();
    }
    int32 MissMask = 0;
    if (bTimeout)
    {
        for (int32 I = 0; I < TargetCount(View.Tier); ++I)
        {
            if (!View.Hit[I]) { MissMask |= 1 << I; }
        }
    }
    if (Apron.IsValid() && (bChangedPhase || LastMissMask != MissMask))
    {
        LastMissMask = MissMask;
        const bool bExamples = View.Phase == EPhase::Ready || View.Phase == EPhase::Left || View.Phase == EPhase::Threat;
        Apron->SetVisibility(bExamples || bTimeout);
        if (bExamples || bTimeout)
        {
            Apron->SetSlateWidget(SNew(SGalleryTrim, bExamples ? ETrim::Examples : ETrim::Misses,
                View.Tier, MissMask, View.Pair));
            Apron->RequestRenderUpdate();
        }
    }
    if (LastSeconds != View.Seconds)
    {
        LastSeconds = View.Seconds;
        Clock.Write(FText::AsNumber(View.Seconds));
    }
    if (LastScore != View.Score)
    {
        LastScore = View.Score;
        Progress.Write(FText::Format(LOCTEXT("Score", "{0} из {1}"), View.Score, Total(View.Tier)));
    }
    const bool bClosedHit = View.Tier == 3 && View.Phase == EPhase::Live
        && View.KnockAge < .65 && !View.bOpen && !View.Hit[1];
    if (bLastClosedHit != bClosedHit && ShutterLabel.Surface.IsValid())
    {
        bLastClosedHit = bClosedHit;
        if (bClosedHit)
        {
            ShutterLabel.Surface->SetRelativeLocation(View.Centers[1] + FVector(-36, 0, -39));
        }
        ShutterLabel.Surface->SetVisibility(bClosedHit);
        if (bClosedHit)
        {
            ShutterLabel.Write(LOCTEXT("Closed", "Закрыта"));
        }
    }
    if (bChangedPhase)
    {
        if (Notice.Surface.IsValid())
        {
            // Reserve a gap between the fixed lane marks for the retry notice.
            const bool bOuterPair = View.Tier == 3 && View.Pair == 0;
            const double Gap = View.Tier == 2 || bOuterPair ? 0. : View.Pair == 1 ? 103. : -103.;
            const double WidthCm = bOuterPair ? 270. : View.Tier == 2 ? 132. : 170.;
            Notice.Surface->SetRelativeLocation(FVector(123, bTimeout ? Gap : 0., 23));
            Notice.Surface->SetDrawSize(FVector2D(bTimeout ? WidthCm * 3. : 1146., 90));
        }
        LastPhase = View.Phase;
        LastPair = View.Pair;
        Notice.Write(GalleryNotice(View));
    }
}
}

#undef LOCTEXT_NAMESPACE
