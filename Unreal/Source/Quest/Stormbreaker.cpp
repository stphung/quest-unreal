#include "Stormbreaker.h"
#include "Components/PointLightComponent.h"
#include "Forging.h"
#include "HavenKit.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Scenery.h"

// Stormbreaker is made. The anvil of the Storm Forge does not wake for just anyone.
// It wakes for a hand that has held the Storm Leviathan. Lightning comes down on it
// and stays, the hero takes hold of that, and with every blow of the hammer one part
// more of it is steel.
namespace Cinema
{
namespace
{
namespace Terra = Meadow::Terra;
using Meadow::Grain;
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);

// Where each view begins, and what happens in it.
constexpr double Near = 4.4, Touch = 6.2, Wake = 8.5, Strike = 10.1, Take = 11.9, Seize = 13., Laid = 14.55;
constexpr double Second = 17.5, Third = 19.6, Lift = 22., Crowned = 24.1, Close = 26.2, Rest = 31.;
constexpr double Blows[] = {16.75, 18.6, 21.};
constexpr double Mouth = 114.;                      // The face of the anvil.
constexpr double Flat = Mouth + 4.6;                // The middle of the blade that lies on it.
constexpr double Struck[] = {-8., 7., 21.};        // Where the hammer meets the blade, along the anvil.
constexpr double Haft = 42.;                        // From the hand to the middle of the head of the hammer.
constexpr double Peen = 15.;                        // From there to its face.
const V Heart(40., 0., 1010.);                      // The storm that hangs between the tusks.

double Slide(double A, double B, double X)
{
    return FMath::SmoothStep(0., 1., (X - A) / (B - A));
}

// Lightning in the clouds, far away, and where it is.
struct Bolt
{
    double At, Power, Yaw;
};
const Bolt Bolts[] = {{.9, .8, 14.}, {3.1, .6, -35.}, {5.3, .5, 150.}, {7.6, .6, 30.}, {9.2, .8, -12.}, {12.6, .5, 60.}, {15.6, .5, -30.}, {19.9, .8, 20.}, {22.9, .6, 170.}, {27.6, .35, 24.}};
double Glare(const Bolt &B, double Time)
{
    const double Age = Time - B.At;
    double Sum = 0.;
    if (Age > 0. && Age < 1.2)
        for (const auto &[Late, Much] : {TPair<double, double>{0., .75}, {.075, 1.}, {.21, .5}})
            if (Age >= Late)
                Sum = FMath::Max(Sum, Much * exp(-(Age - Late) * 7.5));
    return B.Power * Sum;
}

// One of the two horns of steel that lean over the anvil, from the foot at zero.
struct Tusk
{
    int S;
    V At(double T) const { return Terra::BendPoint(V(130., S * 400., -20.), V(130., S * 690., 640.), V(52., S * 120., 1090.), T); }
    V Along(double T) const { return (At(FMath::Min(1., T + .02)) - At(FMath::Max(0., T - .02))).GetSafeNormal(); }
    static double Girth(double T) { return 74. * FMath::Pow(FMath::Max(0., 1. - T), .72) + 2.; }
};

// Where the four bowls of fire stand.
V Bowl(int I) { return V(I < 2 ? 300. : -230., (I % 2 ? 1. : -1.) * (I < 2 ? 250. : 330.), 0.); }

// The turn of a thing whose haft runs along Z and whose face looks along Y.
FQuat Turned(const V &Along, const V &Face) { return FRotationMatrix::MakeFromZY(Along, Face).ToQuat(); }

struct Forged final : Film
{
    Meadow::Outfit Own, Armed;
    const Meadow::Physique *Build = nullptr;
    double Taller = 0., Nearer = 0.;
    Script Lines{{{TEXT("Near"), Near}, {TEXT("Touch"), Touch}, {TEXT("Wake"), Wake}, {TEXT("Strike"), Strike}, {TEXT("Take"), Take}, {TEXT("Seize"), Seize}, {TEXT("Laid"), Laid},
                  {TEXT("First"), Blows[0]}, {TEXT("Again"), Second}, {TEXT("Second"), Blows[1]}, {TEXT("Last"), Third}, {TEXT("Third"), Blows[2]}, {TEXT("Lift"), Lift}, {TEXT("Crowned"), Crowned},
                  {TEXT("Close"), Close}, {TEXT("Rest"), Rest}}};
    Trek Trail;

    Mesh Floor{true}, Iron{true}, Beyond{false}, Peaks{false}, Dome{false}, Marks{false}, Tool{false}, Thirds[3] = {Mesh(false), Mesh(false), Mesh(false)}, Left{false};
    UProceduralMeshComponent *Hammer = nullptr, *Made[3] = {}, *Sky = nullptr, *Stroke = nullptr, *Halo = nullptr, *Cloud = nullptr, *Fire = nullptr, *Kept = nullptr;
    UMaterialInstanceDynamic *SkySkin = nullptr, *StrokeSkin = nullptr, *MarkSkin = nullptr, *CloudSkin = nullptr, *FireSkin = nullptr;
    UPointLightComponent *Edge = nullptr, *Crown = nullptr, *Coals[4] = {};

    const TCHAR *Sequence() const override { return TEXT("/Game/Scenes/S_Stormbreaker.S_Stormbreaker"); }
    bool Cue(const TMap<FName, double> &Written, const Trek &Walked) override
    {
        Trail = Walked;
        if (!Lines.Read(Written))
            return false;
        Said[0] = {Lines.Now(.7), Lines.Now(4.1), TEXT("This anvil does not wake for just anyone.")};
        Said[1] = {Lines.Now(Touch + .3), Lines.Now(Wake + .9), TEXT("Only for a hand that has held the Leviathan.")};
        Said[2] = {Lines.Now(Lift + .3), Lines.Now(Crowned - .15), TEXT("Thunder can be given a shape.")};
        return true;
    }
    double Length() const override { return Lines.Now(Rest); }
    const TCHAR *Title() const override { return TEXT("STORMBREAKER"); }
    double TitleAt() const override { return Lines.Now(Close + 1.5); }
    Caption Said[3] = {};
    TConstArrayView<Caption> Captions() const override { return Said; }
    void Cast(const Role &Who) override
    {
        Own = Armed = Who.Now;
        Armed.Weapon = Stormbreaker();
        Build = &Meadow::Build(Who.Now.Body);
        const Measure Size(Who.Now.Body);
        Taller = Size.Taller;
        Nearer = Size.Nearer;
    }

