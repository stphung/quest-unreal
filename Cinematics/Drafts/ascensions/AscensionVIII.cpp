#include "Cinema.h"
#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Scenery.h"
#include "QuestTerrainArt.h"
#include "Score.h"

// The moon is a single 89 m shell throughout the throw and the fall.
// The lake lifts to meet it. At contact only one wave crosses the lake.
namespace Cinema::Moonfall
{
using namespace Ascent;
using Meadow::Terra::Blend;

constexpr double Radius = 4460., CastAt = 5.87, Catch = 9.06, Contact = 19.74, Under = 22.4;
constexpr double Hauls[] = {13.44, 14.71, 15.99, 17.31, 18.58};
const V King(0., 3110., 0.), Deck = King + Up * 5654., Deep(0., -2690., 0.);

struct MoonPath
{
    double Pull = 0., Paid = 0., Hill, Flood, Hook, Slip;
    V Orb;

    explicit MoonPath(double T)
    {
        for (double At : Hauls)
        {
            Pull += Swell(T, At - .42, At + .06, At + .22, At + .71);
            Paid += Ease(T, At - .21, At + .54) / UE_ARRAY_COUNT(Hauls);
        }
        const double Touch = Ease(T, 19.1, Contact);
        const double Down = Ease(T, Contact, Under);
        const double Near = 1. - FMath::Square(1. - Paid);
        Orb = FMath::Lerp(V(2306., -25500., 14300.), Deep + Up * (Radius + 1950.), Near);
        Orb.Z -= 352. * Touch + 10621. * Down;
        Hill = 1598. * Paid * (1. - Ease(T, 20.09, 22.05));
        Flood = Ease(T, 20.91, 21.96);
        Slip = Ease(T, 9.48, 11.68);
        Hook = Swell(T, 11.37, 11.73, 21.41, 22.86);
    }
    double Water(V P) const
    {
        return Hill * (1. - Ease((P - Deep).Size2D(), 0., 3570.));
    }
};

struct AscensionVIII final : Film
{
    Meadow::Outfit Gear;
    NightLake Night;
    Flight Wings;
    Mesh Rock{false}, Face{false}, Edge{false}, Sky{false}, Glints{false};
    UProceduralMeshComponent *Disk = nullptr, *Aura = nullptr, *Silk = nullptr, *Spray = nullptr;
    UPointLightComponent *Well[4] = {}, *Guide = nullptr;

    void Cast(const Role &Part) override
    {
        Gear = Part.Now;
        Gear.Ascension = 8;
    }
    double Length() const override { return 26.; }
    const TCHAR *Title() const override { return TEXT("ASCENSION VIII"); }
    double TitleAt() const override { return 23.; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Words[] = {{14., 17.4, TEXT("Nothing is out of reach.")}};
        return Words;
    }

    void Soundtrack()
    {
        Score S(Length());
        S.Wind(0., 6.94, 149., 771., [](double T) { return .059 + .026 * cos(2.17 * T); });
        S.Horn(35, {.14, 4.39, .153, -.21, .72, 1.04});
        for (int I = 0; I < 3; ++I)
        {
            const double At = 3.35 + .83 * I;
            S.Wind(At, At + .84, 341., 4160., [=](double T) { return (.091 + .042 * I) * sin(Pi * (T - At) / .84); });
            S.Harp(54. + I * 7., At + .44, .094 + I * .02);
        }
        S.Strings(83, {5.77, 7.04, .087, .42, .93, .21});
        S.Step(8.18, .042, -.17, true, 33);
        S.Bell(94, Catch, .132, .13, .42);
        S.Drum(9.29, .39, 47.);
        S.Wind(9.18, 11.87, 280., 3470., [](double T) { return .16 * Swell(T, 9.18, 9.62, 11.34, 11.87); });
        S.Crackle(11.59, 11.91, .32, 17);
        S.Step(11.7, .31, -.17, true, 319);
        for (int I = 0; I < UE_ARRAY_COUNT(Hauls); ++I)
        {
            const double At = Hauls[I];
            S.Drum(At, .31 + I * .021, 56. - I * 3.);
            S.Wind(At - .3, At + .54, 196., 1700., [=](double T) { return .089 * Swell(T, At - .3, At, At + .14, At + .54); });
            S.Strings(35. + I * 7., {At - .38, 19.54, .118, .4 * cos(I), .47, .48});
        }
        S.Horn(54, {15.22, 16.15, .139, -.28, .33, .59});
        S.Horn(50, {16.13, 16.94, .137, -.28, .22, .54});
        S.Horn(49, {16.91, 19.43, .142, -.28, .28, .54});
        S.Bell(30, Contact, .49, -.05, 5.41);
        S.Wind(22.13, 26., 462., 2180., [](double T) { return .033 + .024 * sin(T * 3.5); });
        S.Harp(59, 23.54, .126, -.2);
        S.Harp(66, 24.69, .107, .24);
        S.Finish(Sound);
    }

