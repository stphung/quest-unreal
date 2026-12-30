#include "AscensionSet.h"
#include "Async/ParallelFor.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuestTerrainArt.h"
#include "Scenery.h"
#include "Score.h"

// The sixth Ascension. A crack runs along the whole sky and burns behind it. The hero
// takes one edge in each hand and pulls it shut across the chest.
//
// Most of the crack is a line on the painted sky. In the east it climbs steeply, and
// there sixty meters of it are real: two edges of black glass that fit each other, with
// one plain sheet of light behind them. The hero looks east, into the fire.
namespace Cinema::ShutSky
{
using namespace Ascent;
using Meadow::Terra::Blend;

constexpr double Tip = 1.5, Fly = 3.6, Arrive = 6.7, Inside = 7., Grip = 7.75, First = 8.5, Slip = 11., Swing = 14.6, Hold2 = 15.5, Second = 16.7;
constexpr double Shut = 19.85, Dark = 20., Gold = 20.75, Fall = 21.6, Lie = 24., Rest = 28.;
constexpr double Away = 2600.;                               // How far in the east the edges are.
constexpr double Waist = StillRain::Ceiling + 2500.;         // Where the hero hangs before them.
constexpr double Middle = 112.;                              // The body turns about this height above the boots.
constexpr double Half = 3000.;                               // Up and down from there.
const Finish Glass(0x0b0d16, .13, .35, .05), Rim(0x1a1a26, .2, .3, .08), Ember(0xff5a1e, .7, 0., 2.6);

// The line where both edges meet. It is nearly straight where the hands are.
double Jag(double Z)
{
    const double D = FMath::Abs(Z - Waist), Wild = Ease(D, 90., 420.);
    const auto Tooth = [](double X) { return 2. * FMath::Abs(X - FMath::FloorToDouble(X) - .5) - .5; };
    return Wild * (150. * Tooth(Z / 730. + .3) + 62. * Tooth(Z / 271.) + 23. * Tooth(Z / 97.)) + 340. * FMath::Cube((Z - Waist) / Half);
}
// From one edge to the other.
double Gap(double T, double Reach)
{
    const double Wide = 163. * Reach;
    return Along(T, {{0., Wide + 16.}, {Grip, Wide}, {First, Wide}, {9.9, Wide - 23.}, {Slip - .05, Wide - 19.}, {Slip + .14, Wide + 87.}, {Slip + .5, Wide + 71.}, {Swing, Wide + 66.}, {Hold2, Wide + 2.},
                     {Second, Wide - 4.}, {17.7, Wide - 62.}, {18.1, Wide - 58.}, {19.1, 46.}, {19.4, 41.}, {Shut, 0.}, {Rest, 0.}});
}
// Where the body hangs, sideways and high. Without the right hand it drops below the left.
double Aside(double T, double Reach) { return Swell(T, Slip, Slip + .55, Swing - .3, Hold2 - .1) * (-.5 * Gap(T, Reach) + 27.); }

struct AscensionVI final : Climb
{
    NightLake Night;
    Flight Wings;
    Mesh Deck{false}, Sea{false}, Slope{false}, Surf{false}, Line{false}, Halo{false}, Left{false}, Right{false}, Bloom{false}, Seams{false}, SeamGlow{false}, Fleet{false}, King{false}, Chip{false};
    TArray<UProceduralMeshComponent *> High, Torn, Healed;
    UProceduralMeshComponent *Edges[2] = {}, *Sheet = nullptr, *Boat = nullptr, *Shard = nullptr;
    UProceduralMeshComponent *Bits = nullptr, *Smoke = nullptr, *Shine = nullptr, *Threads = nullptr;
    UPointLightComponent *Furnace[2] = {}, *Tips[2] = {}, *Seal = nullptr, *Lantern = nullptr;

    AscensionVI() : Climb(6, {{TEXT("Fly"), Fly}, {TEXT("Inside"), Inside}, {TEXT("First"), First}, {TEXT("Slip"), Slip}, {TEXT("Swing"), Swing}, {TEXT("Second"), Second},
                              {TEXT("Shut"), Shut}, {TEXT("Gold"), Gold}, {TEXT("Fall"), Fall}, {TEXT("Lie"), Lie}, {TEXT("Rest"), Rest}},
                          {{8.6, 11., TEXT("Hold on.")}}, Rest, 25.)
    {
    }

