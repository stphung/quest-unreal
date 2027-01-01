// Puts the cloth of the cloaks through a day on the road, without Unreal.
// Built and judged by check_cloth.py. Exits with 1 when a cape stands still,
// passes through its wearer, tears, or fails to recover.
#include "../Source/Quest/Cloth.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>

using namespace Cloth;

namespace
{
constexpr int Wide = 25, Long = 19;
constexpr float Pi = 3.14159265f;
int Failures = 0;

void Expect(bool Good, const std::string &Case, const char *What, double Got)
{
    if (!Good)
    {
        ++Failures;
        std::printf("FAILED %s: %s (%.2f)\n", Case.c_str(), What, Got);
    }
}

Frame Turned(const Vec &At, float Yaw, float Lean)
{
    Frame F;
    const Vec Side{std::cos(Yaw), std::sin(Yaw), 0}, Ahead{-std::sin(Yaw), std::cos(Yaw), 0}, Up{0, 0, 1};
    F.X = Side;
    F.Y = Ahead * std::cos(Lean) - Up * std::sin(Lean);
    F.Z = Ahead * std::sin(Lean) + Up * std::cos(Lean);
    // Bend at the hips, 110 above the ground.
    F.P = At + Up * 110.f - F.Z * 110.f;
    return F;
}

// Where the hero stands, which way they face, how far they bow, and how far
// through a stride they are.
struct Stance
{
    Vec At;
    float Yaw = 0, Lean = 0, Stride = 0;
};

Wearer Stand(const Stance &S)
{
    Wearer W;
    W.Chest = Turned(S.At, S.Yaw, S.Lean);
    W.Hips = Turned(S.At, S.Yaw, 0);
    W.Floor = S.At.Z;
    for (float Side : {-1.f, 1.f})
    {
        const float Swing = Side * std::sin(S.Stride);
        const Vec Hip{Side * 10, 0, 105}, Knee{Side * 11, 18 * Swing + 4, 58}, Heel{Side * 11, 34 * Swing - 6, 12};
        W.Add(W.Hips.Out(Hip), W.Hips.Out(Knee), 13.5f);
        W.Add(W.Hips.Out(Knee), W.Hips.Out(Heel), 11.5f);
        const Vec Shoulder{Side * 27, 0, 176}, Elbow{Side * 35, -8 - 10 * Swing, 146}, Hand{Side * 30, 16 - 14 * Swing, 124};
        W.Add(W.Chest.Out(Shoulder), W.Chest.Out(Elbow), 9);
        W.Add(W.Chest.Out(Elbow), W.Chest.Out(Hand), 8);
    }
    return W;
}

Fabric Cut(bool Mane)
{
    Fabric F;
    F.Torso.Clear(80, 215);
    F.Skirt.Clear(50, 140);
    for (float A = 0; A < 2 * Pi; A += .04f)
        for (float Z = 50; Z < 195; Z += 1.5f)
            (Z < 125 ? F.Skirt : F.Torso).Mark({(Z < 125 ? 20.f : 25.f) * std::cos(A), 15.f * std::sin(A), Z});
    F.Torso.Finish();
    F.Skirt.Finish();
    std::vector<Vec> Seam;
    for (int I = 0; I < Wide; ++I)
    {
        const float S = 1.f - 2.f * I / (Wide - 1.f), X = 27.5f * S, Z = 180.f - 6.5f * S * S;
        Seam.push_back({X, std::min(F.Torso.At(X, Z), 0.f) - 1.6f - 2.6f * (1.f + std::cos(S * 5.f * Pi)), Z});
    }
    F.Weave(Wide, Long, Seam, 1.f, [](int I, int J) {
        const float S = 1.f - 2.f * I / (Wide - 1.f), T = J / (Long - 1.f);
        return Vec{S * (38.f + 44.f * T), 0, -145.f * T};
    });
    F.Weave(1, 13, {F.Torso.Knot({-7, -5, 184})}, 4.4f, [](int, int J) { return Vec{0, 0, -115.f * J / 12.f}; });
    if (Mane)
    {
        F.Weave(1, 7, {Vec{0, -20, 184}}, .4f, [](int, int J) { return Vec{0, 0, -8.f * J}; });
        F.Panels.back().Over = 2.5f;
        F.Panels.back().Grip = 7;
    }
    return F;
}

// What was seen of the hem, on the wearer, over a while.
struct Watch
{
    std::vector<Vec> Hem;
    float Deep = -1e4f, Taut = 0, Fast = 0, High = -1e4f, Jerk = 0;
    float HighestHem = -1e4f;
    bool Sound = true;

