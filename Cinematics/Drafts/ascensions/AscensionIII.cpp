#include "Cinema.h"
#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Score.h"

// The five low stones in the first Ascension are the points of a crown.
// A press from the legs, a failed footing, then a press with the whole back.
namespace Cinema::StoneCourt
{
using namespace Ascent;

constexpr double BreakFree = 14.71, Stand = 17.28, Shoulder = 21.8;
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

struct AscensionIII final : Film
{
    Meadow::Outfit Gear;
    NightLake Night;
    Flight Wings;
    Mesh King{false}, Below{false}, Huts{false};
    UProceduralMeshComponent *Ruler = nullptr, *Reflection = nullptr, *Foam = nullptr, *Lamps = nullptr;
    UPointLightComponent *Lantern[2] = {};

    void Cast(const Role &Part) override
    {
        Gear = Part.Now;
        Gear.Ascension = 3;
    }
    double Length() const override { return 26.; }
    const TCHAR *Title() const override { return TEXT("ASCENSION III"); }
    double TitleAt() const override { return 22.6; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Words[] = {{3.8, 6.4, TEXT("Something old was waiting.")}};
        return Words;
    }

    void Soundtrack()
    {
        Score S(Length());
        S.Wind(0., 26., 89., 430., [](double T) {
            return .024 + .091 * Swell(T, 17.32, 19.1, 21.07, 23.6) + .017 * sin(T * 1.7);
        });
        S.Strings(35, {.07, 6.52, .133, 0., 1.6, .84}, .27);
        S.Horn(47, {3.57, 6.39, .063, -.24, .93, .87});
        for (int I = 0; I < 5; ++I) S.Step(.25 + I * .53, .054, .22 * cos(Pi * I), false, I + 36);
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
        for (int I : {0, 1})
            Lantern[I] = Stage.Lamp(House(I * 2) + V(0., 116., 91.), 387., FLinearColor(1.f, .42f, .14f), false);
    }

