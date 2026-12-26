#include "FarRegions.h"
#include "Components/PointLightComponent.h"

// Sound carries stone here. A footfall rings, a path forms around that
// note and, when the note dies, there is nowhere to put the next foot.
namespace Cinema::Far
{
namespace
{
struct Reach final : RegionOpens
{
    using Bridge = Meadow::Country::Oscillation;
    static constexpr double Below = 3.68, Song = 10.08, Night = 19.15, Garden = 24.63;
    const Region &About() const override
    {
        static const Region Mine{TEXT("THE WAILING REACH"), TEXT(""),
                                 TEXT("The Wailing Reach resonates with a core beyond hearing."),
                                 TEXT("Reality forgets itself here. Sound has learned to weep."),
                                 FLinearColor(.04f, .31f, .49f), FLinearColor(.006f, .046f, .109f),
                                 Finish(0x7989a6), Finish(0x242337), Finish(0x4d465e), 35.};
        return Mine;
    }
    double Length() const override { return 29.4; }
    double TitleAt() const override { return 26.2; }
    double UndergroundAt(double T) const override { return T < Below || T >= Song ? Land : 7.48 + .84 * (T - Below); }
    void Compose(TArray<Caption> &Text) override
    {
        Text = {{5.7, 9.84, About().Wakes}, {20.37, 24.57, About().Above}};
        Lament(Sound, Length() + .5);
    }
    void CoreView(double T, V Core, Shot &Out) const override
    {
        // One slow move from just below the equator of the cage to the
        // mouth of the shaft. The metal turns against the camera.
        const double U = Ease(T, 6.27, 13.78), R = 932. + 295. * U, Angle = .3 + 1.58 * U;
        Out.Cut = 7;
        Out.Camera = {Core + V(-R * cos(Angle), -R * sin(Angle), -17. + 919. * U * U),
                      Core + V(0., 0., 29.), 59. + 12. * U, 0., 5.4, 9. - U * 21.};
    }
    void Heart(Mesh &Stone, Mesh &Light) override
    {
        // An open bundle of pipes, built in pairs around a sounding crystal.
        const Finish Silver(0xa9bfd8, .35, .76), Lead(0x313455, .54, .59);
        const Finish Tone = Heated(Finish(0x416987), .95, 0.);
        for (int I = 0; I < 10; ++I)
        {
            const double A = I * UE_DOUBLE_PI * .2, H = 47. + 38. * cos(2. * A);
            const V Root(62. * cos(A), 62. * sin(A), -50.);
            const V Tip = Root + V(0., 0., H + 55.);
            Stone.Stem(Root, Tip, 12., 9., Silver, 18);
            Stone.Stem(Tip - V(0., 0., 6.), Tip + V(0., 0., 3.), 9., 14., Lead, 20);
            Light.Oval(Tip + V(0., 0., 3.), {10., 10., 1.5}, Tone, 16, true);
            Light.Stem(Tip - V(0., 0., 12.), Tip - V(0., 0., 8.), 11., 11., Tone, 16);
            Stone.HornCurve(Root, Root - V(0., 0., 39.), V(0., 0., -85.), 13., Lead);
        }
        Light.Oval({0., 0., 7.}, {37., 37., 80.}, Tone, 28, true);
        for (int K = 0; K < 3; ++K)
        {
            const V Foot(0., 0., -51. + K * 9.);
            Stone.Stem(Foot, Foot + V(0., 0., 4.), 76., 76., Silver, 52);
        }
    }

    Room Sea, Fault, Dark, Corridor;
    Meadow::Country::MovingParts Pieces;
    TArray<UProceduralMeshComponent *> Bars;
    UProceduralMeshComponent *Star = nullptr;
    UPointLightComponent *Moon = nullptr, *Note = nullptr;