    void MoonDisk()
    {
        const Finish Shadow(0x546597, .84, .07, .74), Pearl(0xd6ecff, .96, .02, 1.62), White(0xf3ffff, 1., 0., 2.25);
        struct Hollow { double X, Y, Size; };
        TArray<Hollow> Craters;
        FRandomStream R(1717);
        for (int I = 0; I < 37; ++I)
            Craters.Add(Hollow{R.FRandRange(-.93, .93), R.FRandRange(-.93, .93), R.FRandRange(.023, .139)});
        Face.Patch(259, 101, [&](int I, int J) -> Mesh::PatchSample {
            const double A = I * Tau / 258., U = J / 100., X = U * cos(A), Y = U * sin(A);
            const double Sea = Highland::Broken(2.7 * X, 2.7 * Y, 31, 5);
            const double Ridge = Highland::Broken(16. * X, 16. * Y, 21, 4);
            double Scar = 0.;
            for (const auto &C : Craters)
            {
                const double D = FMath::Square((X - C.X) / C.Size) + FMath::Square((Y - C.Y) / C.Size);
                Scar += .46 * Swell(D, .64, .97, 1., 1.28) - .37 * (1. - Ease(D, .47, .98));
            }
            const double Light = FMath::Clamp(.72 * Ease(Sea, .32, .7) + Ridge * .4 + Scar, 0., 1.);
            const double Depth = 638. * sqrt(FMath::Max(0., 1. - U * U));
            return {V(Depth, X * Radius, Y * Radius), V(1., .16 * X, .16 * Y).GetSafeNormal(),
                    Blend(Blend(Shadow, Pearl, Light), White, Ease(U, .81, 1.))};
        });
        Edge.Glow(V(27., 0., 0.), Across * 7800., Up * 7800., Finish(0xa6d3ff, 1., 0., .39));
        Edge.Glow(V(41., 0., 0.), Across * 12300., Up * 12300., Finish(0x79a7f7, 1., 0., .14));
    }

