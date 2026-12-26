#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "LoomScore.h"
#include "LoomWorks.h"
#include "QuestLandscape.h"
#include "QuestTerrainArt.h"

namespace Cinema
{
namespace
{
const V Ahead(1., 0., 0.), Side(0., 1., 0.), Up(0., 0., 1.);
const V Horizon(920., 0., 0.);
constexpr double Turn = UE_DOUBLE_PI * 2.;

struct Passage
{
    LoomCues Music;
    int Zone, Sub;
    uint32 Silk, Air;
    const TCHAR *Name;
    double Arrive, Speed, Pace, Cycles;
};
const Passage Wilds{{4, 5.65, 9.65, 10.85, 13.45, 18.6, 4, {}}, 31, 4, 0xffaa50, 0xb57478, TEXT("Thread Wilds"), 3.47, 151., 221., 7.5};
const Passage Frontier{{8, 4.8, 8.4, 9.12, 11.72, 16.46, 6, {}}, 37, 3, 0x76eed9, 0x448886, TEXT("Woven Frontier"), 2.93, 228., 274., 11.};
const Passage Tangle{{16, 4.92, 9.27, 11.7, 15., 20.7, 5, {}}, 41, 3, 0xff7195, 0x8c3c6b, TEXT("The Unraveling"), 3., 168., 232., 10.5};
const Passage Design{{22, 6.4, 11.94, 13.1, 16.1, 22.1, 4, {}}, 45, 5, 0x7dcfff, 0x4679c8, TEXT("Grand Design"), 4.23, 103., 198., 8.};
const Passage Final{{28, 7.4, 14.3, 17.1, 21.48, 28.95, 8, {}}, 50, 1, 0xffc975, 0x697dc3, TEXT("Final Weave"), 4.76, 117., 144., 9.5};

// Walk into the pattern the hero has woven. The vision ends at the
// card. Access to the real road still depends on rank and Ascension.
struct Weaving final : Film
{
    explicit Weaving(const Passage &Scene) : P(Scene), C(P.Music) {}
    const Passage &P;
    LoomCues C;
    TOptional<Measure> Body;
    Meadow::Outfit Costume;
    LoomWorks Machine;
    Mesh Ground{false}, Sky{false}, Dust{false}, Mist{false};
    TArray<UProceduralMeshComponent *> Country;
    UProceduralMeshComponent *Motes{};

    UPointLightComponent *Beacon{};

    double Length() const override { return C.End; }
    const TCHAR *Title() const override { return P.Name; }
    double TitleAt() const override
    {
        // Keep the title clear of the helmet in the close shots.
        const double Delay = C.Patterns == 28 ? 5.18 : C.Patterns == 22 || C.Patterns == 16 ? 3.73 : 2.24;
        return C.Land + Delay;
    }
    TConstArrayView<Caption> Captions() const override { return {}; }
    void Cast(const Role &Part) override
    {
        // Quest can equip loot during the shot. Keep the outfit with
        // which this hero walked in until we return control.
        Costume = Part.Now;
        Body.Emplace(Costume.Body);
    }

    double Left(double T) const
    {
        const double Brake = .91, Remain = FMath::Max(0., P.Arrive - T);
        return P.Speed * (Remain > Brake ? Remain - Brake * .5 : .5 * Remain * Remain / Brake);
    }
    // Integrate a short acceleration and its reverse. The stride clock
    // and the shoe sounds both use this distance, right across the cut.
    double Travel(double T, double &Walk) const
    {
        constexpr double Ramp = .56;
        const double Duration = P.Cycles * Actor::StepLength / P.Pace + Ramp;
        const double Time = FMath::Clamp(T - C.Part - (C.Patterns == 28 ? .34 : .04), 0., Duration);
        const double Leg = FMath::Min(Time, Duration - Time);
        Walk = FMath::Min(Leg / Ramp, 1.);
        const double Run = Leg < Ramp ? .5 * Leg * Walk : Leg - .5 * Ramp;
        return Time < Duration * .5 ? Run * P.Pace : P.Cycles * Actor::StepLength - Run * P.Pace;
    }

    void Cross(double T, Actor &Hero) const
    {
        const double D = Travel(T, Hero.Walk);
        Hero.Feet.X += D;
        Hero.Steps += D / Actor::StepLength;
        const double Step = Hero.Walk * sin(Hero.Steps * Turn);
        const double Push = Swell(T, C.Part - .28, C.Part + .18, C.Part + .35, C.Part + .98);
        const double Run = Hero.Walk * P.Pace / 225.;
        const double Wind = sin(T * 3.7);
        Hero.Sway += V(8. * Run + 7. * Push, 3.3 * Step, -8. * Push - 3. * Step * Step);
        Hero.Breath += .64 * Wind * Run - .84 * Push;
        Hero.Lean += 9. * Run + 12. * Push;
        Hero.Bank += 5. * Step;
        Hero.Shrug += 2. * Step + Push * 3.;
        Hero.Twist += 9. * Step;
        Hero.Look += Ease(T, C.Part + .6, C.Land) * 12. * sin(1.64 * T);
        Hero.Nod += 12. * Push + 5. * Step + 6. * Run;
    }

    // Close on the traveller as the beam retracts. Keep the shoulders
    // between the two folds until both feet have crossed the threshold.
    void Opening(double T, Shot &Out) const
    {
        const double U = Ease(T, C.Part - .37, C.Land);
        const V Start = C.Patterns == 28 ? V(-1293., 0., 207.) : C.Patterns == 8 ? V(-942., -379., 117.) :
                        C.Patterns == 22 ? V(-651., 0., 454.) : V(-764., 264., 246.);
        const double Arc = C.Patterns == 16 ? -11. : C.Patterns == 22 ? 12. : C.Patterns == 8 ? 6. : 0.;
        const double View = C.Patterns == 28 || C.Patterns == 8 ? 74. : 63.;
        const double Sign = C.Patterns == 8 || C.Patterns == 22 ? -1. : 1.;
        const V Feet = Out.Hero.Feet;
        Out.Camera = {FMath::Lerp(Start, Feet + V(-361., Sign * 171., 176.), U),
                      FMath::Lerp(V(470., 0., C.Patterns == 28 ? 385. : 302.), Feet + V(330., 0., 154.), U),
                      FMath::Lerp(View, 63., U), 0., 9., Arc * (1. - U)};
    }

