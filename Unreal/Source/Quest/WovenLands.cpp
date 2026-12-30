#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "LoomScore.h"
#include "LoomWorks.h"
#include "ProceduralMeshComponent.h"
#include "QuestLandscape.h"
#include "QuestTerrainArt.h"

// Five times the Loom has enough finished patterns to weave a new land. The hero
// pulls the cord, the shuttle runs, and the cloth parts on the first sight of it.
// One file shows all five, because they share the machine and differ in the rest.
// The vision ends at the card. The real road still asks for rank and Ascension.
namespace Cinema
{
namespace
{
const V Ahead(1., 0., 0.), Side(0., 1., 0.), Up(0., 0., 1.);
const V Horizon(920., 0., 0.); // Where the land begins, behind the cloth.
constexpr double Turn = UE_DOUBLE_PI * 2.;

struct Passage
{
    LoomCues Music;
    const TCHAR *Level;
    double Arrive, TitleAt;
    int Zone, Sub;
    uint32 Silk;
    const TCHAR *Name;
    int Parting; // The shot in which the cloth opens. The land is there from its first picture.
};
// Patterns, then the pull on the cord, the last beat of the reed, the moment that
// the cloth parts, the first picture of the land and the end.
const Passage Wilds{{4, 5.65, 9.65, 10.85, 13.45, 18.6, 4, {}}, TEXT("/Game/Scenes/S_ThreadWilds.S_ThreadWilds"), 3.47, 15.69, 31, 4, 0xffaa50, TEXT("THE THREAD WILDS"), 5};
const Passage Frontier{{8, 4.8, 8.4, 9.12, 11.72, 16.46, 6, {}}, TEXT("/Game/Scenes/S_WovenFrontier.S_WovenFrontier"), 2.93, 13.96, 37, 3, 0x76eed9, TEXT("THE WOVEN FRONTIER"), 4};
const Passage Tangle{{16, 4.92, 9.27, 11.7, 15., 20.7, 5, {}}, TEXT("/Game/Scenes/S_Unraveling.S_Unraveling"), 3., 18.73, 41, 3, 0xff7195, TEXT("THE UNRAVELING"), 5};
const Passage Design{{22, 6.4, 11.94, 13.1, 16.1, 22.1, 4, {}}, TEXT("/Game/Scenes/S_GrandDesign.S_GrandDesign"), 4.23, 19.83, 45, 5, 0x7dcfff, TEXT("THE GRAND DESIGN"), 5};
const Passage Final{{28, 7.4, 14.3, 17.1, 21.48, 28.95, 8, {}}, TEXT("/Game/Scenes/S_FinalWeave.S_FinalWeave"), 4.76, 26.66, 50, 1, 0xffc975, TEXT("THE FINAL WEAVE"), 7};

struct Weaving final : Film
{
    explicit Weaving(const Passage &Scene) : P(Scene), C(P.Music) {}
    const Passage &P;
    const LoomCues &C; // The times that the scene was written with.
    Script Lines{{{TEXT("Arrive"), P.Arrive}, {TEXT("Pull"), C.Pull}, {TEXT("Beat"), C.Beat}, {TEXT("Part"), C.Part}, {TEXT("Land"), C.Land}, {TEXT("End"), C.End}}};
    Trek Trail;
    Measure Fit{Meadow::Outfit().Body};
    Meadow::Outfit Costume;
    LoomWorks Machine;
    Mesh Ground{false}, Sky{false}, Dust{false}, Mist{false};
    TArray<UProceduralMeshComponent *> Country;
    UProceduralMeshComponent *Motes = nullptr;
    UPointLightComponent *Beacon = nullptr;

    const TCHAR *Sequence() const override { return P.Level; }
    bool Cue(const TMap<FName, double> &Written, const Trek &Walked) override
    {
        Trail = Walked;
        return Lines.Read(Written);
    }
    double Length() const override { return Lines.Now(C.End); }
    const TCHAR *Title() const override { return P.Name; }
    // Clear of the helmet in the close shots.
    double TitleAt() const override { return Lines.Now(P.TitleAt); }
    TConstArrayView<Caption> Captions() const override { return {}; }
    void Cast(const Role &Who) override
    {
        // Quest can equip loot during the scene. The hero keeps what they walked in with.
        Costume = Who.Now;
        Fit = Measure(Costume.Body);
    }

