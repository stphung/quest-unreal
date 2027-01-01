#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// A small cloth. Points on a grid keep their distances, hang, take the wind
// and stay behind the body that wears them. Plain C++ without Unreal, so that
// Tools/check_cloth.py can put it through storms and falls on any computer.
// Centimeters and seconds, X across, Y forward and Z up on the wearer.
namespace Cloth
{
struct Vec
{
    float X = 0, Y = 0, Z = 0;
    Vec operator+(const Vec &B) const { return {X + B.X, Y + B.Y, Z + B.Z}; }
    Vec operator-(const Vec &B) const { return {X - B.X, Y - B.Y, Z - B.Z}; }
    Vec operator*(float K) const { return {X * K, Y * K, Z * K}; }
    void operator+=(const Vec &B) { *this = *this + B; }
    void operator-=(const Vec &B) { *this = *this - B; }
};
inline float Dot(const Vec &A, const Vec &B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
inline Vec Cross(const Vec &A, const Vec &B)
{
    return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X};
}
inline float Length(const Vec &A) { return std::sqrt(Dot(A, A)); }
inline Vec Unit(const Vec &A) { return A * (1.f / std::max(Length(A), 1e-6f)); }
inline Vec Mix(const Vec &A, const Vec &B, float T) { return A + (B - A) * T; }

// The place and turn of one stiff piece.
struct Frame
{
    Vec P, X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
    Vec Out(const Vec &L) const { return P + X * L.X + Y * L.Y + Z * L.Z; }
    Vec In(const Vec &W) const
    {
        const Vec D = W - P;
        return {Dot(D, X), Dot(D, Y), Dot(D, Z)};
    }
};
inline Frame Mix(const Frame &A, const Frame &B, float T)
{
    Frame F;
    F.P = Mix(A.P, B.P, T);
    F.Y = Unit(Mix(A.Y, B.Y, T));
    F.X = Unit(Cross(F.Y, Mix(A.Z, B.Z, T)));
    F.Z = Cross(F.X, F.Y);
    return F;
}

// How far back a stiff piece reaches, measured from the mesh that is drawn.
// A cloth may touch this surface and never pass it, however fast it moves.
struct Relief
{
    static constexpr float Cell = 3.f, Open = 1e4f;
    static constexpr int Wide = 45;
    float Bottom = 0;
    int Tall = 0;
    std::vector<float> Back;

    void Clear(float From, float To)
    {
        Bottom = From;
        Tall = int((To - From) / Cell) + 1;
        Back.assign(size_t(Wide) * Tall, Open);
    }
    void Mark(const Vec &P)
    {
        const int I = int(std::floor(P.X / Cell + Wide * .5f)), J = int(std::floor((P.Z - Bottom) / Cell + .5f));
        if (I >= 0 && I < Wide && J >= 0 && J < Tall)
            Back[J * Wide + I] = std::min(Back[J * Wide + I], P.Y);
    }
    // Close the gaps between the plates and let the sides fall away forward,
    // so that a hem can wrap a hip without a sharp edge to catch on.
    void Finish()
    {
        for (int J = 0; J < Tall; ++J)
        {
            float *Row = &Back[J * Wide];
            for (int I = 1; I < Wide; ++I)
                Row[I] = std::min(Row[I], Row[I - 1] + Cell * 1.3f);
            for (int I = Wide - 2; I >= 0; --I)
                Row[I] = std::min(Row[I], Row[I + 1] + Cell * 1.3f);
        }
        for (int I = 0; I < Wide; ++I)
        {
            for (int J = 1; J < Tall; ++J)
                Back[J * Wide + I] = std::min(Back[J * Wide + I], Back[(J - 1) * Wide + I] + Cell * .8f);
            for (int J = Tall - 2; J >= 0; --J)
                Back[J * Wide + I] = std::min(Back[J * Wide + I], Back[(J + 1) * Wide + I] + Cell * .8f);
        }
    }
    // Limit of Y at this place. Beyond the piece there is none.
    float At(float X, float Z) const
    {
        const float U = X / Cell + Wide * .5f - .5f, V = (Z - Bottom) / Cell;
        if (!Tall || U < 0 || U > Wide - 1.001f || V < 0 || V > Tall - 1.001f)
            return Open;
        const int I = int(U), J = int(V);
        const float S = U - I, T = V - J, *A = &Back[J * Wide + I], *B = A + Wide;
        return (A[0] + (A[1] - A[0]) * S) * (1 - T) + (B[0] + (B[1] - B[0]) * S) * T;
    }
    // Fasten the silk under the rolled collar. The cape seam includes
    // the depth of the pleats and can be several fingers behind it.
    Vec Knot(Vec Nape) const
    {
        const float Collar = At(Nape.X, Nape.Z);
        if (Collar < Open)
            Nape.Y = Collar + 3.f;
        return Nape;
    }
};

struct Bone
{
    Vec A, B;
    float R = 0;
    bool Outside = false;
};

// A long weapon rides flat on the outside of the cape. The same
// diagonal locates the hook and presses the cloth against the back.
// Beyond the guard and pommel, leave the hem free to catch the wind.
struct Sling
{
    Vec Hook;
    Vec Axis = Unit({.46f, -.085f, .89f});
    float Weight, Pressure;
    explicit Sling(float Frame = 1, float Closed = 0, float DrawHeight = 0, bool Spear = false, float ShaftLoad = 0)
        : Hook{-16.f * Frame, -29.f - 27.f * Frame, 135.f}, Weight(Closed), Pressure(std::max(Closed, ShaftLoad))
    {
        // The greatsword pivots at the grip. Seat it at the sword shoulder
        // and measure along the blade so the guard still holds the cape in.
        if (DrawHeight > 0)
        {
            Hook.X = -29.f * Frame;
            Hook.Z = DrawHeight;
            Axis = Unit({.46f, 0.f, -.89f});
        }
        else if (Spear)
            // Tip the long shaft away from the locks without moving its grip.
            Axis = Unit({.46f, -.17f, .89f});
    }

