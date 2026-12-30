#include "Cinema.h"
#include "Components/PointLightComponent.h"
#include "Score.h"

// The first picture of a new hero. It is early, and the road is empty. Boots, a
// weapon and a face, all of them the player's own choice a moment ago. Then the
// hero of the running game takes over behind a cut, and the camera walks back to
// where it always stands. That first fight is over after about ten seconds, and
// Quest doesn't wait. So the scene is short, and ends in the middle of it.
// It plays on the first road and in its light. The hero walks along Y, as they
// always do there, and the camera stands on the open side at -X.
namespace Cinema
{
namespace
{
const V Up(0., 0., 1.);
// Where the hero stands in a fight, and the ground there.
const V Stand(0., -131., -3.);

// The story, in seconds. The marks of the sequence move it.
constexpr double Boots = 2.2, Face = 4.2, Stop = 4.75, Draw = 5.2, Fight = 6.1, Rest = 9.2;

struct Dawn final : Film
{
    Measure Fit{Meadow::Outfit().Body};
    Script Lines{{{TEXT("Boots"), Boots}, {TEXT("Face"), Face}, {TEXT("Stop"), Stop}, {TEXT("Draw"), Draw}, {TEXT("Fight"), Fight}, {TEXT("Rest"), Rest}}};
    TArray<double> Steps;
    FString Name;
    UPointLightComponent *Glow = nullptr;

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_Opening.S_Opening"); }
    bool OnRoad() const override { return true; }
    bool Live(double T) const override { return T >= Lines.Now(Fight); }
    // Every hero is introduced, also to a player who reduced motion.
    bool Calm() const override { return true; }
    bool Cue(const TMap<FName, double> &Written, const Trek &Way) override
    {
        Steps = Way.Footfalls();
        return Lines.Read(Written);
    }
    void Cast(const Role &Part) override
    {
        Fit = Measure(Part.Now.Body);
        Name = Part.Name.ToUpper();
    }
    double Length() const override { return Lines.Now(Rest); }
    const TCHAR *Title() const override { return *Name; }
    double TitleAt() const override { return Lines.Now(Stop - .1); }
    TConstArrayView<Caption> Captions() const override { return {}; }

    void Draft() override
    {
        Score S(Length() + 2.4);
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        S.Wind(0., Rest + 1.5, 180., 1100., [](double T) { return .07 * Ease(T, 0., .9) * (1. + .3 * sin(T * 1.3)) * (1. - Ease(T, Rest - .8, Rest + 1.5)); }, -.2, .5, 3);
        for (const double At : Steps)
            if (const double Then = Lines.Story(At); Then < Fight)
                S.Step(Then, Then > Boots && Then < Face ? .42 : .2, .1, false, int(Then * 97.));
        // One long note under the first light, and a phrase that asks where it goes.
        S.Strings(43., {.2, Face, .1, -.2, 1.6, 1.2, .7}, .3);
        S.Strings(50., {.9, Face, .08, .2, 1.6, 1.2, .7}, .35);
        S.Strings(59., {Boots - .1, Face + .3, .05, .3, 1.2, 1., .7}, .4);
        S.Horn(55., {.5, 1.1, .13, -.25, .12, .35, .6});
        S.Horn(62., {1.1, 2.1, .14, -.25, .12, .7, .6});
        for (const auto &[Note, At] : {TTuple<double, double>{67., Boots + .1}, {71., Boots + .43}, {74., Boots + .76}, {71., Boots + 1.09}, {78., Boots + 1.42}, {74., Boots + 1.75}})
            S.Harp(Note, At, .14, .3 * sin(Note));
        S.Choir(67., {Face, Fight, .05, -.2, .8, .8, 1.});
        S.Choir(74., {Face + .3, Fight, .04, .2, .8, .8, 1.});
        // The blade comes out, and the answer.
        S.Wind(Draw, Draw + .5, 2600., 7800., [](double T) { return .2 * Swell(T, Draw, Draw + .08, Draw + .14, Draw + .5); }, .1, .2, 9);
        S.Bell(98., Draw + .1, .03, .2, 1.1);
        S.Drum(Fight, .45, 46.);
        for (const auto &[Note, Level] : {TTuple<double, double>{43., .13}, {50., .1}, {55., .09}, {59., .075}, {67., .06}})
            S.Strings(Note, {Fight - .05, Rest + .4, Level, .4 * sin(Note), .25, 1.9, .8}, .6);
        S.Horn(55., {Fight, Fight + .55, .16, -.2, .08, .2, .8});
        S.Horn(62., {Fight + .55, Fight + 1.1, .16, -.2, .08, .2, .8});
        S.Horn(67., {Fight + 1.1, Rest - .3, .18, -.2, .1, 1.4, .8});
        for (int I = 0; I < 6; ++I)
            S.Drum(Fight + .55 * (I + 1), .2 - .02 * I, I % 2 ? 60. : 50.);
        S.Finish(Sound);
        for (int16 &Sample : Sound)
            Sample = int16(Sample * .59);
    }
    void Raise(Set &Stage) override { Glow = Stage.Lamp(Stand, 420., FLinearColor(1.f, .74f, .46f), false); }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Lines.Story(FMath::Max(0., Now));
        const V Chest = Out.Hero.Feet + Up * (150. + .7 * Fit.Taller);
        if (Out.Cut == 2)
        {
            const double Hip = (7. + .5 * Fit.Taller) * Ease(T, Boots + .6, Face - .3);
            Out.Camera.Eye.Z += Hip;
            Out.Camera.Target.Z += Hip;
        }
        else if (Out.Cut == 3)
        {
            Out.Camera.Eye.Z += .9 * Fit.Face;
            Out.Camera.Target.Z += .9 * Fit.Face;
        }
        if (Gentle && T >= Fight)
        {
            // Without the walk back. It is simply there.
            Out.Camera = Home();
        }
        // The low sun on whoever comes closer.
        Glow->SetWorldLocation(Chest + V(-150., 120., 25.));
        Glow->SetIntensity(float(260. * Swell(T, Boots, Boots + .01, Fight - .01, Fight)));
    }

    // The ordinary picture of the road.
    static Lens Home()
    {
        Lens Cam;
        Cam.Eye = V(-1550., 0., 365.);
        Cam.Focus = 1576.;
        Cam.Target = Cam.Eye + FRotator(-9., 0., 0.).Vector() * Cam.Focus;
        Cam.View = 38.;
        Cam.Stop = 3.85;
        return Cam;
    }
};
} // namespace

static const Billing OpeningBilling(TEXT("Opening"), TEXT("The first morning on the road"), TEXT("The road is waiting."),
                                    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Dawn, ESPMode::ThreadSafe>(); });
} // namespace Cinema