    void Draft() override
    {
        ParallelFor(3, [&](int I) {
            if (I == 0)
                Machine.Draft(C.Patterns, P.Silk);
            else if (I == 1)
                DraftLand();
            else
            {
                LoomCues Heard = C;
                for (double *At : {&Heard.Pull, &Heard.Beat, &Heard.Part, &Heard.Land, &Heard.End})
                    *At = Lines.Now(*At);
                Heard.Feet = Trail.Footfalls();
                LoomScore(Sound, Heard);
            }
        });
    }
    void DraftLand()
    {
        Meadow::Country::BuildAround(Ground, Sky, Dust, Mist, P.Zone, P.Sub);
        // A few more stones under the back of the new path for the low crossing
        // shot, clear of the floor in the hall.
        for (int Row = 0; Row < 2; ++Row)
            for (int J = -6; J <= 6; ++J)
                Meadow::Terra::Paver(Ground, V(-524. - Row * 116., J * 108., -9.), 57.8, 53.8, Finish(Meadow::Grain::Stone, 0x302841));
        // The hem meets the foot of the battle path. Flatten just the near bank of
        // the dunes under the roller.
        if (C.Patterns == 4)
            Ground.Reshape([](V A) {
                A.Z -= FMath::Max(0., A.Z + 3.) * Ease(-A.X, 112., 349.) * (1. - Ease(FMath::Abs(A.Y), 79., 211.));
                return A;
            });
    }
    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        Machine.Raise(Stage);
        const FTransform Place(Horizon);
        Country = {Stage.Put(Ground, Paint::Living, true, Place), Stage.Put(Sky, Paint::Solid, false, Place),
                   Stage.Put(Dust, Paint::Living, false, Place), Stage.Put(Mist, Paint::Glow, false, Place)};
        Mesh Blank(false);
        Motes = Stage.Put(Blank, Paint::Glow, false, FTransform::Identity);
        if (C.Patterns >= 16)
        {
            const V Source = C.Patterns == 16 ? Meadow::Country::FateKnot - Up * 80. :
                             C.Patterns == 22 ? Meadow::Country::NorthStar : Meadow::Country::OriginHalo;
            Beacon = Stage.Lamp(Horizon + Source, 3890., Finish(P.Silk).Color, false);
            Beacon->SetSourceRadius(86.);
        }
    }

    // One pull on the cord. The hand takes the grip, the weight comes down before
    // the arm finishes, and the grip snaps back up only after the hand lets go.
    struct Haul
    {
        double Take, Load, Hold, Release, Drawn, Shock, Shiver;
        V Handle;
    };
    Haul Pulled(double T) const
    {
        Haul H;
        const double Grip = C.Pull - 1.28, After = FMath::Max(0., T - C.Pull);
        const double Heave = Ease(T, Grip + .45, C.Pull);
        H.Take = Ease(T, Grip - 1., Grip);
        H.Load = Swell(T, Grip - .32, Grip + .34, Grip + .46, C.Pull);
        H.Hold = Heave * (1. - Ease(T, C.Pull + .25, C.Pull + 1.56));
        H.Release = Ease(T, C.Pull + .23, C.Pull + .87);
        H.Drawn = H.Take * (1. - H.Release);
        H.Shock = sin(After * 10.) * exp(-After * 3.8);
        H.Shiver = H.Load * sin(T * 31.) * sin(T * 17.);
        const double Drop = Heave * (1. - Ease(T, C.Pull + .69, C.Pull + 1.64));
        H.Handle = V(57. * Fit.Reach - 25. * Drop, -32. - 7. * Fit.Broad - 4. * H.Load,
                     211. + Fit.Taller - 91. * Drop - 8. * H.Load - 4. * H.Shock + H.Shiver + 412. * Ease(T, C.Pull + 1.31, C.Pull + 3.31));
        return H;
    }
    double Passed(double T) const { return FMath::Clamp((T - C.Pull) / (C.Beat - C.Pull), 0., 1.) * C.Passes; }