    void Draft() override
    {
        ParallelFor(13, [&](int I) {
            if (I == 0) Soundtrack();
            else if (I == 1) Night.Horizon(false, false);
            else if (I == 2) Night.Water(false);
            else if (I == 3) MoonDisk();
            else if (I == 4)
            {
                Giant(Rock, false);
                Seam(Sky, Glints, false);
            }
            else Wings.Make(I - 5, 8);
        }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        Night.PlaceLake(Stage);
        Wings.Raise(Stage);
        const auto Here = FTransform::Identity;
        Stage.Put(Rock, Paint::Solid, true, FTransform(King));
        Stage.Put(Sky, Paint::Solid, false, Here);
        Stage.Put(Glints, Paint::Glow, false, Here);
        Disk = Stage.Put(Face, Paint::Solid, false, Here);
        Aura = Stage.Put(Edge, Paint::Glow, false, Here);
        Mesh Empty(false);
        Silk = Stage.Put(Empty, Paint::Solid, false, Here);
        Spray = Stage.Put(Empty, Paint::Glow, false, Here);
        for (int I = 0; I < 4; ++I)
            Well[I] = Stage.Lamp(Round(I * Pi * .5) * 2880. + Up * 29., 9140., FLinearColor(.57f, .81f, 1.f), false);
        Guide = Stage.Lamp(V::ZeroVector, 418., FLinearColor(.24f, 1.f, .76f), false);
    }

    static double Spin(double T)
    {
        return 3. * FMath::Clamp((T - 3.4) / (CastAt - 3.4), 0., 1.);
    }

    void Brace(double T, const MoonPath &Path, Actor &H) const
    {
        const double Cycle = Spin(T) * Tau, Wind = Swell(T, 3.01, 3.58, CastAt, 6.34);
        const double Throw = Swell(T, 5.34, CastAt, 6.08, 6.81);
        const double Shift = Swell(T, 7.67, 8.15, 8.38, 9.16);
        const double Jerk = Swell(T, Catch, 9.39, 9.53, 9.92);
        const double Drag = Swell(T, 9.43, 10.18, 11.18, 11.68);
        const double Hit = Swell(T, 11.58, 11.81, 12.02, 12.47);
        const double Sit = Swell(T, 12.08, 13.14, 21.57, 22.65);
        const double Recover = Ease(T, Under, 24.81);
        const double Study = Swell(T, 22.54, 23.23, 24.19, 24.85);
        const double Work = Swell(T, 9.62, 10.01, 19.22, 19.64);
        const double Piston = Work * sin(4.88 * (T - 13.39));
        const double Weight = Path.Pull;
        const double Breath = .76 * sin(T * 3.7) - Weight;
        H.Gear = &Gear;
        H.Stow = 1.;
        H.Feet = Deck + V(64. - 161. * Path.Slip, 44. - 448. * Path.Slip, 104. * Drag);
        H.Airborne = 104. * Drag;
        H.Heading = -90. - 21. * Wind * sin(Cycle) + 16. * Throw + 18. * Hit + 13. * Recover;
        H.Lean = 12. * Wind * cos(Cycle) + 39. * Throw + 23. * Jerk + 31. * Drag -
                 31. * Hit - 24. * Sit - 22. * Weight + 25. * Study;
        H.Sway = V(16. * Throw - 32. * Sit - 14. * Weight, 17. * Wind * sin(Cycle), -13. * Wind - 41. * Hit - 58. * Sit - 7. * Weight);
        H.Twist = 49. * Wind * sin(Cycle - .58) - 39. * Throw + 34. * Piston;
        H.Bank = 14. * Wind * cos(Cycle) - 17. * Jerk + 37. * Drag - 16. * Hit + 11. * Piston;
        H.Nod = -24. + 18. * Wind + 12. * Weight + 47. * Study;
        H.Look = 32. * Wind * sin(Cycle) - 35. * Hit;
        H.Breath = Breath;
        H.Shrug = 6. * Jerk + 8. * Weight - 5. * Study;
        H.Lids = .97 * Hit + Swell(T, 19.69, 19.92, 20.3, 20.69);
        H.Rear = {13. * Shift + 27. * Path.Hook - 45. * Drag, 16. * Shift + 29. * Drag, 27. * Drag - 19. * Path.Hook};
        H.Lead = {-53. * Drag + 31. * Sit + 14. * Wind, 6. * Wind + 62. * Drag + 24. * Swell(T, 12.28, 12.54, 12.62, 12.99), 58. * Drag - 14. * Sit};
        const auto &Body = Meadow::Build(Gear.Body);
        const V F = Round(H.Heading * Pi / 180.), Side = Up ^ F;
        const V Chest = H.Feet + F * (H.Sway.X + .57 * H.Lean) + Up * (Body.Ribs.Z + H.Sway.Z);
        const V Release = (F * 43. + Side * 24.) * Study;
        H.Hilt = Chest + Body.Reach * (F * (49. + 21. * Piston + 13. * Throw - 23. * Study) +
                 Side * (8. + 32. * Wind) + Up * (16. + 36. * Wind + 31. * Throw + 11. * Piston - 35. * Study)) + Release * .27;
        H.Palm = Chest + Body.Reach * (F * (42. - 23. * Piston - 11. * Wind) -
                 Side * (8. + 17. * Wind) + Up * (11. - 33. * Wind - 11. * Piston - 29. * Study)) - Side * 8. * Study;
        H.Reach = H.Give = 1. - .86 * Recover;
        H.Right.Open = .8 * Swell(T, CastAt, 6.01, 6.58, 7.12) + .86 * Study;
        H.Left.Open = Study;
        H.Right.Fist = (1. - H.Right.Open) * (1. - Recover);
        H.Left.Fist = (1. - H.Left.Open) * (1. - Recover);
        H.Wrist = FRotator(22. - 111. * Study, -79., 13.);
        H.Steel = FRotator(18. + 34. * Wind, H.Heading - 167., -17. + 138. * Study).Quaternion();
    }

    static void Frame(double T, const MoonPath &Path, Shot &Out)
    {
        const V P = Out.Hero.Feet;
        auto &Cam = Out.Camera;
        if (T < 3.4)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.16, 3.74);
            Cam = {P + V(-3151. + 2950. * U, 7821. - 6964. * U, -3361. + 3791. * U),
                   P + V(115., -461., 739. - 469. * U), 74. - 15. * U, 0., 15.};
        }
        else if (T < 7.)
        {
            Out.Cut = 2;
            const double U = Ease(T, 5.51, 6.92);
            Cam = {P + V(937. - 809. * U, 132. + 364. * U, 378. - 147. * U),
                   FMath::Lerp(P + V(0., -27., 171.), Path.Orb, .4 * U * U), 57., 0., 11.};
        }
        else if (T < 9.2)
        {
            Out.Cut = 3;
            Cam = {P + V(104., 314., 214.), P + V(21., -1340., 461.), 48., 0., 9.};
        }
        else if (T < 13.)
        {
            Out.Cut = 4;
            Cam = {P + V(587., 186., 56.), P + V(0., -31., 106.), 57., 0., 8.};
        }
        else if (T < 19.)
        {
            Out.Cut = 5;
            const double U = Path.Paid;
            Cam = {P + V(188. + 244. * U, 643. + 724. * U, 49. + 463. * U),
                   P + V(18., -816., 344. - 186. * U), 32. + 19. * U, 0., 16.};
        }
        else if (T < Under)
        {
            Out.Cut = 6;
            Cam = {V(12670., 3430., 2960.), V(0., -226., 3771.), 79., 0., 16.};
        }
        else
        {
            Out.Cut = 7;
            const double U = Ease(T, Under, 26.41);
            Cam = {P + V(318. + 271. * U, -417. - 341. * U, 208. - 77. * U),
                   P + V(-6., -32., 139.), 44. + 6. * U, 0., 10.};
        }
    }