    void Soundtrack()
    {
        Score S(Lines.Now(Rest) + 1.);
        S.Follow([this](double T) { return Lines.Now(T); }, [this](double T) { return Lines.Story(T); });
        const auto Open = [](double T) { return 1. - Ease(T, Second, Shut); };
        // A breath that only goes in.
        S.Wind(0., Shut, 160., 900., [&](double T) { return .1 * Ease(T, 0., 3.) * Open(T) * (1. + .5 * Swell(T, Slip, Slip + .1, 12., 14.)); }, 0., .45, 3);
        S.Wind(.4, Shut, 1900., 6400., [&](double T) { return .035 * Ease(T, .4, 3.4) * Open(T); }, .3, .7, 4);
        // Fire behind a wall, and then in front of it.
        S.Growl(2.5, Shut - .1, 31., 66., .13, 7);
        for (int I = 0; I < 46; ++I)
        {
            const double At = 3.8 + .345 * I + .1 * sin(I * 3.1);
            S.Crackle(At, At + .09, .09 * Open(At) * (At > Inside ? 1.7 : 1.), I * 7);
        }
        S.Strings(38., {.3, 7.4, .08, -.3, 1.6, .8});
        S.Strings(39., {2.6, 7.4, .07, .3, 1.8, .8});
        S.Horn(45., {4., 6.9, .09, -.2, .8, .7});
        for (const double At : {4., 4.65, 5.35, 6.1})
            S.Wind(At, At + .4, 170., 1200., [=](double T) { return .12 * Swell(T, At, At + .07, At + .1, At + .4); }, 0., .4, int(At * 10.));
        S.Step(Grip - .06, .16, -.25, true, 51);
        S.Step(Grip + .06, .16, .25, true, 52);
        // The glass groans under the first pull, and screams when it gets away.
        S.Growl(First, Slip, 74., 131., .15, 11);
        S.Growl(First + .4, Slip, 213., 281., .05, 12);
        for (int I = 0; I < 4; ++I)
            S.Strings(38. + 7. * I + (I == 3), {First + .15 * I, Slip - .02, .09, .4 * cos(I * 2.), .7, .04});
        S.Crackle(Slip, Slip + .3, .6, 33);
        S.Bell(97., Slip + .02, .2, .3, 1.2);
        S.Bell(98., Slip + .05, .17, -.3, 1.);
        S.Drum(Slip + .1, .9, 41.);
        S.Growl(Slip, 12.3, 370., 520., .08, 21);
        for (const double At : {12.2, 12.9, 13.7})
            S.Wind(At, At + .6, 250., 1800., [=](double T) { return .08 * Swell(T, At, At + .2, At + .3, At + .6); }, 0., .5, int(At * 9.));
        S.Step(Hold2, .2, .2, true, 53);
        // The choir is pressed together to one voice, and that one stops.
        constexpr double Voices[] = {38., 45., 50., 57., 62., 69.};
        for (int I = 0; I < 6; ++I)
            S.Choir(Voices[I], {Second - 1.2 + .1 * I, 17.6 + .4 * (I == 4 ? 5.4 : I < 4 ? I : 4.4), .1, .15 * (I - 2.5), .8, .12});
        S.Growl(Second, Shut, 81., 164., .19, 13);
        for (const double At : {Second + .05, 18.15, 19.45})
            S.Drum(At, .55, 47.);
        S.Drum(Shut, 1., 34.);
        S.Step(Shut, .4, 0., true, 77);
        S.Hush(Dark, Gold - .05, .03);
        // Gold runs out to both sides, and the thunder takes its time.
        S.Bell(50., Gold, .22, 0., 5.);
        S.Harp(74., Gold + .08, .12, -.3);
        S.Harp(78., Gold + .22, .12, .3);
        S.Harp(81., Gold + .4, .1, -.5);
        S.Wind(21.3, 25., 32., 150., [](double T) { return .16 * Swell(T, 21.3, 22.2, 22.8, 25.); }, -.3, .3, 41);
        S.Wind(Fall, Lie, 200., 1500., [](double T) { return .07 * Swell(T, Fall, 22.5, 23.4, Lie); }, 0., .4, 42);
        S.Strings(50., {Fall, Rest + .6, .08, -.35, 1.3, 1.5}, .25);
        S.Strings(57., {Fall + .3, Rest + .6, .07, .35, 1.3, 1.5}, .25);
        S.Strings(66., {22.4, Rest + .6, .06, 0., 1.5, 1.5}, .25);
        S.Wind(Lie, Lie + .8, 500., 4200., [](double T) { return .16 * Swell(T, Lie, Lie + .05, Lie + .15, Lie + .8); }, 0., .5, 43);
        S.Wind(Lie + .1, 27.4, 3000., 7600., [](double T) { return .035 * Swell(T, Lie + .1, 24.4, 25., 27.4); }, .15, .7, 44); // Steam.
        for (const double At : {24.7, 25.9, 27.1})
            S.Wind(At, At + .9, 260., 1500., [=](double T) { return .06 * Swell(T, At, At + .3, At + .45, At + .9); }, 0., .5, int(At * 8.));
        for (const double At : {25.3, 26.9})
            S.Wind(At, At + .5, 400., 2600., [=](double T) { return .05 * Swell(T, At, At + .08, At + .16, At + .5); }, .65, .4, int(At * 6.)); // An oar.
        S.Horn(49., {25.6, Rest + .5, .08, -.2, .6, 1.});
        S.Finish(Sound);
    }

    // ---------------------------------------------------------------- the place