    // The left hand meets the cord, and later whatever comes out of the cloth. The
    // sequence has the weight behind it.
    void Hand(double T, Actor &H, const Haul &Cord) const
    {
        const double Grip = C.Pull - 1.28;
        H.Stow = 1.;
        H.Reach = Cord.Drawn;
        H.Palm = Cord.Handle + V(-11., 2., -13.) * Cord.Release;
        H.Wrist = FRotator(4., -12., 15. + 14. * Cord.Hold);
        H.Left.Grip = Swell(T, Grip - .12, Grip + .08, C.Pull + .2, C.Pull + .36);
        H.Left.Open = .8 * Swell(T, Grip - .9, Grip - .5, Grip - .12, Grip + .05) + .6 * Swell(T, C.Pull + .22, C.Pull + .4, C.Pull + .6, C.Pull + 1.1);
        if (C.Patterns == 16)
        {
            // One thread catches, and the hand comes up before the face.
            const double Flinch = Swell(T, C.Beat - .12, C.Beat + .28, C.Beat + .36, C.Beat + 1.33);
            const double Guard = Swell(T, C.Beat - .16, C.Beat + .35, C.Beat + .89, C.Part + .37);
            H.Reach += Guard;
            H.Palm = FMath::Lerp(H.Palm, H.Feet + V(43. * Fit.Reach, -26. + 23. * Flinch, 161. + Fit.Face + 34. * Flinch), Ease(T, C.Pull + 1., C.Pull + 2.));
            H.Wrist.Roll -= 72. * Guard;
            H.Left.Open += Guard;
            H.Left.Spread = .6 * Guard;
        }
        else if (C.Patterns == 22)
        {
            // Draw the arc of the compass in the air. The same arc comes out of the
            // cloth in stars.
            const double Trace = Traced(T), Angle = Arc(T);
            H.Reach += Trace;
            H.Palm = FMath::Lerp(H.Palm, V(58. * Fit.Reach, -26. + 39. * sin(Angle), 170. + Fit.Face + 54. * cos(Angle)), Ease(T, C.Pull + .87, C.Pull + 1.13));
            H.Wrist.Roll += 26. * Trace * sin(Angle);
            H.Left.Point = Trace;
        }
        else if (C.Patterns == 28)
        {
            const double Lift = Swell(T, C.Beat - .42, C.Beat + .68, C.Part - .32, C.Part + 1.47);
            const double Bless = Swell(T, C.Beat - .83, C.Beat + .63, C.Part - .42, C.Part + .56);
            H.Reach += Bless;
            H.Palm = FMath::Lerp(H.Palm, V(76. * Fit.Reach, -24. + 13. * Lift, 163. + Fit.Taller + 43. * Lift), Ease(T, C.Pull + 1., C.Pull + 2.));
            H.Wrist.Roll += 58. * Bless;
            H.Left.Open += .8 * Bless;
        }
    }
    double Traced(double T) const { return Swell(T, C.Pull + 1.13, C.Pull + 2., C.Beat + .12, C.Part + .41); }
    double Arc(double T) const { return -1.3 + Ease(T, C.Pull + 1.23, C.Beat) * 2.54; }

    // What the hero meets in each land. T starts at its first picture. The left hand
    // does it, and light answers. Light holds what is drawn anew for each picture.
    void Canyon(double T, Actor &H, Mesh &Light) const
    {
        const double Blast = Swell(T, .88, 1.68, 2.03, 3.21), Search = sin(1.83 * T - .72);
        // A hand over the eyes against the storm.
        H.Reach = Ease(T, .93, 1.61) * (1. - .85 * Ease(T, 4.33, 5.86));
        H.Wrist = FRotator(-11., 4., -78.);
        H.Palm = H.Feet + V((44. + Blast * 13.) * Fit.Reach, -17. + 14. * Search - 2. * Fit.Broad, 229. + Fit.Face - 19. * Blast + 4. * Search);
        H.Left.Open = H.Reach;
        // Fine silk tears out of the webs and streams over the rim.
        FRandomStream R(314);
        for (int I = 0; I < 172; ++I)
        {
            const double D = R.FRandRange(-338., 918.);
            const double Across = FMath::Fmod(I * 291.4 + 259. * T + 292. * Ease(T, .96, 2.71), 1550.) - 775.;
            const double Height = R.FRandRange(8., 332.) + 23. * sin(T * 2.8 + I);
            const V P0 = Horizon + V(D, Across, Height);
            const double Size = R.FRandRange(2., 22.) * (1. + Blast);
            const Finish Dusty(I % 4 ? 0xffbc79 : 0xffecd2, 1., 0., .47 + Blast * .34);
            Light.Glow(P0, V(-.32, 1., .17 + .23 * sin(I + T)) * Size, Up * 1.71, Dusty);
        }
    }

