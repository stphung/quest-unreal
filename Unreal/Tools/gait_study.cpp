// Walks heroes of several builds over even ground, hills, stairs and bends,
// without Unreal. Built and judged by check_gait.py. Exits with 1 when a boot
// that is down slides, a sole goes into the ground, a leg can't reach, or the
// hero waddles. With "old" it walks the way that the heroes did before, which
// has to fail. With "curves" it prints the joints of a stride.
#include "../Source/Quest/Gait.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace Gait;

namespace
{
int Failures = 0;
bool Old = false;

struct Sample
{
    double Time, Cycles, Walk;
    Place Now;
    Pose P;
    Spot Hip[2];
    double Knee[2], Floor[2];
};
struct Walk
{
    std::string Name;
    double Seconds;
    // Fills in the moment for a time.
    std::function<void(double, Moment &)> Lead;
    bool Even = false; // Steady enough to judge its rhythm.
};

double Knee(const Body &B, const Spot &Hip, const Spot &Ankle)
{
    const Spot D = Hip - Ankle;
    const double Far = std::sqrt(D.X * D.X + D.Y * D.Y + D.Z * D.Z);
    const double C = (B.Thigh * B.Thigh + B.Calf * B.Calf - Far * Far) / (2 * B.Thigh * B.Calf);
    return 180 - std::acos(Clamp(C, -1, 1)) * 180 / Pi;
}

// The heroes' first walk, for its feet and hips. Meadow.cpp, revision 7f656e2.
Pose Before(const Body &B, const Moment &M)
{
    Pose P;
    const double Phase = M.Cycles * 2 * Pi, Step = std::cos(Phase - .16);
    P.Body = {2.6 * std::sin(Phase), 0, 0, 6 * Step, 2 * std::sin(Phase), 7 - 10 * Step, 3 * std::sin(Phase), 3.2};
    P.Rise = -(1.8 + 2.6 * std::cos(2 * Phase - .47));
    for (int S = 0; S < 2; ++S)
    {
        const double T = std::fmod(M.Cycles + (S ? 0. : .5), 1.), Swing = std::max(0., 2 * T - 1), Arc = std::sin(Pi * Swing);
        const double Along = T < .5 ? 1 - 4 * T : -1 + 2 * Ease(Swing);
        const Spot Own{M.Rest[S].X, -3 + 31 * Along, B.Ankle + Arc * (15 + 3 * std::cos(Pi * Swing))};
        P.Feet[S].At = M.Now.At + Turned(Own, M.Now.Yaw);
        P.Feet[S].Yaw = M.Now.Yaw;
        P.Feet[S].Pitch = -Arc * (7 + 20 * std::cos(Pi * Swing));
        P.Feet[S].Down = T < .5;
    }
    return P;
}

std::vector<Sample> Go(const Body &B, const Walk &W, double Rate)
{
    Walker Steps;
    std::vector<Sample> All;
    for (int I = 0; I <= W.Seconds * Rate; ++I)
    {
        Moment M;
        M.Dt = 1 / Rate;
        M.Rest[0] = {-1.6 * B.Hip, -.26 * B.Leg(), 0};
        M.Rest[1] = {1.6 * B.Hip, .21 * B.Leg(), 0};
        W.Lead(I / Rate, M);
        if (!Old)
            M.Cycles += Steps.Swapped(M.Cycles, M.Walk, M.Bear, M.Rest, B.Leg());
        M.Ribs = M.Bear;
        Sample S;
        S.Time = I / Rate;
        S.Cycles = M.Cycles;
        S.Walk = M.Walk;
        S.Now = M.Now;
        S.P = Old ? Before(B, M) : Steps.Step(B, M);
        for (int F = 0; F < 2; ++F)
        {
            const double Side = F ? 1 : -1;
            S.Hip[F] = M.Now.At + Turned({S.P.Body.Sway + Side * B.Hip, S.P.Ahead + Side * B.Hip * std::sin(Rad(S.P.Body.HipYaw)),
                                          B.Stand + S.P.Rise + Side * B.Hip * std::sin(Rad(S.P.Body.HipRoll))}, M.Now.Yaw);
            S.Knee[F] = Knee(B, S.Hip[F], S.P.Feet[F].At);
            S.Floor[F] = M.Ground ? 0 : M.Now.At.Z;
        }
        All.push_back(S);
    }
    return All;
}

struct Points
{
    Spot Heel, Ball, Toe;
};
Points Sole(const Body &B, const Boot &F)
{
    auto At = [&](double Y, double Z, double Pitch) {
        const double C = std::cos(Rad(Pitch)), S = std::sin(Rad(Pitch));
        return Spot{0, Y * C - Z * S, Y * S + Z * C};
    };
    const Spot Ball = At(B.Ball, -B.Ankle, F.Pitch);
    return {F.At + Turned(At(-B.Heel, -B.Ankle, F.Pitch), F.Yaw), F.At + Turned(Ball, F.Yaw),
            F.At + Turned(Ball + At(B.Toe - B.Ball, 0, F.Pitch + F.Bend), F.Yaw)};
}

void Judge(const std::string &Case, const char *What, double Got, double Least, double Most)
{
    const bool Good = Got >= Least && Got <= Most;
    if (!Good)
        ++Failures;
    if (!Good || std::getenv("LOUD"))
        std::printf("%s %-26s %-34s %8.2f   wanted %g to %g\n", Good ? "  ok  " : "WRONG ", Case.c_str(), What, Got, Least, Most);
}

void Study(const std::string &Who, const Body &B, const Walk &W, double Rate)
{
    const auto All = Go(B, W, Rate);
    const std::string Case = Who + ", " + W.Name;
    Moment Probe;
    W.Lead(0, Probe);
    double Slide = 0, Deep = 0, Over = 0, Jerk = 0, Drop = 0, Air = 0;
    for (size_t I = 0; I < All.size(); ++I)
    {
        const Sample &S = All[I];
        // Nobody sees the hero while the picture is dark.
        const bool Cut = I && std::abs(Around(S.Now.Yaw - All[I - 1].Now.Yaw)) > 75;
        int Down = 0;
        for (int F = 0; F < 2; ++F)
        {
            const Points Now = Sole(B, S.P.Feet[F]);
            for (const Spot &P : {Now.Heel, Now.Ball, Now.Toe})
            {
                Probe.Ground = nullptr;
                Moment M;
                W.Lead(S.Time, M);
                const double Floor = M.Ground ? M.Ground(P.X, P.Y, P.Z) : S.Now.At.Z;
                Deep = std::max(Deep, Floor - P.Z);
            }
            Down += S.P.Feet[F].Down;
            const Spot D = S.Hip[F] - S.P.Feet[F].At;
            if (S.P.Feet[F].Down)
                Over = std::max(Over, std::sqrt(D.X * D.X + D.Y * D.Y + D.Z * D.Z) - B.Thigh - B.Calf);
            if (!I || Cut)
                continue;
            const Sample &L = All[I - 1];
            const Points Then = Sole(B, L.P.Feet[F]);
            if (S.P.Feet[F].Down && L.P.Feet[F].Down)
            {
                // The part that bears the weight is the one that moves least.
                double Least = 1e9;
                for (auto Pair : {std::pair<Spot, Spot>{Now.Heel, Then.Heel}, {Now.Ball, Then.Ball}, {Now.Toe, Then.Toe}})
                {
                    const Spot G = Pair.first - Pair.second;
                    Least = std::min(Least, std::sqrt(G.X * G.X + G.Y * G.Y + G.Z * G.Z));
                }
                Slide = std::max(Slide, Least);
            }
            const Spot G = S.P.Feet[F].At - L.P.Feet[F].At;
            Jerk = std::max(Jerk, std::sqrt(G.X * G.X + G.Y * G.Y + G.Z * G.Z) * Rate);
        }
        Air += !Down;
        if (I && !Cut)
            Drop = std::max(Drop, std::abs(S.P.Rise + S.Now.At.Z - All[I - 1].P.Rise - All[I - 1].Now.At.Z) * Rate);
    }
    if (const char *Show = std::getenv("SHOW"); Show && Case.find(Show) != std::string::npos)
        for (const Sample &S : All)
            std::printf("%.3f c%.3f w%.2f  hip %.1f ahead %.1f | %s y%.1f z%.1f p%.0f k%.0f | %s y%.1f z%.1f p%.0f k%.0f\n", S.Time, S.Cycles, S.Walk, B.Stand + S.P.Rise,
                        S.P.Ahead, S.P.Feet[0].Down ? "down" : "up  ", Turned(S.P.Feet[0].At - S.Now.At, -S.Now.Yaw).Y, S.P.Feet[0].At.Z - S.Now.At.Z, S.P.Feet[0].Pitch, S.Knee[0],
                        S.P.Feet[1].Down ? "down" : "up  ", Turned(S.P.Feet[1].At - S.Now.At, -S.Now.Yaw).Y, S.P.Feet[1].At.Z - S.Now.At.Z, S.P.Feet[1].Pitch, S.Knee[1]);
    Judge(Case, "slide of a boot that is down, cm", Slide, 0, .35);
    Judge(Case, "sole in the ground, cm", Deep, -1, W.Name == "stairs" ? 2 : 1.2);
    Judge(Case, "leg too short, cm", Over, -1e9, .3);
    Judge(Case, "pictures with both boots in the air", Air, 0, 0);
    Judge(Case, "fastest boot, cm a second", Jerk, 0, 900);
    Judge(Case, "fastest rise or fall of the hips", Drop, 0, W.Name == "stairs" ? 190 : W.Name == "hill" ? 142 : 125); // The hill itself climbs 17 a second.
    if (W.Name.find("set off") == 0)
    {
        // The body goes over the leg that stays, and only then can the other lift.
        double SideSpeed = 0;
        for (size_t I = 1; I < All.size(); ++I)
            SideSpeed = std::max(SideSpeed, std::abs(All[I].P.Body.Sway - All[I - 1].P.Body.Sway) * Rate);
        Judge(Case, "sideways speed of hips, cm/s", SideSpeed, 0, .55 * B.Leg());
        double Over = 0, Since = -1, Lifts = -1;
        for (const Sample &S : All)
        {
            if (Since < 0 && std::abs(S.P.Body.Sway) > .3)
                Since = S.Time;
            if (!S.P.Feet[0].Down || !S.P.Feet[1].Down)
            {
                Over = S.P.Body.Sway * (S.P.Feet[0].Down ? -1 : 1);
                Lifts = S.Time;
                // The leg that carried is the one that stays.
                if (W.Name != "set off and stop")
                    Judge(Case, "the free leg steps first", S.P.Feet[1].Down == (W.Name.find("lead") != std::string::npos), 1, 1);
                break;
            }
        }
        Judge(Case, "weight over the leg that stays, cm", Over, .02 * B.Leg(), .09 * B.Leg());
        if (W.Name == "set off and stop")
            Judge(Case, "seconds of it before the first step", Lifts - Since, .3, .7);
    }
    if (!W.Even)
        return;
    double Lo = 1e9, Hi = -1e9, Low = 1e9, High = -1e9, Wide[2] = {0, 0}, Count[2] = {0, 0}, Bear = 0, Bears = 0, Both = 0, Strike = 0, Off = 0;
    double Up = 0, Turn = 0, Lift = 0, Tilt = 0, Lean = 0, Usual = 0;
    for (const Sample &S : All)
    {
        if (S.Cycles < 1.5)
            continue;
        const double X = S.P.Body.Sway;
        Lo = std::min(Lo, X), Hi = std::max(Hi, X);
        Low = std::min(Low, S.P.Rise), High = std::max(High, S.P.Rise);
        Both += S.P.Feet[0].Down && S.P.Feet[1].Down;
        ++Up;
        Turn += S.P.Body.ChestYaw * S.P.Body.HipYaw;
        Tilt += S.P.Body.ChestRoll * S.P.Body.HipRoll;
        Lean = std::max(Lean, std::abs(S.P.Body.ChestRoll));
        Usual += S.P.Body.ChestYaw;
        for (int F = 0; F < 2; ++F)
        {
            const double Share = S.Cycles + (F ? 0 : .5) - std::floor(S.Cycles + (F ? 0 : .5));
            Strike = std::max(Strike, S.P.Feet[F].Down ? S.P.Feet[F].Pitch : 0);
            Off = std::min(Off, S.P.Feet[F].Down ? S.P.Feet[F].Pitch : 0);
            if (!S.P.Feet[F].Down)
                Lift = std::max(Lift, S.Knee[F]);
            if (Share > .2 && Share < .45)
            {
                Wide[F] += Turned(S.P.Feet[F].At - S.Now.At, -S.Now.Yaw).X, ++Count[F];
                Bear += S.Knee[F], ++Bears;
            }
        }
    }
    const double Width = Wide[1] / Count[1] - Wide[0] / Count[0];
    // A person's feet are .13 of a leg apart, and .11 wide. Broad boots need more.
    Judge(Case, "step width in leg lengths", Width / B.Leg(), .08, std::max(.15, 1.95 * B.Half / B.Leg()));
    Judge(Case, "hips from side to side by width", (Hi - Lo) / Width, .15, .45);
    Judge(Case, "hips up and down by leg", (High - Low) / B.Leg(), .02, .06);
    Judge(Case, "bend of the bearing knee", Bear / Bears, 3, 24);
    Judge(Case, "bend of the swinging knee", Lift, 50, 78);
    Judge(Case, "share with both boots down", Both / Up, .17, .30);
    Judge(Case, "toes up as the heel strikes", Strike, 12, 26);
    Judge(Case, "heel up as the toes leave", Off, -65, -32);
    Judge(Case, "chest turns with the hips", Turn / Up, -1e9, -1);
    Judge(Case, "chest tilts with the hips", Tilt / Up, -1e9, 0);
    Judge(Case, "tilt of the chest to a side", Lean, 0, 2);
    Judge(Case, "chest turned to one side", std::abs(Usual / Up), 0, 2);
}

// The equipped Walk study takes about 35 frames per stride at 30 Hz.
// The two toes therefore leave at different fractions of a frame.
void LevelStudy(Body B, int Rate)
{
    B.Thigh = 55.4, B.Calf = 54.753, B.Load = .98;
    B.Heel = 8.79, B.Toe = 24.01, B.Ball = .48 * B.Toe;
    const Walk W{"level study", 20, [=](double T, Moment &M) {
                     M.Walk = 1;
                     M.Now.At.Y = 132 * T;
                     M.Stride = B.Stride();
                     M.Cycles = 20 + M.Now.At.Y / M.Stride;
                     M.Rest[0].Y = -34;
                     M.Ground = [](double, double, double) { return 0.; };
                 }};
    double KneeSum[2] = {}, Count[2] = {}, Least = 180;
    for (const Sample &S : Go(B, W, Rate))
        for (int F = 0; F < 2; ++F)
        {
            const double Share = std::fmod(S.Cycles + (F ? 0. : .5), 1.);
            if (Share >= B.Stance() && Share < .8)
                Least = std::min(Least, S.Knee[F]);
            // Same swing window and limit as gait.py on the rendered rig.
            if (std::abs(Share - .7) < .04)
                KneeSum[F] += S.Knee[F], ++Count[F];
        }
    const auto Case = W.Name + " at " + std::to_string(Rate);
    Judge(Case, "knee at toe-off", Least, 3., 78.);
    Judge(Case, "knee difference in swing", std::abs(KneeSum[0] / Count[0] - KneeSum[1] / Count[1]), 0., 5.);
}

// Standing: one leg carries, never both alike, and the other one now and then.
void Waiting(const std::string &Who, const Body &B)
{
    const std::string Case = Who + ", standing";
    // A lighter belt still carries the same guard. Keep room at the
    // outside of the sleeve, without mistaking width for extra weight.
    Body Mail = B;
    Mail.Load = .45;
    const auto Ordinary = Arm(B, .17, false);
    const auto Belt = Arm(B, .17, false, 1., 0., Mail.Load);
    const double Out = std::max(Ordinary.Out, Arm(Mail, .17, false).Out);
    Judge(Case, "forearm beside a stowed sword", Belt.Out - Out, -.001, .001);
    Judge(Case, "belt changed the swing", Belt.Swing - Ordinary.Swing, -.001, .001);
    Judge(Case, "belt changed the bend", Belt.Elbow - Ordinary.Elbow, -.001, .001);
    // Check the approach to the rear foot as well as the endpoints.
    // On Aspen the forearm caught the crossguard late in the transfer,
    // even though it was clear at both ends of the move.
    for (int I = 0; I <= 100; ++I)
    {
        const double Bear = 1. - 2. * Ease(I / 100.);
        const auto Arms = BesideBelt(Bear);
        if (Bear < -.85)
            Judge(Case, "angle past the crossguard", Arms.Out, .48, 1.55);
        if (Bear > .95)
            Judge(Case, "resting angle on the free hip", Arms.Out, -1.9, -1.24);
        Judge(Case, "shoulder rise at rest", Arms.Lift, 0., 1.65);
        if (I > 0)
        {
            const auto Prev = BesideBelt(1. - 2. * Ease((I - 1) / 100.));
            Judge(Case, "abrupt swing past the belt", std::abs(Prev.Out - Arms.Out), 0., .22);
        }
    }
    // With the feet gathered a transfer must pass through a soft stand,
    // without dropping to guard or lifting the hips past either ankle.
    for (double Bear : {-1., 0., 1.})
    {
        const double Rise = GatheredRise(B, Bear);
        if (Bear != 0.)
        {
            Judge(Case, "double lift over one leg", Rise, 0., 0.);
            continue;
        }
        const Spot Hip{B.Hip, 0., B.Stand + .85 * Rise};
        const Spot Foot{1.45 * B.Hip, .1 * B.Leg(), B.Ankle};
        Judge(Case, "knee passing between feet", Knee(B, Hip, Foot), 12., 32.);
    }
    for (double Drawn : {1., .38})
        for (double Bear : {-1., 1.})
        {
            const Spot Rest[2] = {{-1.6 * B.Hip, -.25 * B.Leg() * Drawn, B.Ankle}, {1.6 * B.Hip, .25 * B.Leg() * Drawn, B.Ankle}};
            const Stand S = Stood(B, Bear, Bear, Rest);
            double Bent[2];
            for (int F = 0; F < 2; ++F)
            {
                const double Side = F ? 1 : -1;
                Bent[F] = Knee(B, {S.Sway + Side * B.Hip, S.Ahead, B.Stand + S.Rise + Side * B.Hip * std::sin(Rad(S.HipRoll))},
                               Rest[F] + ((F == 1) != (Bear > 0) ? Roll(B, -S.Heel, Gait::Bent(-S.Heel)) : Spot()));
                Judge(Case, "bend of a knee", Bent[F], 9, 62);
            }
            Judge(Case, "one knee against the other", std::abs(Bent[0] - Bent[1]), 6, 45);
            if (Drawn < 1)
                Judge(Case, "free knee softer than the bearing one", Bent[Bear < 0] - Bent[Bear > 0], 6, 45);
            Judge(Case, "hips over the leg that carries, cm", S.Sway * Bear, .02 * B.Leg(), .12 * B.Leg());
            Judge(Case, "shoulders tip back over it", S.ChestRoll * S.HipRoll, -1e9, -1);
        }
    const double Scrub = Legs(103.27, 20);
    double Since = -1, Short = 1e9, Long = 0, Both = 0, All = 0, Last = Legs(0);
    for (double T = 0; T < 7200; T += .01)
    {
        const double Now = Legs(T);
        if (Now * Last < 0)
        {
            if (Since >= 0)
                Short = std::min(Short, T - Since), Long = std::max(Long, T - Since);
            Since = T;
        }
        Both += std::abs(Now) < .5;
        ++All;
        Last = Now;
    }
    Judge(Case, "shortest time on a leg", Short, 8, 9.5);
    Judge(Case, "longest time on a leg", Long, 13.5, 15);
    Judge(Case, "share with the weight on both", Both / All, 0, .05);
    Judge(Case, "repeatable by seed", Legs(103.27, 20) - Scrub, 0, 0);
    Judge(Case, "other seeds change the stance", std::abs(Legs(4., 20) - Legs(4., 21)), 1, 2);
}

void Delays()
{
    const std::string Case = "delayed motion";
    // Whatever moves itself starts at the hips. Whatever is moved, where it was touched.
    const double Own[] = {Late(Part::Hips), Late(Part::Chest), Late(Part::Head), Late(Part::Hands)};
    for (int I = 0; I < 3; ++I)
        Judge(Case, "a later part comes later", Own[I + 1] - Own[I], .03, .1);
    for (Part P : {Part::Hips, Part::Chest, Part::Hands})
        Judge(Case, "a knock on the head starts there", Late(P, Part::Head) - Late(Part::Head, Part::Head), .03, .2);
    for (Part P : {Part::Hips, Part::Chest, Part::Head, Part::Hands})
        Judge(Case, "the part touched moves first", Late(P, P), 0, 0);
    Trail Seen;
    for (double T = 0; T < 3; T += 1 / 144.)
        Seen.Note(T, std::sin(T));
    Judge(Case, "a trail against its track", std::abs(After(Seen, 2.9, Part::Hands) - std::sin(2.75)), 0, .001);
    Seen.Note(.5, 8);
    Seen.Note(.5, 9);
    Judge(Case, "new take discards the old samples", After(Seen, .5, Part::Hands), 9, 9);
    Seen.Note(2., -4);
    Judge(Case, "a gap resets the trail", After(Seen, 2., Part::Hands), -4, -4);
}

void Curves(const Body &B)
{
    Walk W{"", 6, [&](double T, Moment &M) { M.Cycles = T; M.Walk = 1; M.Now.At = {0, T * B.Stride(), 0}; }, true};
    const auto All = Go(B, W, 100);
    std::printf("share  hip-high knee  pitch bend ankle-y ankle-z   sway hipyaw hiproll chestyaw chestroll  arm elbow\n");
    for (int I = 300; I < 400; I += 5)
    {
        const Sample &S = All[I];
        const Spot A = S.P.Feet[1].At - S.Now.At;
        const Limb L = Arm(B, S.Cycles, true);
        std::printf("%5.2f %8.1f %5.0f %6.0f %4.0f %7.1f %7.1f %6.1f %6.1f %7.1f %8.1f %9.1f %5.0f %5.0f\n", (I - 300) / 100., S.Hip[1].Z, S.Knee[1],
                    S.P.Feet[1].Pitch, S.P.Feet[1].Bend, A.Y, A.Z, S.P.Body.Sway, S.P.Body.HipYaw, S.P.Body.HipRoll, S.P.Body.ChestYaw,
                    S.P.Body.ChestRoll, L.Swing, L.Elbow);
    }
}
} // namespace