    // Along the whole sky. In the east it climbs the way that the real edges do.
    static V OnSky(double A, double Far = 27600.)
    {
        const double Turn = FMath::UnwindRadians(A), Rise = (Waist - 2600.) * 27600. / 12000.;
        const double Step2 = Ease(Turn, -.075, .075), Z = FMath::Lerp(Rise - 5200., Rise + 5200., Step2);
        const double Rough = 520. * sin(3. * Turn) + 210. * sin(11. * Turn + 1.) + 95. * sin(37. * Turn) + 60. * sin(83. * Turn + 2.);
        return (Round(A) * 27600. + Up * (Z + Rough * (1. - .6 * exp(-FMath::Square(Turn / .1))))) * (Far / 27600.);
    }
    void Heavens()
    {
        StillRain::CloudHole(Deck, StillRain::Opened);
        StillRain::CloudSea(Sea);
        constexpr int Parts = 420;
        for (int I = 0; I < Parts; ++I)
        {
            const double A = Tau * I / Parts, B = Tau * (I + 1) / Parts;
            const V P = OnSky(A), Q = OnSky(B);
            const double Wide = 34. + 22. * sin(I * .9) + 9. * sin(I * 2.7);
            Line.Stem(P, Q, Wide, 34. + 22. * sin((I + 1) * .9) + 9. * sin((I + 1) * 2.7), Finish(0xff6a2c, 1., 0., 2.4), 4);
            if (I % 2 == 0)
            {
                Halo.Glow(P, (Q - P).GetSafeNormal() * 1300., ((Q - P) ^ Round(A)).GetSafeNormal() * 330., Finish(0xff4a1c, 1., 0., .32));
                // Where it healed it is even and calm.
                SeamGlow.Glow(P, (Q - P).GetSafeNormal() * 1300., ((Q - P) ^ Round(A)).GetSafeNormal() * 170., Finish(0xffaa4e, 1., 0., .24));
            }
            Seams.Stem(P, Q, 19., 19., Finish(0xffbd5a, .67, .08, 2.05), 4);
        }
    }
    // One side of the crack, measured from the line where both meet. Broken plates of
    // black glass, as thick as a door, that end somewhere in the night.
    static void Plate(Mesh &M, double Side)
    {
        constexpr int Rows = 151;
        const auto Z = [](int J) { return Waist - Half + 2. * Half * J / (Rows - 1.); };
        const auto Width = [&](int J) {
            const double Seed = J * .37 + 4. * Side;
            return 235. + 120. * sin(Seed) + 70. * sin(2.3 * Seed + 1.) + 190. * FMath::FloorToDouble(3. * Highland::Noise(float(J * .11), float(Side * 3. + 7.), 5)) / 3.;
        };
        constexpr double Front = -23., Back = 21.;
        const auto P = [&](int J, double Out, double X) { return V(X, Jag(Z(J)) + Side * Out, Z(J)); };
        for (int J = 0; J + 1 < Rows; ++J)
        {
            const double A = Width(J), B = Width(J + 1), Tilt = 9. * sin(J * 1.9 + Side);
            // The broken face burns. It is smooth where hands can hold it.
            M.Quad(P(J, 0., Front + 5.), P(J, 0., Back), P(J + 1, 0., Back), P(J + 1, 0., Front + 5.), Finish(0x3a1410, .3, .2, .5), Across * -Side);
            M.Quad(P(J, 1., Back - 9.), P(J, -.6, Back), P(J + 1, -.6, Back), P(J + 1, 1., Back - 9.), Ember, Across * -Side);
            M.Quad(P(J, 0., Front + 5.), P(J, 7., Front), P(J + 1, 7., Front), P(J + 1, 0., Front + 5.), Rim, -East);
            for (const double Face : {-1., 1.})
            {
                const double X = Face < 0. ? Front : Back;
                const Finish Dye = Glass.Shade(.8 + .5 * FMath::Frac(J * .618));
                M.Tri(P(J, 7., X), P(J, A, X + Tilt), P(J + 1, 7., X), Dye, East * Face);
                M.Tri(P(J + 1, 7., X), P(J, A, X + Tilt), P(J + 1, B, X - Tilt), Dye.Shade(1.3), East * Face);
            }
            // Hair cracks with fire in them.
            if (J % 5 == 2)
            {
                const V From = P(J, 3., Front - 1.2), Mid = P(J, .4 * A, Front - 1.2 + .4 * Tilt) + Up * (22. * sin(J * 2.)), To = P(J, .8 * A, Front - 1.2 + .8 * Tilt) + Up * (57. * sin(J * 2.));
                M.Stem(From, Mid, 1.3, .9, Ember, 4);
                M.Stem(Mid, To, .9, .2, Ember, 4);
            }
        }
    }

