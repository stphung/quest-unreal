// Swings an arm through everything that a hero does with it, without Unreal.
// Built and judged by check_anatomy.py. Exits with 1 when an elbow goes where
// no elbow goes, or when a strapped plate flips, jumps or lets go of the arm.
#include "../Source/Quest/Anatomy.h"
#include "../Source/Quest/ArmAudit.h"
#include "../Source/Quest/ElbowStudy.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace Anatomy;

namespace
{
int Failures = 0, Reaches = 0;
constexpr double Degree = 180. / Pi;

// The worst of one measure, and where it was.
struct Worst
{
    const char *What;
    double Limit, Value = 0.;
    std::string Where{};
    void Take(double Now, const std::string &At)
    {
        if (Meadow::ArmStudy::Worse(Now, Value))
        {
            Value = Now;
            Where = At;
        }
    }
    void Judge()
    {
        const bool Good = std::isfinite(Value) && Value <= Limit;
        Failures += !Good;
        std::printf("%s %-58s %7.2f of %6.2f  %s\n", Good ? "ok    " : "FAILED", What, Value, Limit, Where.c_str());
    }
};

// Where the hand goes about its own shoulder, with X away from the body.
struct Hold
{
    const char *Name;
    Vec At;
};
const Hold Holds[] = {{"hang", {9, 9, -84}},    {"ahead", {4, 86, 2}},   {"above", {12, 10, 88}},   {"aside", {86, 8, 4}},
                      {"brow", {-12, 38, 34}},  {"across", {-46, 36, -10}}, {"ready", {-13, 45, -52}}, {"wound", {8, -6, 42}},
                      {"through", {-52, 42, -48}}, {"behind", {14, -40, -72}}, {"other brow", {-33, 38, 28}}, {"chin", {-20, 30, 15}},
                      {"hilt over the head", {-20, 15, 60}}, {"belt", {-10, 25, -45}}, {"fist", {5, 20, 70}}};

struct Arm
{
    const char *Name;
    Rest Of;
    Vec Root; // Of the collarbone.
};
// Where the films lay an empty hand, and how they turn it, from the numbers in
// their files. X is away from the body, about the shoulder of the first hero.
struct Laid
{
    const char *Name;
    Vec At;
    double Pitch, Yaw, Bank;
};
const Laid Films[] = {{"hang", {15, -5, -72}, 0, 0, 68},          {"shield, Black Mouth", {-28, 23, 8}, 0, 0, 24},
                      {"wide, Black Mouth", {10, 45, -25}, 0, 0, 60}, {"work, Hollow Throne", {17, 29, -71}, 0, 4, -39},
                      {"worked, Hollow Throne", {17, -3, -87}, 0, 4, -60}, {"face, Hollow Throne", {-17, 23, -18}, -6, 9, -72},
                      {"push, Hollow Throne", {15, 54, -38}, 23, -28, -54}, {"brow, Red Fault", {-45, 40, 25}, 0, -90, -148},
                      {"ward, Soulforge", {-21, 29, 1}, 70, 0, -30}, {"low across, Wailing Reach", {-64, 29, -62}, 0, 0, -42},
                      {"release, Wailing Reach", {17, 78, 7}, -18, -7, -81}, {"offer, Ascension", {21, 48, -14}, -41, 17, 30},
                      {"heart, Ascension", {-13, 25, -10}, -66, 17, 8}, {"hold, Stormbreaker", {-12, 34, -19}, 10, -25, 40},
                      {"shield, Stormbreaker", {-15, 40, 20}, -62, 20, 20}, {"touch, Gateway", {-5, 70, -10}, -9, -18, 43},
                      {"brush, Gateway", {-5, 60, -15}, -9, -18, 72},   {"heart, Last Boss", {0, 40, -30}, 0, 47, 79},
                      {"wonder, Last Boss", {-12, 50, 5}, 0, -39, -14}, {"mirror, Mirror Scar", {-5, 65, 0}, 0, 0, 88},
                      {"rise, Woven Lands", {5, 45, -30}, -26, 0, -86}, {"risen, Woven Lands", {5, 60, -10}, -26, 0, 45},
                      {"lock, Woven Lands", {5, 89, 0}, -24, 6, 30},  {"press, Woven Lands", {31, 75, -20}, -11, 4, -78},
                      {"stump, Haven", {-1, 60, -76}, 0, 0, 40},      {"knee, First Prestige", {5, 45, -55}, 60, 0, 0},
                      {"throat, First Prestige", {-25, 15, 0}, 15, 0, 0}};

// How a closed fist holds a weapon or a tool, with X away from the body.
struct Grasp
{
    const char *Name;
    Vec At, Fingers, Thumb;
};
const Grasp Grips[] = {{"guard", {-13, 45, -40}, {0, 1, -.3}, {0, .3, 1}},
                       {"ready", {-13, 45, -52}, {-.15, 1, .1}, {0, -.2, 1}},
                       {"wound", {8, -6, 42}, {-.2, .1, 1}, {.25, -1, -.35}},
                       {"through", {-52, 42, -48}, {-.7, .65, -.5}, {-.55, .1, .8}},
                       {"contact, blade ahead", {-10, 78, -20}, {0, .25, -1}, {0, 1, .25}},
                       {"contact, blade level", {-15, 75, -10}, {0, .05, -1}, {-.3, 1, .05}},
                       {"contact, low", {-20, 65, -50}, {0, -.3, -1}, {0, 1, -.3}},
                       {"rod", {-5, 55, -45}, {0, .5, -.85}, {0, .85, .5}},
                       {"spear", {0, 50, -45}, {.2, .4, -.9}, {0, .9, .4}},
                       {"hilt up", {-20, 15, 60}, {0, .9, .3}, {0, -.3, .95}},
                       {"across cut", {-40, 60, -10}, {0, .2, -1}, {-1, .3, .05}}};

// The rest poses in rowan.py and aspen.py. Every other body lies near these.
const Arm Bodies[] = {{"right", {{-29, -3, 178}, {-29, -3, 132}, {-29, 45, 132}, -1, {-6.73, -10.92, -2.72}, {}}, {-5, 8, 174}},
                      {"left", {{25, 10, 175}, {24.8, 25.3, 131.6}, {14, 58, 165}, 1, {4.60, -10.92, -2.72}, {}}, {5, 10, 174}},
                      {"slim right", {{-13.6, -1.6, 181.5}, {-13.6, -1.6, 142}, {-13.6, 39.9, 142}, -1, {-4.05, -8.38, -2.09}, {}}, {-3.6, 5, 179}},
                      {"slim left", {{13.9, 6.6, 179.5}, {13.9, 19.5, 142.2}, {4.4, 48, 170.8}, 1, {3.95, -8.38, -2.09}, {}}, {3.6, 6.6, 179}}};

// The guard that every body is sculpted in, from the same files: what the upper
// arm, the forearm and the hand turn by since the rest pose.
Turn Spun(const Vec &By) { return About(By, Length(By)); }
struct Cast
{
    Vec Upper, Lower, Hand;
};
Cast Guarded(double Side, bool Slim)
{
    if (Slim)
        return Side < 0 ? Cast{{.41, .42, 0}, {-.15, .01, -.45}, {-.94, .07, -.16}}
                        : Cast{{-.53, -.42, -.01}, {-.25, -.01, -.82}, {.34, -.06, -.55}};
    return Side < 0 ? Cast{{.45, .40, 0}, {-.14, 0, -.44}, {-.94, .06, -.17}}
                    : Cast{{-.55, -.42, -.01}, {-.25, -.02, -.84}, {.36, -.06, -.54}};
}

void CheckAudit()
{
    using Meadow::ArmStudy::RibDepth;
    using Meadow::ArmStudy::Wrung;
    using Peak = Meadow::ArmStudy::Worst;
    Peak Finite;
    Finite.Take(1.504, 17);
    Finite.Take(1.504, 18);
    Finite.Take(1., 19);
    bool Good = Finite.Value == 1.504 && Finite.Frame == 17;
    for (double X : {-.5, 0., .5, 26.})
        Good &= std::abs(RibDepth(X, 3., 150., 1.) - (26. - std::abs(X))) < 1e-10;
    struct Straight
    {
        Vec Upper{}, Lower{1, 0, 0}, Twist{2, 0, 0};
        double Fold = 0.;
    };
    const auto At = [](Vec V) { return V; };
    const Vec Skin{0, 1, 0};
    Good &= Wrung(Straight{}, At, Skin) == 0.;
    const double Inf = std::numeric_limits<double>::infinity();
    for (double Bad : {std::numeric_limits<double>::quiet_NaN(), Inf, -Inf})
    {
        for (int AtFrame : {16, 18, 20})
        {
            Peak Snap;
            for (int Frame = 16; Frame <= 20; ++Frame)
                Snap.Take(Frame == AtFrame ? Bad : Frame == 17 ? 2. : 1., Frame);
            Snap.Take(Inf, 21);
            Good &= !std::isfinite(Snap.Value) && Snap.Frame == AtFrame;
        }
        Straight Arm;
        Arm.Twist.X = Bad;
        Good &= !std::isfinite(Wrung(Arm, At, Skin)) && !std::isfinite(Wrung(Straight{}, At, Vec{Bad, 0, 0}));
        Good &= !std::isfinite(RibDepth(Bad, 3., 180., 1.)) && !std::isfinite(RibDepth(0., 3., Bad, 1.));
    }
    std::printf("%s arm audit: first invalid frame, straight elbow and chest centerline\n", Good ? "ok    " : "FAILED");
    Failures += !Good;
}

// Bare support hand at frame 82 of the arm study. Measuring toward the
// grip hid 15.85 degrees of a 30 degree twist behind the wrist bend.
void CheckElbow()
{
    const struct
    {
        Vec Upper, Lower, Twist, Palm;
        double Fold;
    } A{{23.757055, 6.643217, 180.156694}, {66.059517, -5.680708, 193.434970},
        {85.394412, -20.094379, 220.928823}, {94.233024, -17.030262, 227.447603}, 53.5};
    const auto At = [](const Vec &V) { return V; };
    const Vec Way = Unit(A.Lower - A.Upper), Hinge{-.148853956, -.914993703, -.375005363};
    const Vec Skin = About(Way, -A.Fold / Degree)(Hinge);
    const double Clean = Meadow::ArmStudy::Wrung(A, At, Skin);
    const double Twisted = Meadow::ArmStudy::Wrung(A, At, About(Way, -30. / Degree)(Skin));
    const bool Rejected = Clean < .001 && Twisted > 25. && std::abs(Twisted - 30.) < .001;
    std::printf("%s elbow audit: %.3f degrees clean, %.3f with 30 injected (limit 25)\n", Rejected ? "ok    " : "FAILED", Clean, Twisted);
    Failures += !Rejected;
}

// A grip sits to one side of the bones in a fitted hand. Both ends of
// the forearm have to turn around the elbow-to-wrist line. A difference
// bows the skin near halfway, even when the hand lands on its mark.
void CheckForearm()
{
    const Rest Arms[] = {{{-24, -2, 194}, {-24, -2, 155.36}, {-24, 38.32, 155.36}, -1, {-5.62, -8.73, -2.18}, {-5., -8., -2.}},
                         {{22, 8, 192}, {21.832, 20.852, 155.544}, {12.76, 48.32, 183.6}, 1, {4.2, -8.73, -2.18}, {4., -8., -2.}}};
    Worst Bow{"forearm skin away from the wrist axis, degrees", .01};
    Worst Pinch{"Rowan forearm radius lost between roll bones, percent", 2.};
    Worst Cap{"turn between the clavicle and the raised deltoid, degrees", 104.};
    const Turn Shrug{};
    for (const auto &R : Arms)
    {
        for (const auto &H : Holds)
        {
            const Vec Along = Unit(R.Hand + R.Heel - R.Elbow);
            const Pose P = Solve(R, R.Shoulder, R.Shoulder + Vec{R.Side * H.At.X, H.At.Y, H.At.Z} * .84, 0.);
            for (int I = -3; I <= 3; ++I)
            {
                const Turn Hand = About(P.Lower, I * Pi / 6.) * Toward({0., 1., 0.}, P.Lower);
                const Skin S = Flesh(R, P, Hand, false, 0., &Shrug);
                // Use the open upper arm of the sculpt to measure the skin
                // twist at the shoulder. The bones have different bind poses.
                if (P.Upper.Z > .6 || (P.Upper.Y > .43 && -R.Side * P.Upper.X > .5))
                {
                    const Vec U = Unit(R.Elbow - R.Shoulder);
                    const Vec Guard = R.Side > 0. ? Vec{-.54, -.225, -.01} : Vec{.45, .40, 0.};
                    const Turn Start = About(Guard, Length(Guard));
                    const Turn Open = Toward(Start(U), Unit({R.Side * .51, -.06, -1.})) * Start;
                    Cap.Take((S.Shoulder * (S.Clavicle * Open).Back()).Angle() * Degree, H.Name);
                }
                // The quadratic weights in rowan_form.roll_weights are
                // equal at midspan. At an interior stop they blend 1:6:1.
                const Vec Spoke = Unit(Cross(Along, {0., 0., 1.}));
                Vec Before{}, Prior{};
                for (int J = 0; J <= Skin::Sections; ++J)
                {
                    const Turn End = S.Forearm(J);
                    Bow.Take(Between(End(Along), P.Lower) * Degree, H.Name);
                    const Vec Here = End(Spoke);
                    if (J > 0)
                        Pinch.Take(100. * (1. - .5 * Length(Prior + Here)), H.Name);
                    if (J > 1)
                        Pinch.Take(100. * (1. - .125 * Length(Before + Prior * 6. + Here)), H.Name);
                    Before = Prior;
                    Prior = Here;
                }
            }
        }
    }
    Bow.Judge();
    Pinch.Judge();
    Cap.Judge();
}

void CheckSupport()
{
    // Same movement at different tick rates. A closeup should show the
    // weight settle. A cut, a held frame or a rigid plate cannot pump it.
    bool Good = true;
    double Low = 1., High = 0., Quiet = 0., Error = 0.;
    for (const int Hz : {24, 30, 60, 120, 240})
    {
        Bodice Shirt, Leather, Plate;
        double Peak = 0.;
        for (int I = 0; I <= 4 * Hz; ++I)
        {
            const double T = double(I) / Hz, Step = 2. * Pi * std::min(T, 3.);
            const Vec P{3. * std::sin(Step), 1.4 * std::sin(Step * 2.), 161. + 2.7 * std::cos(Step * 2.)};
            const Vec D = Shirt.Follow(P, T, 1, 1.);
            Peak = std::max(Peak, Length(D));
            Error = std::max(Error, Length(Leather.Follow(P, T, 1, .3) - D * .3));
            Good &= std::isfinite(Length(D)) && Length(D - Shirt.Follow(P, T, 1, 1.)) == 0. && Length(Plate.Follow(P, T, 1, 0.)) == 0.;
            if (T >= 3.4)
                Quiet = std::max(Quiet, Length(D));
        }
        Low = std::min(Low, Peak);
        High = std::max(High, Peak);
    }
    Bodice Fast;
    Vec P{};
    for (int I = 0; I < 180; ++I)
    {
        P.Z = I % 2 ? 4. : -4.;
        Good &= Length(Fast.Follow(P, I / 60., 1, 1.)) <= .68;
    }
    Good &= Length(Fast.Follow(P, 3., 1, 0.)) == 0.;
    for (int Reason = 0; Reason < 4; ++Reason)
    {
        Bodice Cut;
        Cut.Follow({}, 0., 1, 1.);
        Cut.Follow({}, .02, 1, 1.);
        Good &= Length(Cut.Follow({0., 0., 2.}, .04, 1, 1.)) > .01;
        const double T = Reason == 0 ? .4 : Reason == 1 ? 0. : .06;
        Good &= Length(Cut.Follow({0., 0., Reason == 2 ? 400. : 2.}, T, Reason == 3 ? 2 : 1, 1.)) == 0.;
    }
    // At 8 fps a walk still has a rhythm. Dropping a single 100 ms
    // frame must not clear the response and start it from rest.
    Bodice Slow;
    double Previous = 0.;
    for (int I = 0; I < 32; ++I)
    {
        const double T = I / 8.;
        const double Now = Length(Slow.Follow({0., 0., 2.7 * std::cos(4. * Pi * T)}, T, 1, 1.));
        if (I > 3)
            Good &= Now + Previous > .02 && Now < .4;
        Previous = Now;
    }
    Good &= Low > .1 && High < .35 && High - Low < .02 && Quiet < .001 && Error < 1e-8;
    std::printf("%s supported fabric, 24-240 Hz: %.3f to %.3f cm, settled %.5f cm\n", Good ? "ok    " : "FAILED", Low, High, Quiet);
    Failures += !Good;
}
} // namespace

