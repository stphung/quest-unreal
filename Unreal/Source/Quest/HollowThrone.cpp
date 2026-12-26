#include "FarRegions.h"
#include "Components/PointLightComponent.h"

// A court with nobody in it. The watchers at the foot of the stair still
// know the ceremony. At the top, the newcomer decides what to do.
namespace Cinema::Far
{
namespace
{
struct Throne final : RegionOpens
{
    static constexpr double Hall = 6.78, Pages = 13.56, Stair = 16.54, Bow = 23.88;
    const Region &About() const override
    {
        static const Region Mine{TEXT("THE HOLLOW THRONE"), TEXT(""),
                                 TEXT("The Hollow Throne yields an ancient core."),
                                 TEXT("Beyond the wound, a kingdom older than the world still waits."),
                                 FLinearColor(.42f, .18f, .04f), FLinearColor(.062f, .021f, .008f),
                                 Finish(0x9c8570), Finish(0x361832), Finish(0x69404a), 38.};
        return Mine;
    }
    double Length() const override { return 28.8; }
    double TitleAt() const override { return 25.68; }
    void Compose(TArray<Caption> &Text) override
    {
        Text = {{2.74, 6.16, About().Wakes}, {10.78, 15.82, About().Above}};
        Procession(Sound, Length() + .95);
    }
    double UndergroundAt(double T) const override { return T < Hall ? Gaze + T : Land; }
    void CoreView(double T, V Core, Shot &Out) const override
    {
        if (T < Ignite - .37 || T >= Face)
            return;
        Out.Cut = 6;
        const double U = (T - Ignite + .37) / (Face - Ignite + .37);
        Out.Camera = {Core + V(-1010. + U * 159., -290. + U * 390., 263. - U * 257.), Core + V(0., 0., 18.), 60., 0., 6.};
    }
    void Heart(Mesh &Stone, Mesh &Light) override
    {
        // A crown of chased gold. Each tooth splits into two leaves and
        // rejoins around a cabochon of amber.
        const Finish Gold(0xd89241, .33, .72), Dark(0x4b2334, .56, .45);
        const Finish Amber = Heated(Finish(0x8b441f), .97, 0.);
        Stone.Stem({0., 0., -64.}, {0., 0., -28.}, 64., 70., Dark, 64);
        for (int I = 0; I < 4; ++I)
        {
            const double Z = -65. + I * 12.;
            Stone.Stem({0., 0., Z}, {0., 0., Z + 4.}, 69. + I, 69. + I, Gold, 64);
        }
        Light.Oval(V(0., 0., -8.), V(58., 58., 64.), Amber, 36, true);
        for (int K = 0; K < 12; ++K)
        {
            const double Angle = K * UE_DOUBLE_PI / 6.;
            const V N(cos(Angle), sin(Angle), 0.), Side(-N.Y, N.X, 0.);
            const V Root = N * 69. - V(0., 0., 36.), End = N * 86. + V(0., 0., K % 2 ? 46. : 92.);
            for (int S : {-1, 1})
                Stone.HornCurve(Root, N * 71. + Side * S * 34. + V(0., 0., 8.), End, 8., Gold);
            Light.Oval(FMath::Lerp(Root, End, .45), {6., 6., 15.}, Amber, 14, true);
            Stone.Oval(End, V(4.), Gold, 10, true);
            Light.Oval(N * 69. - V(0., 0., 45.), V(5.), Amber, 12, true);
        }
    }

    Room Aisle, Archive, Court;
    Meadow::Country::MovingParts Statues;
    TArray<UProceduralMeshComponent *> Masks;
    TArray<UPointLightComponent *> Lamps;
    UPointLightComponent *JewelLight[2]{};
    void DraftLand() override
    {
        Aisle.Draft(21, 3, &Statues);
        Archive.Draft(22, 5);
        Court.Draft(23, 5);
    }
    void RaiseLand(Set &Stage) override
    {
        Aisle.Raise(Stage);
        Archive.Raise(Stage);
        Court.Raise(Stage);
        for (auto &Guard : Statues.Row)
        {
            Masks.Add(Stage.Put(Guard.Hood, Set::EPaint::Solid, true, FTransform(Guard.Neck)));
            Lamps.Add(Stage.Lamp(Guard.Wick + V(-9., 0., 21.), 540., FLinearColor(1.f, .39f, .08f), false));
        }
        for (int I = 0; I < 2; ++I)
            JewelLight[I] = Stage.Lamp(V(863., I ? 83. : -83., 181.), 455., FLinearColor(1.f, .17f, .11f), false);
    }