    // Where the sword is before anybody carries it: a stroke that stands on the
    // anvil, then in a fist, and then down on its flat side.
    static FTransform Lying() { return FTransform(Turned(V(0., 1., 0.), Up), V(0., -50., Flat)); }
    static FTransform Blade(double T)
    {
        const double Down = FMath::Pow(Slide(Seize + .55, Laid, T), 1.35), Pull = Swell(T, Seize, Seize + .3, Seize + .5, Laid);
        const FQuat Stands = Turned(Up, V(1., 0., 0.)), Lies = Lying().GetRotation();
        const V Held = FMath::Lerp(V(-4., -40., 146.), Lying().GetLocation(), Down) + V(-9. * sin(UE_DOUBLE_PI * Down) - 6. * Pull, 0., 12. * sin(UE_DOUBLE_PI * Down) + 5. * Pull);
        return FTransform(FQuat::Slerp(Stands, Lies, Down), Held);
    }
    // The hammer in the right hand: up over the shoulder, down on the blade, and a
    // short way back up from it.
    static FTransform Mallet(double T)
    {
        const V Toward = V(.58, -.81, 0.).GetSafeNormal();
        const FQuat Down = Turned(Toward, -Up), High = Turned(V(-.62, .2, .76).GetSafeNormal(), V(.74, -.18, .65).GetSafeNormal()), Ready = Turned(V(.42, -.5, .76).GetSafeNormal(), V(.5, -.58, -.64).GetSafeNormal());
        const int I = T < Second ? 0 : T < Third ? 1 : 2;
        const double At = Blows[I], Big = I == 2 ? 1. : .82;
        const V Met = V(0., Struck[I], Flat + 3.) - Toward * Haft + Up * Peen;
        const V Over(-52., 40., 236.), Wait = Met + V(-14., 6., 24.);
        const double Lifts = Slide(At - 1.35, At - .38, T), Falls = FMath::Pow(FMath::Clamp((T - At + .24) / .24, 0., 1.), 1.8), After = T < At ? 0. : 1. - exp(-(T - At) * 7.) * cos((T - At) * 9.);
        V Hand = FMath::Lerp(Wait, FMath::Lerp(Wait, Over, Big), Lifts);
        FQuat Turn = FQuat::Slerp(Ready, High, Lifts * Big);
        // It comes down in an arc, ahead of the shoulder.
        Hand = FMath::Lerp(Hand, Met, Falls) + V(26., 0., 8.) * sin(UE_DOUBLE_PI * Falls);
        Turn = FQuat::Slerp(Turn, Down, FMath::Pow(Falls, .8));
        if (T >= At)
            Hand = Met + V(-9., 7., 9.) * After, Turn = FQuat::Slerp(Down, Ready, .22 * After);
        return FTransform(Turn, Hand);
    }
    // Until the hero takes it, the hammer stands on its head at the end of the anvil.
    static FTransform Waiting() { return FTransform(Turned(-Up, V(.3, 1., 0.).GetSafeNormal()), V(3., 88., Mouth + 7.5 + Haft)); }

    // The hands on the finished sword, for the first body: the hilt across, ahead and
    // up, then how far the blade has swung and turned.
    static TStaticArray<double, 5> Swung(double T)
    {
        static constexpr Beat<5> Up_[] = {{Lift + .9, {2, 46, 150, 8, 0}}, {Lift + 1.35, {-2, 42, 166, -4, 0}}, {Crowned - .35, {-6, 34, 196, -14, 0}}, {Crowned - .08, {-8, 18, 244, -6, 0}}, {Close, {-8, 17, 246, -5, 0}}};
        static constexpr Beat<5> Last[] = {{Close, {-14, 40, 142, 9, 40}}, {Close + 1.2, {-14, 40, 140, 12, 46}}, {Close + 2.8, {-17, 38, 126, 31, 66}}, {Rest, {-17, 38, 126, 32, 66}}};
        using Row = TConstArrayView<Beat<5>>;
        return Flow<5>(T < Close ? Row(Up_) : Row(Last), T);
    }
    FTransform Steel(double T, const Actor &H) const
    {
        const auto Key = Swung(T);
        const V Hips(-H.Sway.Y, H.Sway.X - 4., H.Sway.Z);
        const FTransform Carried(H.Facing() * FRotator(0., Key[4], Key[3]).Quaternion(), H.Feet + H.Facing().RotateVector(Hips + Build->Hand(V(Key[0], Key[1], Key[2]), true)));
        if (T >= Close)
            return Carried;
        const double Off = Ease(T, Lift + .2, Lift + 1.3);
        return FTransform(FQuat::Slerp(Lying().GetRotation(), Carried.GetRotation(), Off), FMath::Lerp(Lying().GetLocation(), Carried.GetLocation(), Off));
    }

    // Both hands, wherever the sequence has the body.
    void Grasp(double T, Actor &H) const
    {
        if (T < Near || T >= Lift)
        {
            H.Gear = T < Near ? &Own : &Armed;
            if (T < Near)
                return;
            const FTransform Sword = Steel(T, H);
            H.Give = 1.;
            H.Hilt = Sword.GetLocation();
            H.Steel = Sword.GetRotation();
            H.Reach = 1.;
            H.Palm = Sword.TransformPosition(Up * -Meadow::GreatswordSpacing);
            H.Wrist = (H.Facing().Inverse() * H.Steel).Rotator();
            return;
        }
        H.Gear = &Armed;
        H.Bare = true;
        H.Feet.X += Nearer * .3;
        // The left hand: flat on the iron, before the face, on the light, on the grip.
        const FQuat Prone = Turned(V(0., 1., 0.), V(1., 0., 0.)), Shield = Turned(V(.1, .85, -.5).GetSafeNormal(), V(0., .5, .86).GetSafeNormal());
        const V Pressed(2., -22., Mouth + 2.6), Before = H.Feet + H.Facing().RotateVector(Build->Hand(V(12., 52., 196.), false));
        V Palm = Pressed;
        FQuat Turn = Prone;
        if (T < Wake)
            H.Reach = Ease(T, Touch - 1.25, Touch), Palm += V(-16., -6., 26.) * (1. - Ease(T, Touch - .55, Touch));
        else
        {
            H.Reach = 1.;
            const double Guards = Swell(T, Strike - .12, Strike + .16, Take + .3, Seize - .15);
            const FTransform Light = Blade(T);
            const double Holds = Ease(T, Take + .45, Seize);
            Palm = FMath::Lerp(FMath::Lerp(Pressed, Light.GetLocation() - V(20., 10., 6.) * (1. - Holds), T < Take ? 0. : 1.), Before, Guards);
            // The fist has the grip across, thumb to the blade. The flat of the blade turns under it.
            const V Along = Light.GetUnitAxis(EAxis::Z);
            Turn = FQuat::Slerp(T < Take ? Prone : Turned(Along, V(1., 0., 0.)), Shield, Guards);
        }
        H.Palm = Palm;
        H.Wrist = (H.Facing().Inverse() * Turn).Rotator();
        const double Closed = Slide(Seize - .16, Seize + .02, T);
        H.Left.Open = 1. - Closed;
        H.Left.Spread = .5 * (1. - Closed);
        H.Left.Grip = Closed;
        // The right one has nothing to do until the hammer.
        H.Stow = 1.;
        if (T >= Laid + .35)
        {
            const FTransform Tool_ = Mallet(T);
            H.Give = 1.;
            H.Hilt = Tool_.GetLocation();
            H.Steel = Tool_.GetRotation();
            H.Right.Grip = 1.;
        }
    }