    void Gauntlet(double T, Actor &H, const V &Eye, Mesh &Light) const
    {
        const double Reach = Ease(T, 1.94, 2.81), Press = Swell(T, 2.46, 3.19, 3.32, 4.31), Lift = Ease(T, 3.17, 4.97), Drag = sin(T * 2.9);
        H.Reach = Reach;
        H.Palm = H.Feet + V((64. + 21. * Press) * Fit.Reach, -37. - 19. * Press - 7. * Fit.Broad + 12. * Drag,
                            139. + Fit.Face + 86. * Lift - 17. * Press + 5. * Drag);
        H.Wrist = FRotator(-20. + 29. * Lift, -12., -67. + 34. * Lift);
        H.Left.Open = Reach * (1. - Press);
        H.Left.Pinch = Reach * Press;
        // Draw one of the gate threads out of the curtain. A plucked
        // wave runs up it as the gloved hand follows its recoil.
        const V Touch = FMath::Lerp(Horizon + V(608., -106., 158.), H.Palm, Reach);
        for (int S : {-1, 1})
        {
            V Last = Touch;
            for (int K = 1; K <= 31; ++K)
            {
                const double U = K / 31.;
                const double Wave = (U - 1.2 * (T - 2.86)) * 4.;
                const double Ring = exp(-Wave * Wave);
                const V Q = FMath::Lerp(Touch, Horizon + V(808., -71., S > 0 ? 405. : 1.), U) +
                            sin(U * UE_DOUBLE_PI) * V(-81., (26. + 47. * Ring) * sin(U * 9. - 4. * T), 18.);
                Fibre(Light, Last, Q, Eye, 4.6 + 4. * Ring, Finish(P.Silk, 1., 0., .71 + Ring));
                Last = Q;
            }
        }
        Light.Glow(Touch, Side * 29., Up * 29., Finish(0xe1fff5, 1., 0., .68 * Reach + .71 * Press));
    }

    void Snarl(double T, Actor &H, const V &Eye, Mesh &Light) const
    {
        const double Offer = Swell(T, 1.84, 2.66, 4.15, 5.47), Lock = Swell(T, 2.59, 3.29, 3.44, 3.92), Snap = Swell(T, 3.39, 3.91, 3.97, 4.83);
        H.Reach = Offer;
        H.Palm = H.Feet + V((57. + 42. * Lock - 31. * Snap) * Fit.Reach, -35. - 27. * Lock + 16. * Snap, 172. + Fit.Face - 54. * Lock + 14. * Snap);
        H.Wrist = FRotator(-24. + 35. * Snap, 6., -27. + 57. * Lock);
        H.Left.Fist = Offer * Lock;
        H.Left.Open = Offer * (1. - Lock);
        const double Loose = Ease(T, 3.49, 4.97);
        const double Shine = Swell(T, 1.34, 2.33, 4.22, 5.01);
        if (Shine < .01)
            return;
        const V Knot = Horizon + Meadow::Country::FateKnot - Up * 80.;
        for (int I = 0; I < 7; ++I)
        {
            V Last = Knot;
            for (int J = 1; J <= 39; ++J)
            {
                const double Vary = J / 39.;
                const double A = Vary * 11. + T * 4.1 + I * Turn / 7.;
                const double R = (83. - 69. * Lock) * sin(UE_DOUBLE_PI * Vary) + Vary * Loose * 367.;
                V Q = FMath::Lerp(Knot, H.Palm, Vary * (1. - .67 * Loose)) +
                      V(0., R * cos(A), R * sin(A) - 276. * Loose * Vary);
                Fibre(Light, Last, Q, Eye, 3.4, Finish(I % 3 ? P.Silk : 0xffc2a8, 1., 0., .71 * Shine));
                Last = Q;
            }
        }
    }