    Vec Mean() const
    {
        Vec M;
        for (const Vec &P : Hem)
            M += P;
        return M * (1.f / std::max<size_t>(Hem.size(), 1));
    }
    // Usual distance from the middle of its swing.
    float Sway() const
    {
        const Vec M = Mean();
        float Sum = 0;
        for (const Vec &P : Hem)
            Sum += Dot(P - M, P - M);
        return std::sqrt(Sum / std::max<size_t>(Hem.size(), 1));
    }
};

struct Scene
{
    Fabric Cloth;
    Air Wind;
    double Now = 40;
    float Rate = 60;

    explicit Scene(bool Mane = false, bool Calm = false) : Cloth(Cut(Mane))
    {
        Wind.Calm = Calm;
        Wind.Seconds = Now;
        Cloth.Settle(Stand({}), Wind);
    }
    void See(Watch &W, const Wearer &Body) const
    {
        const Panel &P = Cloth.Panels[0];
        const Vec Hem = Body.Chest.In(Cloth.Points[P.At(P.Columns / 4, P.Rows - 1)]);
        if (!W.Hem.empty())
            W.Jerk = std::max(W.Jerk, Length(Hem - W.Hem.back()));
        W.Hem.push_back(Hem);
        for (int I = 0; I < P.Columns; ++I)
        {
            const float Rise = Cloth.Points[P.At(I, P.Rows - 1)].Z - Cloth.Points[P.At(I, 0)].Z;
            W.HighestHem = std::max(W.HighestHem, Rise);
        }
        W.Deep = std::max(W.Deep, Cloth.Depth(Body));
        W.Taut = std::max(W.Taut, Cloth.Stretch());
        W.Fast = std::max(W.Fast, Cloth.Fastest());
        for (const Vec &At : Cloth.Points)
        {
            W.Sound &= std::isfinite(At.X) && std::isfinite(At.Y) && std::isfinite(At.Z);
            W.High = std::max(W.High, At.Z - Body.Chest.Out({0, 0, 184}).Z);
        }
    }
    Watch Play(float Seconds, const std::function<Stance(float)> &Pose)
    {
        Watch W;
        const int Frames = int(Seconds * Rate);
        for (int F = 1; F <= Frames; ++F)
        {
            Now += 1. / Rate;
            Wind.Seconds = Now;
            const Wearer Body = Stand(Pose(F / Rate));
            Cloth.Step(1. / Rate, Body, Wind);
            See(W, Body);
        }
        return W;
    }
};

// True of every cape at every moment. A blow may pull a thread for an instant.
void Sane(const std::string &Case, const Watch &W, bool Violent = false)
{
    Expect(W.Sound, Case, "a point is not a number", 0);
    Expect(W.Deep < .6f, Case, "the cape went into the body, cm", W.Deep);
    Expect(W.Taut < (Violent ? 3.f : 1.35f), Case, "a thread stretched, of its length", W.Taut);
    Expect(W.Fast < Fabric::Speed * 1.001f, Case, "the cape moved too fast, cm/s", W.Fast);
    Expect(W.High < (Violent ? 75 : 45), Case, "the cape flew over the shoulders, cm", W.High);
}

float Ease(float T)
{
    T = std::min(std::max(T, 0.f), 1.f);
    return T * T * (3 - 2 * T);
}
} // namespace