    void Draft() override;
    void Raise(Set &Stage) override;
    void Dress(double Now, Shot &Out) override;
    void Weather(double T, const Shot &Out, double Power);
};

void Forged::Draft()
{
    using namespace Hearth;
    const Finish Rock = Hue::Basalt.Shade(1.05), Black(Grain::Iron, 0x23252f), Worn(Grain::WornSteel, 0x4a5268), Gold = Hue::Gold.Shade(.62), Cold(0x6f63c4, .25, 0., .35f);
    FRandomStream Pick(1203);
    // The floor, in rings around the anvil.
    for (int K = 0; K < 9; ++K)
    {
        const double R = 60. + 74. * K;
        const Meadow::V Middle = V::ZeroVector;
        const Ground Ring{Middle, R + 74.};
        const int Total = 9 + 7 * K;
        for (int I = 0; I < Total; ++I)
            Block(Floor, Ring, Tau * Ring.Radius * I / Total + 1.2, Tau * Ring.Radius * (I + 1.) / Total - 1.2, .8, 73.2, 7., Tint(Rock.Shade(1.2 - .05 * K), I * 1.7 + K * 3.1, .2), I + K * 11., .05, -7.);
    }
    Floor.Stem(Up * -14., Up * -3., 738., 738., Rock.Shade(.28), 64);
    for (int K = 0; K < 3; ++K)
    {
        // It goes down in three broad steps on every side.
        const double R = 730. + 95. * K;
        const Drum Wall{Side(Up * (-24. * (K + 1) - 6.)), R, R, 24.};
        Masonry(Floor, Wall, 0., Tau * Wall.Mean(), 0., 24., 24., 92., 5., Rock.Shade(.9 - .1 * K), 31. + K * 7.);
        Floor.Stem(Up * (-24. * (K + 1) - 16.), Up * (-24. * (K + 1) - 6.), R + 96., R + 96., Rock.Shade(.62 - .1 * K), 64);
    }
    // The anvil: a waist of rough stone, black iron on it, and old marks in the iron.
    Chunk(Floor, Side(V(0., 40., 24.)), 74., 26., 21., Rock.Shade(1.1), 3., .2);
    Chunk(Floor, Side(V(1., 40., 58.)), 56., 12., 18., Rock.Shade(.95), 4., .22);
    {
        // Its long side runs along Y. The horn is at the far end.
        struct Rib { double Z, X, Y; Finish Dye; };
        const Rib Rows[] = {{66., 27., 62., Black}, {72., 28., 64., Worn}, {76., 24., 58., Black}, {84., 15., 46., Black}, {92., 15., 48., Black.Shade(1.2f)}, {98., 21., 60., Black}, {101., 24., 65., Worn},
                            {104., 24.5, 66., Black.Shade(1.3f)}, {111., 24.5, 66., Worn.Shade(1.1f)}, {113.4, 23.6, 65., Hue::Steel}, {Mouth, 22., 63.5, Hue::Steel.Shade(1.15f)}};
        constexpr int N = UE_ARRAY_COUNT(Rows), Sides = 40;
        const auto At = [&](int I, int J) {
            const Rib &R = Rows[FMath::Clamp(J, 0, N - 1)];
            const double A = Tau * I / Sides, C = cos(A), S = sin(A), Square = FMath::Pow(FMath::Pow(FMath::Abs(C), 8.) + FMath::Pow(FMath::Abs(S), 8.), -1. / 8.);
            return V(R.X * C * Square, 43. + R.Y * S * Square, R.Z);
        };
        Iron.Patch(Sides + 1, N, [&](int I, int J) -> Mesh::PatchSample {
            const V N_ = ((At(I + 1, J) - At(I - 1, J)) ^ (At(I, J + 1) - At(I, J - 1))).GetSafeNormal();
            return {At(I, J), N_, Rows[J].Dye.Shade(float(.92 + .1 * sin(I * 1.7 + J)))};
        });
        Iron.Patch(3, 9, [&](int I, int J) -> Mesh::PatchSample { return {V(21.6 * (I - 1.), 43. + 63. * (J / 4. - 1.), Mouth), Up, Hue::Steel.Shade(1.05f)}; });
        Lathe(Iron, V(0., 105., 103.), V(0., 1., .07), {{12.4, 0., Black}, {12., 3., Worn}, {9.6, 16., Hue::Steel}, {5.4, 33., Hue::Steel.Shade(1.1f)}, {.6, 47., Hue::Steel.Shade(1.2f)}}, 24);
        for (int S : {-1, 1})
        {
            Lathe(Iron, V(0., 43. + 50. * S, 63.), Up, {{9., 0., Gold}, {10., 2., Gold.Shade(1.3f)}, {8., 5., Gold}, {0., 6.4, Gold}}, 14);
            for (int I = 0; I < 7; ++I)
            {
                const V P(S * 24.9, -8. + 17. * I, 107.4);
                Etch(Iron, I + (S > 0 ? 7 : 0), P, V(0., S * 4.6, 0.), Up * 2.6, .32, Black.Shade(.5f));
                Carve(Marks, I + (S > 0 ? 7 : 0), P + V(S * .5, 0., 0.), V(0., S * 4.6, 0.), Up * 2.6, .55, .35 * FMath::Abs(P.Y + 22.) * .03, Finish(0x9fdcff, 1., 0., 5.));
            }
        }
    }
    // Two horns of steel lean over it and call the lightning down.
    for (int S : {-1, 1})
    {
        const Tusk Horn{S};
        Iron.Patch(25, 41, [&](int I, int J) -> Mesh::PatchSample {
            const double T = J / 40., A = (I % 24) * Tau / 24.;
            const V Goes = Horn.Along(T), X(1., 0., 0.), Y = (Goes ^ X).GetSafeNormal(), W = Y ^ Goes, Out = W * cos(A) + Y * sin(A);
            return {Horn.At(T) + Out * Tusk::Girth(T) * (1. + .05 * cos(A * 6.)), Out, Black.Shade(float((1. + .8 * T) * (1. + .14 * cos(A * 6.))))};
        });
        for (double T : {.06, .2, .34, .48, .61, .73})
        {
            const double R = Tusk::Girth(T) + 3.;
            Lathe(Iron, Horn.At(T) - Horn.Along(T) * 11., Horn.Along(T), {{R, 0., Gold.Shade(.7f)}, {R + 5., 3., Gold}, {R + 5., 18., Gold.Shade(1.25f)}, {R - 1., 23., Gold}}, 26);
        }
        // The marks between the bands wake from the foot to the point.
        for (int I = 0; I < 6; ++I)
        {
            const double T = .13 + .128 * I;
            const V Out = V(-1., 0., 0.), High = Horn.Along(T), Over = (High ^ Out).GetSafeNormal();
            Carve(Marks, 3 + I + (S > 0 ? 5 : 0), Horn.At(T) + Out * (Tusk::Girth(T) * 1.06 + 1.), -Over * Tusk::Girth(T) * .34, High * 24., 3.2, 4. + 9. * T, Finish(0xa9b8ff, 1., 0., 5.));
        }
        // A chain from each horn to its ring in the floor.
        const V Link = Horn.At(.56) - V(30., 0., 0.), Ring(-150., S * 520., 6.);
        for (int I = 0; I < 46; ++I)
        {
            const auto On = [&](double U) { return FMath::Lerp(Link, Ring, U) - Up * (150. * 4. * U * (1. - U)); };
            const V P = On(I / 46.), Q = On((I + 1.2) / 46.);
            Timber(Iron, P, Q, I % 2 ? V(1., 0., 0.) : V(0., .5, .86), I % 2 ? 6.4 : 2.6, I % 2 ? 2.6 : 6.4, Hue::Iron.Shade(1.2f), I);
        }
        Chunk(Floor, Side(Ring), 26., 10., 26., Rock, 9. + S, .2);
        // Bowls on stone, cold since the forge was built.
        for (int K = 0; K < 2; ++K)
        {
            const V Foot = Bowl(K * 2 + (S > 0));
            Chunk(Floor, Side(V(Foot.X, Foot.Y, 30.)), 22., 31., 22., Rock.Shade(1.1), 14. + K * 2. + S, .16);
            Lathe(Iron, V(Foot.X, Foot.Y, 60.), Up, {{12., 0., Black}, {15., 6., Gold}, {30., 20., Black}, {38., 34., Worn}, {41., 37., Gold.Shade(1.2f)}, {38., 39., Gold}, {33., 33., Black.Shade(.5f)}, {0., 26., Black.Shade(.4f)}}, 28);
        }
    }
    // The storm in its crystal.
    Crystal(Iron, Heart - Up * 58., Up, 128., 34., Cold);
    Crystal(Iron, Heart - Up * 48., -Up, 62., 29., Cold);
    for (int I = 0; I < 6; ++I)
    {
        const double A = Tau * I / 6.;
        Crystal(Iron, Heart + V(cos(A) * 66., sin(A) * 66., -12. + 22. * sin(I * 2.)), V(cos(A) * .3, sin(A) * .3, 1.), 42., 10., Cold);
    }
    // Broken crystals where the lightning has been before.
    for (int I = 0; I < 26; ++I)
    {
        const double A = Tau * Pick.FRand(), R = Pick.FRandRange(430.f, 690.f), H = Pick.FRandRange(12.f, 58.f);
        if (cos(A) > -.92)
            Crystal(Iron, V(cos(A) * R, sin(A) * R, -4.), V(Pick.FRandRange(-.5f, .5f), Pick.FRandRange(-.5f, .5f), 1.), H, H * .22, Cold.Shade(Pick.FRandRange(.4f, .8f)));
    }
    // Two towers of the Haven stand behind it, and the mountains around.
    for (int S : {-1, 1})
    {
        Turret Tower;
        Tower.Foot = 190., Tower.Head = 165., Tower.Wall = 780., Tower.Rise = 520., Tower.Eave = 70.;
        Tower.Rock = Finish(Grain::Stone, 0x3b3b50), Tower.Roof = Hue::Violet.As(Grain::Stone), Tower.Trim = Gold, Tower.Key = 141. + S;
        Mesh Raised(false);
        Turret Small = Tower;
        Small.Foot = 12.7, Small.Head = 11., Small.Wall = 52., Small.Rise = 34.7, Small.Eave = 4.7;
        const Drum Wall = Hearth::Raise(Raised, Side(V::ZeroVector), Small);
        Pane Slit;
        Slit.Wide = 4.2, Slit.Tall = 11., Slit.Arch = Slit.Stone = true, Slit.Trim = Hue::Basalt.Shade(1.5), Slit.Across = 1;
        for (double W : {15., 32.})
            Window(Raised, Wall.At(S * -3., W, .8), Slit, W + S);
        Raised.Reshape([S](V P) { return P * 15. + V(1050., S * 760., -210.); }, 0);
        Beyond.Append(Raised);
    }
    Range(Peaks, 24000., 4300., 1500., Finish(0x11131f, 1.), Finish(0x2c3350, 1.), V(-.5, .4, .4), 5);
    // They are painted for a day. This is the night.
    Peaks.Retouch(0, [](const V &, FLinearColor &Dye, float &Glow) {
        Dye = FLinearColor(.19f, .25f, .5f) * (.25f + .75f * Dye.GetLuminance()) * .5f;
        Glow *= .5f;
    });

    // The hammer that waits there. Its grip is as thick as that of a sword.
    {
        using Meadow::Forging::Turn;
        Tool.Stem(V(0., 0., -15.), V(0., 0., Haft + 9.), 3.5, 3.3, Finish(Grain::Wood, 0x3a2a22), 20);
        for (int I = 0; I < 9; ++I)
            Tool.Stem(V(0., 0., -11. + 2.6 * I), V(0., 0., -9.2 + 2.6 * I), 3.75, 3.75, Finish(Grain::Leather, 0x5b3a2a), 20);
        Turn(Tool, Up, {{-19., 1.6, 1., Gold}, {-18., 3.9, 1.1, Gold}, {-15., 4.4, 1.2, Gold}, {-13.4, 3.9, .9, Gold}});
        Turn(Tool, V(0., 1., 0.), {{-13.5, 5.6, 1., Worn}, {-12.6, 6.8, 1.2, Hue::Steel}, {-10., 7., .9, Black}, {-6., 7.2, 1., Black}, {-5., 7.8, 1.1, Gold}, {-3., 7.8, 1.2, Gold}, {-2., 7.1, .9, Black},
                                 {2., 7.1, .9, Black}, {3., 7.8, 1.1, Gold}, {5., 7.8, 1.2, Gold}, {6., 7.2, 1., Black}, {11., 7.4, 1., Black}, {12., 8.2, 1.2, Worn}, {14.2, 8., 1.2, Hue::Steel}, {Peen, 7.2, 1.3, Hue::Steel}}, V(0., 0., Haft));
        for (int S : {-1, 1})
            Etch(Tool, 2 + S, V(S * 7.3, 0., Haft), V(0., S * 3., 0.), Up * 2.6, .3, Finish(0x8fd2ff, .4, 0., .5f));
    }
    // The finished sword in three parts, and the hero's own weapon, which waits on a stone.
    {
        const Meadow::Traveler Smith(Armed), Before(Own);
        const double Cuts[] = {-1000., 32., 88., 1000.};
        for (int I = 0; I < 3; ++I)
            Thirds[I] = Smith.Weapon.Between(Cuts[I], Cuts[I + 1]);
        Left = Before.Weapon;
        Chunk(Floor, Side(V(150., 250., 17.)), 60., 20., 24., Rock.Shade(1.15), 21., .14);
    }

    constexpr int Round = 72, High = 40;
    Dome.Patch(Round + 1, High + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double A = -Tau * I / Round, E = UE_DOUBLE_PI * (J / double(High) - .5);
        const V Out(cos(E) * cos(A), cos(E) * sin(A), sin(E));
        return {Out * SkyRadius, -Out, Finish(0xffffff)};
    });
    StormbreakerCues Heard;
    Heard.Steps = Trail.Footfalls();
    Heard.Steps.RemoveAll([&](double At) { return At > Lines.Now(Near); });
    for (const Bolt &B : Bolts)
        Heard.Bolts.Add(Lines.Now(B.At));
    for (double At : Blows)
        Heard.Blows.Add(Lines.Now(At));
    Heard.Touch = Lines.Now(Touch), Heard.Wake = Lines.Now(Wake), Heard.Strike = Lines.Now(Strike), Heard.Seize = Lines.Now(Seize), Heard.Laid = Lines.Now(Laid);
    Heard.Lift = Lines.Now(Lift), Heard.Raise = Lines.Now(Crowned), Heard.Rest = Lines.Now(Close);
    StormbreakerScore(Sound, Length() + 4.2, Heard);
}