int main(int Count, char **Given)
{
    CheckAudit();
    CheckSupport();
    CheckForearm();
    CheckElbow();
    const bool Table = Count > 1 && std::string(Given[1]) == "--poses";
    // The hand as one piece with the forearm, and one that bends at a wrist so far behind the grip.
    // The last are the sculpted hands. Their wrists lie behind a shaft, and move as the fingers open.
    std::vector<double> Palms{0., 11., -1.};
    if (Count > 2 && std::string(Given[1]) == "--wrist")
        Palms = {std::atof(Given[2])};
    Worst Odd{"share of raised arms behind the back or neck, percent", 2}, Jump{"elbow for each centimeter of the hand", 2.5},
        Tip{"tilt of the shoulder plate", 60}, Flip{"tilt of the lowest lame beside the arm", 35},
        Snap{"turn of a plate for each degree of the arm", 1.6}, Wring{"twist of the upper arm", 85},
        Crease{"elbow hinge away from the bend", .5}, Long{"stretch of a bone in centimeters", .01},
        Glide{"travel of the shoulder in centimeters", 11}, Shrug{"travel of the shoulder for each centimeter of the hand", .5},
        Break{"range that an empty wrist uses in the films", 1.25}, Jerk{"turn of an eased hand in one frame beyond what was asked", 5},
        Wrap{"turn of a bracer in one frame of a film, degrees", 35}, Seam{"skin of the upper arm away from its sculpted guard", 8},
        Wrung{"twist between both ends of the upper arm's skin", 80},
        Hard{"range that the wrist of a fist uses", 1.75},
        // Its handle lies along the forearm, where sliding the fist is no help. No wrist does
        // this. The elbow, the shoulder and the chest have to help before this can be 1.75 too.
        Level{"the same with a blade held level, still to be solved", 2.05},
        Slant{"slant of a handle in the fist", 36}, Slip{"turn of a fist for each degree of its handle", 12};
    Worst Miss{"hand short of a place in its reach, centimeters", 1}, Straight{"bend of a hand that hangs loose", .5};
    Worst Edge{"wrist roll against the back of the hand, degrees", .01};
    Worst Bow{"forearm skin axis 10 cm back from the wrist, cm off line", .01};
    for (const double Palm : Palms)
    for (Arm Body : Bodies)
    {
        const std::string Title = std::string(Body.Name) + (Palm > 0 ? ", wrist at " + std::to_string(int(Palm)) : Palm < 0 ? ", sculpted hand" : "");
        Body.Name = Title.c_str();
        const bool Slim = Body.Of.Upper() + Body.Of.Lower() < .95 * 94.;
        const Cast Made = Guarded(Body.Of.Side, Slim);
        const Vec U0 = Body.Of.Elbow - Body.Of.Shoulder, V0 = Body.Of.Hand - Body.Of.Elbow;
        const Rest &R = Body.Of;
        const double Full = R.Upper() + R.Lower(), Size = Full / 94.;
        Body.Of.Wrist = Palm >= 0 ? Vec{0, -Palm, 0} * Size : R.Heel;
        const Vec Ahead{0, 1, 0}, Above{0, 0, 1};
        const auto Settle = [&](const Vec &Target, const Vec &Fingers, const Vec &Thumb, double Holds, double Loose, Vec &Shoulder) {
            const Turn Asked = Carry(Ahead, Above, Fingers, Thumb);
            Shoulder = R.Shoulder;
            for (int Round = 0; Round < 2; ++Round)
                Shoulder = Body.Root + Collar(R.Shoulder - Body.Root, Target - R.Shoulder, Full,
                                              Reach(R, Shoulder, Target, Asked, Ahead, 0, Holds, Loose).Arm.Upper, R.Side);
            return Reach(R, Shoulder, Target, Asked, Ahead, 0, Holds, Loose);
        };
        // The offset of the hand and the line through the skin are different.
        // Probe both sides of the stretch of skin shared by the two bones.
        const auto CheckForearm = [&](const Pose &P, const Turn &Hand, const std::string &At) {
            if (Length(R.Wrist) > 0.)
            {
                const Skin S = Flesh(R, P, Hand, Slim);
                const Vec Back = Slim ? Unit(R.Elbow - R.Hand - R.Heel) : Unit(R.Heel);
                const Vec Inside = S.Wrist + S.Radius(Back * 10.);
                Bow.Take(Length(Inside - (P.Wrist - P.Lower * 10.)), At);
                if (Slim)
                {
                    Bow.Take(Length(S.Ulna(Back * -10.) - P.Lower * 10.), At + ", elbow end");
                    // The same axis can still leave a seam if the two ovals
                    // disagree about which way the thumb points.
                    const Vec Mark = Toward(Ahead, Back * -1.)(Above);
                    for (const double Tilt : {0., .26, -.26})
                    {
                        const Turn PalmTurn = Hand * About({1, 0, 0}, Tilt);
                        const Vec Thumb = Toward(PalmTurn(Ahead), P.Lower)(PalmTurn(Above));
                        const Skin Held = Flesh(R, P, Hand, Slim, Tilt);
                        Edge.Take(Between(Held.Radius(Mark), Thumb) * Degree, At);
                    }
                }
            }
        };
        // A straight arm stops just short of its full length. Nothing else may keep a hand from its place.
        const auto Missed = [&](const Pose &P, const Vec &Target, const Vec &Shoulder) {
            const double Far = Length(P.Wrist + (Target - P.Hand) - Shoulder) - (R.Upper() + R.Fore() - 1.6);
            return Length(P.Hand - Target) - std::max(0., Far);
        };
        {
            // The bones have to stand in the guard as the skin was made there.
            Pose P;
            P.Upper = Unit(Spun(Made.Upper)(U0));
            P.Lower = Unit(Spun(Made.Lower)(V0));
            P.Hinge = Unit(Cross(P.Upper, P.Lower));
            P.UpperTurn = Carry(Unit(U0), Unit(Cross(U0, V0)), P.Upper, P.Hinge);
            P.Elbow = R.Shoulder + P.Upper * R.Upper();
            P.Hand = P.Elbow + P.Lower * R.Lower();
            const Skin S = Flesh(R, P, Spun(Made.Hand));
            for (const Turn &End : {S.Shoulder, S.Biceps})
                Seam.Take((End * Spun(Made.Upper).Back()).Angle() * Degree, Body.Name);
        }
        for (const Grasp &G : Grips)
        {
            const std::string At = std::string(Body.Name) + ", " + G.Name;
            Vec Shoulder, Offset = G.At * Size, Fingers = Unit(G.Fingers), Thumb = Unit(G.Thumb - Fingers * Dot(Fingers, G.Thumb));
            for (Vec *V : {&Offset, &Fingers, &Thumb})
                V->X *= R.Side;
            const auto [P, Eased] = Settle(R.Shoulder + Offset, Fingers, Thumb, 1., 0., Shoulder);
            Miss.Take(Missed(P, R.Shoulder + Offset, Shoulder), At);
            CheckForearm(P, Eased * Carry(Ahead, Above, Fingers, Thumb), At);
            (std::string(G.Name) == "contact, blade level" ? Level : Hard).Take(Strain(P, Eased(Fingers), Eased(Thumb), R.Side), At);
            Slant.Take(Between(Thumb, Eased(Thumb)) * Degree, At);
            if (Table)
                std::printf("%-11s %-26s wrist %.2f to %.2f  handle slants %3.0f\n", Body.Name, G.Name, Strain(P, Fingers, Thumb, R.Side),
                            Strain(P, Eased(Fingers), Eased(Thumb), R.Side), Between(Thumb, Eased(Thumb)) * Degree);
            // Twist and tilt the handle a little every way, all around this grip.
            for (int Tilt = -60; Tilt <= 60; ++Tilt)
                for (const Vec &Axis : {Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}})
                {
                    const auto Hand = [&](double Angle) {
                        const Turn T = About(Axis, Angle / Degree);
                        return Reach(R, Shoulder, R.Shoulder + Offset, T * Carry(Ahead, Above, Fingers, Thumb), Ahead, 0, 1., 0.).Eased * T;
                    };
                    Slip.Take((Hand(Tilt + 1) * Hand(Tilt).Back()).Angle() * Degree, At);
                }
        }
        if (Palm < 0)
            Body.Of.Wrist = Slim ? Vec{1.55 * R.Side, -9.15, 0} : Vec{1.86 * R.Side, -11.25, 0};
        int High = 0, Wrong = 0;
        for (const Hold &From : Holds)
            for (const Hold &To : Holds)
            {
                // A hand behind the hip comes back past it before it goes anywhere else.
                if ((From.At.Y < -30 && To.At.Z > -40) || (To.At.Y < -30 && From.At.Z > -40))
                    continue;
                ++Reaches;
                Pose Last;
                Vec LastShoulder, LastTarget;
                const double Angle = Between(From.At, To.At);
                for (int I = 0; I <= 240; ++I)
                {
                    const double T = I / 240.;
                    // A hand swings about the shoulder and never cuts through the chest.
                    const Vec Way = About(Cross(From.At, To.At), Angle * T)(Unit(From.At));
                    Vec Offset = Way * (Length(From.At) * (1 - T) + Length(To.At) * T) * Size;
                    Offset.X *= R.Side;
                    const Vec Target = R.Shoulder + Offset;
                    Vec Shoulder;
                    // The hand points on from the shoulder, with the thumb on the side away from the elbow.
                    const Vec Point = Unit(Offset), Edge = ElbowSide(Point, R.Side, 0) * -1.;
                    const Pose P = Settle(Target, Point, Edge, 0., 0., Shoulder).Arm;
                    const Reached Hangs = Reach(R, Shoulder, Target, Carry(Ahead, Above, Point, Edge), Ahead, 0, 0., 1.);
                    Straight.Take(Between(Hangs.Eased(Point), Hangs.Arm.Lower) * Degree, "");
                    const std::string At = std::string(Body.Name) + ", " + From.Name + " to " + To.Name + " at " + std::to_string(I * 100 / 240) + "%";
                    Long.Take(std::abs(Length(P.Elbow - Shoulder) - R.Upper()) + std::abs(Length(P.Wrist - P.Elbow) - R.Fore()), At);
                    Miss.Take(Missed(P, Target, Shoulder), At);
                    if (P.Bend > .05)
                        Crease.Take(Between(P.Hinge, Cross(P.Upper, P.Lower)) * Degree, At);
                    Wring.Take(std::abs(P.Twist) * Degree, At);
                    Wrung.Take(std::abs(Flesh(R, P, Turn{}).Wrung) * Degree, At);
                    Glide.Take(Length(Shoulder - R.Shoulder) / Size, At);
                    const double Raise = Raised(P.Upper);
                    double Plane = std::atan2(P.Upper.Y, P.Upper.X * R.Side) * Degree;
                    Plane += Plane < -90 ? 360 : 0;
                    High += Raise > 70;
                    Wrong += Raise > 160 || (Raise > 70 && (Plane < -30 || Plane > 140));
                    const Vec Up{0, 0, 1};
                    Tip.Take(Between(Lame(P.Upper, R.Side, 0)(Up), Up) * Degree, At);
                    Flip.Take(Between(Lame(P.Upper, R.Side, 1)(Down), P.Upper) * Degree, At);
                    if (I)
                    {
                        const double Hand = Length(Target - LastTarget);
                        const double Turned = Between(P.Upper, Last.Upper);
                        if (Hand > .02)
                        {
                            Jump.Take(Length((P.Elbow - Shoulder) - (Last.Elbow - LastShoulder)) / Hand, At);
                            Shrug.Take(Length(Shoulder - LastShoulder) / Hand, At);
                        }
                        if (Turned > .002)
                            for (double Low : {0., .5, 1.})
                                Snap.Take((Lame(P.Upper, R.Side, Low) * Lame(Last.Upper, R.Side, Low).Back()).Angle() / Turned, At);
                    }
                    Last = P;
                    LastShoulder = Shoulder;
                    LastTarget = Target;
                }
            }
        // From one to another of the same film, and up from the side and back, in
        // half a second at 30 frames.
        for (const Laid &From : Films)
            for (const Laid &To : Films)
            {
                const std::string Scene = std::string(From.Name), Other = std::string(To.Name);
                const auto Title = [](const std::string &Name) { return Name.substr(std::min(Name.size(), Name.rfind(',') + 1)); };
                if (&From != Films && &To != Films && Title(Scene) != Title(Other))
                    continue;
                ++Reaches;
                Vec LastFingers, LastThumb, LastWay, AskedFingers, AskedThumb;
                double LastRoll = 0;
                for (int I = 0; I <= 15; ++I)
                {
                    const double T = Ease(0, 15, I);
                    const auto Turned = [&](const Laid &L, bool Thumb) {
                        const double P = L.Pitch / Degree, Y = L.Yaw / Degree, B = L.Bank / Degree;
                        return Thumb ? Vec{-(std::cos(B) * std::sin(P) * std::cos(Y) + std::sin(B) * std::sin(Y)),
                                           std::cos(Y) * std::sin(B) - std::cos(B) * std::sin(P) * std::sin(Y), std::cos(B) * std::cos(P)}
                                     : Vec{std::sin(B) * std::sin(P) * std::cos(Y) - std::cos(B) * std::sin(Y),
                                           std::sin(B) * std::sin(P) * std::sin(Y) + std::cos(B) * std::cos(Y), -std::sin(B) * std::cos(P)};
                    };
                    // The films lead the left hand. The right one mirrors it.
                    const auto Mirrored = [&](Vec V) {
                        V.X *= R.Side;
                        return V;
                    };
                    const Turn Part = Swing(Carry(Ahead, Above, Turned(From, false), Turned(From, true)),
                                            Carry(Ahead, Above, Turned(To, false), Turned(To, true)), T, [&](const Turn &Hold) {
                                                const Vec Point = Mirrored(Hold(Ahead)), Edge = Mirrored(Hold(Above));
                                                Vec Shoulder;
                                                return Wound(Settle(R.Shoulder + Mirrored(From.At + To.At) * (.5 * Size), Point, Edge, 0., 0., Shoulder).Arm,
                                                             Point, Edge);
                                            });
                    Vec Fingers = Mirrored(Part(Ahead)), Thumb = Mirrored(Part(Above)), Offset = Mirrored(From.At * (1 - T) + To.At * T) * Size;
                    Vec Shoulder;
                    const auto [P, Eased] = Settle(R.Shoulder + Offset, Fingers, Thumb, 0., 0., Shoulder);
                    const std::string At = std::string(Body.Name) + ", " + From.Name + " to " + To.Name + " at " + std::to_string(I * 100 / 15) + "%";
                    Miss.Take(Missed(P, R.Shoulder + Offset, Shoulder), At);
                    CheckForearm(P, Eased * Carry(Ahead, Above, Fingers, Thumb), At);
                    const double Before = Strain(P, Fingers, Thumb, R.Side);
                    const Vec Fingers0 = Fingers, Thumb0 = Thumb;
                    Fingers = Eased(Fingers);
                    Thumb = Eased(Thumb);
                    Break.Take(Strain(P, Fingers, Thumb, R.Side), At);
                    const double Rolls = Roll(P, Fingers, Thumb);
                    if (Table && &From == &To && !I)
                        std::printf("%-11s %-26s raised %4.0f plane %4.0f bend %4.0f  wrist %.2f to %.2f  roll %4.0f\n", Body.Name, From.Name,
                                    Raised(P.Upper), std::atan2(P.Upper.Y, P.Upper.X * R.Side) * Degree, P.Bend * Degree, Before,
                                    Strain(P, Fingers, Thumb, R.Side), Rolls * Degree);
                    if (I)
                    {
                        // What the film and the forearm did anyway is no fault of the wrist.
                        const double Asked = Carry(AskedFingers, AskedThumb, Fingers0, Thumb0).Angle() + Between(P.Lower, LastWay);
                        Jerk.Take((Carry(LastFingers, LastThumb, Fingers, Thumb).Angle() - Asked) * Degree, At);
                        Wrap.Take(std::abs(Rolls - LastRoll) * Degree, At);
                    }
                    LastFingers = Fingers;
                    LastThumb = Thumb;
                    AskedFingers = Fingers0;
                    AskedThumb = Thumb0;
                    LastWay = P.Lower;
                    LastRoll = Rolls;
                }
            }
        Odd.Take(100. * Wrong / std::max(1, High), Body.Name);
        if (Table)
            for (const Hold &At : Holds)
            {
                Vec Shoulder, Offset = At.At * Size;
                Offset.X *= R.Side;
                const Vec Point = Unit(Offset);
                const Pose P = Settle(R.Shoulder + Offset, Point, ElbowSide(Point, R.Side, 0) * -1., 0., 0., Shoulder).Arm;
                const Vec Moved = Shoulder - R.Shoulder;
                std::printf("%-11s %-19s raised %4.0f plane %4.0f bend %4.0f twist %4.0f  shoulder out %4.1f ahead %4.1f up %4.1f  plate %3.0f\n",
                            Body.Name, At.Name, Raised(P.Upper), std::atan2(P.Upper.Y, P.Upper.X * R.Side) * Degree, P.Bend * Degree,
                            P.Twist * Degree, Moved.X * R.Side, Moved.Y, Moved.Z, Lame(P.Upper, R.Side, 0).Angle() * Degree);
            }
    }
    for (Worst *W : {&Odd, &Jump, &Tip, &Flip, &Snap, &Wring, &Crease, &Long, &Glide, &Shrug, &Break, &Jerk, &Wrap, &Seam, &Wrung, &Hard, &Level, &Slant, &Slip, &Miss, &Straight, &Bow, &Edge})
        W->Judge();
    if (!Failures)
        std::printf("The arm bends and stays strapped in %d reaches\n", Reaches);
    return Failures ? 1 : 0;
}
