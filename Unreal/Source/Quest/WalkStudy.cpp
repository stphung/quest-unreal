#include "Cinema.h"

#if QUEST_DEBUG_MENU
#include "HAL/IConsoleManager.h"

// A plain floor to judge how a hero walks. Tools/walk.py films it from every
// side and measures the joints. No player ever sees it.
namespace Cinema
{
namespace
{
constexpr double Tile = 50.;
// Lanes of their own for level ground, a hill, a stair and a bend.
constexpr double Hill = 3000., Stair = 6000., Bend = -3000.;
constexpr double RampLength = 420., Downhill = 620.;

constexpr double Tread = 80., Rise = 19.;

// Replay a wardrobe refresh on the same 30 Hz sample as the reported stop.
// The override belongs to this debug film alone, never to the player's gear.
TAutoConsoleVariable<int32> SwapHelmetAt(TEXT("Quest.WalkSwapAt"), 0,
    TEXT("Change the Walk study headpiece on this 30 Hz sample. Zero keeps the live outfit."));

double Ground(double X, double Lane)
{
    if (Lane == Hill)
    {
        // Up at eight degrees, along the top and down again.
        const double Up = FMath::Clamp(X, 0., RampLength), Down = FMath::Clamp(X - Downhill, 0., RampLength);
        return .1405 * (Up - Down);
    }
    // Broad steps up to a landing, each as deep as a step is long.
    if (Lane == Stair)
        return Rise * FMath::Clamp(FMath::FloorToDouble(X / Tread) + 1., 0., 5.);
    return 0.;
}

struct View
{
    double From, Side, Ahead, High, Aim, Lens;
};
// Each angle of the level walk lasts as long as five or six steps.
constexpr double Span = 4.;
constexpr View Views[] = {{0., -900., 0., 120., 119., 38.},     // Side
                          {0., 0., 960., 130., 119., 37.},      // Front
                          {0., 0., -960., 130., 119., 37.},     // Back
                          {0., -640., 690., 150., 119., 37.},   // Three quarters
                          {0., -360., 40., 40., 38., 32.}};     // Feet
constexpr double Uphill = 5 * Span, Standing = Uphill + 9.6, Turning = Standing + 8., Behind = Turning + 5.,
                 Climbing = Behind + 5., Waiting = Climbing + 5.6, End = Waiting + 11.;

class WalkStudy final : public Film
{
    Mesh Floor{false};
    Meadow::Outfit Changed;
    int SwapAt = 0;

  public:
    void Cast(const Role &Who) override
    {
        SwapAt = SwapHelmetAt.GetValueOnGameThread();
        Changed = Who.Now;
        // Match the burden of the fixed outfit for both gear comparisons.
        Changed.Helmet.Model = Who.Now.Helmet.Is(TEXT("Cap")) ? TEXT("Coif") : TEXT("Crown");
    }