void Forged::Raise(Set &Stage)
{
    using EPaint = Set::EPaint;
    const FTransform Here = FTransform::Identity;
    Stage.Put(Floor, EPaint::Solid, true, Here);
    Stage.Put(Iron, EPaint::Solid, true, Here);
    Stage.Put(Beyond, EPaint::Solid, false, Here);
    Stage.Put(Peaks, EPaint::Solid, false, Here);
    Stage.Put(Peaks, EPaint::Solid, false, FTransform(FRotator(0., 180., 0.), V::ZeroVector, V(1.12)));
    Hammer = Stage.Put(Tool, EPaint::Solid, true, Waiting());
    for (int I = 0; I < 3; ++I)
        Made[I] = Stage.Put(Thirds[I], EPaint::Solid, true, Lying());
    Kept = Stage.Put(Left, EPaint::Solid, true, FTransform(Turned(V(-.35, .93, .02).GetSafeNormal(), Up), V(160., 205., 41.5)));
    Sky = Stage.Put(Dome, EPaint::Heaven, false, Here);
    SkySkin = Stage.Skin(Sky);
    MarkSkin = Stage.Skin(Stage.Put(Marks, EPaint::Trail, false, Here));
    Mesh None(false);
    Stroke = Stage.Put(None, EPaint::Trail, false, Here);
    StrokeSkin = Stage.Skin(Stroke);
    StrokeSkin->SetScalarParameterValue(TEXT("Reach"), 1000.f);
    Halo = Stage.Put(None, EPaint::Glow, false, Here);
    Cloud = Stage.Put(None, EPaint::Smoke, false, Here);
    CloudSkin = UMaterialInstanceDynamic::Create(Cloud->GetMaterial(0), Cloud);
    Cloud->SetMaterial(0, CloudSkin);
    Fire = Stage.Put(None, EPaint::Flame, false, Here);
    FireSkin = Stage.Skin(Fire);
    for (auto *Piece : {Stroke, Halo, Cloud, Fire})
        Piece->SetVisibleInRayTracing(false);
    Edge = Stage.Lamp(V(0., 0., Flat), 1500., FLinearColor(.5f, .74f, 1.f), true);
    Edge->SetSourceRadius(22.f);
    Edge->SetSpecularScale(.22f);
    Crown = Stage.Lamp(Heart - Up * 60., 3400., FLinearColor(.6f, .66f, 1.f), true);
    Crown->SetSourceRadius(60.f);
    for (int I = 0; I < 4; ++I)
        Coals[I] = Stage.Lamp(Bowl(I) + Up * 128., 900., FLinearColor(.36f, .62f, 1.f), false);
}