int main(int Count, char **Words)
{
    for (int I = 1; I < Count; ++I)
        Old = Old || !std::strcmp(Words[I], "old");
    Body Broad, Slender, Laden, Small;
    Slender.Thigh = 59, Slender.Calf = 50.9, Slender.Hip = 11, Slender.Shoulder = 18.4;
    Slender.Heel = 7.5, Slender.Ball = 10, Slender.Toe = 20.5, Slender.Half = 8;
    Laden = Broad;
    Laden.Load = 1;
    // Nobody has this build yet. The walk must fit whoever comes next.
    Small = Broad;
    for (double *Part : {&Small.Thigh, &Small.Calf, &Small.Hip, &Small.Shoulder, &Small.Stand, &Small.Heel, &Small.Ball, &Small.Toe, &Small.Half})
        *Part *= .7;
    Small.Stand += 3.9; // The ankle keeps its height.
    if (Count > 1 && !std::strcmp(Words[1], "curves"))
    {
        Curves(Broad);
        Curves(Slender);
        return 0;
    }
    Delays();
    if (!Old)
        for (int Rate : {30, 60, 144})
            LevelStudy(Slender, Rate);
    int Cases = 0;
    const std::pair<const char *, Body> Builds[] = {{"broad", Broad}, {"slender", Slender}, {"laden", Laden}, {"small", Small}};
    for (const auto &Build : Builds)
    {
        const char *Who = Build.first;
        const Body B = Build.second;
        if (!Old)
            Waiting(Who, B);
        const double Long = Old ? 124 : B.Stride(), Speed = 1.06 * B.Leg();
        const auto SetOff = [=](double T, Moment &M) {
            // As the scenes do it, with nothing said about the end.
            const double Ramp = .9, Whole = 3 * Long, Hold = Whole / Speed - Ramp, S = T - 1;
            const double Far = S <= 0 ? 0 : S < Ramp ? Speed * S * S / (2 * Ramp) : S < Ramp + Hold ? Speed * (S - .5 * Ramp)
                             : Whole - Speed * std::pow(std::max(0., 2 * Ramp + Hold - S), 2) / (2 * Ramp);
            M.Walk = Ease(S, 0, .8 * Ramp) * (1 - Ease(S, 1.2 * Ramp + Hold, 2 * Ramp + Hold));
            M.Now.At = {0, Far, 0};
            M.Cycles = Far / Long;
        };
        // At ease the feet are closer than on guard.
        const auto Drawn = [](Moment &M) { M.Rest[0].Y *= .38, M.Rest[1].Y *= .38; };
        const std::vector<Walk> Walks = {
            {"steady", 6, [=](double T, Moment &M) {
                 M.Walk = 1;
                 M.Now.At = {0, Speed * T, 0};
                 M.Cycles = Speed * T / Long;
             }, true},
            {"set off and stop", 7, SetOff},
            {"set off from the lead leg", 7, [=](double T, Moment &M) { SetOff(T, M), Drawn(M), M.Bear = 1; }},
            {"set off from the rear leg", 7, [=](double T, Moment &M) { SetOff(T, M), Drawn(M), M.Bear = -1; }},
            {"waiting", 32, [=](double T, Moment &M) {
                 Drawn(M);
                 M.Bear = Legs(T, 7);
             }},
            {"short road", 2.4, [=](double T, Moment &M) {
                 // Two strides between two fights, with the end known.
                 const double U = Clamp(T / 2.3), Ramp = .15, V = std::min(U, 1 - U);
                 const double D = (V < Ramp ? V * V / (2 * Ramp) : V - Ramp * .5) / (1 - Ramp), P = U > .5 ? 1 - D : D;
                 const double Far = 2.9 * B.Leg();
                 M.Walk = Ease(U, 0, .15) * (1 - Ease(U, .85, 1));
                 M.Now.At = {0, Far * P, 0};
                 M.Cycles = 2 * P;
                 M.End = 2;
                 M.Stride = Far / 2;
                 M.Route = [=](double C) { return Place{{0, Far * .5 * C, 0}, 0}; };
             }},
            {"hill", 9, [=](double T, Moment &M) {
                 auto High = [](double Y) { return .1405 * (Clamp(Y - 200, 0, 420) - Clamp(Y - 800, 0, 420)); };
                 M.Walk = 1;
                 M.Now.At = {0, Speed * T, High(Speed * T)};
                 M.Cycles = Speed * T / Long;
                 M.Ground = [=](double, double Y, double) { return High(Y); };
             }},
            {"stairs", 8, [=](double T, Moment &M) {
                 const double Tread = .5 * Long;
                 M.Walk = 1;
                 M.Now.At = {0, .8 * Speed * T, .22 * Tread * Clamp((.8 * Speed * T - 300) / Tread + .5, 0, 5)};
                 M.Cycles = .8 * Speed * T / Long;
                 M.Ground = [=](double, double Y, double) { return .22 * Tread * Clamp(std::floor((Y - 300) / Tread) + 1, 0, 5); };
             }},
            {"bend", 6, [=](double T, Moment &M) {
                 const double Far = Speed * T, Round = 1.9 * B.Leg(), Angle = Clamp((Far - 150) / Round, 0, .6 * Pi);
                 const double After = std::max(0., Far - 150 - Round * Angle);
                 M.Walk = 1;
                 M.Now.At = {-(Round * (1 - std::cos(Angle)) + After * std::sin(Angle)), std::min(Far, 150.) + Round * std::sin(Angle) + After * std::cos(Angle), 0};
                 M.Now.Yaw = Angle * 180 / Pi;
                 M.Cycles = Far / Long;
             }},
            {"about turn behind a fade", 3, [=](double T, Moment &M) {
                 // Away from the pond, and back from the same place on the road.
                 const double Far = Speed * T;
                 M.Walk = 1;
                 M.Now = T < 1.2 ? Place{{0, -Far, 0}, 180} : Place{Turned({0, Far - 2.4 * Speed, 0}, 24), 24};
                 M.Cycles = Far / Long;
             }},
            {"turn on the spot", 4, [=](double T, Moment &M) { M.Now.Yaw = 130 * Ease(T, .5, 2.2); }},
        };
        for (const Walk &W : Walks)
            for (double Rate : {30., 60., 144.})
            {
                Study(std::string(Who) + (Rate == 30 ? " at 30" : Rate == 60 ? " at 60" : " at 144"), B, W, Rate);
                ++Cases;
            }
    }
    if (Failures)
        std::printf("%d of the numbers are wrong\n", Failures);
    else
        std::printf("Boots stay planted and hips stay over them in %d walks\n", Cases);
    return Failures ? 1 : 0;
}