int main(int Count, char **Words)
{
    if (Count > 1)
    {
        // Print the breeze at one place and time, to hold against the grass.
        std::printf("%.6f\n", Bend({std::stof(Words[1]), std::stof(Words[2]), std::stof(Words[3])}, std::stof(Words[4])));
        return 0;
    }
    const auto Still = [](float) { return Stance{}; };
    const auto Walk = [](float T) { return Stance{{0, 118.f * T, 0}, 0, .05f, 5.8f * T}; };

    // The scarf must emerge from the collar, even when the cape
    // billows well clear of the back.
    {
        const Fabric Cape = Cut(false);
        const Vec Knot = Cape.Panels[1].Seam[0];
        const float Gap = Cape.Torso.At(Knot.X, Knot.Z) - Knot.Y;
        Expect(Gap <= 0 && Gap >= -4, "scarf", "distance from collar to ribbon, cm", Gap);
    }

    // Reach around the same ribbon from either side. Both arms must
    // separate it from the sleeve, without dropping the outside collider.
    for (bool Outside : {false, true})
    {
        Fabric Strip;
        Strip.Weave(1, 2, {{0, -35, 160}}, 0.f, [](int, int J) { return Vec{0, 0, -20.f * J}; });
        Wearer Body;
        Body.Add({0, -35, 125}, {0, -35, 150}, 5.f, Outside);
        Strip.Settle(Body, {});
        const float Gap = (Strip.Points.back().Y + 35.f) * (Outside ? 1.f : -1.f);
        Expect(Gap > 5.f, "sling", "inside or outside forearm separation, cm", Gap);
    }

    // Catch a loose hem, scarf and hair between the hero and a slung
    // weapon. Try both shoulder widths through a complete stride.
    for (const Sling &Strap : {Sling(1.f, 1), Sling(13.6f / 29.f, 1),
                               Sling(24.f / 29.f, 1, 0, true), Sling(13.6f / 29.f, 1, 0, true),
                               Sling(24.f / 29.f, 1, 194.f), Sling(13.6f / 29.f, 1, 181.5f)})
    {
        Fabric Cape = Cut(true);
        float Worst = 0;
        for (int I = 0; I < 150; ++I)
        {
            const float T = I / 60.f;
            Wearer W = Stand(Walk(T));
            W.Strap = Strap;
            Air Wind;
            Wind.Seconds = T;
            if (!I)
                Cape.Settle(W, Wind);
            else
                Cape.Step(1. / 60., W, Wind);
            for (const Vec &Point : Cape.Points)
            {
                const Vec P = W.Chest.In(Point);
                Worst = std::max(Worst, W.Strap.Inside(P) - P.Y);
            }
        }
        Expect(Worst < .1f, "sling", "cape through a stowed weapon, cm", Worst);
    }

    // Standing in the breeze. It may never rest, in any stretch of four seconds.
    Vec Rest;
    float Lively = 0;
    for (float Rate : {30.f, 60.f, 144.f})
    {
        const std::string Case = "standing at " + std::to_string(int(Rate)) + " pictures a second";
        Scene S(true);
        S.Rate = Rate;
        Watch All;
        for (int Part = 0; Part < 5; ++Part)
        {
            const Watch W = S.Play(4, Still);
            Sane(Case, W);
            Expect(W.Fast < 700, Case, "the cape buzzes, cm/s", W.Fast);
            Expect(W.Sway() > 3, Case, "the cape stands still, sway in cm", W.Sway());
            All.Hem.insert(All.Hem.end(), W.Hem.begin(), W.Hem.end());
        }
        Expect(All.Sway() < 30, Case, "the breeze throws the cape about, sway in cm", All.Sway());
        Expect(S.Cloth.Restarts == 0, Case, "the cape started again without a reason", S.Cloth.Restarts);
        if (Rate == 30)
            Rest = All.Mean();
        else
            Expect(Length(All.Mean() - Rest) < 6, Case, "it hangs elsewhere than at 30, cm", Length(All.Mean() - Rest));
        Lively = All.Sway();
        std::printf("%-38s sway %5.1f cm\n", Case.c_str(), All.Sway());
    }
    {
        Scene S(true, true);
        const Watch W = S.Play(16, Still);
        Sane("reduced motion", W);
        Expect(W.Sway() < .4f * Lively, "reduced motion", "the cape is not much calmer, sway in cm", W.Sway());
        std::printf("%-38s sway %5.1f cm\n", "reduced motion", W.Sway());
    }
    {
        Scene S(true);
        S.Play(2, Walk);
        const Watch W = S.Play(6, [&](float T) { return Walk(T + 2); });
        Sane("walking", W);
        Expect(W.Mean().Y < Rest.Y - 15, "walking", "the cape does not stream behind, cm", W.Mean().Y - Rest.Y);
        std::printf("%-38s hem %5.1f cm further back\n", "walking", Rest.Y - W.Mean().Y);
        // Stop, and it falls back to where it hung.
        S.Play(3, [&](float) { return Stance{Walk(8).At, 0, 0, 0}; });
        const Watch After = S.Play(12, [&](float) { return Stance{Walk(8).At, 0, 0, 0}; });
        Sane("stopping", After);
        Expect(Length(After.Mean() - Rest) < 14, "stopping", "the cape did not settle, cm", Length(After.Mean() - Rest));
    }
    {
        // Half a turn on the spot. The hem comes round after the shoulders.
        Scene S(true);
        const Watch W = S.Play(1.2f, [](float T) { return Stance{{}, Pi * Ease(T / .8f), 0, 0}; });
        Sane("turning", W, true);
        Expect(S.Cloth.Restarts == 0, "turning", "the cape reset during the pivot", S.Cloth.Restarts);
        float Side = 0;
        for (const Vec &P : W.Hem)
            Side = std::max(Side, std::abs(P.X - Rest.X));
        Expect(Side > 14, "turning", "the hem does not lag behind the turn, cm", Side);
        std::printf("%-38s hem %5.1f cm behind\n", "turning", Side);
    }
    {
        // Twenty strikes, each a coil, a drop over the front foot and back up.
        Scene S(true);
        const Watch W = S.Play(20, [](float T) {
            const float P = std::fmod(T, 1.f), Hit = Ease((P - .3f) / .12f) * (1 - Ease((P - .6f) / .3f));
            return Stance{{0, 40 * Hit, -14 * Hit}, .7f * Ease(P / .25f) * (1 - Ease((P - .3f) / .12f)), .95f * Hit, 0};
        });
        Sane("striking", W, true);
        Expect(W.Sway() > 6, "striking", "the cape ignores the blows, sway in cm", W.Sway());
        std::printf("%-38s sway %5.1f cm\n", "striking", W.Sway());
    }
    {
        // Down on one knee, bowed, and up again.
        Scene S(true);
        Sane("kneeling", S.Play(8, [](float T) {
            const float Down = Ease(T / 1.5f) * (1 - Ease((T - 6) / 1.5f));
            return Stance{{0, 0, -48 * Down}, 0, .5f * Down, 0};
        }));
    }
    // Whatever is not motion starts from a calm pose, and never as a throw.
    const struct { const char *Name; double Step; Vec Jump; float Yaw; } Breaks[] = {
        {"a pause of ten seconds", 10, {}, 0},
        {"a hidden window for an hour", 3600, {}, 0},
        {"a clock that went back", -2, {}, 0},
        {"a time that is not a number", std::numeric_limits<double>::quiet_NaN(), {}, 0},
        {"another place", 1 / 60., {900, -4000, 60}, 2},
        {"a small jump", 1 / 60., {0, 90, 0}, 0},
    };
    for (const auto &B : Breaks)
    {
        Scene S(true);
        S.Play(3, Walk);
        Stance There;
        There.At = Walk(3).At + B.Jump;
        There.Yaw = B.Yaw;
        const Wearer Body = Stand(There);
        if (B.Step > 0)
            S.Wind.Seconds = S.Now += B.Step;
        const int Before = S.Cloth.Restarts;
        S.Cloth.Step(B.Step, Body, S.Wind);
        Watch W;
        S.See(W, Body);
        Sane(B.Name, W);
        Expect(S.Cloth.Restarts == Before + 1, B.Name, "the cape did not start again", S.Cloth.Restarts - Before);
        Expect(W.Fast < 320, B.Name, "it does not start calm, cm/s", W.Fast);
        const Watch After = S.Play(3, [&](float) { return There; });
        Sane(B.Name, After);
        Expect(After.Jerk * S.Rate < 420, B.Name, "it jerked after the start, cm/s", After.Jerk * S.Rate);
    }
    for (float Rate : {30.f, 60.f})
    {
        // On retreat the hero is still bent forward and walking when the
        // dungeon gives way to the road, almost in place but facing back.
        Scene S(true);
        S.Rate = Rate;
        S.Play(1, Walk);
        const Stance Exit{{0, 126, 0}, Pi - .07f, .25f, 5.8f};
        const Watch W = S.Play(1, [&](float T) {
            Stance Road = Exit;
            Road.At.Y -= 118.f * T;
            Road.Stride += 5.8f * T;
            return Road;
        });
        const std::string Case = "dungeon exit at " + std::to_string(int(Rate)) + " fps";
        Sane(Case, W, true);
        Expect(W.HighestHem < 0, Case, "hem above its shoulder seam, cm", W.HighestHem);
        Expect(S.Cloth.Restarts == 0, Case, "the cape lost its drape at the cut", S.Cloth.Restarts);
    }
    for (const bool Pressed : {false, true})
    {
        // A scene can put the hero far below the road, out of its picture.
        // The second time a floor presses all of the cloth flat.
        Fabric Cape = Cut(true);
        Wearer Body = Stand({{-9000, 61000, -20000}});
        Body.Floor = Pressed ? -9999.f : Wearer().Floor;
        Air Wind;
        Cape.Settle(Body, Wind);
        bool Sound = true;
        for (int I = 1; I <= 1800; ++I)
        {
            Wind.Seconds = I / 60.;
            Cape.Step(1. / 60., Body, Wind);
            for (const Vec &At : Cape.Points)
                Sound &= std::isfinite(At.X) && std::isfinite(At.Y) && std::isfinite(At.Z);
        }
        const Panel &P = Cape.Panels[0];
        const float Rise = Cape.Points[P.At(P.Columns / 2, P.Rows - 1)].Z - Cape.Points[P.At(P.Columns / 2, 0)].Z;
        Expect(Sound, Pressed ? "pressed flat" : "far below", "a point is not a number", 0);
        Expect(Pressed || Rise < -50, "far below", "the hem does not hang, cm", Rise);
    }
    {
        // A held picture. Moving the hero by hand takes the cape along.
        Scene S(true);
        S.Play(2, Walk);
        const Wearer A = Stand(Walk(2));
        Stance Moved = Walk(2);
        Moved.At += {30, 10, 0};
        Moved.Yaw = .4f;
        const Wearer B = Stand(Moved);
        const std::vector<Vec> Was = S.Cloth.Points;
        S.Cloth.Step(0, B, S.Wind);
        float Off = 0;
        for (size_t I = 0; I < Was.size(); ++I)
            Off = std::max(Off, Length(B.Chest.In(S.Cloth.Points[I]) - A.Chest.In(Was[I])));
        Expect(Off < .05f, "a held picture", "the cape moved on its own, cm", Off);
    }
    {
        // A film is rendered twice, and must match itself.
        Scene A(true), B(true);
        A.Play(4, Walk);
        B.Play(4, Walk);
        float Off = 0;
        for (size_t I = 0; I < A.Cloth.Points.size(); ++I)
            Off = std::max(Off, Length(A.Cloth.Points[I] - B.Cloth.Points[I]));
        Expect(Off == 0, "the same steps twice", "the cape differs, cm", Off);
    }
    {
        Scene S(true);
        const auto Began = std::chrono::steady_clock::now();
        S.Play(10, Walk);
        const double Spent = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
        std::printf("%-38s %.2f ms a picture, with the measuring\n", "cost", Spent / 600);
    }
    if (Failures)
        return 1;
    std::printf("The cape hangs, sways, streams, lags, settles and recovers in 21 scenes\n");
    return 0;
}
