#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "LoomScore.h"
#include "LoomWorks.h"
#include "QuestLandscape.h"
#include "QuestTerrainArt.h"

namespace Cinema
{
namespace
{
const V Ahead(1., 0., 0.), Side(0., 1., 0.), Up(0., 0., 1.);
const V Horizon(1350., 0., 128.);
constexpr double Turn = UE_DOUBLE_PI * 2.;

struct Passage
{
    LoomCues Music;
    int Zone, Sub;
    uint32 Silk, Air;
    const TCHAR *Name;
    double Arrive, Speed;
};
const Passage Wilds{{4, 5.65, 9.65, 10.85, 13.45, 18.6, 4, {}}, 31, 4, 0xffaa50, 0xb57478, TEXT("Thread Wilds"), 3.47, 151.};
const Passage Frontier{{8, 4.8, 8.4, 9.12, 11.72, 16.46, 6, {}}, 37, 3, 0x76eed9, 0x448886, TEXT("Woven Frontier"), 2.93, 228.};
const Passage Tangle{{16, 4.92, 9.27, 11.7, 15., 20.7, 5, {}}, 41, 3, 0xff7195, 0x8c3c6b, TEXT("The Unraveling"), 3., 168.};
const Passage Design{{22, 6.4, 11.94, 13.1, 16.1, 22.1, 4, {}}, 45, 5, 0x7dcfff, 0x4679c8, TEXT("Grand Design"), 4.23, 103.};
const Passage Final{{28, 7.4, 14.3, 17.1, 21.48, 28.95, 8, {}}, 50, 1, 0xffc975, 0x697dc3, TEXT("Final Weave"), 4.76, 117.};

// The hero stays on this side throughout. Only the camera sees the country
// within the pattern. Rank and Ascension can still stand in the way.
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