    void Draft() override
    {
        ParallelFor(15, [&](int I) {
            if (I == 0) Soundtrack();
            else if (I == 1) Night.Horizon(true, false);
            else if (I == 2) Night.Water(false);
            else if (I == 3) Heavens();
            else if (I == 4)
            {
                Plate(Left, -1.);
                Plate(Right, 1.);
                Giant(King, true);
            }
            else if (I == 5)
            {
                Mesh Trees(false), Loose(false);
                Avalanche::Mountainside(Slope, Trees);
                Avalanche::Cabins(Slope);
            }
            else if (I == 6)
            {
                Mesh Loose(false);
                Avalanche::Breaker(Surf, Loose);
                Boats(Fleet, 0., [](V) { return 0.; });
                for (int K = 0; K < 5; ++K)
                    Chip.Block(V(4. * K, 31. * sin(K * 2.), 38. * (K - 2)), V(19., 44. + 13. * sin(K * 3.), 31.), K % 2 ? Glass : Rim, FRotator(9. * K, 0., 23. * sin(K * 4.)));
            }
            else Wings.Make(I - 7, 6);
        }, EParallelForFlags::Unbalanced);
    }

    void Raise(Set &Stage) override
    {
        using Paint = Set::EPaint;
        const auto Here = FTransform::Identity;
        High.Reset();
        Torn.Reset();
        Healed.Reset();
        Night.PlaceLake(Stage);
        Wings.Raise(Stage);
        Stage.Put(King, Paint::Solid, false, Here);
        High.Add(Stage.Put(Deck, Paint::Solid, false, Here));
        High.Add(Stage.Put(Sea, Paint::Solid, false, Here));
        High.Add(Stage.Put(Slope, Paint::Solid, false, Here));
        High.Add(Stage.Put(Surf, Paint::Solid, false, FTransform(Avalanche::Halted())));
        Torn.Add(Stage.Put(Line, Paint::Solid, false, Here));
        Torn.Add(Stage.Put(Halo, Paint::Glow, false, Here));
        Healed.Add(Stage.Put(Seams, Paint::Solid, false, Here));
        Healed.Add(Stage.Put(SeamGlow, Paint::Glow, false, Here));
        Edges[0] = Stage.Put(Left, Paint::Solid, true, Here);
        Edges[1] = Stage.Put(Right, Paint::Solid, true, Here);
        Boat = Stage.Put(Fleet, Paint::Solid, false, Here);
        Shard = Stage.Put(Chip, Paint::Solid, false, Here);
        Mesh Empty(false);
        Sheet = Stage.Put(Empty, Paint::Solid, false, Here);
        Bits = Stage.Put(Empty, Paint::Solid, false, Here);
        Smoke = Stage.Put(Empty, Paint::Smoke, false, Here);
        Shine = Stage.Put(Empty, Paint::Glow, false, Here);
        Threads = Stage.Put(Empty, Paint::Trail, false, Here);
        auto *Gleam = Stage.Skin(Threads);
        Gleam->SetScalarParameterValue(TEXT("Reach"), 1000.f);
        Gleam->SetScalarParameterValue(TEXT("Power"), .9f);
        // The fire is the only strong light. The edges cut it, so it gets as narrow as they do.
        Furnace[0] = Stage.Lamp(V(Away + 420., 0., Waist + 60.), 2600., FLinearColor(1.f, .33f, .1f), true);
        Furnace[1] = Stage.Lamp(V(Away + 700., 0., Waist + 900.), 3800., FLinearColor(1.f, .24f, .07f), false);
        for (auto *&Lamp : Tips)
            Lamp = Stage.Lamp(V::ZeroVector, 520., FLinearColor(1.f, .4f, .12f), false);
        Seal = Stage.Lamp(V(Away - 60., 0., Waist), 1500., FLinearColor(1.f, .7f, .3f), false);
        Lantern = Stage.Lamp(V(-700., -900., 160.), 1900., FLinearColor(1.f, .55f, .22f), false);
    }

    // -------------------------------------------------------------- the contact