    void Draft() override
    {
        Sound.SetNumZeroed(SampleRate * 2);
        auto Lane = [this](double Y, double From, double To, double Wide) {
            for (double X = From; X < To;)
            {
                // Split tiles straddling a slope change. Their straight edges
                // must follow the same ground that supports the boots.
                const int Column = FMath::FloorToInt((X - From) / Tile);
                double Next = From + (Column + 1) * Tile;
                if (Y == Hill)
                    for (double Edge : {0., RampLength, Downhill, Downhill + RampLength})
                        if (X < Edge)
                            Next = FMath::Min(Next, Edge);
                for (double Across = -Wide; Across < Wide; Across += Tile)
                {
                    const bool Dark = (Column + FMath::RoundToInt((Across + Wide) / Tile)) % 2;
                    const double A = Ground(X, Y), B = Ground(Next, Y);
                    Floor.Quad(V(X, Y + Across, A), V(Next, Y + Across, B), V(Next, Y + Across + Tile, B),
                               V(X, Y + Across + Tile, A), Finish(Dark ? 0x767b80 : 0x8d9296, .9), V::UpVector);
                }
                X = Next;
            }
        };
        Lane(0., -1500., 2600., 800.);
        Lane(Hill, -1000., 1900., 500.);
        Lane(Bend, -800., 1200., 1000.);
        for (int I = 0; I < 16; ++I)
        {
            const double X = -640. + Tread * I, Z = Ground(X + 1., Stair), Below = Ground(X - 1., Stair);
            for (double Y = Stair - 300.; Y < Stair + 300.; Y += Tile)
            {
                const Finish Stone((I + FMath::RoundToInt(Y / Tile)) % 2 ? 0x767b80 : 0x8d9296, .9);
                Floor.Quad(V(X, Y, Z), V(X + Tread, Y, Z), V(X + Tread, Y + Tile, Z), V(X, Y + Tile, Z), Stone, V::UpVector);
                if (Z > Below)
                    Floor.Quad(V(X, Y, Below), V(X, Y, Z), V(X, Y + Tile, Z), V(X, Y + Tile, Below), Stone.Shade(.7), -V::ForwardVector);
            }
        }
    }
    void Raise(Set &Stage) override { Stage.Put(Floor, Set::EPaint::Solid, false, FTransform::Identity); }