    float Inside(Vec P) const
    {
        const float Rise = (P.Z - Hook.Z) / Axis.Z;
        const Vec Center = Hook + Axis * Rise;
        const float Width = std::max(10.f, 43.f - .72f * std::abs(Rise - 26.f));
        const float Free = std::max({0.f, std::abs(P.X - Center.X) - Width, -Rise - 73.f});
        return Center.Y + 14.f - .052f * Free * Free;
    }
};

// The body for one picture, in the world.
struct Wearer
{
    static constexpr int Most = 10;
    Frame Chest, Hips;
    Sling Strap;
    Bone Limbs[Most];
    int Count = 0;
    float Floor = -1e9f; // None, unless somebody sets one.
    void Add(const Vec &A, const Vec &B, float R, bool Outside = false)
    {
        if (Count < Most)
            Limbs[Count++] = {A, B, R, Outside};
    }
};

// The same waves that bend the grass in Tools/breeze.ush, so that a gust
// crosses the field and the cloak together. check_cloth.py compares the two.
inline float Bend(const Vec &p, float Seconds)
{
    const float wave = p.Y*.008f + p.X*.004f - Seconds*1.62f;
    const float ripple = p.Y*.028f - p.X*.018f - Seconds*3.4f + p.Z*.004f;
    const float gust = .65f + .35f*std::sin(p.X*.0031f+p.Y*.0019f-Seconds*.79f);
    return (.7f*std::sin(wave)+.27f*std::sin(ripple)+.15f*std::sin(wave*2.f+ripple))*gust;
}

struct Air
{
    double Seconds = 0;
    float Shelter = 1; // One in the open. Lower between walls.
    bool Calm = false; // For a player who asked for less motion.
    Vec Gust{0, 0, 0}; // On top of that, whatever the shelter.