    void Lasso(double T, const MoonPath &Path, const Actor &H, V Eye, Mesh &M, Mesh &Glow)
    {
        // Pay out the waiting coils at the speed of the flying loop.
        const double Away = Ease(T, CastAt, 7.41);
        const double Loose = Ease(T, 21.86, 22.98);
        const double Wind = Ease(T, 2.91, 3.61), Angle = Spin(T) * Tau;
        const V Floor = Deck + V(173., 16., 8.);
        const V Grip = H.Hilt;
        const V Center = H.Hilt + V(69. * cos(Angle), -78. * sin(Angle), 21. + 82. * Wind);
        const double R = 49. + 139. * Wind + 38. * Ease(T, 4.98, CastAt);
        const V Toward = (Eye - Path.Orb).GetSafeNormal2D();
        const V Right = Up ^ Toward;
        const V Mark = Path.Orb + Right * (.74 * Radius) + Up * (.69 * Radius);
        const V Snap = FMath::Lerp(Center + East * R, Mark, Away);
        const V End = FMath::Lerp(Snap, Floor, Loose);
        const double Tight = Ease(T, 9.02, 9.28);
        const double Back = Ease(T, 21.22, 22.38);
        const double Turns = 2.87 * (1. - Away) + 3.76 * Path.Paid;
        TArray<V> Line;
        for (int I = 0; I < 126; ++I)
        {
            const double U = I / 125.;
            const V P = Floor + Round(U * Tau * Turns) * (201. - 97. * U);
            Line.Add(FMath::Lerp(P, H.Palm, Ease(U, .84, 1.) * (1. - Loose)));
        }
        Line.Add(FMath::Lerp(H.Hilt, H.Feet + Up * 9., Loose));
        if (T < CastAt)
        {
            for (int I = 0; I <= 90; ++I)
            {
                const double A = I * Tau / 90.;
                const V Side = Across * (R * sin(A));
                Line.Add(Center + Side + East * (R * cos(A)) + Up * (sin(A + Angle) * 46.));
            }
            Line.Add(H.Hilt);
        }
        else if (T < 22.98)
        {
            const V From = FMath::Lerp(Grip, H.Feet + Up * 9., Loose);
            for (int I = 1; I <= 109; ++I)
            {
                const double U = I / 109., Hang = sin(Pi * U);
                const double Arc = 1131. * (1. - Tight) * (1. - Away) + 193. * (1. - Tight) + 77. * sin(T * 14.) * Path.Pull;
                const V ArcLine = FMath::Lerp(From, End, U) + Up * (Hang * Arc);
                Line.Add(ArcLine + Right * (Hang * 27. * sin(23. * U + 5. * T) * (1. - Tight)));
            }
            if (Back < 1.)
            {
                const double Close = Ease(T, CastAt, 8.89);
                const double RadiusNow = FMath::Lerp(R, Radius * 1.012, Close);
                const V Centre = FMath::Lerp(Snap - Right * R, Path.Orb, Close);
                for (int I = 0; I <= 122; ++I)
                {
                    const double A = I * Tau * (1. - Back) / 122. + .75 * Close;
                    Line.Add(Centre + (Right * cos(A) + Up * sin(A)) * RadiusNow);
                }
            }
        }
        Braid(M, Line, 16, 608. * (Path.Paid - Away));
        const double Flash = Swell(T, 8.89, Catch, 9.09, 9.32);
        if (Flash > 0.) Glow.Glow(Mark, Right * 1680., Up * 1510., Finish(0xfff6bd, 1., 0., 6. * Flash));
        if (T > 9.3 && T < 19.)
        {
            const V Sparks = (H.Hilt - H.Palm).GetSafeNormal();
            for (int I = 0; I < 22; ++I)
            {
                const double Age = FMath::Frac(I / 22. + T * 1.64);
                const V P = H.Hilt + (Round(42. * I) + Sparks) * (41. * Age) - Up * (84. * Age * Age);
                Glow.Glow(P, East * 3., Up * 3., Finish(0xffc86d, 1., 0., 2. * (1. - Age)));
            }
        }
    }

