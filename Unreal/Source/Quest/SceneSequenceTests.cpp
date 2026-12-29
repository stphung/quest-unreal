#include "Reel.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

// The sequence of a scene must show what the scene gives in code, at every moment
// and in any order, and give the world back when it ends.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSceneSequenceTest, "Quest.Scenes.Sequencer",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestSceneSequenceTest::RunTest(const FString &Parameters)
{
    using namespace Cinema;
    const auto *Bill = Find(TEXT("Haven"));
    if (!TestNotNull(TEXT("Haven has a scene"), Bill))
        return false;
    auto *Game = NewObject<UGameInstance>(GEngine);
    Game->InitializeStandalone(TEXT("SceneSequenceTest"));
    UWorld *World = Game->GetWorld();
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    ON_SCOPE_EXIT
    {
        Game->Shutdown();
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    for (const double Stride : {160., 148.})
    {
        TGuardValue<double> Step(Actor::StepLength, Stride);
        auto Film = Bill->Make();
        Film->Draft();
        auto Reel = Reel::Open(Film->Sequence());
        if (!TestTrue(TEXT("Its sequence loads"), Reel.IsValid()))
            return false;
        for (const auto &[Name, At] : Film->Times())
            TestEqual(*FString::Printf(TEXT("The mark %s"), *Name), Reel->Marks.FindRef(*Name), At, 1e-3);
        auto Count = [World] {
            int Here = 0;
            for (TActorIterator<AActor> It(World); It; ++It)
                ++Here;
            return Here;
        };
        const int Before = Count();
        const FTransform Middle(FVector(0., 61000., 0.));
        if (!TestTrue(TEXT("It starts"), Reel->Start(World, Middle, 0.)))
            return false;
        TMap<FString, TPair<double, double>> Worst;
        // The bolt strikes between two samples of the converter. Its jump is spread
        // over them, and the curve is itself again 1/50 s later.
        const double Bolt = Film->Times().FindRef(TEXT("Strike"));
        auto Check = [&](double T) {
            for (const double Stroke : {0., .1, .24, .52})
                if (FMath::Abs(T - Bolt - Stroke) < 1. / 50.)
                    return;
            Shot Code, Seen;
            Film->Perform(T < 0. ? -FMath::Max(.001, T - Reel->Opening()) : T, Code);
            Reel->Hold(T);
            Reel->See(Seen);
            auto Off = [&](const TCHAR *What, double Much) {
                auto &Most = Worst.FindOrAdd(What, {0., 0.});
                if (Much > Most.Key)
                    Most = {Much, T};
            };
            const FVector Eye = Code.Camera.Eye + Code.Camera.Jolt;
            Off(TEXT("eye cm"), FVector::Dist(Eye, Seen.Camera.Eye));
            Off(TEXT("aim degrees"), FMath::RadiansToDegrees(FMath::Acos(FMath::Min(1., (Code.Camera.Target - Eye).GetSafeNormal() |
                                                                                          (Seen.Camera.Target - Seen.Camera.Eye).GetSafeNormal()))));
            Off(TEXT("lens degrees"), FMath::Abs(Code.Camera.View - Seen.Camera.View));
            Off(TEXT("stop"), FMath::Abs(Code.Camera.Stop - Seen.Camera.Stop));
            Off(TEXT("focus percent"), 100. * FMath::Abs(Seen.Camera.Focus / (Code.Camera.Focus > 0. ? Code.Camera.Focus : FVector::Dist(Code.Camera.Target, Code.Camera.Eye)) - 1.));
            Off(TEXT("feet cm"), FVector::Dist(Code.Hero.Feet, Seen.Hero.Feet));
            Off(TEXT("palm cm"), Code.Hero.Reach > 0. ? FVector::Dist(Code.Hero.Palm, Seen.Hero.Palm) : 0.);
            const double Phase = FMath::Abs(Code.Hero.Steps - Seen.Hero.Steps);
            Off(TEXT("steps"), T < 0. ? 0. : FMath::Min(FMath::Frac(Phase), 1. - FMath::Frac(Phase)));
            Off(TEXT("look and lean degrees"), FMath::Max3(FMath::Abs(Code.Hero.Look - Seen.Hero.Look), FMath::Abs(Code.Hero.Nod - Seen.Hero.Nod),
                                                          FMath::Abs(Code.Hero.Lean - Seen.Hero.Lean)));
            Off(TEXT("pose"), FMath::Max(FMath::Max3(FMath::Abs(Code.Hero.Walk - Seen.Hero.Walk), FMath::Abs(Code.Hero.Stow - Seen.Hero.Stow),
                                                     FMath::Abs(Code.Hero.Gather - Seen.Hero.Gather)),
                                         FMath::Abs(Code.Hero.Reach - Seen.Hero.Reach)));
            const auto &A = Code.Light, &B = Seen.Light;
            Off(TEXT("sun degrees"), FMath::Max(FMath::Abs(A.SunYaw - B.SunYaw), FMath::Abs(A.SunPitch - B.SunPitch)));
            Off(TEXT("light"), FMath::Max3(FMath::Abs(A.Sun - B.Sun), FMath::Abs(A.Sky - B.Sky),
                                           FMath::Max3(FMath::Abs(A.Face - B.Face), FMath::Abs(A.Rim - B.Rim), FMath::Abs(A.Fill - B.Fill))));
            Off(TEXT("bounce, bloom and vignette"), FMath::Max3(FMath::Abs(A.Bounce - B.Bounce), FMath::Abs(A.Bloom - B.Bloom), FMath::Abs(A.Vignette - B.Vignette)));
            Off(TEXT("air"), FMath::Max3(FMath::Abs(A.Density - B.Density), FMath::Abs(A.Haze - B.Haze), FMath::Abs(A.Veil - B.Veil) * .01));
            Off(TEXT("shadows cm"), FMath::Abs(A.Shadows - B.Shadows));
            const bool Same = A.Air.Equals(B.Air, .004f) && A.SunTint.Equals(B.SunTint, .004f) && A.RimTint.Equals(B.RimTint, .004f) &&
                              A.BounceTint.Equals(B.BounceTint, .004f);
            Off(TEXT("tints"), Same ? 0. : 1.);
        };
        // Away from the ticks of the converter, forward and then in another order.
        for (double T = Reel->Opening() + .0371; T < 0.; T += .977)
            Check(T);
        for (double T = .0013; T < Reel->End(); T += .0171)
            Check(T);
        for (int I = 0; I < 200; ++I)
            Check(FMath::Fmod(I * 17.3171, Reel->End()));
        const TMap<FString, double> Limits = {{TEXT("eye cm"), .3}, {TEXT("aim degrees"), .04}, {TEXT("lens degrees"), .03}, {TEXT("stop"), .02},
                                              {TEXT("focus percent"), .5}, {TEXT("feet cm"), .15}, {TEXT("palm cm"), .1}, {TEXT("steps"), .003},
                                              {TEXT("look and lean degrees"), .08}, {TEXT("pose"), .008}, {TEXT("sun degrees"), .06}, {TEXT("light"), .03},
                                              {TEXT("bounce, bloom and vignette"), .012}, {TEXT("air"), .03}, {TEXT("shadows cm"), 2.}, {TEXT("tints"), .5}};
        for (const auto &[What, Most] : Worst)
        {
            UE_LOG(LogTemp, Display, TEXT("Quest sequence stride %.0f: %s off by %.4f at %.3f s"), Stride, *What, Most.Key, Most.Value);
            TestTrue(*FString::Printf(TEXT("%s within %.3f"), *What, Limits[What]), Most.Key <= Limits[What]);
        }

        Reel->Hold(0.);
        Reel->Roll();
        for (int I = 0; I < 60; ++I)
            World->Tick(LEVELTICK_All, 1.f / 60);
        TestEqual(TEXT("It keeps the time of the world"), Reel->Now(), 1., .04);
        Reel->Hold(Reel->Now());
        const double Held = Reel->Now();
        for (int I = 0; I < 30; ++I)
            World->Tick(LEVELTICK_All, 1.f / 60);
        TestEqual(TEXT("It holds still"), Reel->Now(), Held, 1e-3);
        Reel->Stop();
        World->Tick(LEVELTICK_All, 1.f / 60);
        TestEqual(TEXT("Nothing of it is left in the world"), Count(), Before);
        // The hero can be replaced and the scene seen again.
        TestTrue(TEXT("It starts again"), Reel->Start(World, Middle, 3.) && FMath::IsNearlyEqual(Reel->Now(), 3., 1e-3));
        Reel->Stop();
    }
    return true;
}
#endif