    Vec At(const Vec &P) const
    {
        const float T = float(std::fmod(Seconds, 3600.)), Lively = Calm ? .12f : 1.f;
        const float Lean = Bend(P, T);
        // Eddies about as wide as a fold, carried down the wind. They start
        // the ripples that then travel through the cloth by themselves.
        const float Eddy = std::sin(P.Y * .062f + P.X * .049f - P.Z * .035f + T * 7.3f) +
                           .6f * std::sin(P.Y * .093f - P.X * .081f + P.Z * .058f + T * 10.9f);
        const float Roll = std::sin(P.X * .071f + P.Z * .043f + T * 5.1f);
        return Vec{-54.f + Lively * (46.f * std::cos(T * .53f + P.Y * .004f) + 52.f * Roll),
                   -146.f + Lively * (158.f * Lean + 76.f * Eddy),
                   Lively * (18.f * Eddy + 12.f * Roll)} * Shelter + Gust;
    }
};

// One piece of cloth. The top row is sewn to the chest. A single column is a
// ribbon, which has no face of its own to catch the wind.
struct Panel
{
    int Columns = 0, Rows = 0, First = 0;
    float Sail = 1; // How much wind it takes for its weight.
    std::vector<Vec> Seam, Sewn; // Where it is held now, and at the last step.
    float Grip = 0; // How strongly it goes along with where it is held.
    float Over = -1; // Zero or more lies on top of the first panel, this far off.
    int At(int I, int J) const { return First + J * Columns + I; }
};

class Fabric
{
  public:
    // A pause this long, or a jump this far, is not motion to follow.
    static constexpr double Hitch = .25;
    static constexpr float Leap = 55, Speed = 1400;

    std::vector<Panel> Panels;
    std::vector<Vec> Points;
    Relief Torso, Skirt;
    int Restarts = 0;

    void Clear()
    {
        *this = Fabric();
    }