    void Draft() override
    {
        ParallelFor(3, [&](int I) {
            if (I == 0)
                Machine.Draft(C.Patterns, P.Silk);
            else if (I == 1)
            {
                Meadow::Country::Build(Ground, Sky, Dust, Mist, P.Zone, P.Sub);
                // Continue the painted sky around the sides of the set
                // for the reverse angles on the hand and face.
                Sky.Reshape([](V A) {
                    if (A.X > 4800. && FMath::Abs(A.Y) > 3050.)
                    {
                        const double U = (FMath::Abs(A.Y) - 3050.) / 8383.;
                        const double Angle = FMath::Lerp(.555, UE_DOUBLE_PI, U);
                        A.X = 5788. * cos(Angle);
                        A.Y = FMath::Sign(A.Y) * 5788. * sin(Angle);
                    }
                    return A;
                });
                // A few more stones under the back of the new path for
                // the low crossing shot, clear of the floor in the hall.
                for (int Row = 0; Row < 2; ++Row)
                    for (int J = -6; J <= 6; ++J)
                        Meadow::Terra::Paver(Ground, V(-524. - Row * 116., J * 108., -9.), 57.8, 53.8, 0x302841);
                // The hem meets the foot of the battle path. Flatten
                // just the near bank of the dunes under the roller.
                if (C.Patterns == 4)
                    Ground.Reshape([](V A) {
                        A.Z -= FMath::Max(0., A.Z + 3.) * Ease(-A.X, 112., 349.) * (1. - Ease(FMath::Abs(A.Y), 79., 211.));
                        return A;
                    });
            }
            else
            {
                for (double Distance = 22.; Distance < Left(0.); Distance += Actor::StepLength * .5)
                {
                    double A = 0., B = P.Arrive;
                    for (int N = 0; N < 18; ++N)
                    {
                        const double Mid = (A + B) * .5;
                        if (Left(Mid) > Distance) A = Mid;
                        else B = Mid;
                    }
                    C.Feet.Add(A);
                }
                double Walk = 0.;
                for (double D = Actor::StepLength * .5; D < P.Cycles * Actor::StepLength; D += Actor::StepLength * .5)
                {
                    double A = C.Part, B = C.End;
                    for (int N = 0; N < 18; ++N)
                    {
                        const double Mid = (A + B) * .5;
                        if (Travel(Mid, Walk) < D) A = Mid;
                        else B = Mid;
                    }
                    C.Feet.Add(A);
                }
                LoomScore(Sound, C);
            }
        });
    }
    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        Machine.Raise(Stage);
        FTransform Place(Horizon);
        Country.Add(Stage.Put(Ground, Paint::Living, true, Place));
        Country.Add(Stage.Put(Sky, Paint::Solid, false, Place));
        Country.Add(Stage.Put(Dust, Paint::Living, false, Place));
        Country.Add(Stage.Put(Mist, Paint::Glow, false, Place));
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