    static FQuat Lies(const Actor &H) { return H.Facing() * FRotator(0., 90., 0.).Quaternion(); }
    void Hands(double T, Actor &H) const
    {
        const double Arm = Build->Reach, Wide = Gap(T, Arm);
        const FQuat Body = Lies(H);
        const V Chest = H.Feet + Body.RotateVector(V(H.Sway.X + .5 * H.Lean, H.Sway.Y, Build->SwordArm.Z + H.Sway.Z));
        const auto By = [&](double Ahead, double Right2, double Up2) { return Chest + Body.RotateVector(V(Ahead, Right2, Up2) * Arm); };
        const double Shield = Swell(T, 4.4, 5.1, 6.5, 7.1), On = Ease(T, 7.2, Grip), Off = Ease(T, 21.35, 21.75), Held = On * (1. - Off);
        const double Lost = Swell(T, Slip, Slip + .12, Hold2 - .35, Hold2), Elbow = Ease(T, 15.7, Second), Work = Swell(T, First, 9., Slip - .1, Slip) + Swell(T, Second, 17.2, Shut - .1, Shut + .2);
        const double Shake = Work * (sin(T * 37.) + .6 * sin(T * 59.));
        // Fingers on the front of each edge. The palms never leave the glass while it moves.
        const double High2 = Waist + 26. + 9. * sin(1.);
        const V Edge(Away - 27., 0., High2);
        const V LeftOn = Edge + V(0., -.5 * Wide - 6. + Jag(High2), 7. - 9. * Elbow), RightOn = Edge + V(0., .5 * Wide + 6. + Jag(High2 - 8.), -6. + 15. * Elbow);
        const double Flail = sin(T * 5.7);
        const V Loose = By(9. + 13. * Flail, 71., -21. + 33. * sin(T * 3.9)), Reaching = By(43., 46., 21.);
        const double Search = Swell(T, 13.4, 14.2, Hold2 - .3, Hold2);
        V Right2 = FMath::Lerp(RightOn, FMath::Lerp(Loose, Reaching, Search), Lost), Left2 = LeftOn;
        // At the end both fists lie on the seam, one above the other.
        const double Cross = Ease(T, 18.6, Shut);
        Right2 += V(-4., -9., 11.) * Cross;
        Left2 += V(-13., 9., -11.) * Cross;
        // Lying on the water, one hand on the chest.
        const double Laid = Ease(T, Lie - .9, Lie + .2);
        H.Give = Held;
        H.Reach = FMath::Max3(Shield, Held, Laid);
        H.Hilt = Right2 + V(.2, .5, .5) * Shake;
        H.Palm = FMath::Lerp(FMath::Lerp(By(43., 6., 39.), Left2, On), By(24., 13., -21. + 1.6 * sin(T * 2.4)), Laid) + V(.2, -.5, .5) * Shake * (1. - Laid);
        H.Right.Fist = Held * (1. - Lost) * .8;
        H.Left.Fist = Held * .8;
        H.Right.Open = Lost + .5 * Off;
        H.Left.Open = FMath::Max(.6 * Shield, .6 * Laid);
        H.Right.Spread = .7 * Lost;
        const FRotator Hold(13., 24., -81.);
        H.Wrist = FMath::Lerp(FMath::Lerp(FRotator(-7., 5., 84.), Hold, On), FRotator(-8., 71., 4.), Laid);
        H.Steel = Body * FRotator(-14., -34., 82.).Quaternion();
    }
    void Spread(double T, Flight::Stroke &L, Flight::Stroke &R) const
    {
        const double Fast = Swell(T, 0., .5, Arrive - .4, Inside), Beat = sin(Tau * (T - .6) / .69) * Fast, Hang = Swell(T, Inside, 7.6, 14.4, 15.4) * sin(T * 3.1);
        const double Drift = Swell(T, Fall, Fall + .5, Lie - .3, Lie);
        // They reach round and press on the glass from this side.
        const double Fold = Along(T, {{0., 17.}, {Arrive, 13.}, {Grip, 22.}, {Slip, 19.}, {Slip + .2, 47.}, {12.4, 39.}, {Swing, 27.}, {Second - .3, 3.}, {Second + .5, -31.}, {Shut, -53.}, {Gold + .3, -47.}, {Fall + .3, 6.},
                                     {23.2, -5.}, {Lie, -41.}, {Rest, -42.}});
        const double Shake = Swell(T, Second, 17., Shut - .1, Shut) * sin(T * 41.);
        L = {Fold, 7. + 32. * Beat + 6. * Hang + 1.5 * Shake + 23. * Drift - 7. * Ease(T, Lie - .1, Lie + .4), 5. * Beat};
        R = L;
        const double Jerked = Swell(T, Slip, Slip + .17, 11.7, 13.);
        L.Pitch += 31. * Jerked;
        R.Fold += 29. * Jerked;
        R.Pitch -= 19. * Jerked;
        R.Pitch += 4. * sin(T * 1.7) * Drift;
    }