    // First the steady tread. A scrape at the left shoulder, then another
    // across the aisle. Recoil onto the back foot and turn to face it.
    void Approach(double T, Actor &A) const
    {
        const double Start = Ease(T, 8.96, 9.45), Lunge = Swell(T, 9.85, 10.41, 10.62, 11.52);
        const double WalkTo = FMath::Min(T, 9.46);
        A.Feet = V(-123. + 124. * (WalkTo - Hall) - 31. * FMath::Square(FMath::Max(0., (WalkTo - 8.96) * 2.)), -66., 0.);
        A.Steps = (A.Feet.X + 123.) / A.StepLength;
        A.Walk = 1. - Start;
        A.Left.On = A.Right.On = Start;
        A.Left.At = {193., -86., 0.};
        A.Right.At = {167., -45., 0.};
        Stride(A.Right, T, 9.96, 10.39, V(125., -4., 0.), 18., 10.);
        Stride(A.Left, T, 10.73, 11.29, V(172., -54., 0.), 13., -4.);
        Stride(A.Right, T, 11.66, 12.19, V(220., -10., 0.), 18., 4.);
        Stride(A.Left, T, 12.27, 12.75, V(279., -48., 0.), 19., 3.);
        Stride(A.Right, T, 12.82, 13.32, V(339., -9., 0.), 17., 7.);
        A.Feet.X += Track(T, {{9.84, 0.}, {10.56, -36.}, {11.29, -26.}, {11.64, -19.}, {12.27, 37.}, {12.83, 92.}, {13.56, 158.}});
        A.Feet.Y += Track(T, {{9.88, 0.}, {10.65, 44.}, {11.5, 27.}, {12.14, 40.}, {12.72, 29.}, {13.3, 42.}});
        A.Look = Track(T, {{6.66, 8.}, {7.62, -6.}, {8.85, -44.}, {9.94, -51.}, {10.64, 53.}, {11.23, 45.}, {12.01, 0.}, {13.57, -12.}});
        A.Twist = .48 * A.Look + 7. * sin((T - 11.4) * 5.) * Start;
        A.Nod = Track(T, {{6.74, -17.}, {8.04, -5.}, {9.94, 12.}, {10.74, 1.}, {12.05, -13.}, {13.57, -27.}});
        A.Crouch = Start * 4. + Lunge * 17. + 4. * Swell(T, 11.42, 11.74, 11.82, 12.29);
        A.Bank = -8. * Lunge;
        A.Lean = 4. - 14. * Lunge + 6. * Ease(T, 11.22, 11.76);
        A.Spread = .61 * Lunge;
        A.Reach = .91 * Swell(T, 9.78, 10.45, 10.89, 11.87);
        A.Palm = A.Feet + V(64. * Fit.Reach, -34. - Fit.Broad * 8., 137. + Fit.Face + 23. * Lunge);
        A.Wrist = FRotator(-6., 9., -72.);
        A.Shrug = Lunge;
        A.Lids = Swell(T, 9.93, 10.01, 10.05, 10.15);
        A.Breath = sin(T * 3.1) * .55 + .35 * Lunge;
        Alive(A, T);
    }

    void Ascend(double T, Actor &A) const
    {
        // Transfer the weight before the trailing foot lifts. The stride
        // shortens to the depth of one step, then the leading boot stays.
        A.Left.On = A.Right.On = 1.;
        A.Left.At = {399., -67., 0.};
        A.Right.At = {438., -27., 0.};
        double X = 419., Z = 0., Side = 0., Work = 0.;
        for (int K = 0; K < 8; ++K)
        {
            const double At = StepAt + K * Tread, Sign = K % 2 ? 1. : -1.;
            const double On = Ease(T, At - .16, At + Tread + .1);
            Stride(K % 2 ? A.Right : A.Left, T, At, At + .39, V(478. + K * 39., -47. + 20. * Sign, 12. + 13. * K), 26., 9.);
            X += 39. * On;
            Z += 13. * Ease(T, At + .04, At + Tread + .15);
            Side += Sign * 9. * On;
            Work += Sign * Swell(T, At - .16, At + .19, At + .22, At + .63);
        }
        const double Halt = Swell(T, 19.86, 20.28, 20.48, 21.28), Bend = Swell(T, 23.9, 25.12, 25.64, 27.6);
        A.Feet = {X, -47. + Side, Z};
        A.Sway.X = 8. * Halt + 6. * Bend - 6. * Ease(T, 21.1, 21.95);
        A.Crouch = 7. + 5. * FMath::Abs(Work) + 13. * Halt + 10. * Bend - 5. * Ease(T, 20.49, 21.34);
        A.Lean = Track(T, {{16.48, 10.}, {17.56, 18.}, {19.72, 13.}, {20.35, 23.}, {21.15, 4.}, {23.48, 1.}, {25.21, 31.}, {25.66, 30.}, {27.68, 3.}}) + Work;
        A.Twist = Work * 16. - 10. * Halt + 14. * Ease(T, 21.25, 23.4);
        A.Bank = 6. * Work - 4. * Halt;
        A.Nod = Track(T, {{16.4, 11.}, {18.25, 6.}, {19.87, -20.}, {20.6, -4.}, {21.8, -13.}, {23.95, 4.}, {25., 25.}, {25.68, 22.}, {27.1, -14.}, {28.6, -6.}});
        A.Look = 16. + 3. * Work - 8. * Bend;
        A.Breath = .85 * sin(T * 3.9) - .49 * Bend;
        A.Shrug = .36 * FMath::Abs(Work) - .55 * Bend;
        A.Spread = .18 * FMath::Abs(Work) + .28 * Halt;
        A.Reach = .86 * Swell(T, 16.58, 17.06, 19.86, 21.24);
        A.Palm = A.Feet + V((39. - 32. * Work) * Fit.Reach, -36. - 10. * Fit.Broad, 104. + Fit.Taller - A.Crouch - 16. * Work);
        A.Wrist = FRotator(0., 4., -39. - 21. * Work);
        A.Lids = Swell(T, 24.49, 24.78, 25.69, 26.14);
        const double Salute = Swell(T, 23.4, 24.59, 26.01, 27.21);
        if (Salute > 0.)
        {
            A.Reach = Salute;
            A.Palm = A.Feet + V(33. + .83 * A.Lean, -6. - Fit.Broad * 3., 157. + Fit.Face - A.Crouch - 16. * Bend);
            A.Wrist = FRotator(23., -28., -54.);
        }
        A.Gust = {-18. - 53. * Work * Work, 19. * Work, 4.};
        Alive(A, T, .8);
    }