    void StarMap(double T, Actor &H, Mesh &Light) const
    {
        const double Down = Swell(T, 2.38, 3.13, 3.56, 4.94), Rise = Ease(T, 3.44, 5.27), Sweep = sin(2.7 * T);
        H.Reach = Swell(T, 2.26, 3.09, 5.1, 6.71);
        H.Palm = H.Feet + V(59. * Fit.Reach, -28. + 24. * Sweep, 163. - 137. * Down + 61. * Rise + Fit.Face * (1. - Down));
        H.Wrist = FRotator(-26., 0., -86. + 131. * Rise);
        H.Left.Open = H.Reach;
        H.Left.Spread = H.Reach * Down;
        // The star under the palm lights the compass, point by point.
        const V Center = Horizon + Meadow::Country::NorthDial;
        for (int I = 0; I < 8; ++I)
        {
            const double A = I * Turn / 8.;
            const V Ray(cos(A), sin(A), 0.), Tangent(-Ray.Y, Ray.X, 0.);
            const double Flare = Ease(T, 2.88 + I * .079, 3.23 + I * .079);
            const V Tip = Center + Ray * (I % 2 ? 83. : 143.);
            Light.Glow((Tip + Center) * .5 + Up, (Tip - Center) * .81, Tangent * 12., Finish(P.Silk, 1., 0., .83 * Flare));
            const double Flight = Ease(T, 3.48 + I * .09, 5.38 + I * .113);
            const V Q = FMath::Lerp(Tip, Horizon + Meadow::Country::NorthStar, Flight) +
                        sin(Flight * UE_DOUBLE_PI) * (Up * (124. + 91. * cos(I * 3.2)) + Side * 98. * sin(I));
            Light.Glow(Q + Up * 2., Side * 19., Up * 24., Finish(0xe4f6ff, 1., 0., Flare));
            Light.Glow(Q + Up * 2., Side * 5., Up * 51., Finish(P.Silk, 1., 0., Flare));
        }
    }