    void SwellLake(double T, const MoonPath &Path, Mesh &M) const
    {
        const Finish Lake(0x182a4d, .29, .52, .38), White(0xc3e7ff, .21, .28, 1.48);
        M.Patch(161, 63, [&](int I, int J) -> Mesh::PatchSample {
            const double A = Tau * I / 160.;
            const V P = Round(A) * (J * 126.);
            const double H = Path.Water(P);
            const double Foam = .08 * sin(T + P.X * .012 + 4. * cos(.006 * P.Y)) + .04 * sin(.019 * P.Y - 2. * T);
            const V N(Path.Water(P - East) - H, Path.Water(P - Across) - H, 1.);
            return {P + Up * (H + 3. + Foam * 7.), N.GetSafeNormal(),
                    Meadow::Terra::Blend(Lake, White, Path.Flood).Shade(.92 + Foam + .24 * Path.Paid)};
        });
        Boats(M, T, [&](V P) { return Path.Water(P) + 5.; });
        if (T >= Contact)
        {
            const double Age = T - Contact;
            const double Distance = 2600. * Age * (1. - .24 * Age / 3.94);
            const double Height = Path.Water(Deep + East * Distance);
            Ripple(M, Deep + Up * (Height + 8.), Age, 2600., 39., 3.94, White);
        }
        if (T > 13.39 && T < Contact)
        {
            FRandomStream R(6822);
            for (int I = 0; I < 192; ++I)
            {
                const V Ray = Round(I * 2.416);
                const V From = Deep + Ray * R.FRandRange(660., 2870.);
                const double U = Ease(T, R.FRandRange(13.38, 17.78), Contact);
                if (U > 0.)
                {
                    const V P = FMath::Lerp(From + Up * Path.Water(From), Path.Orb, U * U);
                    M.Oval(P, V(8., 8., 16.), White, 5);
                }
            }
        }
    }