    double Length() const override { return C.End; }
    const TCHAR *Title() const override { return P.Name; }
    double TitleAt() const override { return C.Land + .76; }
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
    void Draft() override
    {
        ParallelFor(3, [&](int I) {
            if (I == 0)
                Machine.Draft(C.Patterns, P.Silk);
            else if (I == 1)
            {
                Meadow::Country::Build(Ground, Sky, Dust, Mist, P.Zone, P.Sub);
                // The travelling camera looks down past the near edge of the
                // battle path. Continue its paving right up to the hem.
                Ground.Reshape([](V A) {
                    A.X -= 2.48 * FMath::Clamp(-A.X - 345., 0., 118.);
                    A.Z -= 76. * Ease(-A.X, 516., 762.);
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
        else
        {
            Out.Cut = 4;
            const double U = Ease(T, C.Beat, C.Land + 1.5), Through = Ease(T, C.Part - .57, C.Land);
            Cam = {FMath::Lerp(V(-719. + 550. * U, 239. - 82. * U, 181. + 146. * U),
                               Horizon + V(-1020., 169., 108.), Through),
                   FMath::Lerp(V(488., 0., 351.), Horizon + V(1390., 21., 143.), Through),
                   59. - 15. * Through, 0., 8.};
        }
    }
    void Running(double T, Shot &Out) const
    {
        Lens &Cam = Out.Camera;
        const Actor &Hero = Out.Hero;
        if (T < 2.65)
        {
            // Run level with the boots, then overtake the hero.
            Out.Cut = 1;
            const double U = Ease(T, .11, 2.97);
            Cam = {Hero.Feet + V(-63. + 269. * U, 363. + 159. * U, 41. + 138. * U),
                   Hero.Feet + V(51., 0., 66. + 56. * U), 62., 0., 8.};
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
        else
        {
            Out.Cut = 4;
            const double U = Ease(T, C.Beat, C.Land);
            Cam = {FMath::Lerp(V(-942., -379., 143.), Horizon + V(-917., 0., 129.), U),
                   FMath::Lerp(V(446., 17., 307.), Horizon + V(1333., 0., 214.), U),
                   74. - U * 14., 0., 9., 6. * (1. - U)};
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
            Cam = {V(219. + U * 59., 137. - U * 123., 253. - U * 98.),
                   V(25., -16., 195. + Body->Face + Hero.Sway.Z * 1.66), 49., 0., 5., -6. * U};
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
        else
        {
            Out.Cut = 4;
            const double U = Ease(T, C.Part, C.Land);
            Cam = {FMath::Lerp(V(-743., 271., 316.), Horizon + V(-914., 202., 148.), U),
                   FMath::Lerp(V(413., -43., 298.), Horizon + V(1419., -26., 306.), U),
                   69. - 18. * U, 0., 8., -12. + 19. * U};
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
        else
        {
            Out.Cut = 4;
            const double U = Ease(T, C.Part, C.Land);
            Cam = {FMath::Lerp(V(-521., 0., 437.), Horizon + V(-903., 0., 186.), U),
                   FMath::Lerp(V(490., 0., 374.), Horizon + V(2191., -59., 297.), U),
                   51. - 8. * U, 0., 10., 12. * (1. - U)};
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
        else
        {
            Out.Cut = 4;
            const double U = Ease(T, C.Part, C.Land);
            Cam = {FMath::Lerp(V(-1311., 0., 203.), Horizon + V(-898., 0., 172.), U) + Up * (146. * sin(U * UE_DOUBLE_PI)),
                   FMath::Lerp(V(470., 0., 404.), Horizon + V(1517., 0., 304.), U),
                   74. - 22. * U, 0., 10.};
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
    void Beyond(double T, Shot &Out)
    {
        Out.Cut = 4;
        const double U = 1. - exp(-.29 * (T - C.Land));
        Lens &Cam = Out.Camera;
        Cam = {Horizon + V(-1020. + 450. * U, 169. - 246. * U, 108. + 112. * U),
               Horizon + V(1390., 21., 143.), 44., 0., 11.};
        if (C.Patterns == 8)
            Cam = {Horizon + V(-917. + 1531. * U, 106. * U, 129. - 58. * U),
                   Horizon + V(1333., 0., 214. + 41. * U), 60. + 8. * U, 0., 9.};
        if (C.Patterns == 16)
            Cam = {Horizon + V(-914. + 704. * U, 202. - 534. * U, 148. + 203. * U),
                   Horizon + V(1419., -26., 306.), 51. - 7. * U, 0., 9., 7. - 11. * U};
        if (C.Patterns == 22)
            Cam = {Horizon + V(-903. + 593. * U, 176. * U, 186. + 213. * U),
                   Horizon + V(2191., -59., 297.), 43. - 9. * U, 0., 9.};
        if (C.Patterns == 28)
        {
            Cam = {Horizon + V(-898. + 868. * U, -146. * U, 172. + 194. * U),
                   Horizon + V(1517., 0., 304. + 34. * U), 52. - 9. * U, 0., 9.};
        }
        // Stray silk in the wind. As we cross the threshold it resolves
        // into the loose threads in the canyon.
        Motes->SetVisibility(true);
        Mesh M(false);
        for (int I = 0; I < 19; ++I)
        {
            const double High = 14. + 16. * I;
            auto At = [&](double U0) {
                return Horizon + V(67. + I * 27. + 74. * sin(U0 * 4. + I), U0 * 770.,
                                   High + U0 * (I * 4. - 51.) + 21. * sin(U0 * 5. - T * 1.4 + I));
            };
            for (int J = 0; J < 25; ++J)
            {
                V A = At(J * .08 - 1.), B = At(J * .08 - .92);
                M.Glow((A + B) * .5, (B - A) * .93, Up * 1.4, Finish(P.Silk, 1., 0., .21 * Ease(T, C.Land, C.Land + .9)));
            }
        }
        M.Apply(Motes, Motes->GetMaterial(0));
    }

    void Play(double Now, Shot &Out) override
    {
        const bool Away = Now < 0.;
        const double T = FMath::Max(Now, 0.);
        const bool Land = T >= C.Land;
        const bool AtLoom = T < C.Land - .62;
        Machine.Show(AtLoom);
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
        L.Sun = 2.94 + 1.2 * Dawn;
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
        if (Land)
        {
            Out.Hero.Feet = V(-9000., 0., 0.);
            Beyond(T, Out);
            return;
        }
        auto At = Draw(T, Out.Hero);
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
            if (C.Patterns == 8) Running(T, Out);
            else if (C.Patterns == 16) LooseEnds(T, Out);
            else if (C.Patterns == 22) Compass(T, Out);
            else if (C.Patterns == 28) LastThread(T, Out);
            else FirstThread(T, Out);
        }
        Strand(T, Out);
        if (AtLoom) Machine.Turn(At, Out.Camera);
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