    void Beginning(double T, const Shot &Out, Actor &H, Mesh &Light) const
    {
        const double Cup = Swell(T, 1.16, 3.06, 3.72, 4.92), Offer = Ease(T, 3.51, 5.43), Exhale = Swell(T, 4.96, 5.64, 5.87, 7.31), Rest = Ease(T, 5.46, 8.73);
        H.Reach = Swell(T, .76, 2.14, 5.84, 8.39);
        // The palm goes with the advancing shoulder, in front of even a broad plate.
        const double Forward = 74. * Fit.Reach + (9. + 19. * Fit.Broad) * Cup;
        H.Palm = H.Feet + H.Sway + V(Forward, -29. + 19. * Cup - 17. * Exhale, 141. + Fit.Face + 21. * Cup + 68. * Offer - 49. * Rest);
        H.Wrist = FRotator(-26. + 31. * Offer, 10., 44. + 26. * Exhale);
        H.Left.Cradle = H.Reach * (1. - Offer);
        H.Left.Open = H.Reach * Offer;
        const V Halo = Horizon + Meadow::Country::OriginHalo;
        const V Across = (Out.Camera.Target - Out.Camera.Eye).Rotation().RotateVector(Side);
        if (Out.Cut == P.Parting + 2)
        {
            // A few loose threads drift on the far side of the road.
            // Keep the middle quiet behind the hand and the face.
            for (int I = 0; I < 6; ++I)
            {
                auto Drift = [&](double Y) {
                    return Horizon + V(-886. - 41. * I, Y,
                        219. + 18. * I + .28 * Y + (67. + I * 3.) * sin(.0047 * Y + T * .68 + I * .17));
                };
                V Last = Drift(-1200.);
                for (int J = 1; J <= 79; ++J)
                {
                    V Next = Drift(-1200. + J * 40.);
                    Fibre(Light, Last, Next, Out.Camera.Eye, I % 3 ? 2.6 : 4.8,
                          Finish(I % 3 ? 0x82b6ff : P.Silk, 1., 0., I % 3 ? .39 : .51));
                    Last = Next;
                }
            }
        }
        // All twenty-eight points become a single strand. It lifts from
        // the open palm, crosses the stairs and joins the first thread.
        const double Gather = Ease(T, .43, 2.61);
        const double Launch = Ease(T, 5.08, 7.28);
        // Resolve the points individually while the hand passes the face.
        const double Size = .69 + .31 * Ease(T, 4.47, 5.21);
        const V Seed = FMath::Lerp(H.Palm + Up * 17., Halo, Launch) + Up * (184. * sin(Launch * UE_DOUBLE_PI));
        for (int I = 0; I < 28; ++I)
        {
            const double A = Turn * I / 28. + 2. * T;
            const double Radius = (1. - Gather) * (213. + 28. * (I % 4)) + 9. + 4. * sin(A * 3.);
            const V Q = Seed + V(sin(A * 2.) * .64, cos(A), sin(A)) * Radius;
            Light.Glow(Q, Across * (4.5 * Size), Up * (6. * Size), Finish(I % 3 ? P.Silk : 0xb6e3ff, 1., 0., .36));
        }
        Light.Glow(Seed, Across * (26. * Size), Up * (26. * Size), Finish(P.Silk, 1., 0., .47 * Gather * Size));
        for (int I = 0; I < 28; ++I)
        {
            const double A = Turn * I / 28.;
            const V Radial(0., cos(A), sin(A));
            const double Lit = Ease(T, 4.63 + I * .079, 5.21 + I * .079);
            const double D = 237. + 6. * sin(A * 5. - T * 2.6);
            Light.Glow(Halo + Radial * D - Ahead * 8., Radial * (63. + 46. * sin(A * 3. + T)), (Radial ^ Ahead) * 9.,
                       Finish(P.Silk, 1., 0., .98 * Lit));
        }
    }

    // A length of fine light. Its visible width stays perpendicular to
    // the run of thread, even when the camera comes in at a low angle.
    static void Fibre(Mesh &M, V A, V B, V Eye, double Width, Finish Dye)
    {
        const V Across = ((B - A) ^ (Eye - A)).GetSafeNormal();
        M.Glow((A + B) * .5, (B - A) * 1.08, Across * Width, Dye);
    }

    // The loose end remains with the palm through the gesture. It draws
    // a constellation, snaps into loose fibres, or joins the last socket.
    void Strand(double T, const Shot &Out)
    {
        const Actor &Hero = Out.Hero;
        const bool Snap = C.Patterns == 16;
        const double Light = Snap ? Swell(T, C.Beat - .88, C.Beat - .21, C.Beat, C.Beat + .89) :
            C.Patterns == 22 || C.Patterns == 28 ? Ease(Hero.Reach, .86, 1.) * Ease(T, C.Pull + 1., C.Pull + 2.) : 0.;
        Motes->SetVisibility(Light > .01);
        if (Light <= .01)
            return;
        const V End = C.Patterns == 28 ? V(368., 553., 781.) : V(447., 0., 368.);
        const V Start = Snap ? V(402., 364., 97.) : Hero.Palm + V(5., 0., 5.);
        const double Break = Snap ? Ease(T, C.Beat, C.Beat + .93) : 0.;
        const FRotator View = (Out.Camera.Target - Out.Camera.Eye).Rotation();
        const V Across = View.RotateVector(Side), High = View.RotateVector(Up);
        FRandomStream Seed(53);
        Mesh M(false);
        for (int I = 0; I < (Snap ? 11 : 4); ++I)
        {
            const V Drift = Seed.VRand() * (Break * 187.);
            V Last = Start;
            for (int K = 1; K <= 32; ++K)
            {
                const double U = K / 32.;
                const double Radius = sin(U * UE_DOUBLE_PI) * (Snap ? 61. : 16.);
                const double A = 8. * U + 1.6 * I - T * 2.9;
                const V Point = FMath::Lerp(Start, End, U) + Radius * V(-1. + cos(A), sin(A), -.5 + cos(A));
                const double Glint = .47 + .28 * cos(U * 12. - T * 6. + I);
                const Finish Dye(P.Silk, 1., 0., Glint * Light * (Snap ? 1.6 : 1.));
                const V Center = (Point + Last) * .5 + Drift - Ahead * Break * (477. + 42. * sin(K));
                const V Width = ((Point - Last) ^ (Center - Out.Camera.Eye)).GetSafeNormal() * 1.4;
                M.Glow(Center, (Point - Last) * .85 - Ahead * (Break * 19.), Width, Dye);
                if (K % 5 == 0)
                    M.Glow(Center, Across * 4., High * 4., Dye);
                Last = Point;
            }
        }
        M.Apply(Motes, Motes->GetMaterial(0));
    }