    void Dress(double Now, Shot &Out) override
    {
        const double T = Now < 0. ? 0. : Lines.Story(Now), Arm = Build->Reach;
        Actor &H = Out.Hero;
        H.Gear = &Worn;
        H.Gale = T < Shut ? 1.3 : .4;
        Out.Sky = T < Dark ? 0 : T < Fall ? 1 : T < Lie ? 2 : 3;
        Hands(T, H);
        Flight::Stroke L, R;
        Spread(T, L, R);
        Wings.Carry(H, *Build, L, R);
        const double Wide = Gap(T, Arm), Burns = Ease(Wide, 0., 60.);
        for (auto *Part : High)
            Part->SetVisibility(T < Lie);
        for (auto *Part : Torn)
            Part->SetVisibility(T < Shut);
        const bool Up2 = T < Fall + .01;
        for (const int I : {0, 1})
        {
            Edges[I]->SetVisibility(Up2);
            Edges[I]->SetWorldLocation(District + V(Away, (I ? .5 : -.5) * Wide, 0.));
        }
        // The gold runs from the hands to both horizons. Before that the sky is one piece of dark.
        for (auto *Part : Healed)
            Part->SetVisibility(T >= Gold + .55);
        Boat->SetVisibility(T >= Lie);
        Boat->SetWorldLocationAndRotation(District + V(-2650. + 74. * (T - Lie), 520., 0.), FRotator(0., 47., 0.));
        Lantern->SetIntensity(T >= Lie ? 5200. * Ease(T, 25.2, 27.5) : 0.);
        const double Flicker = 1. + .07 * sin(T * 11.) + .05 * sin(T * 27.);
        Furnace[0]->SetWorldLocation(District + V(Away + 420., .3 * Aside(T, Arm), Waist + 60.));
        Furnace[0]->SetIntensity(36000. * Burns * Flicker * Ease(T, 1., 3.4));
        Furnace[1]->SetIntensity(30000. * Burns * Flicker);
        Seal->SetIntensity(9500. * Swell(T, Gold - .05, Gold + .15, 21.2, Fall + .3));
        // A piece of the edge breaks off without a sound.
        const double Drop = T - 1.95;
        Shard->SetVisibility(Drop > 0. && T < Fly + 1.);
        Shard->SetWorldLocationAndRotation(District + V(Away - 60. - 40. * Drop, 230., Waist + 190. - 210. * Drop * Drop), FRotator(41. * Drop, 17. * Drop, 63. * Drop));
        Fire(T, Out, L, R, Wide, Burns);
    }