    void Play(double T, Shot &Out) override
    {
        T = FMath::Clamp(T, 0., End);
        constexpr double Pace = 132.;
        Actor &Hero = Out.Hero;
        if (SwapAt > 0 && FMath::RoundToInt(T * 30.) >= SwapAt)
            Hero.Gear = &Changed;
        Lens &Cam = Out.Camera;
        Hero.Walk = 1.;
        View Now = Views[0];
        double Far = 0., Lane = 0., Start = -300.;
        if (T < Uphill)
        {
            Out.Cut = int(T / Span);
            Now = Views[Out.Cut];
            Far = Pace * T;
            Start = -600.;
        }
        else if (T < Standing)
        {
            Out.Cut = 5;
            Lane = Hill;
            Far = Pace * (T - Uphill);
            Start = -160.;
            Now = {0., -900., 0., 135., 119., 38.};
        }
        else if (T < Turning)
        {
            // Stand, set off, walk, stop and stand again.
            Out.Cut = 6;
            constexpr double Wait = 1.2, Ramp = .9;
            const double Whole = FMath::RoundToDouble(500. / Actor::StepLength) * Actor::StepLength, Hold = Whole / Pace - Ramp;
            const double S = T - Standing - Wait;
            if (S <= 0.)
                Far = 0.;
            else if (S < Ramp)
                Far = Pace * S * S / (2. * Ramp);
            else if (S < Ramp + Hold)
                Far = Pace * (S - .5 * Ramp);
            else
                Far = Whole - Pace * FMath::Square(FMath::Max(0., 2. * Ramp + Hold - S)) / (2. * Ramp);
            Hero.Walk = Ease(S, 0., .8 * Ramp) * (1. - Ease(S, 1.2 * Ramp + Hold, 2. * Ramp + Hold));
            Now = {0., -700., 160., 124., 110., 27.};
        }
        else if (T < Behind)
        {
            Out.Cut = 7;
            Lane = Bend;
            Far = Pace * (T - Turning);
        }
        else if (T < Climbing)
        {
            // From behind, with the weapon away. Shoulders show most here.
            Out.Cut = 8;
            Far = Pace * (T - Behind);
            Start = -500.;
            Hero.Stow = 1.;
            Now = {0., 250., -640., 175., 157., 36.};
        }
        else if (T >= Waiting)
        {
            // Wait on the lead leg, then on the rear one, and set off with the free foot.
            Out.Cut = 10;
            constexpr double Ramp = .9, Leave = 5.6;
            const double S = T - Waiting, U = S - Leave, Whole = 2. * Actor::StepLength, Hold = Whole / Pace - Ramp;
            Far = U <= 0. ? 0. : U < Ramp ? Pace * U * U / (2. * Ramp) : U < Ramp + Hold ? Pace * (U - .5 * Ramp)
                              : Whole - Pace * FMath::Square(FMath::Max(0., 2. * Ramp + Hold - U)) / (2. * Ramp);
            Hero.Walk = Ease(U, 0., .8 * Ramp) * (1. - Ease(U, 1.2 * Ramp + Hold, 2. * Ramp + Hold));
            Hero.Gather = .9;
            Hero.Bear = 1. - 2. * Ease(S, 2.6, 3.5);
            Hero.Stow = 1.;
        }
        else
        {
            Out.Cut = 9;
            Lane = Stair;
            Far = .8 * Pace * (T - Climbing);
            Start = -260.;
        }
        Hero.Steps = Far / Actor::StepLength + (Out.Cut == 6 || Out.Cut == 10 ? 0. : 20.);
        double X = Start + Far, Y = Lane;
        if (Lane == Hill)
        {
            // The pace is along the ground.
            X = Start;
            for (double Left = Far; Left > 0.; Left -= 2.)
                X += FMath::Min(Left, 2.) / FMath::Sqrt(1. + FMath::Square((Ground(X + 1., Hill) - Ground(X - 1., Hill)) * .5));
        }
        else if (Lane == Bend)
        {
            // Straight, round a bend to the right, and straight again.
            constexpr double Round = 230., Before = 150.;
            const double Angle = FMath::Clamp((Far - Before) / Round, 0., UE_DOUBLE_PI * .6);
            const double After = FMath::Max(0., Far - Before - Round * Angle);
            X = FMath::Min(Far, Before) + Round * sin(Angle) + After * cos(Angle) - 200.;
            Y = Bend - 100. + Round * (1. - cos(Angle)) + After * sin(Angle);
            Hero.Heading = FMath::RadiansToDegrees(Angle);
        }
        // The body rises evenly over the stairs. Only the boots meet each one.
        const double High = Lane == Stair ? Rise * FMath::Clamp((X + .5 * Tread) / Tread, 0., 5.) : Ground(X, Lane);
        Hero.Feet = V(X, Y, High);
        Hero.Ground = [Lane](const V &At) { return Ground(At.X, Lane); };
        const V Home = Hero.Feet;
        Cam.Eye = Home + V(Now.Ahead, Now.Side, Now.High);
        Cam.Target = Home + V(0., 0., Now.Aim);
        Cam.View = Now.Lens;
        if (Out.Cut == 6)
        {
            // From one place, so that a foot that slides shows.
            Cam.Eye = V(-30., -1150., 130.);
            Cam.Target = V(-30., 0., 105.);
            Cam.View = 34.;
        }
        if (Out.Cut == 10)
        {
            Cam.Eye = V(420., -760., 140.);
            Cam.Target = V(-170., 0., 108.);
            Cam.View = 40.;
        }
        if (Lane == Bend)
        {
            Cam.Eye = V(620., Bend - 560., 420.);
            Cam.Target = V(60., Bend + 40., 70.);
            Cam.View = 52.;
        }
        if (Lane == Stair)
        {
            Cam.Eye = V(60., Stair - 1150., 190.);
            Cam.Target = V(60., Stair, 140.);
            Cam.View = 43.;
        }
        Cam.Stop = 22.;
        Mood &Light = Out.Light;
        Light.SunYaw = 60.;
        Light.SunPitch = -48.;
        Light.Sun = 4.2;
        Light.SunTint = {1.f, .95f, .88f};
        Light.Sky = 1.3;
        Light.Bloom = .1;
        Light.Vignette = 0.;
        Light.Density = 0.;
    }
    double Length() const override { return End; }
    TConstArrayView<Caption> Captions() const override { return {}; }
    const TCHAR *Title() const override { return TEXT(""); }
    double TitleAt() const override { return 1000.; }
};
} // namespace

static const Billing WalkBilling(TEXT("Walk"), TEXT("The walk"), TEXT(""),
                                 []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<WalkStudy, ESPMode::ThreadSafe>(); });
} // namespace Cinema
#endif