    // Swing into the cord with the left shoulder leading. The hand closes
    // above the eyes. The weight comes down before the arm finishes the pull.
    LoomWorks::Motion Draw(double T, Actor &Hero) const
    {
        const double Stride = Left(T) / Actor::StepLength;
        Hero.Gear = &Costume;
        Hero.Feet = -Ahead * Left(T);
        Hero.Steps = 100. - Stride;
        Hero.Walk = Ease(P.Arrive - T, 0., .76);
        Hero.Stow = 1.;
        const double Beat = sin(Hero.Steps * Turn) * Hero.Walk;
        const double Grip = C.Pull - 1.28;
        const double Take = Ease(T, Grip - 1., Grip), Load = Swell(T, Grip - .32, Grip + .34, Grip + .46, C.Pull);
        const double Heave = Ease(T, Grip + .45, C.Pull);
        const double Hold = Heave * (1. - Ease(T, C.Pull + .25, C.Pull + 1.56));
        const double Release = Ease(T, C.Pull + .23, C.Pull + .87);
        const double Drawn = Take * (1. - Release);
        const double After = FMath::Max(0., T - C.Pull);
        const double Shock = sin(After * 10.) * exp(-After * 3.8);
        const double Catch = Swell(T, C.Beat - .1, C.Beat + .42, C.Beat + .53, C.Part + .6);
        const double Awed = Ease(T, C.Pull + .28, C.Pull + 1.72);
        const double Rise = Ease(T, C.Part, C.Land);
        const double Shiver = Load * sin(T * 31.) * sin(T * 17.);
        const double Breath = sin(T * 2.65);
        Hero.Lean = 5. * Hero.Walk + 9. * Drawn - 13. * Load + 16. * Hold + 8. * Shock - 7. * Catch;
        Hero.Breath = .58 * Breath + .8 * Load - Hold - Catch;
        Hero.Sway = V(9. * Drawn - 13. * Hold - 7. * Catch + 1.4 * Breath,
                      3. * Beat - 7. * Drawn + 10. * Hold + 2. * sin(T * 1.71),
                      -2. * Beat * Beat - 19. * Hold - 6. * Shock - 8. * Catch + Shiver);
        Hero.Twist = 13. * Drawn - 29. * Hold + 8. * sin(1.46 * T) * Awed;
        Hero.Bank = 3. * Beat - 6. * Drawn + 14. * Hold + 4. * Catch;
        Hero.Shrug = 4. * Drawn + 3. * Load - 7. * Hold + 2. * Shiver;
        Hero.Nod = -8. - 11. * Load + 27. * Hold - 8. * Awed + 7. * Rise + 2. * Breath;
        Hero.Tip = -5. * Load + 7. * Hold + 3. * sin(T * 1.3);
        const double Pass = FMath::Clamp((T - C.Pull) / (C.Beat - C.Pull), 0., 1.) * C.Passes;
        double Track = -cos(UE_DOUBLE_PI * Pass) * Awed * (1. - Ease(T, C.Beat, C.Part));
        Hero.Look = -14. * Take * (1. - Awed) + 23. * Track;
        Hero.Eyes = FVector2D(.6 * Track - .41 * Drawn, .29 + .37 * Load - .78 * Hold);
        Hero.Lids = FMath::Max(Swell(T, Grip - .6, Grip - .49, Grip - .46, Grip - .34),
                               Swell(T, C.Pull - .22, C.Pull, C.Pull + .09, C.Pull + .32));
        // The grip snaps back up only after the palm lets go.
        const double Drop = Heave * (1. - Ease(T, C.Pull + .69, C.Pull + 1.64));
        V GripAt(57. * Body->Reach - 25. * Drop, -32. - 7. * Body->Broad - 4. * Load,
                 211. + Body->Taller - 91. * Drop - 8. * Load - 4. * Shock + Shiver);
        GripAt.Z += 412. * Ease(T, C.Pull + 1.31, C.Pull + 3.31);
        Hero.Reach = Drawn;
        Hero.Palm = GripAt + V(-11., 2., -13.) * Release;
        Hero.Wrist = FRotator(4., -12., 15. + 14. * Hold);
        if (C.Patterns == 8)
        {
            // Carry the last stride into the pull. Duck the first two
            // throws, then follow the shuttle up on the balls of the feet.
            const double Rush = Hero.Walk;
            const double Stop = Swell(T, P.Arrive - .59, P.Arrive, P.Arrive + .08, Grip);
            const double Duck = Swell(T, C.Pull + .37, C.Pull + .97, C.Pull + 1.11, C.Pull + 2.18);
            Hero.Lean += Rush * 9. + Stop * 18. + Duck * 15.;
            Hero.Sway += V(10. * Rush + 14. * Stop + Duck * 9., -8. * Duck, -7. * Stop - 13. * Duck);
            Hero.Bank += 7. * Beat - Duck * 12.;
            Hero.Twist += 9. * Beat + Duck * 12.;
            Hero.Breath += sin(T * 7.) * Rush;
            Hero.Nod -= 11. * Stop + 9. * Duck;
        }
        else if (C.Patterns == 16)
        {
            // One thread catches. Step back twice as the tension lets go.
            const double Snare = Swell(T, C.Beat - 1.37, C.Beat - .12, C.Beat, C.Beat + .26);
            const double Flinch = Swell(T, C.Beat - .12, C.Beat + .28, C.Beat + .36, C.Beat + 1.33);
            const double Back = Ease(T, C.Beat + .01, C.Beat + 1.29);
            const double Guard = Swell(T, C.Beat - .16, C.Beat + .35, C.Beat + .89, C.Part + .37);
            Hero.Walk += Swell(T, C.Beat, C.Beat + .25, C.Beat + 1., C.Beat + 1.41);
            Hero.Feet -= Ahead * (Actor::StepLength * Back);
            Hero.Steps -= Back;
            Hero.Lean += 14. * Snare - 21. * Flinch + 12. * Guard;
            Hero.Twist -= 8. * Snare + 14. * Guard;
            Hero.Bank += 13. * Flinch;
            Hero.Nod += 15. * Guard;
            Hero.Sway += V(11. * Snare - 18. * Flinch, 12. * Flinch, -11. * Guard);
            Hero.Lids = FMath::Max(Hero.Lids, Swell(T, C.Beat - .12, C.Beat + .07, C.Beat + .48, C.Beat + .89));
            Hero.Reach += Guard;
            const V Palm(43. * Body->Reach, -26. + 23. * Flinch, 161. + Body->Face + 34. * Flinch);
            Hero.Palm = FMath::Lerp(Hero.Palm, Hero.Feet + Palm, Ease(T, C.Pull + 1., C.Pull + 2.));
            Hero.Wrist.Roll -= 72. * Guard;
        }
        else if (C.Patterns == 22)
        {
            // Look down at the compass underfoot, then draw its arc in
            // the air. The same arc comes out of the cloth in stars.
            const double Search = Swell(T, .4, P.Arrive - .7, P.Arrive - .47, Grip);
            const double Trace = Swell(T, C.Pull + 1.13, C.Pull + 2., C.Beat + .12, C.Part + .41);
            const double Angle = -1.3 + Ease(T, C.Pull + 1.23, C.Beat) * 2.54;
            Hero.Sway += V(4. * Search + 7. * Trace, 7. * Trace * sin(Angle), 3. * Trace);
            Hero.Nod += 32. * Search - 11. * Trace * cos(Angle);
            Hero.Twist += 19. * Trace * sin(Angle);
            Hero.Bank += 8. * Trace * sin(Angle);
            Hero.Look = FMath::Lerp(Hero.Look, 29. * sin(Angle), Trace);
            Hero.Reach += Trace;
            const V Palm(58. * Body->Reach, -26. + 39. * sin(Angle), 170. + Body->Face + 54. * cos(Angle));
            Hero.Palm = FMath::Lerp(Hero.Palm, Palm, Ease(T, C.Pull + .87, C.Pull + 1.13));
            Hero.Wrist.Roll += 26. * Trace * sin(Angle);
        }
        else if (C.Patterns == 28)
        {
            // It takes the hero's whole weight to set the last pattern.
            // Hang on the line until it moves, then come up in two attempts.
            const double Down = Ease(T, C.Pull - .17, C.Pull + .72);
            const double Falter = Swell(T, C.Pull + 1.96, C.Pull + 2.51, C.Pull + 2.6, C.Pull + 3.12);
            const double Stand = Ease(T, C.Pull + 3.16, C.Pull + 4.58);
            const double Bow = Swell(T, C.Pull + .1, C.Pull + .96, C.Pull + 1.38, C.Pull + 3.53);
            const double Lift = Swell(T, C.Beat - .42, C.Beat + .68, C.Part - .32, C.Part + 1.47);
            Hero.Kneel = Down - Stand - .24 * Falter;
            Hero.Gather = .35 * Hero.Kneel;
            Hero.Sway += V(14. * Bow + 7. * Falter, 9. * Hero.Kneel, 8. * Hold - 3. * Bow);
            Hero.Nod += 32. * Bow - 8. * Lift + 12. * Hero.Walk;
            Hero.Lean += 15. * Bow + 9. * Falter + 4. * Hero.Walk;
            Hero.Bank -= 8. * Hero.Kneel;
            Hero.Shrug -= 5. * Bow;
            Hero.Breath += Hero.Kneel * sin(5.2 * T);
            Hero.Lids = FMath::Max(Hero.Lids, Swell(T, C.Pull + .44, C.Pull + .77, C.Pull + 1.44, C.Pull + 2.));
            Hero.Look = Hero.Look * (1. - Bow) + 17. * Lift;
            const double Bless = Swell(T, C.Beat - .83, C.Beat + .93, C.Beat + 1.18, C.Part + .56);
            Hero.Reach += Bless;
            const V Palm(76. * Body->Reach, -24. + 13. * Lift, 163. + Body->Taller + 43. * Lift);
            Hero.Palm = FMath::Lerp(Hero.Palm, Palm, Ease(T, C.Pull + 1., C.Pull + 2.));
            Hero.Wrist.Roll += 58. * Bless;
        }
        return {T, Pass, Pass / C.Passes, Rise, Load + .41 * Hold, GripAt};
    }