    void PlayLand(double T, Shot &Out, bool Away) override
    {
        if (Away)
            T = 7.4 - .18 * sin(T * .52);
        const bool First = T < Pages, Last = T >= Stair;
        Aisle.Show(First);
        Archive.Show(!First && !Last);
        Court.Show(Last);
        Out.Sky = First ? 21 : Last ? 23 : 22;
        Mood &M = Out.Light;
        M.SunYaw = Last ? 44. : -56.;
        M.SunPitch = -29.;
        M.SunTint = First ? FLinearColor(1.f, .61f, .29f) : Last ? FLinearColor(1.f, .72f, .48f) : FLinearColor(.66f, .78f, 1.f);
        M.Sun = First ? 3.7 : Last ? 4.3 : 2.6;
        M.Sky = .47;
        M.Air = First ? FLinearColor(.42f, .19f, .08f) : FLinearColor(.22f, .19f, .34f);
        M.Veil = 405.;
        M.Density = .21;
        M.Haze = .53;
        M.Bloom = .1;
        M.Bounce = M.Fill = 0.;
        M.Rim = 1.4;
        M.Face = .7;
        Actor &A = Out.Hero;
        A.Stow = 1.;
        if (First)
            Approach(T, A);
        if (Last)
            Ascend(T, A);
        if (Away || (!First && !Last))
            A.Feet = V(-7500., 0., 0.);

        Lens &Cam = Out.Camera;
        if (T < 8.65)
        {
            Out.Cut = 11;
            const double U = (T - Hall) / (8.65 - Hall);
            Cam = {V(-474. + 132. * U, 62. + 32. * U, 92. + 115. * U), V(554., -3., 181.), 72., 620., 5.};
        }
        else if (T < 10.18)
        {
            Out.Cut = 12;
            const double U = Ease(T, 8.1, 10.48);
            Cam = {V(105. + 74. * U, -225. - 42. * U, 116. + 12. * U), V(299., -401., 102.), 41., 0., 3.7};
        }
        else if (T < 11.94)
        {
            Out.Cut = 13;
            const double U = Ease(T, 9.87, 12.66);
            Cam = {V(209. - 140. * U, 272. - 38. * U, 154. + 63. * U), A.Feet + V(9., 15., 196. + Fit.Face - A.Crouch), 54. + 2. * Fit.Broad, 0., 3.6};
        }
        else if (First)
        {
            Out.Cut = 14;
            const double U = (T - 11.94) / (Pages - 11.94);
            Cam = {V(-59. + 138. * U, -232. + 172. * U, 179. + U * 135.), V(791., 90., 172.), 75., 619., 5.};
        }
        else if (!Last)
        {
            Out.Cut = 15;
            const double U = (T - Pages) / (Stair - Pages);
            Cam = {V(322. + 382. * U, 171. * cos(3.1 * U), 255. + 155. * U), V(967., -97. * U, 359.), 57., 0., 4.1, -14. + U * 39.};
        }
        else if (T < 18.46)
        {
            Out.Cut = 16;
            Cam = {A.Feet + V(-131., -297., 53.), A.Feet + V(7., 0., 47.), 48., 0., 3.5};
        }
        else if (T < 21.53)
        {
            Out.Cut = 17;
            const double U = Ease(T, 18.1, 21.88);
            Cam = {V(788. + 11. * U, 227. - 44. * U, 215. + 111. * U), A.Feet + V(12., 0., 188. + 12. * U + Fit.Face - A.Crouch), 66. - U * 6., 0., 4.5};
        }
        else if (T < Bow)
        {
            Out.Cut = 18;
            const double U = Ease(T, 20.81, 24.8);
            Cam = {V(725. - 16. * U, 141. + U * 28., 250. + U * 64.), V(960., 0., 202. + U * 89.), 74., 0., 3.6};
        }
        else
        {
            Out.Cut = 19;
            const double U = Ease(T, 22.9, 29.75);
            Cam = {V(437. - U * 354., 229. + U * 59., 247. - U * 130.), V(908., -21. + U * 92., 234. + .3 * Fit.Taller), 66., 0., 5.6};
        }
        Air Sky(Cam);
        for (int I = 0; I < Masks.Num(); ++I)
        {
            const auto &Guard = Statues.Row[I];
            const double Side = FMath::Sign(Guard.Neck.Y);
            const double At = 8.87 + 1.04 * (Guard.Neck.X - 318.) / 317. + (Side > 0. ? 1.01 : 0.);
            const double Lit = Away ? 0. : Ease(T, At - .32, At);
            const double Turn = Ease(T, At, At + .63) + .06 * Swell(T, At + .31, At + .54, At + .57, At + .84);
            Masks[I]->SetVisibility(First);
            Masks[I]->SetRelativeRotation(FRotator(-5. + 13. * Turn, Side * (9. + 57. * Turn), 0.));
            const double Flame = First ? .18 + .41 * Lit + .75 * Turn + .08 * sin(13. * T + I) : 0.;
            Lamps[I]->SetIntensity(1770. * Flame);
            if (First)
            {
                Sky.Mote(Guard.Wick + V(0., 0., Guard.Scale * 11.), 34. * Guard.Scale, About().Light, Flame * .24);
                for (int K = 0; K < 27; ++K)
                {
                    const double Age = FMath::Frac(T * (.7 + .2 * sin(K * 3.)) + .724 * K);
                    Sky.Mote(Guard.Wick + V(12. * sin(11. * Age + K), 9. * cos(12. * Age + K), Age * (69. + K)) * Guard.Scale,
                             .52 + .6 * Age, About().Light, Flame * (1. - Age));
                }
            }
        }
        if (First && !Away)
        {
            // The light of the core travels along the brass edges of the
            // aisle. Each branch reaches a bowl just before the head turns.
            for (int S : {-1, 1})
            {
                const double Front = 318. + (T - 8.87 - (S > 0 ? 1.01 : 0.)) * 317. / 1.04;
                for (int K = 0; K < 64; ++K)
                {
                    const double U = K / 63., X = Front - 182. * U;
                    if (X > 1431.)
                        continue;
                    const double Floor = X < 454. ? 0. : FMath::Min(145., 11. + 13. * floor((X - 454.) / 39.));
                    const double Edge = 145. + 6. * sin(X * .031);
                    Sky.Mote(V(X, S * Edge, Floor + 4. + 14. * U * sin(K * 5.)), 4. + 6. * U, About().Light,
                             1.27 * FMath::Square(1. - U) * (1. - Ease(X, 1246., 1431.)));
                }
            }
        }
        const double Pulse = Swell(T, 21.74, 22.62, 23.93, 25.28) + .46 * Ease(T, 25.12, 26.69);
        for (auto *Lamp : JewelLight)
            Lamp->SetIntensity(Last ? 2750. * Pulse : 0.);
        FRandomStream Pick(3419);
        for (int I = 0; I < 467; ++I)
        {
            const double Angle = Pick.FRand() * 6.28 + .32 * T, R = Pick.FRandRange(17., 176.);
            const double Z = FMath::Fmod(Pick.FRand() * 380. + T * Pick.FRandRange(15., 32.), 380.);
            const V P = Last ? V(924. + .51 * R * cos(Angle), R * sin(Angle), 145. + Z) :
                               V(198. + I * 2., R * 2.4 * sin(Angle), Z + 56.);
            Sky.Mote(P, Pick.FRandRange(.26, 1.22), FLinearColor(1.f, .67f, .29f), (.36 + .68 * Pulse) * sin(Z * UE_DOUBLE_PI / 380.));
        }
        Sky.Light.Apply(Motes, Motes->GetMaterial(0));
        Sky.Dust.Apply(Billows, Billows->GetMaterial(0));
    }
};
} // namespace
} // namespace Cinema::Far

namespace Cinema
{
static const Billing HollowThroneBilling(TEXT("HollowThrone"), TEXT("The Hollow Throne opens"), TEXT("A kingdom waits."),
                                         []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Far::Throne, ESPMode::ThreadSafe>(); });
} // namespace Cinema