    void Dress(double Now, Shot &Out) override
    {
        const bool Away = Now < 0.;
        const double T = Away ? 0. : Lines.Story(Now);
        const bool Beyond = !Away && T >= C.Land, Open = !Away && Out.Cut >= P.Parting;
        Actor &Hero = Out.Hero;
        Hero.Gear = &Costume;
        Out.Sky = Beyond;
        Machine.Show(!Beyond);
        for (auto *Part : Country)
            Part->SetVisibility(Open);
        if (Beacon)
        {
            const double Power = C.Patterns == 22 ? 5.1e5 : C.Patterns == 16 ? 2.4e5 : 2.95e5;
            Beacon->SetVisibility(Open);
            Beacon->SetIntensity(Power * Ease(T, C.Part, C.Land + 1.) * (.92 + .08 * sin(T * 2.5)));
        }
        const Haul Cord = Pulled(T);
        Hand(T, Hero, Cord);
        if (!Beyond)
        {
            const double Woven = Passed(T);
            Strand(T, Out);
            Machine.Turn({Away ? -Now : T, Woven, Woven / C.Passes, Ease(T, C.Part, C.Land), Cord.Load + .41 * Cord.Hold, Cord.Handle}, Out.Camera);
            return;
        }
        Mesh Light(false);
        const double Age = T - C.Land;
        Hero.Left = {};
        if (C.Patterns == 4)
            Canyon(Age, Hero, Light);
        else if (C.Patterns == 8)
            Gauntlet(Age, Hero, Out.Camera.Eye, Light);
        else if (C.Patterns == 16)
            Snarl(Age, Hero, Out.Camera.Eye, Light);
        else if (C.Patterns == 22)
            StarMap(Age, Hero, Light);
        else
            Beginning(Age, Out, Hero, Light);
        Motes->SetVisibility(Light.FirstVertex() > 0);
        if (Light.FirstVertex() > 0)
            Light.Apply(Motes, Motes->GetMaterial(0));
    }
};
} // namespace

static const Billing WildsBilling(TEXT("ThreadWilds"), TEXT("The Thread Wilds"), TEXT("A thread stirs in the Loom."),
                                  []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Weaving, ESPMode::ThreadSafe>(Wilds); });
static const Billing FrontierBilling(TEXT("WovenFrontier"), TEXT("The Woven Frontier"), TEXT("The shuttles quicken."),
                                     []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Weaving, ESPMode::ThreadSafe>(Frontier); });
static const Billing TangleBilling(TEXT("Unraveling"), TEXT("The Unraveling"), TEXT("The threads pull tight."),
                                   []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Weaving, ESPMode::ThreadSafe>(Tangle); });
static const Billing DesignBilling(TEXT("GrandDesign"), TEXT("The Grand Design"), TEXT("Stars gather in the cloth."),
                                   []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Weaving, ESPMode::ThreadSafe>(Design); });
static const Billing FinalBilling(TEXT("FinalWeave"), TEXT("The Final Weave"), TEXT("One thread remains."),
                                  []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Weaving, ESPMode::ThreadSafe>(Final); });
} // namespace Cinema