    // Flat(I, J) lays the pattern out on a table. Its distances are the cloth.
    template <typename Pattern> void Weave(int Columns, int Rows, const std::vector<Vec> &Seam, float Sail, Pattern Flat)
    {
        Panel P;
        P.Columns = Columns;
        P.Rows = Rows;
        P.First = int(Points.size());
        P.Sail = Sail;
        P.Seam = P.Sewn = Seam;
        Cover.resize(Points.size() + Columns * Rows, Relief::Open);
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Columns; ++I)
            {
                Points.push_back(Seam[I] + Vec{0, -4.f - 2.f * J, 0} + (Flat(I, J) - Flat(I, 0)));
                Tether.push_back(J ? Tether[P.At(I, J - 1)] + Length(Flat(I, J) - Flat(I, J - 1)) : 0.f);
            }
        auto Tie = [&](int I, int J, int K, int L, float Give, bool Fold) {
            if (K >= 0 && K < Columns && L < Rows && (J || L))
                Links.push_back({P.At(I, J), P.At(K, L), Length(Flat(I, J) - Flat(K, L)), Give, Fold});
        };
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Columns; ++I)
            {
                Tie(I, J, I + 1, J + 1, Shear, false);
                Tie(I + 1, J, I, J + 1, Shear, false);
                Tie(I, J, I + 2, J, Stiff, true);
                Tie(I, J, I, J + 2, Stiff, true);
                Tie(I, J, I + 4, J, Wide, true);
                Tie(I, J, I, J + 4, Broad, true);
            }
        // The threads have the last word, so that no fold can stretch them.
        for (int J = 0; J < Rows; ++J)
        {
            for (int I = 0; I < Columns; ++I)
                if (J)
                    Tie(I, J - 1, I, J, 0.f, false);
            for (int I = 0; I < Columns; ++I)
                Tie(I, J, I + 1, J, 0.f, false);
        }
        Panels.push_back(P);
        Speeds.assign(Points.size(), Vec());
        Normals = Winds = Before = Speeds;
        Calm = Points;
        Hung = false;
    }

    // Forget the past. The next step starts from a calm hanging pose.
    void Hang() { Hung = false; }

    // Move by this many seconds. The wearer moves there from the last step.
    // The same steps always give the same cloth.
    void Step(double Seconds, const Wearer &Now, const Air &Wind)
    {
        if (Points.empty())
            return;
        const float Jump = Length(Now.Chest.P - Last.Chest.P);
        // A dungeon retreat cuts to almost the same spot facing the other
        // way. Follow the hips so a twist of the shoulders stays in motion.
        const bool Reversed = Dot(Last.Hips.Y, Now.Hips.Y) < -.9f;
        const bool Lost = !(Seconds >= 0 && Seconds <= Hitch) || !(Jump <= Leap || Jump <= Speed * Seconds) || Broken;
        if (!Hung || Lost)
        {
            Restart(Now, Wind, .4f);
            return;
        }
        if (Seconds > 0 && !Reversed)
            Run(float(Seconds), Now, Wind);
        else
        {
            // At a cut or a held picture the drape travels with the wearer.
            for (Vec &P : Points)
                P = Now.Chest.Out(Last.Chest.In(P));
            if (Reversed)
            {
                Frame From = Last.Chest, To = Now.Chest;
                From.P = To.P = {};
                for (Vec &V : Speeds)
                    V = To.Out(From.In(V));
            }
            Last = Now;
        }
    }

    // Find the pose to start from. Used once for each new cut.
    void Settle(const Wearer &Now, const Air &Wind)
    {
        Restart(Now, Wind, 2.2f);
        for (size_t I = 0; I < Points.size(); ++I)
            Calm[I] = Now.Chest.In(Points[I]);
        Restarts = 0;
    }

    float Fastest() const
    {
        float Top = 0;
        for (const Vec &V : Speeds)
            Top = std::max(Top, Length(V));
        return Top;
    }

    // Deepest that any point lies inside the body. Zero or less is outside.
    float Depth(const Wearer &Body) const
    {
        float Worst = -1e4f;
        for (const Panel &P : Panels)
            for (int N = P.First + P.Columns; N < P.First + P.Columns * P.Rows; ++N)
            {
                const Vec C = Body.Chest.In(Points[N]), H = Body.Hips.In(Points[N]);
                Worst = std::max(Worst, std::max(C.Y - Torso.At(C.X, C.Z), H.Y - Skirt.At(H.X, H.Z)));
            }
        return Worst;
    }

    // Longest thread against its cut length.
    float Stretch() const
    {
        float Most = 0;
        for (const Link &L : Links)
            if (!L.Fold && L.Give == 0.f)
                Most = std::max(Most, Length(Points[L.A] - Points[L.B]) / L.Rest);
        return Most;
    }

  private:
    struct Link
    {
        int A, B;
        float Rest, Give;
        bool Fold; // Only resists folding, never pulls.
    };
    static constexpr float Shear = 6e-4f, Stiff = 5e-6f, Broad = 1.6e-5f, Wide = 8e-6f, Skin = 1.4f, Seat = 100;
    static constexpr float Rub = .25f; // At each of 240 steps in a second.
    // Faster than this the cloth goes along with the body. A strike turns
    // the shoulders quicker than any real pair, and would throw it overhead.
    static constexpr float Brisk = 190;

    std::vector<Link> Links;
    std::vector<Vec> Speeds, Before, Normals, Winds, Calm;
    std::vector<float> Tether, Cover;
    Wearer Last;
    bool Hung = false, Broken = false;

    void Restart(const Wearer &Now, const Air &Wind, float Lead)
    {
        // Hang straight down behind the shoulders, whichever way they lean.
        Frame Upright;
        Upright.P = Now.Chest.P;
        Upright.Y = Unit({Now.Chest.Y.X, Now.Chest.Y.Y, 0});
        Upright.X = Cross(Upright.Y, Upright.Z);
        for (size_t I = 0; I < Points.size(); ++I)
        {
            Points[I] = Upright.Out(Calm[I]);
            Speeds[I] = {};
        }
        for (Panel &P : Panels)
            P.Sewn = P.Seam;
        Last = Now;
        Hung = true;
        Broken = false;
        ++Restarts;
        // Arrive with the wind already in it.
        Air Lull = Wind;
        for (float Left = Lead; Left > 0; Left -= .05f)
        {
            Lull.Seconds = Wind.Seconds - Left;
            Run(.05f, Now, Lull);
        }
    }

    void Run(float Seconds, const Wearer &Now, const Air &Wind)
    {
        const int Steps = std::max(1, int(std::ceil(Seconds * 240.f - .01f)));
        const float H = Seconds / Steps;
        for (const Panel &P : Panels)
            if (P.Over >= 0)
                Lay(P, Now.Chest);
        for (const Panel &P : Panels)
            for (int N = P.First; N < P.First + P.Columns * P.Rows; ++N)
                Winds[N] = Wind.At(Points[N]);
        for (int S = 1; S <= Steps; ++S)
        {
            const float T = float(S) / Steps;
            Bear(Mix(Last.Chest, Now.Chest, T - 1.f / Steps), Mix(Last.Chest, Now.Chest, T), H);
            Substep(H, T, Now, Wind.Calm ? 5.f : .5f);
        }
        Last = Now;
        for (Panel &P : Panels)
            P.Sewn = P.Seam;
        for (const Vec &P : Points)
            if (!(std::abs(P.X) < 1e6f && std::abs(P.Y) < 1e6f && std::abs(P.Z) < 1e6f))
                Broken = true;
    }

    // How far back the cape reaches under each point that lies on it.
    void Lay(const Panel &P, const Frame &Chest)
    {
        for (int N = P.First + P.Columns; N < P.First + P.Columns * P.Rows; ++N)
        {
            const Vec Here = Chest.In(Points[N]);
            Cover[N] = Relief::Open;
            for (int K = 0; K < Panels[0].Columns * Panels[0].Rows; ++K)
            {
                const Vec Under = Chest.In(Points[K]);
                // Fades with distance, so that no row or fold is felt as a step.
                const float Aside = std::max(0.f, std::abs(Under.X - Here.X) - 5) + std::max(0.f, std::abs(Under.Z - Here.Z) - 2);
                Cover[N] = std::min(Cover[N], Under.Y - P.Over + Aside * 1.5f);
            }
            // A cape that flies out further than this can reach leaves it behind.
            Cover[N] = std::max(Cover[N], P.Seam[0].Y - .8f * Tether[N]);
        }
    }

    // Take the cloth along for what the body does too fast for it.
    void Bear(const Frame &From, const Frame &To, float H)
    {
        const auto Level = [](const Frame &F) {
            Frame G;
            G.P = F.P + F.Z * 185.f;
            G.Y = Unit({F.Y.X, F.Y.Y, 0});
            G.X = Cross(G.Y, G.Z);
            return G;
        };
        const Frame A = Level(From), B = Level(To);
        for (Vec &P : Points)
        {
            const Vec Shift = B.Out(A.In(P)) - P;
            const float Fast = Length(Shift) / H;
            if (Fast > Brisk)
                P += Shift * (1.f - Brisk / Fast);
        }
    }

    void Substep(float H, float T, const Wearer &Now, float Drag)
    {
        const Frame Chest = Mix(Last.Chest, Now.Chest, T), Hips = Mix(Last.Hips, Now.Hips, T);
        const float Keep = std::exp(-Drag * H);
        Before = Points;
        for (const Panel &P : Panels)
        {
            const int C = P.Columns, End = P.First + C * P.Rows;
            for (int I = 0; I < C; ++I)
                Points[P.First + I] = Chest.Out(Mix(P.Sewn[I], P.Seam[I], T));
            const Vec Held = (Points[P.First] - Before[P.First]) * (1.f / H);
            const float Along = 1.f - std::exp(-P.Grip * H);
            for (int J = 1; J < P.Rows; ++J)
                for (int I = 0; I < C; ++I)
                {
                    const int N = P.At(I, J);
                    const Vec U = Before[I + 1 < C ? N + 1 : N] - Before[I ? N - 1 : N];
                    const Vec V = Before[N + C < End ? N + C : N] - Before[N - C];
                    // Threads rub on each other, which stills any buzz.
                    const Vec Around = (Speeds[I ? N - 1 : N] + Speeds[I + 1 < C ? N + 1 : N] + Speeds[J > 1 ? N - C : N] +
                                        Speeds[N + C < End ? N + C : N]) * .25f;
                    Speeds[N] = Mix(Speeds[N], Around, Rub);
                    const Vec Face = Unit(Cross(U, V));
                    Normals[N] = Face;
                    // Air pushes on a face and slips along it.
                    const Vec Flow = Winds[N] - Speeds[N], Push = C > 1 ? Face * Dot(Flow, Face) : Flow - V * (Dot(Flow, V) / std::max(Dot(V, V), 1e-6f));
                    Vec Pull = Push * (std::min(Length(Push), 900.f) * .021f * P.Sail) + Flow * (.55f * P.Sail);
                    Pull.Z -= 981.f;
                    Speeds[N] = (Speeds[N] + (Held - Speeds[N]) * Along + Pull * H) * Keep;
                    Points[N] += Speeds[N] * H;
                }
        }
        const float Soft = 1.f / (H * H);
        for (const Link &L : Links)
        {
            const Vec D = Points[L.B] - Points[L.A];
            const float Long = Length(D);
            if (Long < 1e-4f || (L.Fold && Long >= L.Rest))
                continue;
            const float A = Tether[L.A] > 0 ? 1.f : 0.f, B = Tether[L.B] > 0 ? 1.f : 0.f;
            const Vec Fix = D * ((Long - L.Rest) / (Long * (A + B + L.Give * Soft)));
            Points[L.A] += Fix * A;
            Points[L.B] -= Fix * B;
        }
        Bone Limbs[Wearer::Most];
        const int Count = std::min(Last.Count, Now.Count);
        for (int K = 0; K < Count; ++K)
            Limbs[K] = {Chest.In(Mix(Last.Limbs[K].A, Now.Limbs[K].A, T)),
                        Chest.In(Mix(Last.Limbs[K].B, Now.Limbs[K].B, T)), Now.Limbs[K].R, Now.Limbs[K].Outside};
        for (const Panel &P : Panels)
            for (int N = P.First + P.Columns; N < P.First + P.Columns * P.Rows; ++N)
            {
                Vec &At = Points[N];
                // Never longer than its thread to the seam, however hard the pull.
                const Vec Root = Points[P.First + (N - P.First) % P.Columns], Reach = At - Root;
                const float Far = Length(Reach), Most = Tether[N] * 1.03f;
                if (Far > Most)
                    At = Root + Reach * (Most / Far);
                const Vec Free = At;
                Vec L = Chest.In(At);
                float Limit = std::min(Torso.At(L.X, L.Z), Cover[N]);
                // The weapon bears on the outer face of the cloth. Let
                // the body take precedence in a tight bend at the hip.
                float Back = L.Y;
                if (Now.Strap.Pressure > 0)
                {
                    // Leave space outside the broad cape for the scarf and hair.
                    Back += Now.Strap.Pressure * std::max(0.f, Now.Strap.Inside(L) + (P.Columns > 1 ? 7.f : 0.f) - L.Y);
                }
                for (int K = 0; K < Count; ++K)
                    FitLimb(Limbs[K], L, Back, Limit);
                Back = std::min(Back, Limit - Skin);
                if (L.Y != Back)
                {
                    L.Y = Back;
                    At = Chest.Out(L);
                }
                Vec W = Hips.In(At);
                // Between the legs it may swing no further than the hips.
                float Stop = Skirt.At(W.X, W.Z);
                if (W.Z < Seat)
                    Stop = std::min(Stop, std::max(0.f, std::abs(W.X) - 26.f) * 1.3f + 2.f);
                Stop -= Skin;
                if (W.Y > Stop)
                {
                    W.Y = Stop;
                    At = Hips.Out(W);
                }
                At.Z = std::max(At.Z, Now.Floor + 1.f);
                // Cloth that lies on the body moves with it a little.
                Speeds[N] = (At - Before[N]) * (1.f / H);
                if (Dot(At - Free, At - Free) > 0)
                    Speeds[N] = Speeds[N] * .985f;
                const float Fast = Length(Speeds[N]);
                if (Fast > Speed)
                    Speeds[N] = Speeds[N] * (Speed / Fast);
            }
    }

    // Reverse the contact normal when a hand reaches around the outside
    // of the cape. The same projected capsule still separates both surfaces.
    static void FitLimb(const Bone &Limb, const Vec &P, float &Back, float &Limit)
    {
        const Vec D = Limb.B - Limb.A;
        const float Along = ((P.X - Limb.A.X) * D.X + (P.Z - Limb.A.Z) * D.Z) / std::max(D.X * D.X + D.Z * D.Z, 1.f);
        const Vec Near = Limb.A + D * std::min(std::max(Along, 0.f), 1.f);
        const float Side = std::sqrt((P.X - Near.X) * (P.X - Near.X) + (P.Z - Near.Z) * (P.Z - Near.Z));
        if (Side > Limb.R * 2.5f)
            return;
        const float Round = std::min(Side, Limb.R * .75f);
        const float Depth = std::sqrt(Limb.R * Limb.R - Round * Round);
        const float Fade = std::max(0.f, Side - Limb.R * .75f) * 1.4f;
        if (Limb.Outside)
            Back = std::max(Back, Near.Y + Depth - Fade + Skin);
        else
            Limit = std::min(Limit, Near.Y - Depth + Fade);
    }
};
} // namespace Cloth