    void Strain(double T, const Heave &Load, Actor &H) const
    {
        const auto &Body = Meadow::Build(Gear.Body);
        const double Touch = Swell(T, 2.02, 2.95, 3.47, 4.28), Wipe = Swell(T, 3.52, 3.94, 4.18, 4.71);
        const double Approach = Ease(T, 0., 2.91), Set = Ease(T, 4.78, 6.71);
        const double Back = Swell(T, 11.42, 12.61, 15.76, 16.85);
        const double Inhale = Swell(T, 12.1, 12.96, 13.11, 13.55);
        const double Jolt = Swell(T, BreakFree, 14.96, 15.13, 15.57);
        const double Chase = Ease(T, 16.01, 17.18);
        const double Wave = Swell(T, 17.28, 18.18, 18.21, 19.64);
        const double Flutter = sin(T * 6.4) * Swell(T, 17.61, 18.42, 20.84, 21.94);
        const double Land = Swell(T, 21.54, 21.92, 22.32, 23.46);
        const double Pant = (.5 + .46 * cos(T * 5.7)) * Ease(T, 21.93, 22.87);
        const double Turn = Ease(T, 23.44, 24.78);
        const double Fly = Load.FlightTime;
        const double Air = Swell(T, 17.82, 18.51, 21.43, Shoulder);
        const double StandUp = Ease(T, BreakFree, 15.02);
        const V Foot(713. + 42. * (1. - Approach) - 42. * Back + 22. * Chase, -142. + 307. * Approach - 162. * Set, -Load.Sink);
        const V Pad = Load.Stone.TransformPosition(Landing);
        // Stay clear of the nose and the widening cloak. Circle to the
        // lit shoulder in the last wingbeat, then ride the statue's rock.
        const V Arc = V(1349., -812., 163.) * sin(Pi * Fly) + Up * (136. * Wave + 27. * Flutter);
        H.Gear = &Gear;
        H.Stow = 1.;
        H.Feet = FMath::Lerp(Foot, Pad, Fly) + Arc;
        H.Airborne = FMath::Max(0., H.Feet.Z) * Air;
        H.Heading = 97. + 24. * Touch - 66. * Back + 74. * Chase - 103. * Fly - 68. * Turn;
        H.Steps = Approach * 307. / Actor::StepLength;
        H.Walk = Swell(T, 0., .32, 2.22, 2.84);
        H.Lead = {40. * Wipe + 23. * Load.Brace - 25. * Air + 19. * Land,
                  14. * Wipe + 38. * Swell(T, 11.15, 11.55, 11.64, 12.11) + 16. * Air, 15. * Wipe + 44. * Air};
        H.Rear = {-31. * Load.Brace - 64. * Air - 18. * Land,
                  28. * Swell(T, 11.74, 12.07, 12.18, 12.53) + 32. * Air + 9. * Land, 61. * Air + 24. * Land};
        H.Breath = .57 * sin(3.3 * T) + Inhale - .9 * Load.First + .64 * Pant;
        H.Shrug = 6. * Load.Brace + 4.1 * Inhale + 7. * Load.Upstroke + 4. * Pant;
        H.Sway = V(5. * Wipe + 17. * Back + 14. * Jolt + 12. * Land,
                   -9. * Load.Brace + 18. * Back - 7. * Load.Upstroke,
                   Load.Brace * (Load.Rim + Load.Sink - Body.SwordArm.Z + 3. - 38. * StandUp - 119. * Load.Lift)
                   - 22. * Jolt - 39. * Land - 5. * Pant);
        H.Lean = 7. * Touch + 26. * Wipe + 21. * Load.Brace + 26. * Back + 21. * Jolt - 14. * Load.First +
                 14. * Air + 28. * Land + 9. * Pant + 2.4 * Load.Shiver;
        H.Bank = -13. * Load.Brace + 9. * Back + 11. * Wipe - 17. * Land + 7. * Flutter;
        H.Twist = -31. * Touch - 19. * Load.Brace + 26. * Back + 13. * Jolt + 24. * Land;
        H.Nod = 31. * Wipe + 18. * Load.Brace + 16. * Jolt - 35. * Chase +
                37. * Ease(T, 21.21, 22.14) - 11. * Turn + 9. * Pant;
        H.Look = 27. * Touch - 16. * Wipe - 32. * Back + 23. * Land;
        H.Lids = Swell(T, 8.45, 8.75, 9.4, 9.81) + Swell(T, 13.67, 14.41, 14.69, 14.94) + .84 * Land;

        const double Press = Swell(T, 6.19, 7.13, 16.61, 17.08);
        const double Hold = Swell(T, 21.34, 21.92, 23.08, 23.96);
        const double StoneZ = FMath::Min(Load.Rim, H.Feet.Z + Body.SwordArm.Z + 64.);
        const V Cross = V(661., 47., StoneZ - 4.);
        H.Hilt = FMath::Lerp(V(563., 223., 123.), Cross, Set);
        H.Palm = FMath::Lerp(Cross + V(4., -71., 0.), Load.Stone.TransformPosition(V(193., -527., 4311.)), Hold);
        H.Give = Touch + Press;
        H.Reach = Press + Hold;
        H.Right.Open = H.Give;
        H.Left.Open = H.Reach;
        H.Right.Spread = H.Left.Spread = .68 * Press;
        H.Steel = FRotator(-76., H.Heading - 67., -7.).Quaternion();
        H.Wrist = FRotator(67., 12. + 46. * Hold, -4. + 87. * Hold);
    }