    void DraftLand() override
    {
        Sea.Draft(24, 4);
        Fault.Draft(25, 3, &Pieces);
        Dark.Draft(26, 4, &Pieces);
        Corridor.Draft(26, 5);
    }
    void RaiseLand(Set &Stage) override
    {
        Sea.Raise(Stage);
        Fault.Raise(Stage);
        Dark.Raise(Stage);
        Corridor.Raise(Stage);
        for (auto &Bar : Pieces.Stones)
            Bars.Add(Stage.Put(Bar, Set::EPaint::Solid, true, FTransform::Identity));
        Star = Stage.Put(Pieces.Glow, Set::EPaint::Solid, false, FTransform(Pieces.Source));
        Moon = Stage.Lamp(Pieces.Source, 790., FLinearColor(.54f, .78f, 1.f), true);
        Note = Stage.Lamp({Bridge::Across, 0., 192.}, 518., About().Light, false);
    }

    void Listen(double T, Actor &A) const
    {
        A.Feet = {85., -64., 0.};
        A.Left.On = A.Right.On = 1.;
        A.Left.At = {57., -84., 0.};
        A.Right.At = {107., -44., 0.};
        Stride(A.Left, T, .14, .73, {171., -85., 0.}, 18., -4.);
        Stride(A.Right, T, .91, 1.62, {205., -46., 0.}, 17., 3.);
        A.Feet.X += Track(T, {{0., 0.}, {.83, 53.}, {1.7, 112.}, {2.16, 100.}, {2.81, 88.}, {3.71, 102.}});
        A.Sway.Y = Track(T, {{.08, 9.}, {.88, -11.}, {1.72, 8.}, {2.4, -4.}});
        A.Lean = Track(T, {{0., 7.}, {1.63, 14.}, {2.11, 10.}, {2.78, -6.}, {3.62, 3.}});
        A.Crouch = 8. * Swell(T, .6, .8, 1., 1.34) + 11. * Swell(T, 1.44, 1.73, 1.92, 2.57);
        A.Twist = Track(T, {{0., 13.}, {.71, -14.}, {1.57, 14.}, {2.87, -27.}, {3.62, -17.}});
        A.Nod = Track(T, {{0., 4.}, {1.88, 21.}, {2.51, -3.}, {3.67, 14.}});
        A.Look = -42. * Ease(T, 2., 2.71);
        A.Tip = 14. * Swell(T, 2.08, 2.61, 3.18, 3.81);
        A.Breath = sin(T * 3.);
        A.Lids = Swell(T, 2.11, 2.17, 2.22, 2.31);
        Alive(A, T);
    }

    static V Place(int I)
    {
        const double Y = -465. + 62. * I;
        return V(Bridge::Across + (I % 2 ? -17. : 17.), Y, Bridge::Height(Y) + 3.);
    }

    void Cross(double T, Actor &A) const
    {
        A.Heading = 90.;
        A.Left.On = A.Right.On = 1.;
        A.Left.At = Place(-2);
        A.Right.At = Place(-1);
        const double Phase = (T - FirstNote) / Beat;
        for (int I = 0; I <= 15; ++I)
        {
            const double At = FirstNote + I * Beat;
            Stride(I % 2 ? A.Right : A.Left, T, At - Beat, At, Place(I), 23., 10.);
        }
        // The sixteenth note dies. Draw the raised knee back, counter
        // with both arms and wait for the missing bar to sing again.
        const double Dangle = Swell(T, 15.44, 15.97, 16.41, 17.61), Rock = Swell(T, 15.74, 16.58, 16.83, 17.58);
        const double Plant = Swell(T, 17.48, 17.92, 18.07, 18.91);
        Stride(A.Left, T, 15.46, 16., Place(16) + V(0., -21., 35.), 22., 22.);
        Stride(A.Left, T, 16.07, 16.72, Place(15) + V(39., -11., 46.), 8., 19.);
        Stride(A.Left, T, 17.19, 17.87, Place(16), 11., 4.);
        const double Run = Phase < 14.75 ? Phase : 15. - .25 * FMath::Square(1. - FMath::Clamp((Phase - 14.75) * 2., 0., 1.)), Swing = sin((Phase + .6) * UE_DOUBLE_PI) * (1. - Ease(T, 15.21, 15.62));
        const double Y = -465. + 62. * (Run - .42) + Track(T, {{15.35, 0.}, {15.91, 41.}, {16.65, 17.}, {17.28, 26.}, {18.09, 73.}, {18.92, 60.}});
        A.Feet = {Bridge::Across + Swing * 6. - 14. * Dangle, Y, Bridge::Height(Y) + 3.};
        A.Crouch = 7. + 5. * FMath::Square(Swing) + 16. * Dangle + 21. * Plant;
        A.Sway.Y = Swing * 2. - 9. * Rock;
        A.Lean = Track(T, {{10., 8.}, {12.41, 18.}, {15.43, 16.}, {16., 26.}, {16.69, -10.}, {17.44, 10.}, {17.94, 25.}, {18.91, 1.}});
        A.Bank = 4. * Swing - 16. * Dangle + 25. * Rock + 6. * Plant;
        A.Twist = -18. * Swing + 29. * Dangle - 46. * Rock + 13. * Plant;
        A.Look = -16. + 19. * sin(T * 2.1) + 24. * Dangle;
        A.Nod = -11. + 33. * Swell(T, 15.03, 15.67, 17.95, 18.69);
        A.Spread = .17 + .83 * Swell(T, 15.35, 16.03, 17.25, 18.72);
        A.Shrug = .23 * Swing + .62 * Dangle - .84 * Plant;
        A.Reach = .92 * (1. - Ease(T, 15.31, 15.88));
        A.Palm = A.Feet + V(35. + 8. * Fit.Broad, (39. - 34. * Swing) * Fit.Reach, 113. + Fit.Taller - A.Crouch - 18. * Swing);
        A.Wrist = FRotator(0., 0., -42. - 19. * Swing);
        A.Gust = V(-83. + 61. * Dangle, 20. * Swing, 24. * Plant);
        A.Breath = sin(T * 4.6) * .81 - .43 * Rock;
        Alive(A, T, .45);
    }