    void Play(double Now, Shot &Out) override
    {
        const double T = FMath::Max(Now, 0.);
        const MoonPath Path(T);
        Actor &H = Out.Hero;
        Brace(T, Path, H);
        Frame(T, Path, Out);
        Out.Dark = Now < 0. ? 0. : 1. - Ease(T, 0., .71);
        auto &L = Out.Light;
        Moonlight(L);
        const auto Aim = (-Path.Orb).Rotation();
        L.SunYaw = Aim.Yaw;
        L.SunPitch = FMath::Min(-4., Aim.Pitch);
        L.Sun = (5.8 + 4.1 * Path.Paid) * (1. - Path.Flood);
        L.SunTint = FMath::Lerp(L.SunTint, FLinearColor(.91f, .98f, 1.f), Path.Paid);
        L.Sky = 1.53 + 1.39 * Path.Flood;
        L.Veil = 4270.;
        L.Density = .018;
        const V Eye = Out.Camera.Eye;
        const FQuat Turn = (Eye - Path.Orb).GetSafeNormal2D().Rotation().Quaternion();
        for (auto *Part : {Disk, Aura})
        {
            Part->SetVisibility(T < Under);
            Part->SetWorldLocationAndRotation(District + Path.Orb, Turn);
        }
        for (auto *Lamp : Well) Lamp->SetIntensity(310000. * Path.Flood);
        Guide->SetWorldLocation(District + H.Hilt + Up * 16.);
        Guide->SetIntensity(446. * (1. - Ease(T, Under, 23.12)));
        Mesh M(false), Glow(false);
        SwellLake(T, Path, M);
        Lasso(T, Path, H, Eye, M, Glow);
        const V F = Round(H.Heading * Pi / 180.);
        const V Back = H.Feet + F * (H.Sway.X - 31. + .57 * H.Lean) +
                       Up * (Meadow::Build(Gear.Body).Cape.Z - 41. + H.Sway.Z);
        Wings.Fly(Back, H.Heading, 78. - 39. * Path.Hook, 6. + 19. * sin(Spin(T) * Tau) +
                  Path.Hook * (12. - 29. * Path.Pull), H.Bank, 5. * Path.Pull);
        if (Now < 0.) H.Feet = V(0., 0., -978.);
        M.Apply(Silk, Silk->GetMaterial(0));
        Glow.Apply(Spray, Spray->GetMaterial(0));
    }
};

static const Billing AscensionVIIIBilling(TEXT("AscensionVIII"), TEXT("The fallen moon"), TEXT("Nothing is out of reach."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionVIII, ESPMode::ThreadSafe>(); });
} // namespace Cinema::Moonfall