void Forged::Dress(double Now, Shot &Out)
{
    const bool Away = Now < 0.;
    const double Clock = Away ? -Now : Now, T = Away ? 0. : Lines.Story(Now);
    Actor &Hero = Out.Hero;
    Mood &Light = Out.Light;
    Grasp(T, Hero);

    // The things that are not in the hands of the hero. The two stay where they
    // are until the shot in which they are used.
    const bool Held = !Away && T >= Laid + .35 && T < Lift;
    Hammer->SetWorldTransform((Held ? FTransform(Hero.Steel, Hero.Hilt) : Waiting()) * FTransform(District));
    Kept->SetVisibility(!Away && T >= Near);
    for (int I = 0; I < 3; ++I)
    {
        Made[I]->SetWorldTransform(Lying() * FTransform(District));
        Made[I]->SetVisibility(!Away && T >= Blows[I] && T < Lift);
    }

    double Power = 0., Yaw = 20.;
    if (!Gentle)
        for (const Bolt &B : Bolts)
            if (const double P = Away ? .7 * Glare(B, FMath::Fmod(Clock, 26.)) : Glare(B, T); P > Power)
                Power = P, Yaw = B.Yaw;
    double Blow = 0., Shone = 0.;
    for (double At : Blows)
        Blow = FMath::Max(Blow, Swell(T, At - .012, At + .012, At + .05, At + .5));
    const double Hit = Swell(T, Strike - .02, Strike + .02, Strike + .1, Strike + .9), Answer = Swell(T, Crowned - .02, Crowned + .02, Crowned + .12, Crowned + 1.1);
    if (!Away)
        Shone = FMath::Max3(Hit, Answer, .8 * Blow) * (Gentle ? .35 : 1.);

    const V Bolted = FRotator(0., Yaw, 0.).RotateVector(V(1., 0., .5)).GetSafeNormal();
    if (Power > .06)
    {
        const FRotator Down = (-V(Bolted.X, Bolted.Y, .75)).Rotation();
        Light.SunYaw = Down.Yaw, Light.SunPitch = Down.Pitch;
    }
    Light.Sun += 7. * Power;
    Light.Sky += 1.6 * Power + 1.1 * Shone;
    Light.Air *= float(1. + 1.6 * Power + .7 * Shone);
    Light.Rim += 2.5 * Power + 3. * Shone;
    Light.Bloom += .5 * Shone;
    Light.Mirror = 0.;

    // The forge wakes from the anvil outward and up both horns.
    const double Wakes = Away ? 0. : 6. * Ease(T, Touch + .15, Wake) + 9.5 * FMath::Square(Slide(Wake, Strike, T));
    MarkSkin->SetScalarParameterValue(TEXT("Reach"), Wakes);
    MarkSkin->SetScalarParameterValue(TEXT("Power"), (.75 + .25 * sin(Clock * 2.6)) * (1. + 1.4 * Shone));
    MarkSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);

    SkySkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock * 2.2);
    SkySkin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.05f, .92f, 1.5f));
    SkySkin->SetVectorParameterValue(TEXT("Origin"), FLinearColor(0.f, 0.f, float(-.05 * SkyRadius)));
    SkySkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(.8f, .35f, .25f));
    SkySkin->SetVectorParameterValue(TEXT("Light"), FLinearColor(.6f, .6f, 1.f));
    SkySkin->SetVectorParameterValue(TEXT("Bolt"), FLinearColor(Bolted.X, Bolted.Y, Bolted.Z, float(FMath::Max(Power, .7 * Shone))));

    // What shines on the hero: the spark under the palm, the light that stands on
    // the anvil, and what is left of it in the steel.
    const double Flicker = Gentle ? 1. : .8 + .2 * sin(Clock * 47.) * sin(Clock * 31.);
    const FTransform Sword = T >= Lift ? FTransform(Hero.Steel, Hero.Hilt) : Blade(T);
    double Glows = 0.;
    V Lamp = Sword.TransformPosition(Up * 70.);
    if (Away || T < Touch)
        ;
    else if (T < Strike)
        Glows = .16 * Ease(T, Touch, Touch + 1.2) + .22 * Ease(T, Wake, Strike), Lamp = V(8., -20., Mouth + 22.);
    else if (T < Lift)
        Glows = 1. - .22 * ((T >= Blows[0]) + (T >= Blows[1])) - .3 * Slide(Blows[2], Lift, T), Lamp = Sword.TransformPosition(Up * 62.) + V(-4., 0., 16.);
    else
        Glows = .35 + .5 * Slide(Lift + .8, Crowned, T) - .5 * Slide(Close - .4, Close + 1., T), Lamp = Sword.TransformPosition(V(0., 24., 70.));
    Edge->SetWorldLocation(District + Lamp);
    Edge->SetIntensity(15000. * (Glows * Flicker + 1.7 * Shone));
    const double Overhead = Away ? .04 : .04 + .12 * Ease(T, Wake, Strike) + .1 * Slide(Strike, Strike + .4, T) - .1 * Slide(Close, Close + 1.5, T);
    Crown->SetIntensity(150000. * (Overhead * Flicker + .7 * Shone + .1 * Power));
    for (int I = 0; I < 4; ++I)
        Coals[I]->SetIntensity(Away ? 0. : 9000. * Slide(Strike + .05 * I, Strike + .7 + .05 * I, T) * (.85 + .15 * sin(Clock * 9. + I * 2.)));
    if (!Away || Clock > 0.)
        Weather(Away ? -Clock : T, Out, Power);
}