    static void Frame(double T, const Heave &Load, Shot &Out)
    {
        const V P = Out.Hero.Feet;
        auto &Cam = Out.Camera;
        if (T < 3.4)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.34, 3.84);
            Cam = {V(2410. - 1440. * U, 2740. - 2040. * U, 680. - 578. * U),
                   FMath::Lerp(V(113., 0., 319.), P + V(-84., 23., 144.), U), 51. + 5. * U, 0., 11.};
        }
        else if (T < 6.2)
        {
            Out.Cut = 2;
            const double U = Ease(T, 3.22, 6.84);
            Cam = {V(313. - 226. * U, 0., 3530. - 517. * U), V(84., 0., 0.), 54., 0., 13.};
        }
        else if (T < 10.6)
        {
            Out.Cut = 3;
            const double U = Ease(T, 6.1, 10.6);
            Cam = {V(963. - 143. * U, 602. - 178. * U, 62. - 43. * U), V(684., 24., 88. - 53. * U), 53., 0., 7.};
        }
        else if (T < Stand)
        {
            Out.Cut = 4;
            const double U = Ease(T, 13.24, 17.66);
            Cam = {V(927. + 521. * U, 302. + U * 778., 39. + 178. * U),
                   V(692. - 240. * U, 31., 98. - Load.Sink * .58 + 86. * U), 43. + 14. * U, 0., 8.};
        }
        else if (T < Shoulder)
        {
            Out.Cut = 5;
            const double U = Ease(T, 17.11, 21.71);
            Cam = {V(3390. + 3060. * U, -1711. - 2016. * U, 46. + 339. * U),
                   V(418. - 313. * U, -279., 279. + 2421. * U), 53. + 21. * U, 0., 16.};
        }
        else
        {
            Out.Cut = 6;
            const double U = Ease(T, Shoulder, 26.39);
            Cam = {P + V(624. + 863. * U, -231. + 1193. * U, 207. + 846. * U),
                   P + V(-48., -97. - 536. * U, 134. - 561. * U), 48. + 18. * U, 0., 11.};
        }
    }

    void Flood(double T, const Heave &Load, const Lens &Cam)
    {
        const V Look = (Cam.Target - Cam.Eye).GetSafeNormal(), Right = (Up ^ Look).GetSafeNormal(), High = Look ^ Right;
        const Finish FoamLine(0xb4e2ff, .31, .3, .93), Lamp(0xffb253, 1., 0., 2.84);
        Mesh Water(false), Air(false);
        for (int I = 0; I < 15; ++I)
        {
            if (I >= 3 && T < 22.08 + .27 * (I - 3)) continue;
            const V Window = House(I) + V(0., 96., 73.);
            Water.Block(Window, V(21., 4., 23.), Lamp);
            Air.Glow(Window + Across * 5., 119. * Right, 123. * High, Finish(0xff933f, 1., 0., .78));
        }
        const V Surface(0., 0., 3.);
        for (int I = 0; I < 5; ++I)
            Ripple(Water, Surface + V(753., -139. + I * 62., 0.), T - (.25 + I * .53), 103., 1.6, 1.31, FoamLine);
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
                const V Side = Up ^ Way;
                auto At = [&](double Age) {
                    const Heave Past(T - Age, 179.);
                    return Past.Stone.TransformPosition(Source) +
                           Way * (Age * 277. + 34. * sin(I + 4. * Age)) - Up * (490. * Age * Age);
                };
                V Tail = At(0.);
                for (int J = 1; J < 29; ++J)
                {
                    const double Age = J * .107;
                    const V Drop = At(Age);
                    if (Drop.Z < 0.) break;
                    const double Feed = Ease(Stop + Age - T, 0., .72);
                    if (Feed > .01)
                    {
                        const double Width = (21. + 9. * sin(19. * Age + I - 12. * T)) * Feed;
                        Water.Ribbon(Tail, Drop, Side * Width, Side * (Width * .91), 0., 0., FoamLine);
                    }
                    Tail = Drop;
                }
            }
            const double Age = T - Stand;
            const double Front = 706. + FMath::Max(0., Age) * 765.;
            if (Age > 0. && Front < 5900.)
            {
                Water.Patch(157, 14, [&](int I, int J) -> Mesh::PatchSample {
                    const double A = Tau * I / 156., U = J / 13.;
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
            const double Size = I < 112 ? 3.6 : 7.1;
            Water.Oval(P, V(Size, Size, 1.69 * Size), I >= 112 && I < 145 ? Finish(0x433e3b) : FoamLine, 5);
        }
        Water.Apply(Foam, Foam->GetMaterial(0));
        Air.Apply(Lamps, Lamps->GetMaterial(0));
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = FMath::Max(0., Now);
        const auto &Body = Meadow::Build(Gear.Body);
        const Heave Load(T, Body.SwordArm.Z);
        Actor &H = Out.Hero;
        Strain(T, Load, H);
        Frame(T, Load, Out);
        Moonlight(Out.Light);
        Out.Dark = Now < 0. ? 0. : 1. - Ease(T, 0., .8);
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
                        Up * (Body.Cape.Z - 41. + H.Sway.Z);
        Wings.Fly(Joint, H.Heading, 79. - Open * 62., 6. - 37. * Beat + 8. * Load.Upstroke,
                  .48 * H.Bank, 4. * Beat);
        Flood(T, Load, Out.Camera);
        if (Now < 0.) H.Feet = V(-9990., 0., -889.);
    }
};

static const Billing AscensionIIIBilling(TEXT("AscensionIII"), TEXT("The stone giant"), TEXT("Something old was waiting."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionIII, ESPMode::ThreadSafe>(); });
} // namespace Cinema::StoneCourt