    V LightAt(double T, Actor &A) const
    {
        const double Hand = Swell(T, 19.81, 21.71, 22.32, 24.41), Release = Ease(T, 22.25, 23.51);
        A.Feet = V(348., 17., 0.);
        A.Left.On = A.Right.On = 1.;
        A.Left.At = {325., -7., 0.};
        A.Right.At = {372., 38., 0.};
        Stride(A.Left, T, 19.49, 20.31, {424., -11., 0.}, 19., 3.);
        A.Feet.X += 51. * Ease(T, 19.31, 20.51);
        A.Lean = 7. + 11. * Hand - 18. * Release + 14. * Ease(T, 23.22, 24.78);
        A.Crouch = 11. * Hand + 5. * Swell(T, 19.73, 20.34, 20.42, 20.91);
        A.Breath = .8 * cos(T * 2.83);
        A.Sway.Y = -10. * Hand;
        A.Reach = Hand;
        A.Palm = A.Feet + V(88. * Fit.Reach, -37. - 8. * Fit.Broad, 157. + Fit.Face + 25. * Release + 4. * sin(T * 4.));
        A.Wrist = FRotator(-18., -7., -81.);
        A.Twist = 18. * Hand;
        A.Nod = -18. + 32. * Hand - 15. * Release;
        A.Look = -14. + 10. * Release;
        A.Tip = -11. * Hand;
        A.Lids = Swell(T, 22.26, 22.36, 22.51, 22.7);
        Alive(A, T, .69);
        return FMath::Lerp(Pieces.Source, A.Palm + V(12., 0., 19.), Swell(T, 19.3, 21.81, 22.26, 24.41));
    }