void Forged::Weather(double T, const Shot &Out, double Power)
{
    const V Eye = Out.Camera.Eye, Look = Out.Camera.Target - Eye;
    const bool Away = T < 0.;
    const double Clock = FMath::Abs(T);
    Mesh Bolt_(false), Glows(false), Soft(false), Flames(false);
    double Bright = 0.;
    const auto Seed = [&](double Rate) { return Gentle ? 7 : int(Clock * Rate) * 13 + 5; };
    const auto Disk = [&](V P, double R, Finish Dye, double Flat_ = 1.) {
        const V Sight = (P - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        Glows.Glow(P, Wide * R, Tall * (R * Flat_), Dye);
    };
    struct Puff { V P; double R; FLinearColor Dye; double Body, Key; };
    TArray<Puff> Puffs;
    FRandomStream Pick(808);
    // Mist lies around the forge and slides over its floor.
    for (int I = 0; I < 64; ++I)
    {
        const double Late = Pick.FRand(), Key = Pick.FRand() * 9., A = Tau * Pick.FRand() + .03 * Clock * (.5 + Late), Far = FMath::Lerp(640., 2300., FMath::Sqrt(Pick.FRand()));
        Puffs.Add({V(cos(A) * Far, sin(A) * Far, -90. - .07 * Far + 40. * Late), 240. + 260. * Late, FLinearColor(.042f, .046f, .085f) * float(1. + 2.4 * Power + .3 * Late), .5, Key});
    }
    if (!Away)
    {
        const FTransform Sword = T >= Lift ? FTransform(Out.Hero.Steel, Out.Hero.Hilt) : Blade(T);
        const double Long = Armed.Weapon.BladeEnd();
        const auto On = [&](double Z) { return Sword.TransformPosition(Up * Z); };
        FRandomStream Skip(Seed(22.));
        // The spark goes from the palm into the iron.
        if (T > Touch && T < Strike)
        {
            const double Much = Ease(T, Touch, Touch + .5);
            for (int I = 0; I < 4; ++I)
            {
                const V From(Skip.FRandRange(-8.f, 14.f), -22. + Skip.FRandRange(-7.f, 7.f), Mouth + .6);
                Fork(Bolt_, From, V(Skip.FRandRange(-20.f, 20.f), From.Y + Skip.FRandRange(-20.f, 20.f) + 60. * Skip.FRand() * Ease(T, Touch + .4, Wake), Mouth + .8), Eye, .22, Skip.RandRange(1, 9000));
            }
            Disk(V(4., -22., Mouth + 3.), 34., Finish(0x6aa8ff, 1., 0., float(.5 * Much)));
            Bright = Much;
        }
        // It climbs the horns, and jumps from them into the crystal.
        if (T > Wake && T < Strike + .2)
            for (int S : {-1, 1})
            {
                const Tusk Horn{S};
                const double Top = FMath::Square(Slide(Wake, Strike - .15, T));
                for (int I = 0; I < 5; ++I)
                {
                    const double A = FMath::Max(0., Top - .05 - .11 * I * Skip.FRand()), B = FMath::Min(1., A + .07);
                    const V Off(-Tusk::Girth(A) * 1.05, Skip.FRandRange(-20.f, 20.f), 0.);
                    Fork(Bolt_, Horn.At(A) + Off, Horn.At(B) + Off, Eye, 1.3, Skip.RandRange(1, 9000));
                }
                Disk(Horn.At(Top) - V(50., 0., 0.), 190., Finish(0x7f9dff, 1., 0., .5f));
                if (Top > .93)
                    Fork(Bolt_, Horn.At(1.), Heart, Eye, 1.6, Skip.RandRange(1, 9000));
                Bright = 1.;
            }
        // The stroke that comes down and stays. The clouds let go of it when the fist
        // pulls, and the rest of it is as long as the blade.
        if (T >= Strike && T < Seize + .75)
        {
            const double Loose = Slide(Seize + .3, Seize + .72, T), Fresh = Swell(T, Strike - .01, Strike, Strike + .1, Strike + .5);
            const V Foot = On(-34.), Head = FMath::Lerp(On(Long), Heart - Up * 60., 1. - Loose);
            const V Bottom(Foot.X, Foot.Y, FMath::Lerp(Mouth, Foot.Z, Slide(Seize, Seize + .3, T)));
            // The last stretch is finer than the long way down from the crystal.
            const V Waist = Bottom + (Head - Bottom).GetSafeNormal() * FMath::Min((Head - Bottom).Size() * .6, 230.);
            for (int I = 0; I < 4; ++I)
            {
                const V Bend = Waist + V(Skip.FRandRange(-9.f, 9.f), Skip.FRandRange(-9.f, 9.f), Skip.FRandRange(-30.f, 30.f));
                if (I < 3)
                    Fork(Bolt_, Head + V(Skip.FRandRange(-14.f, 14.f), Skip.FRandRange(-14.f, 14.f), 0.) * (I > 0), Bend, Eye, (I ? 1. : 2.) * (1. + 1.6 * Fresh), Skip.RandRange(1, 9000));
                Fork(Bolt_, Bend, Bottom + V(Skip.FRandRange(-2.f, 2.f), Skip.FRandRange(-2.f, 2.f), 0.), Eye, (I ? .55 : 1.2) * (1. + 1.6 * Fresh), Skip.RandRange(1, 9000));
            }
            const V Mid = (Head + Bottom) * .5, Sight = (Mid - Eye).GetSafeNormal(), Over = ((Head - Bottom) ^ Sight).GetSafeNormal();
            Glows.Glow(Mid, (Head - Bottom) * .56, Over * (90. + 160. * Fresh), Finish(0x5f82ff, 1., 0., float(.34 + .6 * Fresh)));
            Disk(Bottom, 60. + 260. * Fresh, Finish(0xbcd2ff, 1., 0., float(.5 + .9 * Fresh)));
            for (int S : {-1, 1})
                Fork(Bolt_, Tusk{S}.At(1.), Heart, Eye, 1.8, Skip.RandRange(1, 9000));
            Bright = 1.;
        }
        // Raw thunder in the shape of a blade. What the hammer has met is steel, and
        // what it has not is still wild.
        if (T >= Seize && T < Lift)
        {
            const double Ends[] = {-34., 32., 88., Long}, Shape = Slide(Seize + .3, Laid, T);
            for (int K = 0; K < 3; ++K)
            {
                const double Hot = T < Blows[K] ? 1. : 0., Wild = (T < Blows[0] ? 7. : T < Blows[1] ? 5. : 3.4) * (1.5 - .5 * Shape);
                if (Hot <= 0.)
                    continue;
                // It covers the seam to what is already steel.
                const double From = Ends[K] - (K && T >= Blows[K - 1] ? 11. : 0.), Until = Ends[K + 1];
                for (int I = 0; I < 5; ++I)
                {
                    const double Side = (I - 2) * (K ? 3.2 : 1.6) * Shape;
                    const V Off(Side + Skip.FRandRange(-1.f, 1.f) * Wild * .4, Skip.FRandRange(-1.f, 1.f) * Wild * .3, 0.);
                    const V A = Sword.TransformPosition(V(Off.X, Off.Y, From)), B = Sword.TransformPosition(V(K == 2 ? .15 * Off.X : Off.X, Off.Y, Until));
                    Fork(Bolt_, A, B, Eye, I == 2 ? 1. : .5, Skip.RandRange(1, 9000));
                }
                // It licks at what is around it.
                for (int I = 0; I < 2; ++I)
                {
                    const V A = On(Skip.FRandRange(float(From), float(Until)));
                    Fork(Bolt_, A, A + V(Skip.FRandRange(-1.f, 1.f), Skip.FRandRange(-1.f, 1.f), Skip.FRandRange(-.6f, 1.f)) * (4. * Wild), Eye, .3, Skip.RandRange(1, 9000));
                }
                const V Mid = On((From + Until) * .5), Sight = (Mid - Eye).GetSafeNormal(), Axis = Sword.GetUnitAxis(EAxis::Z), Over = (Axis ^ Sight).GetSafeNormal();
                Glows.Glow(Mid, Axis * ((Until - From) * .72), Over * 12., Finish(0xe6f1ff, 1., 0., 1.5f));
                Glows.Glow(Mid, Axis * ((Until - From) * .95), Over * 46., Finish(0x5d86ff, 1., 0., .42f));
            }
            // It runs up the arm that holds it.
            const double Bites = Swell(T, Seize, Seize + .1, Laid, Laid + .6);
            if (Bites > .05)
            {
                const V Fist = On(0.), Elbow = FMath::Lerp(Fist, Out.Hero.Feet + V(4., -44., 176. + Taller), .55) - Up * 14.;
                for (int I = 0; I < 3; ++I)
                    Fork(Bolt_, Fist + V(Skip.FRandRange(-5.f, 5.f), Skip.FRandRange(-5.f, 5.f), 0.), Elbow + V(Skip.FRandRange(-9.f, 9.f), Skip.FRandRange(-9.f, 9.f), Skip.FRandRange(-9.f, 9.f)), Eye, .3 * Bites, Skip.RandRange(1, 9000));
            }
            Bright = 1.;
        }
        for (int K = 0; K < 3; ++K)
        {
            const double At = Blows[K], Age = T - At;
            if (Age < 0. || Age > 1.9)
                continue;
            const V From(0., Struck[K], Flat + 4.);
            // Sparks, blue at first and gold when they are old.
            FRandomStream Own_(900 + K);
            const int Total = 130 + 45 * K;
            for (int I = 0; I < Total; ++I)
            {
                const double A = Tau * Own_.FRand(), S = Own_.FRandRange(120.f, 620.f), Life = .25 + .85 * Own_.FRand() * Own_.FRand() + .12 * K, Rise_ = Own_.FRandRange(-.05f, .95f);
                if (Age > Life)
                    continue;
                const V Speed(cos(A) * S, sin(A) * S, Rise_ * S), Slows = Speed * exp(-1.6 * Age);
                V P = From + Speed * ((1. - exp(-1.6 * Age)) / 1.6) - Up * (490. * Age * Age);
                if (P.Z < 1.)
                    continue;
                const V Going = Slows - Up * (981. * Age), Thin = (Going ^ (P - Eye)).GetSafeNormal() * FMath::Min(.8, .0016 * (P - Eye).Size());
                Finish Spark = Terra::Blend(Finish(0xcfe4ff, 1.), Finish(0xffb45e, 1.), FMath::Min(1., 2.2 * Age / Life));
                Spark.Glow = float(6. * (1. - Age / Life));
                Bolt_.Ribbon(P - Going * .008, P + Going * .008, Thin, Thin, 0., 0., Spark);
            }
            const double Hot = exp(-Age * 9.);
            if (Hot > .03)
            {
                for (int I = 0; I < 7; ++I)
                {
                    const double A = Tau * (I + Skip.FRand()) / 7.;
                    Fork(Bolt_, From, From + V(cos(A) * 90., sin(A) * 130., 20. + 60. * Skip.FRand()) * (.6 + .5 * K), Eye, .7 * Hot, Skip.RandRange(1, 9000));
                }
                Disk(From, 34. + 14. * K, Finish(0xeaf3ff, 1., 0., float(1.5 * Hot)));
                Disk(From, 190. + 90. * K, Finish(0x6f98ff, 1., 0., float(.34 * Hot)));
                // The sky answers every blow, and the last one most of all.
                const V Near_ = From + V(8., 0., 190.);
                Fork(Bolt_, Heart - Up * 60., Near_, Eye, (1.2 + 1.4 * K) * Hot, Skip.RandRange(1, 9000));
                Fork(Bolt_, Near_, From, Eye, (.8 + .7 * K) * Hot, Skip.RandRange(1, 9000));
            }
            // Steam from the new steel.
            for (int I = 0; I < 12; ++I)
            {
                const double Late = Own_.FRand(), Key = Own_.FRand() * 9., Born = .1 + .9 * Late, U = (Age - Born) / 1.1;
                if (U > 0. && U < 1.)
                    Puffs.Add({V(-3. + 14. * (Late - .5), Struck[K] + 46. * (Own_.FRand() - .5), Flat + 5. + 62. * U), 6. + 24. * U, FLinearColor(.17f, .2f, .3f), .3 * sin(UE_DOUBLE_PI * U), Key});
            }
            Bright = 1.;
        }
        // Dust that the stroke drives off the anvil and over the floor.
        if (const double Age = T - Strike; Age > 0. && Age < 2.6)
            for (int I = 0; I < 40; ++I)
            {
                const double A = Tau * Pick.FRand(), Late = Pick.FRand(), Key = Pick.FRand() * 9., Go = 1. - exp(-2.4 * Age), U = Age / (1.4 + 1.2 * Late);
                if (U < 1.)
                    Puffs.Add({V(cos(A) * (60. + 420. * Go * (.4 + Late)), sin(A) * (80. + 420. * Go * (.4 + Late)), 12. + 60. * Late * Go), 40. + 100. * Go, FLinearColor(.12f, .14f, .24f), .4 * (1. - U) * FMath::Min(1., 8. * Age), Key});
            }
        // Held up, the storm runs into it once more. This time it obeys.
        if (T >= Lift + .7)
        {
            const double Charge = .25 * Ease(T, Lift + .7, Lift + 1.2) + .75 * Ease(T, Crowned - .6, Crowned) - .82 * Slide(Close - .5, Close + 1.4, T);
            const double Answer = Swell(T, Crowned - .01, Crowned, Crowned + .5, Close - .2);
            const V Tip = On(Long - 3.);
            for (int I = 0; I < 5; ++I)
            {
                const double A = Skip.FRandRange(24.f, 108.f);
                Fork(Bolt_, Sword.TransformPosition(V(Skip.FRandRange(-8.f, 8.f), Skip.FRandRange(-3.f, 3.f), A)), Sword.TransformPosition(V(Skip.FRandRange(-8.f, 8.f), Skip.FRandRange(-3.f, 3.f), A + Skip.FRandRange(16.f, 40.f))), Eye, .12 + .3 * Charge, Skip.RandRange(1, 9000));
            }
            const V Mid = On(94.), Sight = (Mid - Eye).GetSafeNormal(), Axis = Sword.GetUnitAxis(EAxis::Z), Over = (Axis ^ Sight).GetSafeNormal();
            Glows.Glow(Mid, Axis * 96., Over * 34., Finish(0x79a9ff, 1., 0., float(.7 * Charge)));
            if (Answer > .02)
            {
                const double Fresh = exp(-(T - Crowned) * 3.);
                for (int S : {-1, 1})
                    Fork(Bolt_, Tusk{S}.At(1.), Tip, Eye, (1. + 1.6 * Fresh) * Answer, Skip.RandRange(1, 9000)), Fork(Bolt_, Tusk{S}.At(1.), Heart, Eye, 1.6 * Answer, Skip.RandRange(1, 9000));
                Fork(Bolt_, Heart - Up * 60., Tip, Eye, (1.6 + 3. * Fresh) * Answer, Skip.RandRange(1, 9000));
                Disk(Tip, 46. + 40. * Fresh, Finish(0xdce8ff, 1., 0., float((.5 + .7 * Fresh) * Answer)));
                Disk(Tip, 260., Finish(0x5f86ff, 1., 0., float((.16 + .34 * Fresh) * Answer)));
            }
            Bright = 1.;
        }
        // The four bowls burn as soon as the forge is awake.
        for (int I = 0; I < 4; ++I)
            if (const double Lit = Slide(Strike + .05 * I, Strike + .8 + .05 * I, T); Lit > .02)
                for (int K = 0; K < 4; ++K)
                {
                    const V Root = Bowl(I) + V(9. * cos(K * 1.7), 13. * (K - 1.5), 88.), Wide = (Up ^ (Root - Eye)).GetSafeNormal() * (17. + 3. * K);
                    const double High = (34. + 8. * sin(K * 2.1 + I)) * Lit;
                    Flames.Puff(Root + Up * High, Wide, Up * High, FLinearColor(.13f, .34f, 1.1f), float(.85 * Lit), float(I * 3.1 + K * 1.3), Mesh::Fuel::Torch, true);
                }
    }
    Puffs.Sort([&](const Puff &A, const Puff &B) { return (A.P - Eye).SizeSquared() > (B.P - Eye).SizeSquared(); });
    for (const Puff &One : Puffs)
    {
        const V Sight = (One.P - Eye).GetSafeNormal(), Wide = (Up ^ Sight).GetSafeNormal(), Tall = Sight ^ Wide;
        const double Body = One.Body * FMath::SmoothStep(.5 * One.R, 1.6 * One.R, (One.P - Eye).Size()), C = cos(One.Key), S = sin(One.Key);
        if (Body > .01)
            Soft.Puff(One.P, (Wide * C + Tall * S) * One.R, (Tall * C - Wide * S) * One.R, One.Dye, float(Body), float(One.Key));
    }
    Soft.Apply(Cloud, CloudSkin);
    const V Right = (Up ^ Look).GetSafeNormal(), Toward = V(.5, .3, .8).GetSafeNormal();
    CloudSkin->SetVectorParameterValue(TEXT("Lit"), FLinearColor(1.1f, 1.2f, 1.7f));
    CloudSkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(float(Toward | Right), float(Toward | (Look.GetSafeNormal() ^ Right)), 0.f));
    CloudSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
    CloudSkin->SetScalarParameterValue(TEXT("Detail"), 1.f);
    CloudSkin->SetScalarParameterValue(TEXT("Soft"), 60.f);
    Bolt_.Apply(Stroke, Stroke->GetMaterial(0));
    StrokeSkin->SetScalarParameterValue(TEXT("Power"), Bright);
    StrokeSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
    Glows.Apply(Halo, Halo->GetMaterial(0));
    Flames.Apply(Fire, Fire->GetMaterial(0));
    FireSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
}

} // namespace

static const Billing StormbreakerBilling(TEXT("Stormbreaker"), TEXT("Stormbreaker"), TEXT("The anvil in the Storm Forge begins to hum."),
                                         []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Forged, ESPMode::ThreadSafe>(); });
} // namespace Cinema