    void Fire(double T, const Shot &Out, const Flight::Stroke &L, const Flight::Stroke &R, double Wide, double Burns)
    {
        const Actor &H = Out.Hero;
        const V Eye = Out.Camera.Eye, View = (Out.Camera.Target - Eye).GetSafeNormal(), Beside = (Up ^ View).GetSafeNormal(), Over = View ^ Beside;
        Mesh Light(false), Solid(false), Mist(false), Glows(false), Lines2(false);
        FRandomStream Pick(616);
        const auto Cloud = [&](V P, double Size, double Body, double Seed, const FLinearColor &Dye) {
            const double Seen = Body * Ease((P - Eye).Size(), 1.1 * Size, 2.6 * Size);
            if (Seen > .004)
                Mist.Puff(P, Beside * Size, Over * (Size * .8), Dye, float(Seen), float(Seed));
        };
        const auto Dot = [&](V P, double Size, uint32 Dye, double Bright) {
            if (Bright > .003 && ((P - Eye) | View) > 10.)
                Glows.Glow(P, Beside * Size, Over * Size, Finish(Dye, 1., 0., Bright));
        };
        // Behind the edges is one plain sheet of light, a little wider than what they leave open.
        if (Wide > .3 && T < Shut)
        {
            constexpr int Rows = 121;
            if (Eye.X < Away + 60.)
                Light.Patch(7, Rows, [&](int I, int J) -> Mesh::PatchSample {
                const double Z = Waist - Half + 2. * Half * J / (Rows - 1.), U = I / 3. - 1.;
                const double Stir = Highland::Broken(float(U * 2. + .2 * T), float(Z * .004 - T * .9), 33, 3);
                const Finish Core(0xffe0a0, 1., 0., 3.4), Red(0xff4414, 1., 0., 1.9);
                // It bulges away from the eye, so nothing behind it can ever be seen.
                return {V(Away + 95., Jag(Z) + U * (.5 * Wide + 70.), Z), -East, Blend(Core, Red, FMath::Clamp(.9 * FMath::Abs(U) + 1.1 * (Stir - .4), 0., 1.))};
            });
            // From inside, the camera stands in it.
            const double Before = 1. - Ease(Eye.X, Away - 500., Away - 150.);
            for (int J = 0; J < 40 && Before > 0.; ++J)
            {
                const double Z = Waist - Half + 2. * Half * J / 39.;
                Dot(V(Away + 10., Jag(Z), Z), 130. + 1.4 * Wide, 0xff5a20, .2 * Burns * Before);
            }
        }
        // Clouds, embers and feathers go up and into it.
        const double Draws = Ease(T, .1, 1.5) * (1. - Ease(T, Shut - .3, Shut));
        if (Draws > 0.)
            for (int I = 0; I < 210; ++I)
            {
                const double Long = Pick.FRandRange(1.7, 3.8), Phase = Pick.FRand(), U = FMath::Frac(T / Long + Phase), A = Pick.FRandRange(0., Tau), Far = Pick.FRandRange(300., 2500.), Seed = Pick.FRand();
                const V From = V(Away, 0., Waist) + V(-FMath::Abs(cos(A)) * Far - 500., 1.2 * sin(A) * Far, -900. - 1500. * Seed), To(Away + 30., Jag(Waist + 900. * (Seed - .5)), Waist + 900. * (Seed - .5));
                const double Go = U * U * (.4 + .6 * U);
                const V P = FMath::Lerp(From, To, Go) + (Up * 260. + Across * (200. * sin(Seed * 40.))) * sin(Pi * Go);
                const double Seen = Draws * Swell(U, 0., .15, .93, 1.);
                if (I % 5 == 0)
                    Cloud(P, (210. + 160. * Seed) * (1. - .75 * Go), .13 * Seen, I * .37, FLinearColor(.36f + .4f * float(Go), .33f + .05f * float(Go), .37f));
                else if (I % 11 == 0)
                {
                    const V Way = V(sin(T * 3. + I), cos(T * 2.3 + I), .5).GetSafeNormal();
                    Feather(Solid, P - Way * 17., P + Way * 17., Way ^ Up, 5., 2., I, .7, false);
                }
                else
                {
                    const V Tail = (To - P).GetSafeNormal() * (14. + 40. * Go);
                    const V Side = (Tail ^ (P - Eye)).GetSafeNormal() * FMath::Max(.8, .0009 * (P - Eye).Size());
                    Lines2.Ribbon(P - Tail, P, Side, Side, 0., 0., Finish(I % 3 ? 0xff7a2c : 0xffc070, 1., 0., 1.5 * Seen));
                }
            }
        // Glass splinters when it springs open.
        for (int I = 0; I < 90; ++I)
        {
            const double Age = T - Slip - .05 * Pick.FRand(), Side = I % 2 ? 1. : -1.;
            const V Speed(Pick.FRandRange(-520., -40.), -Side * Pick.FRandRange(20., 230.), Pick.FRandRange(-160., 330.));
            const double Z = Waist + Pick.FRandRange(-230., 260.), Size = Pick.FRandRange(1.2, 5.);
            if (Age <= 0. || Age > 1.6)
                continue;
            const V P = V(Away - 20., Jag(Z) + Side * .5 * Wide, Z) + Speed * Age - Up * (490. * Age * Age);
            Solid.Block(P, V(Size, .3 * Size, 1.6 * Size), I % 3 ? Rim : Ember, FRotator(500. * Age + I, 300. * Age, 40. * I));
        }
        // The tips of the wings catch fire. When the fire has gone they glow, smoke and lose their ends.
        const double Lit = Swell(T, Slip + .5, 12.6, 21.8, Lie), Burnt = Ease(T, 12.2, 14.);
        if (Lit > 0. || Burnt > 0.)
            for (int I = 0; I < 64; ++I)
            {
                const auto &W = Wings.Rows[I % 2];
                const FTransform At = Flight::Hinge(H, *Build, W, W.Side < 0 ? L : R);
                // The long feathers of the outer half. Their ends are where the wing is widest.
                const double U = .5 + .5 * Pick.FRand(), Seed = Pick.FRand();
                const V Tip2 = V(-80. - 84. * sin(Pi * U) - 50. * U, W.Side * (64. + 416. * U + 29. * sin(U * 3.7)), -109. + 332. * U * U + 44. * U);
                const V P = At.TransformPosition(Tip2 * (.93 + .06 * Seed));
                const double Beat = .7 + .3 * sin(T * (13. + 9. * Seed) + I);
                Solid.Oval(P, V(2.6 + 2. * Seed), Finish(0xff5a1c, 1., 0., 2.9 * Lit * Beat), 5);
                Dot(P, 19. + 15. * Seed, 0xff6a24, .75 * Lit * Beat);
                if (I < 14)
                    for (int K = 0; K < 3; ++K)
                    {
                        // Flames lean toward the crack while it draws, and up when it is shut.
                        const double Life = .5, Age = FMath::Frac(T / Life + Seed + K / 3.) * Life;
                        const V Way = FMath::Lerp(Up, East * .8 + Up * .5, T < Shut ? 1. : 0.);
                        Dot(P + Way * (150. * Age), (17. - 22. * Age), K % 2 ? 0xff8a30 : 0xffc268, 1.1 * Swell(T, Slip + .6, 12.2, Shut, Gold) * (1. - Age / Life));
                    }
                if (I < 22)
                {
                    const double Life = 1.9, Age = FMath::Frac(T / Life + Seed) * Life;
                    const double Born = T - Age;
                    if (Born > Slip + .7)
                    {
                        const Actor Then = this->At(Born);
                        Flight::Stroke A, B;
                        Spread(Born, A, B);
                        const V From = Flight::Hinge(Then, *Build, W, W.Side < 0 ? A : B).TransformPosition(Tip2);
                        // Thin steam once they lie in the water.
                        const FLinearColor Dye = Born > Lie ? FLinearColor(.7f, .78f, .88f) : FLinearColor(.12f, .1f, .11f);
                        Cloud(From + Up * ((T > Fall && T < Lie ? 40. : 80.) * Age) + East * ((T < Shut ? 210. : 9.) * Age), 17. + 34. * Age, (Born > Lie ? .24 : .32) * Swell(Age, 0., .2, .5, Life) * (1. - Ease(Born, 26., 28.5)), Seed * 9., Dye);
                    }
                }
                // Ash falls from them all the way down.
                if (I < 40 && T > Shut)
                {
                    const double Born = Shut + 6. * Seed, Age = T - Born;
                    if (Age > 0. && Age < 2.6)
                    {
                        const Actor Then = this->At(Born);
                        Flight::Stroke A, B;
                        Spread(Born, A, B);
                        const V Q = Flight::Hinge(Then, *Build, W, W.Side < 0 ? A : B).TransformPosition(Tip2) + V(17. * sin(3. * Age + I), 21. * cos(2.3 * Age + I), -46. * Age);
                        if (Q.Z > 1.)
                            Solid.Block(Q, V(3.6, .4, 1.9), Finish(0x15131a, .95, 0., .02), FRotator(160. * Age + I, 90. * Age, 40. * I));
                    }
                }
            }
        // The seam. It starts between the fists.
        const double Ran = FMath::Max(0., T - Gold);
        if (Ran > 0. && T < Fall + .01)
        {
            const double Went = 260. * Ran + 5200. * Ran * Ran;
            constexpr int Rows = 150;
            for (int J = 0; J < Rows; ++J)
            {
                const double A = Waist - Half + 2. * Half * J / Rows, B = Waist - Half + 2. * Half * (J + 1) / Rows, Lit2 = Ease(Went - FMath::Abs(A - Waist - 20.), 0., 160.);
                if (Lit2 <= 0.)
                    continue;
                Solid.Stem(V(Away - 25., Jag(A), A), V(Away - 25., Jag(B), B), 2.6, 2.6, Finish(0xffbd5a, .5, .2, 3. * Lit2), 5);
                if (J % 2)
                    Dot(V(Away - 34., Jag(A), A), 75., 0xffa448, .34 * Lit2 + 1.1 * exp(-FMath::Square((Went - FMath::Abs(A - Waist)) / 190.)));
            }
            Dot(V(Away - 40., 0., Waist + 20.), 160. + 210. * exp(-Ran * 2.5), 0xffc880, .9 * exp(-Ran * 1.4));
        }
        if (T >= Lie)
            Shore2(T, H, Solid, Lines2, Dot);
        Light.Apply(Sheet, Sheet->GetMaterial(0));
        Solid.Apply(Bits, Bits->GetMaterial(0));
        Mist.Apply(Smoke, Smoke->GetMaterial(0));
        Glows.Apply(Shine, Shine->GetMaterial(0));
        Lines2.Apply(Threads, Threads->GetMaterial(0));
        for (const int I : {0, 1})
        {
            const auto &W = Wings.Rows[I];
            Tips[I]->SetWorldLocation(District + Flight::Hinge(H, *Build, W, W.Side < 0 ? L : R).TransformPosition(V(-150., W.Side * 420., 150.)));
            Tips[I]->SetIntensity(2300. * Lit * (1. + .1 * sin(T * 17. + I)));
        }
    }
    // Back on the lake: rings where the body floats, the gold mirrored around it, and lamps that come closer.
    template <typename Mark2> static void Shore2(double T, const Actor &H, Mesh &Solid, Mesh &Lines2, const Mark2 &Dot)
    {
        for (int I = 0; I < 6; ++I)
            Ripple(Solid, V(30. * sin(I * 2.), 25. * cos(I * 3.), 1.6), T - Lie + .25 - .5 * I, 340. - 25. * I, 1.1, 3.2, Finish(0x8db3d4, .3, .3, .35));
        for (int I = 0; I < 3; ++I)
            Ripple(Solid, V(0., 0., 1.6), T - 25.2 - 1.2 * I, 210., .9, 2.6, Finish(0x8db3d4, .3, .3, .35));
        for (int I = 0; I < 130; ++I)
        {
            // Broken by the little waves, brighter and thinner by turns.
            const double A = Tau * I / 130., Stir = sin(A * 23. + 2.1 * T) + .7 * sin(A * 41. - 1.4 * T), R = 610. + 34. * sin(3. * A) + 9. * Stir;
            const V P = Round(A) * R + Up * 2.2, Way = Round(A + .5 * Pi) * (15. + 5. * Stir), Wide = Round(A) * (2.6 + 1.3 * Stir);
            Lines2.Ribbon(P - Way, P + Way, Wide, Wide, 0., 0., Finish(0xffb552, 1., 0., .8 + .25 * Stir));
        }
        for (int I = 0; I < 7; ++I)
        {
            const V P = V(-1150. - 170. * I + 74. * (T - Lie), -820. + 390. * I - 26. * I * I, 46. + 2.4 * sin(1.9 * T + I));
            Solid.Oval(P, V(5., 5., 7.), Finish(0xffa54a, 1., 0., 3.4), 6);
            Dot(P, 74., 0xff9a42, .8);
            for (int K = 1; K < 6; ++K)
                Dot(V(P.X + 34. * K, P.Y + 3. * sin(K * 2. + T * 2.), 3.), 15. - 1.5 * K, 0xff9a42, .5 / K);
        }
    }
};

static const Billing AscensionVIBilling(TEXT("AscensionVI"), TEXT("The crack in the sky"), TEXT("Hold on."),
    []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<AscensionVI, ESPMode::ThreadSafe>(); });
} // namespace Cinema::ShutSky