    void PlayLand(double T, Shot &Out, bool Away) override
    {
        if (Away)
            T = .7 + .13 * sin(.37 * T);
        const bool Still = T < Below, Run = T >= Song && T < Night, Last = T >= Night && T < Garden, End = T >= Garden;
        Sea.Show(Still);
        Fault.Show(Run);
        Dark.Show(Last);
        Corridor.Show(End);
        Star->SetVisibility(Last);
        Out.Sky = Still ? 24 : Run ? 25 : Last ? 26 : 27;
        Out.Dark = Away ? 0. : 1. - Ease(T, 0., .74);
        Mood &M = Out.Light;
        M.Sun = Still ? 3.1 : Run ? 3.6 : Last ? .52 : 2.6;
        M.SunYaw = Run ? -42. : 131.;
        M.SunPitch = -31.;
        M.SunTint = Run ? FLinearColor(.62f, .87f, 1.f) : FLinearColor(.61f, .66f, 1.f);
        M.Sky = Last ? .08 : .44;
        M.Air = Still ? FLinearColor(.34f, .39f, .48f) : FLinearColor(.09f, .09f, .29f);
        M.Veil = Last ? 625. : 270.;
        M.Haze = Last ? .1 : .52;
        M.Density = Still ? .41 : .22;
        M.RimTint = FLinearColor(.34f, .93f, 1.f);
        M.Fill = M.Bounce = 0.;
        M.Face = Last ? .12 : .69;
        M.Rim = Last ? 1.37 : 1.74;
        M.Bloom = Last ? .21 : .24;
        M.Vignette = Last ? .6 : .36;

        Lens &Cam = Out.Camera;
        Actor &A = Out.Hero;
        A.Stow = 1.;
        V Point = Pieces.Source;
        const double Lost = Swell(T, Quiet - .14, Quiet + .22, Return, Return + .41);
        if (Still)
        {
            Listen(T, A);
            if (!Away && T < 1.07)
            {
                Out.Cut = 11;
                Cam = {V(-98. + 59. * T, 128., 19. + 16. * T), V(159., -36., 32. + 8. * T), 56., 0., 4.3};
            }
            else if (Away || T < 2.53)
            {
                Out.Cut = 20;
                const double U = Ease(T, .71, 3.31);
                Cam = {V(-246. + U * 111., 111. + U * 131., 339. + 64. * U), V(814., -49., 81.), 73., 749., 6.};
                if (Away)
                    A.Feet = V(-4400., 0., 0.);
            }
            else
            {
                Out.Cut = 12;
                const double U = Ease(T, 1.53, 4.33);
                Cam = {V(291. + 48. * U, -304. + 75. * U, 144. + U * 86.), A.Feet + V(17., -11., 205. + Fit.Face - A.Crouch), 38., 0., 3.4};
            }
        }
        else if (Run)
        {
            Cross(T, A);
            if (T < 12.66)
            {
                Out.Cut = 13;
                const double U = (T - Song) / (12.66 - Song);
                Cam = {V(41. - U * 106., -207. + 421. * U, 470. - U * 224.),
                       V(648., -373. + 468. * U, 249.), 78., 0., 5.6, -6. + U * 8.};
            }
            else if (T < 14.58)
            {
                Out.Cut = 14;
                Cam = {V(384., A.Feet.Y + 173., 183.), V(625., A.Feet.Y - 19., 157.), 52., 0., 4.9};
            }
            else if (T < 16.51)
            {
                Out.Cut = 15;
                const double U = Ease(T, 14.12, 16.84);
                Cam = {V(117., 528. + 82. * U, 261. + 222. * U), V(639., A.Feet.Y + 61., 271.), 71., 0., 4.7, 7. * Lost};
            }
            else
            {
                Out.Cut = 16;
                const double U = Ease(T, 16., 19.91);
                Cam = {V(249. - 162. * U, 331. - 184. * U, 608. - 478. * U), V(623., 473., 271. + 11. * U), 68., 0., 5., -8. * Lost};
            }
        }
        else if (Last)
        {
            Point = LightAt(T, A);
            if (T < 21.11)
            {
                Out.Cut = 17;
                const double U = Ease(T, 18.91, 21.56);
                Cam = {V(43. + U * 105., -284., 166. + U * 72.), V(502., 8., 204.), 59., 0., 3.8};
            }
            else
            {
                Out.Cut = 18;
                const double U = Ease(T, 20.66, 24.91);
                Cam = {V(599. - 156. * U, -284. - 52. * U, 219. - U * 41.), FMath::Lerp(A.Feet + V(8., 0., 188. + Fit.Face), Point, .54), 49. + 18. * U, 0., 4.1};
            }
        }
        else
        {
            Out.Cut = 19;
            const double U = Ease(T, 23.78, 30.15);
            A.Feet = {27., -89., 0.};
            HalfStep(A, T, 24.71, 25.61);
            HalfStep(A, T, 25.76, 26.81);
            A.Breath = sin(T * 2.53);
            A.Look = 29. - 26. * U;
            A.Lean = 11. - U * 9.;
            A.Nod = -7. + 21. * Swell(T, 24.67, 25.62, 26.38, 28.37);
            A.Gust = V(-62. * U, 13., 9.);
            Alive(A, T, 1.34);
            Cam = {V(-319. - 117. * U, 31. + U * 67., 113. + 114. * U), V(923., 47., 147.), 61. + U * 18., 0., 5.1};
        }

        Air Sky(Cam);
        const double Soft = Ease(T, 20., 21.53) * (1. - Ease(T, 22.43, 24.21));
        Star->SetRelativeTransform(FTransform((Cam.Eye - Point).Rotation(), District + Point, V(.47 - .26 * Soft)));
        Moon->SetRelativeLocation(District + Point);
        Moon->SetIntensity(Last ? (23100. - 22100. * Soft) * (1. + .09 * sin(7.74 * T)) : 0.);
        if (Last)
        {
            Sky.Mote(Point, 49. - 17. * Soft, About().Light, .49);
            Sky.Mote(Point, 24., FLinearColor(.65f, .9f, 1.f), .63);
        }
        for (int I = 0; I < Bars.Num(); ++I)
        {
            const double Y = (I - Bridge::Count / 2) * Bridge::Step;
            // One bar keeps ringing under the planted right boot. The
            // others fall towards the abyss, starting at the far end.
            const double Distance = FMath::Abs(Y - 465.);
            const double Delay = .00049 * Distance;
            const double Drop = Distance < 32. ? 0. : Swell(T, Quiet - .14 + Delay, Quiet + .38 + Delay, Return + Delay * .4, Return + .46 + Delay * .4);
            const double Sink = 1. - Ease(T, 9.16 + I * .049, 9.92 + I * .049);
            Bars[I]->SetVisibility(Run && Drop < .99);
            if (Run)
            {
                const double Fall = 630. * Drop * Drop + 235. * Sink;
                Bars[I]->SetRelativeLocation(District - V(0., 0., Fall));
                const double Sounding = 4. * Sink * (1. - Sink) + 4. * Drop * (1. - Drop);
                if (Sounding > 0.)
                    Sky.Mote(V(Bridge::Across, Y, Bridge::Height(Y) + 7. - Fall), 63., About().Light, .54 * Sounding);
            }
        }
        Note->SetIntensity(Run ? 670. * (1. - Lost) : 0.);
        if (Run)
        {
            Note->SetRelativeLocation(District + A.Feet + V(0., 0., 32.));
            for (int I = 0; I <= 16; ++I)
            {
                const double Age = T - (I == 16 ? 17.87 : FirstNote + I * Beat);
                if (Age <= 0. || Age >= 1.18)
                    continue;
                const V Origin = Place(I);
                for (int J = 0; J < 96; ++J)
                {
                    const double Angle = J * UE_DOUBLE_PI / 48., R = 8. + Age * 176.;
                    const V P = Origin + R * V(cos(Angle), sin(Angle), .07 + .024 * sin(Angle * 6. + 12. * Age));
                    Sky.Mote(P, 1.4 + .024 * R, About().Light, 1.76 * (1. - Lost) * FMath::Square(1. - Age / 1.18));
                }
            }
        }
        if (Last || End || Run)
        {
            FRandomStream Pick(1593);
            for (int I = 0; I < 342; ++I)
            {
                const double U = FMath::Frac(Pick.FRand() + T * .13), Phase = Pick.FRandRange(-3., 3.);
                const V P = Last ? Point + V(cos(Phase), sin(Phase), .76 * sin(11. * Phase)) * (124. * U) :
                                   V(Pick.FRandRange(98., 1103.), Pick.FRandRange(-740., 752.), 551. * U);
                Sky.Mote(P, Last ? .72 : 1.66, About().Light, (.53 + .25 * cos(16. * T + Phase)) * sin(U * UE_DOUBLE_PI));
            }
        }
        Sky.Light.Apply(Motes, Motes->GetMaterial(0));
        Sky.Dust.Apply(Billows, Billows->GetMaterial(0));
    }
};
} // namespace
} // namespace Cinema::Far

namespace Cinema
{
static const Billing WailingReachBilling(TEXT("WailingReach"), TEXT("The Wailing Reach opens"), TEXT("A note hangs in the air."),
                                         []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Far::Reach, ESPMode::ThreadSafe>(); });
} // namespace Cinema