    void FirstThread(double T, Shot &Out) const
    {
        Lens &Cam = Out.Camera;
        const Actor &Hero = Out.Hero;
        if (T < 3.28)
        {
            // Follow the boots out from under the spindles.
            Out.Cut = 1;
            double U = Ease(T, -.8, 4.2);
            Cam = {V(-1050. - 166. * U, -453. + 587. * U, 64. + 144. * U), V(340., 0., 264. + 130. * U), 68., 0., 8.};
        }
        else if (T < C.Pull + .73)
        {
            // Keep the shoulder, fist and cord in the same plane.
            Out.Cut = 2;
            const double U = Ease(T, 3.28, C.Pull + .9);
            Cam = {V(312. - 22. * U, 93. + 126. * U, 231. - 83. * U),
                   V(21., -13., 192. + Body->Face + Hero.Sway.Z * 1.5), 47., 0., 6.};
        }
        else if (T < C.Beat - 1.05)
        {
            Out.Cut = 3;
            const double U = Ease(T, C.Pull + .4, C.Beat - .64);
            const double Follow = -cos(UE_DOUBLE_PI * (T - C.Pull) / (C.Beat - C.Pull) * C.Passes);
            Cam = {V(-128. - U * 97., 468. - U * 315., 155. + U * 86.), V(400., 174. * Follow, 211. - U * 91.), 65., 0., 8.};
        }
        else if (T < C.Beat + .78)
        {
            Out.Cut = 7;
            const double U = Ease(T, C.Beat - 1.1, C.Beat + 1.1);
            Cam = {V(205. - U * 33., 111. - U * 64., 183. + 22. * U),
                   V(11., 0., 206. + Body->Face + Hero.Sway.Z), 37., 0., 4.5};
        }
    }
    void Running(double T, Shot &Out) const
    {
        Lens &Cam = Out.Camera;
        const Actor &Hero = Out.Hero;
        if (T < 2.65)
        {
            // Overtake the runner with room for the helmet and both boots.
            Out.Cut = 1;
            const double U = Ease(T, .11, 2.97);
            Cam = {Hero.Feet + V(-63. + 269. * U, 559. + 74. * U, 41. + 138. * U),
                   Hero.Feet + V(51., 0., 119. + Body->Taller * .5), 65., 0., 8.};
        }
        else if (T < C.Pull + .46)
        {
            Out.Cut = 2;
            const double U = Ease(T, 2.19, C.Pull + .93);
            Cam = {V(219. + U * 116., 251. - 183. * U, 196. - 73. * U),
                   V(26., -17., 184. + Body->Face + 1.53 * Hero.Sway.Z), 55., 0., 7., -4. * U};
        }
        else if (T < C.Beat - .13)
        {
            Out.Cut = 3;
            const double U = Ease(T, C.Pull, C.Beat);
            Cam = {V(-254. - 319. * U, 369. - 628. * U, 109. + 104. * U),
                   V(400., 0., 171. + 63. * U), 76., 0., 8., -4. + 7. * U};
        }
    }
    void LooseEnds(double T, Shot &Out) const
    {
        Lens &Cam = Out.Camera;
        const Actor &Hero = Out.Hero;
        if (T < 2.77)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.23, 3.5);
            Cam = {V(-588. - 284. * U, 534. - U * 212., 287. + 79. * U),
                   V(18., 0., 171. + 96. * U), 72., 0., 7., 9. - 6. * U};
        }
        else if (T < C.Pull + .79)
        {
            Out.Cut = 2;
            const double U = Ease(T, 2.56, C.Pull + .92);
            Cam = {V(219. + U * 59., 117. - U * 147., 253. - U * 98.),
                   V(25., -5., 195. + Body->Face + Hero.Sway.Z * 1.66), 49., 0., 5., -6. * U};
        }
        else if (T < C.Beat - .56)
        {
            Out.Cut = 3;
            const double U = Ease(T, C.Pull + .33, C.Beat);
            Cam = {V(-561. + 464. * U, -238. - 118. * U, 388. - 217. * U),
                   V(445., 0., 313. - U * 134.), 65. - 11. * U, 0., 8., -13. * U};
        }
        else if (T < C.Part - .2)
        {
            Out.Cut = 5;
            const double U = Ease(T, C.Beat, C.Part);
            Cam = {Hero.Feet + V(148. - U * 262., 552. + 39. * U, 143. - 63. * U),
                   Hero.Feet + V(72. - 51. * U, 0., 121. + Hero.Sway.Z), 66., 0., 6., 8. - 14. * U};
        }
    }
    void Compass(double T, Shot &Out) const
    {
        Lens &Cam = Out.Camera;
        const Actor &Hero = Out.Hero;
        if (T < 4.02)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.63, 4.47);
            Cam = {V(-417. + U * 184., 143. - U * 223., 993. - 394. * U),
                   V(-218. + 294. * U, 0., 24.), 69., 0., 11., 22. - 22. * U};
        }
        else if (T < C.Pull + .7)
        {
            Out.Cut = 2;
            const double U = Ease(T, 3.79, C.Pull + 1.21);
            Cam = {V(252. + 72. * U, 222. - 159. * U, 117. + 103. * U),
                   V(21., -14., 191. + Body->Face + 1.38 * Hero.Sway.Z), 51., 0., 5.};
        }
        else if (T < C.Beat - 2.68)
        {
            Out.Cut = 3;
            const double U = Ease(T, C.Pull, C.Beat - 2.);
            Cam = {V(-1146. + U * 217., -369. + 504. * U, 188. - 131. * U), V(541., 0., 385.), 73., 0., 10.};
        }
        else if (T < C.Part - .61)
        {
            Out.Cut = 5;
            const double U = Ease(T, C.Beat - 3., C.Part);
            Cam = {V(129. - 281. * U, -351. + 104. * U, 128. + 68. * U),
                   V(67. + 129. * U, 0., 187. + 63. * U), 60. + 14. * U, 0., 8.};
        }
    }
    void LastThread(double T, Shot &Out) const
    {
        Lens &Cam = Out.Camera;
        const Actor &Hero = Out.Hero;
        if (T < 3.97)
        {
            Out.Cut = 1;
            const double U = Ease(T, -.53, 4.86);
            Cam = {V(-1150. - 138. * U, -331. + U * 429., 882. - 661. * U), V(147., 0., 271. + 139. * U), 75., 0., 11.};
        }
        else if (T < C.Pull - .45)
        {
            Out.Cut = 2;
            const double U = Ease(T, 3.44, C.Pull);
            Cam = {V(214. - U * 63., 173. - U * 154., 141. + U * 63.),
                   V(22., -16., 187. + Body->Face + Hero.Sway.Z + U * 16.), 46., 0., 5.6};
        }
        else if (T < C.Pull + 2.1)
        {
            Out.Cut = 3;
            const double U = Ease(T, C.Pull - .64, C.Pull + 2.3);
            Cam = {V(227. - U * 238., 519. + 27. * U, 167. - 119. * U),
                   V(36., 0., 124. - Hero.Kneel * 33.), 58., 0., 5.6};
        }
        else if (T < C.Beat - 2.72)
        {
            Out.Cut = 5;
            const double U = Ease(T, C.Pull + 1.6, C.Beat - 2.2);
            Cam = {V(-151. - 338. * U, -332. + 154. * U, 52. + 94. * U),
                   V(347., 43., 146. + 181. * U), 71., 0., 9.};
        }
        else if (T < C.Beat + .56)
        {
            Out.Cut = 6;
            const double U = FMath::Clamp((T - C.Beat + 2.7) / 2.7, 0., 1.);
            Cam = {V(80. + 48. * U, -309. + 591. * U, 841. + 33. * U),
                   V(407., -398. + 820. * U, 760. + 14. * U), 67., 0., 7.};
        }
        else if (T < C.Part - .17)
        {
            Out.Cut = 7;
            const double U = Ease(T, C.Beat + .17, C.Part + .23);
            Cam = {V(247. + 36. * U, 165. - U * 134., 149. + 51. * U),
                   V(25., 0., 196. + Body->Face + Hero.Sway.Z), 42., 0., 4.7};
        }
    }
    // The loose end remains with the palm through the gesture. It draws
    // a constellation, snaps into loose fibres, or joins the last socket.
    void Strand(double T, const Shot &Out)
    {
        const Actor &Hero = Out.Hero;
        const bool Snap = C.Patterns == 16;
        const double Light = Snap ? Swell(T, C.Beat - .88, C.Beat - .21, C.Beat, C.Beat + .89) :
            C.Patterns == 22 || C.Patterns == 28 ? Ease(Hero.Reach, .62, 1.) * Ease(T, C.Pull + 1., C.Pull + 2.) : 0.;
        Motes->SetVisibility(Light > .01);
        if (Light <= .01) return;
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
    // A length of fine light. Its visible width stays perpendicular to
    // the run of thread, even when the camera comes in at a low angle.
    static void Fibre(Mesh &M, V A, V B, V Eye, double Width, Finish Dye)
    {
        const V Across = ((B - A) ^ (Eye - A)).GetSafeNormal();
        M.Glow((A + B) * .5, (B - A) * 1.08, Across * Width, Dye);
    }

    void Canyon(double T, Shot &Out, Mesh &Light) const
    {
        Actor &Hero = Out.Hero;
        const double Blast = Swell(T, .88, 1.68, 2.03, 3.21);
        const double Shield = Ease(T, .93, 1.61) * (1. - .85 * Ease(T, 4.33, 5.86));
        const double Search = sin(1.83 * T - .72);
        Hero.Sway += V(-14. * Blast + 4. * Search, -12. * Blast, -17. * Blast);
        Hero.Bank -= 14. * Blast + 3. * Search;
        Hero.Lean += 19. * Blast - 4. * Search;
        Hero.Shrug += 5. * Blast;
        Hero.Reach = Shield;
        Hero.Twist += 18. * Shield - 13. * Search;
        Hero.Look += 16. * Search + 13. * Blast;
        Hero.Nod += 18. * Blast - 5. * Search;
        Hero.Lids = .48 * Blast + .44 * Swell(T, 1.4, 1.54, 1.61, 1.87);
        Hero.Wrist = FRotator(-11., 4., -78.);
        Hero.Palm = Hero.Feet + V((44. + Blast * 13.) * Body->Reach, -17. + 14. * Search - 2. * Body->Broad,
                                 229. + Body->Face - 19. * Blast + 4. * Search);
        const double Sweep = 1. - exp(-.31 * T);
        if (T < 2.68)
            Out.Camera = {Hero.Feet + V(-83. + 559. * Sweep, -387. + 142. * Sweep, 102. + 73. * Sweep),
                          Hero.Feet + V(43., -12., 173. + 19. * Sweep), 54., 0., 8., -3. * Blast};
        else
        {
            Out.Cut = 9;
            Out.Camera = {Hero.Feet + V(-439. - 224. * Sweep, 389. - 269. * Sweep, 119. + 78. * Sweep),
                          Hero.Feet + V(581., 77., 142. + 54. * Sweep), 56., 0., 9.};
        }
        // Fine silk tears out of the webs and streams over the rim.
        FRandomStream R(314);
        for (int I = 0; I < 172; ++I)
        {
            const double D = R.FRandRange(-338., 918.);
            const double Across = FMath::Fmod(I * 291.4 + 259. * T + 292. * Ease(T, .96, 2.71), 1550.) - 775.;
            const double H = R.FRandRange(8., 332.) + 23. * sin(T * 2.8 + I);
            const V P0 = Horizon + V(D, Across, H);
            const double Size = R.FRandRange(2., 22.) * (1. + Blast);
            const Finish Dusty(I % 4 ? 0xffbc79 : 0xffecd2, 1., 0., .47 + Blast * .34);
            Light.Glow(P0, V(-.32, 1., .17 + .23 * sin(I + T)) * Size, Up * 1.71, Dusty);
        }
    }

    void Gauntlet(double T, Shot &Out, Mesh &Light) const
    {
        Actor &Hero = Out.Hero;
        const double Reach = Ease(T, 1.94, 2.81);
        const double Press = Swell(T, 2.46, 3.19, 3.32, 4.31);
        const double Lift = Ease(T, 3.17, 4.97);
        const double Drag = sin(T * 2.9);
        Hero.Sway += V(14. * Press, -8. * Reach + 5. * Drag, -14. * Press + 2. * Lift);
        Hero.Lean += 11. * Press - 9. * Lift;
        Hero.Twist += 19. * Reach - 12. * Lift;
        Hero.Look -= 26. * Reach + 9. * Drag;
        Hero.Nod += 17. * Press - 13. * Lift;
        Hero.Bank -= 14. * Press + 5. * Drag;
        Hero.Reach = Reach;
        Hero.Palm = Hero.Feet + V((64. + 21. * Press) * Body->Reach, -37. - 19. * Press - 7. * Body->Broad + 12. * Drag,
                                  139. + Body->Face + 86. * Lift - 17. * Press + 5. * Drag);
        Hero.Wrist = FRotator(-20. + 29. * Lift, -12., -67. + 34. * Lift);
        const double Move = 1. - exp(-.47 * T);
        if (T < 2.36)
            Out.Camera = {Hero.Feet + V(-539. + 83. * Move, -41. - 164. * Move, 104. + 23. * Move),
                          Hero.Feet + V(539., -98., 163.), 71., 0., 8., 6. * (1. - Move)};
        else
        {
            Out.Cut = 9;
            const double Arc = 1. - exp(-.48 * (T - 2.36));
            Out.Camera = {Hero.Feet + V(-254. - 312. * Arc, -311. + 142. * Arc, 148. - 22. * Arc),
                          Hero.Feet + V(61. + 64. * Arc, 69., 161. + 8. * Lift), 64., 0., 7.};
        }
        // Draw one of the gate threads out of the curtain. A plucked
        // wave runs up it as the gloved hand follows its recoil.
        const V Eye = Out.Camera.Eye;
        const V Touch = FMath::Lerp(Horizon + V(608., -106., 158.), Hero.Palm, Reach);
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

    void Snarl(double T, Shot &Out, Mesh &Light) const
    {
        Actor &Hero = Out.Hero;
        const double Offer = Swell(T, 1.84, 2.66, 4.15, 5.47);
        const double Lock = Swell(T, 2.59, 3.29, 3.44, 3.92);
        const double Snap = Swell(T, 3.39, 3.91, 3.97, 4.83);
        const double Back = Ease(T, 3.57, 4.28);
        Hero.Feet -= Ahead * (Actor::StepLength * .5 * Back);
        Hero.Steps -= .5 * Back;
        Hero.Walk += Swell(T, 3.54, 3.78, 4.06, 4.33);
        Hero.Sway += V(19. * Lock - 16. * Snap, 15. * Snap - 12. * Lock, -11. * Lock - 24. * Snap);
        Hero.Lean += 21. * Lock - 18. * Snap + 6. * Back;
        Hero.Twist += 27. * Lock - 24. * Snap - 8. * Back;
        Hero.Bank -= 14. * Lock - 17. * Snap;
        Hero.Nod += 22. * Lock - 12. * Snap;
        Hero.Lids = Swell(T, 3.47, 3.64, 3.81, 4.09);
        Hero.Look += 26. * sin(3.6 * T) * Offer;
        Hero.Reach = Offer;
        Hero.Palm = Hero.Feet + V((57. + 42. * Lock - 31. * Snap) * Body->Reach,
                                  -35. - 27. * Lock + 16. * Snap, 172. + Body->Face - 54. * Lock + 14. * Snap);
        Hero.Wrist = FRotator(-24. + 35. * Snap, 6., -27. + 57. * Lock);
        const double U = 1. - exp(-.5 * T);
        if (T < 2.37)
            Out.Camera = {Hero.Feet + V(-512., 189. + 61. * U, 283. - 106. * U),
                          Hero.Feet + V(499., 59., 142. + 24. * U), 72., 0., 9., 9. - U * 12.};
        else if (T < 3.81)
        {
            Out.Cut = 10;
            Out.Camera = {Hero.Feet + V(202. + 64. * Lock, -367., 163.), Hero.Feet + V(54., 12., 162.),
                          53., 0., 7., 6. * Lock - 7. * Snap};
        }
        else
        {
            Out.Cut = 9;
            const double Roll = 1. - exp(-.57 * (T - 3.81));
            Out.Camera = {Hero.Feet + V(-559. - Roll * 181., 187. + Roll * 119., 151. + 95. * Roll),
                          Hero.Feet + V(424., 141., 169.), 62. + 8. * Snap, 0., 9., -7. * Snap};
        }
        const double Loose = Ease(T, 3.49, 4.97);
        const double Shine = Swell(T, 1.34, 2.33, 4.22, 5.01);
        if (Shine < .01) return;
        const V Knot = Horizon + Meadow::Country::FateKnot - Up * 80.;
        for (int I = 0; I < 7; ++I)
        {
            V Last = Knot;
            for (int J = 1; J <= 39; ++J)
            {
                const double Vary = J / 39.;
                const double A = Vary * 11. + T * 4.1 + I * Turn / 7.;
                const double R = (83. - 69. * Lock) * sin(UE_DOUBLE_PI * Vary) + Vary * Loose * 367.;
                V Q = FMath::Lerp(Knot, Hero.Palm, Vary * (1. - .67 * Loose)) +
                      V(0., R * cos(A), R * sin(A) - 276. * Loose * Vary);
                Fibre(Light, Last, Q, Out.Camera.Eye, 3.4, Finish(I % 3 ? P.Silk : 0xffc2a8, 1., 0., .71 * Shine));
                Last = Q;
            }
        }
    }

    void StarMap(double T, Shot &Out, Mesh &Light) const
    {
        Actor &Hero = Out.Hero;
        const double Down = Swell(T, 2.38, 3.13, 3.56, 4.94);
        const double Rise = Ease(T, 3.44, 5.27);
        const double Trace = Swell(T, 2.26, 3.09, 5.1, 6.71);
        const double Sweep = sin(2.7 * T);
        Hero.Kneel = Down;
        Hero.Lean += 31. * Down - 7. * Rise;
        Hero.Twist += 12. * Down + 14. * Sweep * Trace;
        Hero.Sway += V(24. * Down, -11. * Down + 6. * Sweep, -5. * Down);
        Hero.Bank -= 14. * Down;
        Hero.Look += 17. * Trace * Sweep;
        Hero.Nod += 39. * Swell(T, 1.43, 2.94, 3.33, 4.59) - 13. * Rise;
        Hero.Reach = Trace;
        Hero.Palm = Hero.Feet + V(59. * Body->Reach, -28. + 24. * Sweep,
                                  163. - 137. * Down + 61. * Rise + Body->Face * (1. - Down));
        Hero.Wrist = FRotator(-26., 0., -86. + 131. * Rise);
        if (T < 3.61)
        {
            const double Tilt = Ease(T, -.53, 4.21);
            Out.Camera = {Hero.Feet + V(-341. + 362. * Tilt, -213. + 9. * Tilt, 467. + 159. * Tilt),
                          Hero.Feet + V(98. - Tilt * 68., 23., 36.), 67., 0., 8., 4. - 34. * Tilt};
        }
        else
        {
            Out.Cut = 9;
            const double Lift = 1. - exp(-.63 * (T - 3.61));
            Out.Camera = {Hero.Feet + V(-394. - 224. * Lift, 159. + 18. * Lift, 92. + 128. * Lift),
                          Hero.Feet + V(264. + 157. * Lift, 61., 84. + 87. * Rise), 59., 0., 9.};
        }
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

    void Beginning(double T, Shot &Out, Mesh &Light) const
    {
        Actor &Hero = Out.Hero;
        const double Cup = Swell(T, 1.16, 3.06, 3.72, 4.92);
        const double Offer = Ease(T, 3.51, 5.43);
        const double Exhale = Swell(T, 4.96, 5.64, 5.87, 7.31);
        const double EaseBack = Ease(T, 5.46, 8.73);
        Hero.Twist += 5. * Cup + 12. * Offer - 17. * EaseBack;
        Hero.Lean += 12. * Cup + 7. * Exhale - 6. * EaseBack;
        Hero.Sway += V(9. * Cup + 14. * Exhale - 4. * EaseBack, -11. * Cup + 7. * Exhale, -11. * Cup - 9. * Exhale);
        Hero.Shrug += 3.4 * Cup - 7. * Exhale;
        Hero.Bank -= 13. * Cup - 5. * Exhale;
        Hero.Nod += 28. * Cup - 17. * Offer + 12. * EaseBack;
        Hero.Look -= 26. * Cup;
        Hero.Breath += .8 * Cup - 1.2 * Exhale;
        Hero.Reach = Swell(T, .76, 2.14, 5.84, 8.39);
        // Carry the palm with the advancing shoulder. The gauntlet
        // must stay in front of even a broad plate on the loaded foot.
        const double Forward = 74. * Body->Reach + (9. + 19. * Body->Broad) * Cup;
        Hero.Palm = Hero.Feet + Hero.Sway + V(Forward, -29. + 19. * Cup - 17. * Exhale,
                                             141. + Body->Face + 21. * Cup + 68. * Offer - 49. * EaseBack);
        Hero.Wrist = FRotator(-26. + 31. * Offer, 10., 44. + 26. * Exhale);
        const double U = 1. - exp(-.37 * T);
        const V Halo = Horizon + Meadow::Country::OriginHalo;
        if (T < 2.04)
            Out.Camera = {Hero.Feet + V(-619. + 189. * U, -127. - 154. * U, 143. + 71. * U),
                          Hero.Feet + V(318. - 128. * U, 0., 139.), 62., 0., 8.};
        else if (T < 4.81)
        {
            Out.Cut = 10;
            const double TurnIn = Ease(T, 1.67, 5.23);
            Out.Camera = {Hero.Feet + V(318. - 29. * TurnIn, -139. + 86. * TurnIn, 131. + 37. * TurnIn),
                          Hero.Feet + V(33., -8., 173. + Body->Face + 14. * Offer), 54., 0., 7.};
        }
        else
        {
            Out.Cut = 9;
            const double Crane = Ease(T, 4.18, 8.55);
            Out.Camera = {Hero.Feet + V(-482. - 539. * Crane, 131. + 91. * Crane, 119. + 252. * Crane),
                          Hero.Feet + V(397. + 518. * Crane, 49., 171. + 84. * Crane), 58. + 11. * Crane, 0., 10.};
        }
        const V Across = (Out.Camera.Target - Out.Camera.Eye).Rotation().RotateVector(Side);
        if (Out.Cut == 10)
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
        const V Seed = FMath::Lerp(Hero.Palm + Up * 17., Halo, Launch) + Up * (184. * sin(Launch * UE_DOUBLE_PI));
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

    void Beyond(double T, Shot &Out)
    {
        Out.Cut = 8;
        Mesh Light(false);
        const double Age = T - C.Land;
        if (C.Patterns == 4) Canyon(Age, Out, Light);
        if (C.Patterns == 8) Gauntlet(Age, Out, Light);
        if (C.Patterns == 16) Snarl(Age, Out, Light);
        if (C.Patterns == 22) StarMap(Age, Out, Light);
        if (C.Patterns == 28) Beginning(Age, Out, Light);
        Motes->SetVisibility(Light.FirstVertex() > 0);
        if (Light.FirstVertex() > 0)
            Light.Apply(Motes, Motes->GetMaterial(0));
    }

    void Play(double Now, Shot &Out) override
    {
        const bool Away = Now < 0.;
        const double T = FMath::Max(Now, 0.);
        const bool Land = T >= C.Land;
        Machine.Show(!Land);
        for (auto *Part : Country)
            Part->SetVisibility(T >= C.Part);
        Mood &L = Out.Light;
        // On the low run to the gate, cross-light the race. Otherwise the
        // shadow of a bearing falls all the way down the far causeway.
        L.SunYaw = C.Patterns == 8 ? 97. : 51.;
        L.SunPitch = -32.;
        L.SunTint = Finish(0xffd6a6).Color;
        if (C.Patterns == 8) L.SunTint = Finish(0xffe5ae).Color;
        if (C.Patterns == 16) L.SunTint = Finish(0xff9583).Color;
        if (C.Patterns == 22) L.SunTint = Finish(0xabc6ff).Color;
        const double Dawn = Ease(T, C.Part, C.Land + 1.);
        if (Beacon)
        {
            const double Power = C.Patterns == 22 ? 5.1e5 : C.Patterns == 16 ? 2.4e5 : 2.95e5;
            Beacon->SetVisibility(T >= C.Part);
            Beacon->SetIntensity(Power * Dawn * (.92 + .08 * sin(T * 2.5)));
        }
        L.Sun = 2.94 + 1.2 * Dawn - (C.Patterns == 28 ? 1.54 * Swell(T - C.Land, 1.58, 2.04, 4.81, 5.19) : 0.);
        L.Sky = .86;
        L.RimTint = Finish(0x9dbaff).Color;
        if (C.Patterns != 4) L.RimTint = Finish(P.Silk).Color;
        L.Rim = 3.25;
        L.Face = 1.55;
        L.Bounce = L.Fill = 0.;
        const uint32 Shade = C.Patterns == 16 ? 0x682350 : C.Patterns == 8 ? 0x255560 : 0x454673;
        L.Air = FMath::Lerp(Finish(Shade).Color, Finish(P.Air).Color, float(Dawn));
        L.Veil = 690.;
        L.Density = .083 + .027 * Dawn;
        L.Haze = .39;
        L.Bloom = .23;
        L.Vignette = .42;
        Out.Sky = Land ? 1 : 0;
        auto At = Draw(T, Out.Hero);
        if (T > C.Part - .28)
            Cross(T, Out.Hero);
        if (Land)
        {
            Beyond(T, Out);
            return;
        }
        if (Away)
        {
            Out.Cut = 6;
            Out.Hero.Feet = V(-9000., 0., 0.);
            Out.Camera = {V(-1052., 260. * sin(.09 * Now), 221.), V(518., 0., 341.), 67., 0., 9.};
            At.Time = -Now;
        }
        else
        {
            Out.Dark = 1. - Ease(T, 0., .86);
            Out.Cut = 4; // The opening, after the last shot at the machine.
            if (C.Patterns == 8) Running(T, Out);
            else if (C.Patterns == 16) LooseEnds(T, Out);
            else if (C.Patterns == 22) Compass(T, Out);
            else if (C.Patterns == 28) LastThread(T, Out);
            else FirstThread(T, Out);
            if (Out.Cut == 4) Opening(T, Out);
        }
        Strand(T, Out);
        Machine.Turn(At, Out.Camera);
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
