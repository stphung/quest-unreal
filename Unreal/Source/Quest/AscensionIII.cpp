#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Score.h"

// The five low stones in the first Ascension are the points of a crown.
// A press from the legs, a failed footing, then a press with the whole back.
namespace Cinema::StoneCourt
{
using namespace Ascent;

constexpr double BreakFree = 14.71, Stand = 17.28, Shoulder = 21.8, Rest = 26.;
const V Landing(214., -646., 4151.);

struct Heave
{
    double First, Sink, Brace, Upstroke, Shiver, Lift, Jump, FlightTime, Rock;
    double Rim;
    FTransform Stone;

    Heave(double T, double ShoulderHeight)
    {
        First = Swell(T, 7.65, 8.48, 8.61, 10.02);
        Sink = 43. * Swell(T, 8.52, 9.19, 11.81, 12.36) + 51. * Swell(T, 9.11, 10.12, 11.39, 11.98);
        Brace = Swell(T, 6.11, 7.53, 16.13, 16.98);
        Upstroke = Swell(T, 10.86, 11.29, 11.39, 12.26);
        Shiver = Swell(T, 13.24, 13.81, 14.6, BreakFree) * (sin(T * 46.) + .36 * sin(T * 64.));
        Jump = Ease(T, BreakFree, 14.89);
        Lift = Ease(T, 16.06, 17.43);
        FlightTime = Ease(T, 18.06, Shoulder);
        const double Water = Ease(T, 17.18, 21.22);
        Rock = 2.7 * sin(Tau * Ease(T, 20.14, 22.93));
        // The edge slips under the shoulder. Water and feet give way
        // together. After the crack the rim stops for a full second.
        const double Hold = ShoulderHeight - 46. - 12. * Ease(T, 7.02, 7.69) +
                            17. * First - Sink + 2. * Shiver + Jump * 49. + 123. * Lift;
        Rim = FMath::Lerp(-145., Hold, Ease(T, 5.24, 6.64));
        const double Base = FMath::Lerp(Rim - 5520., 0., Water);
        Stone = FTransform(FRotator(Rock, 0., -.44 * Rock), V(0., 0., Base));
    }
};

struct AscensionIII final : Climb
{
    NightLake Night;
    Flight Wings;
    TArray<double> Steps;
    Mesh King{false}, Below{false}, Huts{false};
    UProceduralMeshComponent *Ruler = nullptr, *Reflection = nullptr, *Foam = nullptr, *Lamps = nullptr, *Spray = nullptr;
    UPointLightComponent *Lantern[2] = {};

    AscensionIII() : Climb(3, {{TEXT("Crown"), 3.4}, {TEXT("Set"), 6.2}, {TEXT("First"), 8.48}, {TEXT("Again"), 10.6}, {TEXT("BreakFree"), BreakFree}, {TEXT("Stand"), Stand},
                               {TEXT("Shoulder"), Shoulder}, {TEXT("Rest"), Rest}},
                           {{3.8, 6.4, TEXT("Something old was waiting.")}}, Rest, 22.6)
    {
    }

    void Soundtrack()
    {
        Score S(Lines.Now(Rest));
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        S.Wind(0., 26., 89., 430., [](double T) {
            return .024 + .091 * Swell(T, 17.32, 19.1, 21.07, 23.6) + .017 * sin(T * 1.7);
        });
        S.Strings(35, {.07, 6.52, .133, 0., 1.6, .84}, .27);
        S.Horn(47, {3.57, 6.39, .063, -.24, .93, .87});
        for (int I = 0; I < Steps.Num(); ++I) S.Step(Steps[I], .054, .22 * cos(Pi * I), false, I + 36);
        for (double T : {3.88, 8.47, 9.22, 11.32, 11.84, 12.29, 17.94})
        {
            S.Step(T, .096, .18, false, int(51. * T));
            S.Wind(T, T + .68, 680., 5900., [T](double At) { return .151 * Swell(At, T, T + .07, T + .13, T + .68); });
        }
        for (double T : {7.48, 9.39, 12.29, 13.58, 22.5, 23.7})
            S.Wind(T, T + .78, 253., 1841., [T](double At) {
                return .083 * Swell(At, T, T + .2, T + .28, T + .78);
            }, .12);
        S.Wind(7.74, 10.42, 31., 143., [](double T) {
            return (.18 + .09 * sin(71. * T)) * Swell(T, 7.74, 8.06, 9.34, 10.42);
        });
        S.Drum(11.24, .51, 51.);
        S.Drum(BreakFree, .77, 39.);
        S.Crackle(BreakFree, 15.08, .47, 19);
        S.Drum(15.37, .19, 45.);
        S.Wind(16.12, 23.34, 37., 250., [](double T) { return .22 * Swell(T, 16.12, 17.6, 20.11, 23.34); });
        S.Wind(17.19, 24.95, 360., 5160., [](double T) { return .14 * Swell(T, 17.19, 18.64, 20.81, 24.95); });
        for (int I = 0; I < 5; ++I)
        {
            constexpr int Chord[] = {35, 42, 47, 54, 62};
            S.Strings(Chord[I], {16.01 + I * .41, 22.53, .119, .43 * cos(I), 1., 1.42});
        }
        S.Horn(54, {17.17, 18.24, .151, -.19, .28, .54});
        S.Horn(50, {18.22, 18.94, .15, -.19, .18, .54});
        S.Horn(49, {18.89, 20.58, .173, -.19, .21, .93});
        S.Bell(35, 20.69, .32, -.1, 5.3);
        S.Step(Shoulder, .148, .17, true, 58);
        S.Step(22.05, .093, -.21, true, 71);
        S.Finish(Sound);
    }

    static V House(int I)
    {
        const double A = 4.36 - .095 * I + .041 * sin(6. * I);
        return Round(A) * (3810. + 167. * sin(8. * I));
    }

    void Village()
    {
        const Finish Wood(0x573b38, .91, .02, .17), Roof(0x28354e, .82, .14, .24);
        for (int I = 0; I < 15; ++I)
        {
            const V P = House(I);
            Huts.Block(P, V(106., 91., 113.), Wood);
            Huts.Block(P + V(-51., 0., 159.), V(14., 15., 65.), Wood);
            for (int S : {-1, 1})
                Huts.Block(P + V(58. * S, 0., 143.), V(78., 114., 10.), Roof, FRotator(-35. * S, 0., 0.));
            Huts.Tri(P + V(-114., 90., 112.), P + V(114., 90., 112.), P + V(0., 90., 187.), Wood, Across);
        }
    }

    void Draft() override
    {
        Steps = Footfalls();
        ParallelFor(13, [&](int I) {
            if (I == 0) Soundtrack();
            else if (I == 1) Night.Horizon(true, false);
            else if (I == 2) Night.Water(false);
            else if (I == 3) Giant(King, false);
            else if (I == 4)
            {
                Visage(Below, true);
                Village();
            }
            else Wings.Make(I - 5, 3);
        }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        Night.PlaceLake(Stage);
        Wings.Raise(Stage);
        Ruler = Stage.Put(King, Paint::Solid, true, Here);
        Reflection = Stage.Put(Below, Paint::Solid, false, Here);
        Stage.Put(Huts, Paint::Solid, true, Here);
        Mesh Empty(false);
        Foam = Stage.Put(Empty, Paint::Solid, false, Here);
        Lamps = Stage.Put(Empty, Paint::Glow, false, Here);
        Spray = Stage.Put(Empty, Paint::Smoke, false, Here);
        for (int I : {0, 1})
            Lantern[I] = Stage.Lamp(House(I * 2) + V(0., 116., 91.), 387., FLinearColor(1.f, .42f, .14f), false);
    }

    // Both palms go under the rim and stay there until it leaves them. On the shoulder
    // the left one holds on to the stone cheek.
    void Hands(double T, const Heave &Load, Actor &H) const
    {
        const double Touch = Swell(T, 2.02, 2.95, 3.47, 4.28), Set = Ease(T, 4.78, 6.71);
        const double Press = Swell(T, 6.19, 7.13, 16.61, 17.08);
        const double Hold = Swell(T, 21.34, 21.92, 23.08, 23.96);
        const double StoneZ = FMath::Min(Load.Rim, H.Feet.Z + Build->SwordArm.Z + 64.);
        const V Cross = V(661., 47., StoneZ - 4.);
        H.Hilt = FMath::Lerp(V(563., 223., 123.), Cross, Set);
        // On the way to the cheek and back the hand starts at the hip. The crown is far below by then.
        const V Hip = H.Feet + (H.Facing() * FRotator(0., 90., 0.).Quaternion()).RotateVector(V(21., -31., Build->SwordArm.Z - 51.));
        H.Palm = FMath::Lerp(T > 19. ? Hip : Cross + V(4., -71., 0.), Load.Stone.TransformPosition(V(193., -527., 4311.)), Hold);
        H.Give = Touch + Press;
        H.Reach = Press + Hold;
        H.Right.Open = H.Give;
        H.Left.Open = H.Reach;
        H.Right.Spread = H.Left.Spread = .68 * Press;
        H.Steel = FRotator(-76., H.Heading - 67., -7.).Quaternion();
        H.Wrist = FRotator(67., 12. + 46. * Hold, -4. + 87. * Hold);
    }

    void Flood(double T, const Heave &Load, const Lens &Cam)
    {
        const V Look = (Cam.Target - Cam.Eye).GetSafeNormal(), Right = (Up ^ Look).GetSafeNormal(), High = Look ^ Right;
        const Finish FoamLine(0xb4e2ff, .31, .3, .93), Stream(0x6fa3cc, .25, .3, .42), Lamp(0xffb253, 1., 0., 2.84);
        Mesh Water(false), Air(false), Mist(false);
        for (int I = 0; I < 15; ++I)
        {
            if (I >= 3 && T < 22.08 + .27 * (I - 3)) continue;
            const V Window = House(I) + V(0., 96., 73.);
            Water.Block(Window, V(21., 4., 23.), Lamp);
            Air.Glow(Window + Across * 5., 119. * Right, 123. * High, Finish(0xff933f, 1., 0., .78));
        }
        const V Surface(0., 0., 3.);
        for (const double Step : Steps)
            Ripple(Water, Surface + At(Step).Feet, T - Step, 103., 1.6, 1.31, FoamLine);
        Ripple(Water, Surface + V(556., 229., 0.), T - 2.81, 406., 3., 2.82, FoamLine);
        Ripple(Water, Surface + V(694., 217., 0.), T - 3.87, 731., 6., 2.22, FoamLine);
        for (double At : {8.56, 9.17, 11.32, 11.89, 12.29, BreakFree})
            Ripple(Water, Surface + V(704., 0., 0.), T - At, 219., 2.8, 2.33, FoamLine);
        // Twelve ribbons from the eyes, mantle and five wet points. Each
        // lower end follows where the source was when its water left it.
        if (T > 16.87)
        {
            for (int I = 0; I < 12; ++I)
            {
                const double A = Pi + I * Tau / 5.;
                const V Way = I < 5 ? Round(A) : Round((I - 8.) * .61);
                const V Source = I < 5 ? Way * 722. + Up * 5591. :
                                 I < 7 ? V(534., I == 5 ? -195. : 195., 5041.) :
                                 V(Way.X * 814., Way.Y * 1410., 3771.);
                const double Stop = 21.89 + 1.29 * sin(I * 7.41);
                // Water falls in many threads. They tear further apart the longer they fall.
                for (int K = 0; K < 8; ++K)
                {
                    const double Seed = FMath::Frac(I * .618 + K * .377), Turn = 2.4 * K + I;
                    const V Off(9. * FMath::Sqrt(double(K)) * cos(Turn), 9. * FMath::Sqrt(double(K)) * sin(Turn), 0.);
                    const auto Falls = [&](double Age) {
                        const Heave Past(T - Age, 179.);
                        return Past.Stone.TransformPosition(Source) + Off * (1. + .8 * Age) +
                               Way * (Age * (249. + 55. * Seed) + 9. * sin(I + 4. * Age)) - Up * (490. * Age * Age);
                    };
                    const auto Wide = [&](double Age) {
                        // What a thread carries it keeps on the way down, so the gaps fall too.
                        const double Left = T - Age, Beat = .5 + .5 * sin(Left * (17. + 9. * Seed) + 11. * K) * cos(Left * 7.3 + I);
                        return (1.4 + 2.6 * Seed) * (1. + .45 * Age) * Ease(Beat, .5 * Ease(Age, .2, 2.) - .1, .5 * Ease(Age, .2, 2.) + .2) * Ease(Stop - Left, 0., .72);
                    };
                    V Tail = Falls(0.);
                    double Was = Wide(0.);
                    for (int J = 1; J < 58; ++J)
                    {
                        const double Age = J * .0535;
                        const V Drop = Falls(Age);
                        const double Width = Wide(Age) * Ease((Drop - Cam.Eye).Size(), 600., 1200.); // Not right before the lens.
                        if (Drop.Z < 0.)
                        {
                            if (K < 4 && Width > .1)
                                Mist.Puff(V(Drop.X, Drop.Y, 22.), Right * (70. + 30. * Seed), High * (48. + 20. * Seed), FLinearColor(.6f, .74f, .95f), .16f, float(FMath::Frac(Seed + T * .9)));
                            break;
                        }
                        if (Width + Was > .06)
                        {
                            const V Side = ((Drop - Tail) ^ (Drop - Cam.Eye)).GetSafeNormal();
                            Water.Ribbon(Tail, Drop, Side * Was, Side * Width, 0., 0., K % 3 ? Stream : FoamLine);
                        }
                        Tail = Drop;
                        Was = Width;
                    }
                }
            }
            const double Age = T - Stand;
            const double Front = 706. + FMath::Max(0., Age) * 765.;
            if (Age > 0. && Front < 5900.)
            {
                Water.Patch(157, 14, [&](int I, int J) -> Mesh::PatchSample {
                    const double A = -Tau * I / 156., U = J / 13.;
                    const double Z = sin(Pi * U) * (161. + 22. * cos(37. * A)) * Ease(Age, 0., .64) * Ease(5900. - Front, 0., 2011.);
                    const V D = Round(A);
                    const Finish Deep(0x21486a, .41, .46, .31);
                    return {Surface + D * (Front + (U - .5) * 681.) + Up * Z,
                            (Up - D * cos(Pi * U)).GetSafeNormal(), J == 7 ? FoamLine : Deep};
                });
                Ripple(Water, Surface, Age, 1040., 11., 6.28, FoamLine);
            }
        }
        FRandomStream R(187);
        for (int I = 0; I < 168; ++I)
        {
            const double A = R.FRandRange(0., Tau);
            const double Delay = R.FRandRange(0., .39);
            const V Ray = Round(A);
            const double Speed = R.FRandRange(108., 509.);
            const double At = I < 37 ? 8.57 : I < 112 ? 11.26 : I < 145 ? BreakFree : 17.54;
            const double Age = T - At - Delay;
            if (Age <= 0. || Age > 1.1) continue;
            const V Start = I >= 145 ? Ray * 702. : V(707., 0., 0.) + Ray * (At == 11.26 ? 279. : 45.);
            const V P = Start + ((Up + Ray * .57) * Speed - Up * (490. * Age)) * Age;
            if (P.Z < 0.) continue;
            const double Size = (I < 112 ? 2.4 : 5.) * (.5 + .7 * FMath::Frac(I * .618));
            Water.Oval(P, V(Size, Size, 1.69 * Size), I >= 112 && I < 145 ? Finish(0x433e3b) : FoamLine, 9, true);
        }
        Water.Apply(Foam, Foam->GetMaterial(0));
        Air.Apply(Lamps, Lamps->GetMaterial(0));
        Mist.Apply(Spray, Spray->GetMaterial(0));
    }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? 0. : Lines.Story(Now);
        const Heave Load(T, Build->SwordArm.Z);
        Actor &H = Out.Hero;
        H.Gear = &Worn;
        Hands(T, Load, H);
        auto Place = Load.Stone;
        Place.AddToTranslation(District);
        Ruler->SetWorldTransform(Place);
        // At the boot's sweep the nose first breaks through the sheen,
        // followed by the brow and jaw. Once the rim rises it covers them.
        const double Clear = Swell(T, 3.87, 4.76, 5.62, 6.22);
        Reflection->SetVisibility(Clear > 0.);
        Reflection->SetWorldTransform(FTransform(FRotator(90., 0., 0.),
            District + V(4900. * .78, 0., -34. + 27. * Clear), V(.044, .78, .78)));
        for (auto *Light : Lantern) Light->SetIntensity(3710.);
        const double Beat = Swell(T, 10.82, 11.28, 11.36, 11.98) + Swell(T, 13.47, 14.83, 14.98, 15.92) +
                            sin(7.4 * T) * Swell(T, 17.77, 18.32, 21.2, 21.89);
        const double Open = Swell(T, 10.12, 11.19, 21.92, 23.21);
        const V Ahead = Round(H.Heading * Pi / 180.);
        const V Joint = H.Feet + Ahead * (H.Sway.X - 41. + .61 * H.Lean) - (Up ^ Ahead) * H.Sway.Y +
                        Up * (Build->Cape.Z - 41. + H.Sway.Z);
        Wings.Fly(Joint, H.Heading, 79. - Open * 62., 6. - 37. * Beat + 8. * Load.Upstroke,
                  .48 * H.Bank, 4. * Beat);
        Flood(T, Load, Out.Camera);
    }
};

static const Billing AscensionIIIBilling(TEXT("AscensionIII"), TEXT("The stone giant"), TEXT("Something old was waiting."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionIII, ESPMode::ThreadSafe>(); });
} // namespace Cinema::StoneCourt
