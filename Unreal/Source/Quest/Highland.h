#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// Mountains that water has worn, and a sky with weather in it, for the far
// country of a scene. The sun of a set cannot reach this far, so the light is
// worked out here once and painted on. Plain C++ without Unreal, so that a
// picture of it can be made and judged on its own in a second.
// Centimeters. X leads ahead and Z is up. Colours are linear light.
namespace Highland
{
constexpr float Pi = 3.14159265f;

struct Tone
{
    float R = 0, G = 0, B = 0;
    Tone operator+(const Tone &O) const { return {R + O.R, G + O.G, B + O.B}; }
    Tone operator*(const Tone &O) const { return {R * O.R, G * O.G, B * O.B}; }
    Tone operator*(float K) const { return {R * K, G * K, B * K}; }
};
inline Tone Mix(const Tone &A, const Tone &B, float T) { return A * (1.f - T) + B * T; }
inline float Clamp(float X, float A = 0.f, float B = 1.f) { return X < A ? A : X > B ? B : X; }
inline float Smooth(float A, float B, float X)
{
    const float T = Clamp((X - A) / (B - A));
    return T * T * (3.f - 2.f * T);
}
struct Point
{
    float X = 0, Y = 0, Z = 0;
    Point operator+(const Point &O) const { return {X + O.X, Y + O.Y, Z + O.Z}; }
    Point operator-(const Point &O) const { return {X - O.X, Y - O.Y, Z - O.Z}; }
    Point operator*(float K) const { return {X * K, Y * K, Z * K}; }
};
inline float Dot(const Point &A, const Point &B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
inline Point Unit(const Point &A) { return A * (1.f / std::sqrt(std::max(Dot(A, A), 1e-12f))); }

inline float Chance(int X, int Y, int Seed)
{
    unsigned H = unsigned(X) * 374761393u + unsigned(Y) * 668265263u + unsigned(Seed) * 2147483647u;
    H = (H ^ (H >> 13)) * 1274126177u;
    H = (H ^ (H >> 16)) * 2654435769u;
    return float((H ^ (H >> 15)) & 0xffffff) / 16777216.f;
}
// Smooth noise from zero to one.
inline float Noise(float X, float Y, int Seed)
{
    const float FX = std::floor(X), FY = std::floor(Y), U = X - FX, V = Y - FY;
    const int I = int(FX), J = int(FY);
    const float S = U * U * U * (U * (U * 6 - 15) + 10), T = V * V * V * (V * (V * 6 - 15) + 10);
    const float A = Chance(I, J, Seed), B = Chance(I + 1, J, Seed), C = Chance(I, J + 1, Seed), D = Chance(I + 1, J + 1, Seed);
    return A + (B - A) * S + (C - A) * T + (A - B - C + D) * S * T;
}
// Many sizes of it together, each turned so that no grid shows.
inline float Broken(float X, float Y, int Seed, int Octaves, float Fade = .5f)
{
    float Sum = 0, Size = 1, All = 0;
    for (int K = 0; K < Octaves; ++K)
    {
        Sum += Size * Noise(X, Y, Seed + K);
        All += Size;
        Size *= Fade;
        const float Turned = 1.62f * X + 1.18f * Y;
        Y = -1.18f * X + 1.62f * Y + 7.3f;
        X = Turned + 3.1f;
    }
    return Sum / All;
}
// Sharp crests with broken flanks.
inline float Ridges(float X, float Y, int Seed, int Octaves)
{
    float Sum = 0, Size = .5f, Before = 1;
    for (int K = 0; K < Octaves; ++K)
    {
        float N = 1.f - std::fabs(2.f * Noise(X, Y, Seed + K) - 1.f) * 1.25f;
        N = std::max(N, 0.f);
        N *= N;
        Sum += N * Size * Before;
        Before = Clamp(N * 1.7f);
        Size *= .48f;
        const float Turned = 1.58f * X + 1.24f * Y;
        Y = -1.24f * X + 1.58f * Y + 5.7f;
        X = Turned + 1.9f;
    }
    return Sum;
}
// Gullies that run straight down a slope and meet on the way. Along is the
// direction across them, longer where the ground is steeper.
struct Cut
{
    float H = 0, X = 0, Y = 0;
};
inline Cut Gullies(float X, float Y, float AlongX, float AlongY, int Seed)
{
    const float FX = std::floor(X), FY = std::floor(Y);
    Cut Sum;
    float All = 0;
    for (int J = -1; J <= 2; ++J)
        for (int I = -1; I <= 2; ++I)
        {
            const int CX = int(FX) - 1 + I, CY = int(FY) - 1 + J;
            const float PX = X - CX - .5f - .5f * Chance(CX, CY, Seed), PY = Y - CY - .5f - .5f * Chance(CX, CY, Seed + 57);
            const float Weight = std::exp(-2.f * (PX * PX + PY * PY)), Phase = 2.f * Pi * (PX * AlongX + PY * AlongY);
            const float C = std::cos(Phase), S = -std::sin(Phase);
            Sum.H += C * Weight;
            Sum.X += S * AlongX * Weight;
            Sum.Y += S * AlongY * Weight;
            All += Weight;
        }
    const float Whole = 1.f / std::max(All, 1e-6f);
    return {Sum.H * Whole, Sum.X * Whole, Sum.Y * Whole};
}

// The light of the hour, as it falls on everything far away.
struct Hour
{
    Point Sun{38500, 0, 6000};  // A place, so that slopes on both sides turn toward it.
    Tone Glare{2.2f, 1.3f, .7f}; // Full sunlight.
    Tone Shade{.34f, .42f, .7f}; // From the open sky into the shadows.
    Tone High, Middle, Low, Near, Core; // The sky from its top to the horizon, and then toward the sun.
    float Warmth = 1;             // How much of the horizon the sun has.
    Tone CloudLit, CloudDark;
    float Clouds = .5f;           // How much of the sky they cover.
    float Haze = 1;               // How thick the air is.
    Tone Veil{.4f, .4f, .6f};     // The colour of far things, away from the sun.
};

// The open sky in one direction.
inline Tone Heaven(const Point &N, const Hour &At, int Seed = 0)
{
    const float Up = std::max(N.Z, 0.f), Flat = std::max(std::sqrt(N.X * N.X + N.Y * N.Y), 1e-4f);
    const float SunFlat = std::sqrt(At.Sun.X * At.Sun.X + At.Sun.Y * At.Sun.Y);
    const float Near = .5f + .5f * (N.X * At.Sun.X + N.Y * At.Sun.Y) / (Flat * SunFlat);
    const float Low = std::exp(-Up * 6.2f), Mid = std::exp(-Up * 2.4f);
    Tone Sky = Mix(At.High, At.Middle, Mid);
    Sky = Mix(Sky, At.Low, Low * (.35f + .5f * Near));
    Sky = Mix(Sky, At.Near, Low * Near * Near * .85f * At.Warmth);
    Sky = Mix(Sky, At.Core, std::pow(Near, 14.f) * std::exp(-Up * 9.f) * At.Warmth);
    if (At.Clouds <= 0)
        return Sky;
    // They lie on a flat ceiling, so they gather toward the horizon.
    const float Far = 1.f / (Up + .055f), PX = N.X * Far, PY = N.Y * Far;
    const auto Thick = [&](float X, float Y) {
        const float Bend = Broken(X * .16f, Y * .16f, Seed + 40, 3);
        // Long banks across the view, combed by the wind.
        const float Bank = Broken(X * .52f + 1.5f * Bend, Y * .17f + .9f * Bend, Seed + 3, 4);
        const float Fleece = Broken(X * 2.1f + 2.f * Bend, Y * 1.15f, Seed + 11, 5, .56f);
        return Bank * .64f + Fleece * .36f;
    };
    const float Edge = .66f - .3f * At.Clouds;
    const float Body = Thick(PX, PY), Cover = Smooth(Edge, Edge + .16f, Body);
    const Point Way = Unit(At.Sun);
    const float Before = Thick(PX + Way.X * .32f, PY + Way.Y * .32f);
    // Light comes from low down and catches the side toward the sun.
    const float Lit = Clamp(.52f + (Body - Before) * 5.5f) * (.45f + .55f * Near);
    const float Rim = (1.f - Smooth(Edge + .03f, Edge + .2f, Body)) * Near * Near;
    Tone Cloud = Mix(At.CloudDark, At.CloudLit, Clamp(Lit + .55f * Rim));
    Cloud = Cloud + At.Core * (.5f * Rim * std::pow(Near, 8.f) * At.Warmth);
    // Far ones sink into the haze, and none is quite solid.
    const float Seen = Smooth(.012f, .1f, Up) * (1.f - .35f * Smooth(.45f, 1.f, Up));
    return Mix(Sky, Cloud, Cover * .9f * Seen);
}

// A range of mountains in a wide arc around the set.
struct Range
{
    float From = -60, To = 60;          // Degrees, from X toward Y.
    float Foot = 15000, Crest = 30000;  // How far away it starts to rise, and where it stands highest.
    float Ground = -2400, Rise = 3000, Jag = 6000;
    float Peak = 6200;                  // From one peak to the next, about.
    float Pass = 1e6f, Open = 12, Deep = .8f; // A gap in it at this angle, for a sun or a river.
    float Snow = .5f, Wood = .3f;       // Where snow begins and trees end, on its height.
    int Seed = 3;
    int Columns = 1100, Rows = 120;
};

struct Peaks
{
    int Columns = 0, Rows = 0;
    std::vector<Point> Points, Normals;
    std::vector<Tone> Colors;
};

inline float Bare(const Range &R, float X, float Y)
{
    const float Far = std::sqrt(X * X + Y * Y);
    float Angle = std::atan2(Y, X) * 180.f / Pi;
    Angle += Angle < R.From - 60.f ? 360.f : 0.f;
    const float U = X / R.Peak + 3.1f * R.Seed, V = Y / R.Peak - 1.7f * R.Seed;
    const float WX = Noise(U * .7f, V * .7f, R.Seed + 90) - .5f, WY = Noise(U * .7f + 9, V * .7f, R.Seed + 91) - .5f;
    const float T = (Far - R.Foot) / (R.Crest - R.Foot) + .22f * WX;
    // A long apron that steepens into the wall, and falls away behind.
    const float Lift = std::pow(Clamp(T), 1.9f) * (1.f - .55f * Smooth(1.f, 1.5f, T));
    const float Whole = .62f + .75f * (Noise(Angle * .043f + R.Seed * 5.3f, 2.5f, R.Seed + 8) - .5f);
    const float Gap = (Angle - R.Pass) / R.Open;
    const float Gate = 1.f - R.Deep * std::exp(-Gap * Gap);
    return R.Ground + Lift * Gate * (R.Rise * 2.f * Whole + R.Jag * Ridges(U + .55f * WX, V + .55f * WY, R.Seed, 5)) +
           R.Rise * .1f * Smooth(-.1f, .3f, T) * (Noise(U * 3.1f, V * 3.1f, R.Seed + 5) - .5f);
}

// Heights first, then what the water did, then light and shadow.
// Each(N, Work) runs Work(0) to Work(N - 1), at once if it can.
template <typename Run> Peaks Raise(const Range &R, const Hour &At, Run Each)
{
    Peaks Out;
    const int C = Out.Columns = R.Columns, W = Out.Rows = R.Rows;
    Out.Points.resize(size_t(C) * W);
    Out.Normals.resize(Out.Points.size());
    Out.Colors.resize(Out.Points.size());
    std::vector<float> Worn(Out.Points.size());
    const float Back = R.Crest * 1.06f;
    const auto Place = [&](int I, int J) {
        const float A = (R.From + (R.To - R.From) * I / (C - 1.f)) * Pi / 180.f;
        const float Far = R.Foot + (Back - R.Foot) * std::pow(J / (W - 1.f), .86f);
        return Point{std::cos(A) * Far, std::sin(A) * Far, 0};
    };
    const float Tall = R.Rise * 1.2f + R.Jag;
    Each(W, [&](int J) {
        for (int I = 0; I < C; ++I)
        {
            Point P = Place(I, J);
            const float D = R.Peak * .02f, H = Bare(R, P.X, P.Y);
            const float SX = (Bare(R, P.X + D, P.Y) - H) / D, SY = (Bare(R, P.X, P.Y + D) - H) / D;
            const float Steep = std::sqrt(SX * SX + SY * SY), Calm = 1.f / std::max(1.f, Steep * .95f), High = Clamp((H - R.Ground) / Tall * 2.4f);
            float Size = R.Peak * .031f * High * (1.f - .6f * Smooth(1.5f, 2.3f, High * 1.6f)) * Smooth(.12f, .7f, Steep), Fine = 4.4f / R.Peak, Sum = 0, DX = 0, DY = 0, Hold = 0;
            for (int K = 0; K < 5; ++K)
            {
                const Cut G = Gullies(P.X * Fine, P.Y * Fine, (SY * Calm + DY) * .8f, -(SX * Calm + DX) * .8f, R.Seed + 20 + K);
                Sum += G.H * Size;
                Hold += G.H * (K < 3 ? .4f : .2f);
                DX += G.X * Size * Fine * .7f;
                DY += G.Y * Size * Fine * .7f;
                Size *= .44f;
                Fine *= 1.93f;
            }
            P.Z = H + Sum;
            Out.Points[size_t(J) * C + I] = P;
            Worn[size_t(J) * C + I] = Hold; // Above zero on a rib and below it in a gully.
        }
    });
    const auto Height = [&](float X, float Y) {
        float A = std::atan2(Y, X) * 180.f / Pi;
        const float Far = std::sqrt(X * X + Y * Y);
        A += 360.f * std::floor(((R.From + R.To) * .5f - A) / 360.f + .5f); // Near the middle of the arc.
        const float U = Clamp((A - R.From) / (R.To - R.From)) * (C - 1.001f);
        const float V = std::pow(Clamp((Far - R.Foot) / (Back - R.Foot)), 1.f / .86f) * (W - 1.001f);
        const int I = int(U), J = int(V);
        const float S = U - I, T = V - J;
        const Point *Q = &Out.Points[size_t(J) * C + I];
        return (Q[0].Z * (1 - S) + Q[1].Z * S) * (1 - T) + (Q[C].Z * (1 - S) + Q[C + 1].Z * S) * T;
    };
    std::vector<Tone> Horizon(C);
    std::vector<float> Toward(C);
    Hour Open = At;
    Open.Clouds = 0;
    for (int I = 0; I < C; ++I)
    {
        const Point P = Unit(Place(I, 0));
        Horizon[I] = Heaven(Unit({P.X, P.Y, .035f}), Open) * .85f;
        Toward[I] = .5f + .5f * Dot(P, Unit({At.Sun.X, At.Sun.Y, 0}));
    }
    Each(W, [&](int J) {
        for (int I = 0; I < C; ++I)
        {
            const size_t N = size_t(J) * C + I;
            const Point P = Out.Points[N];
            const Point Along = Out.Points[N + (I + 1 < C)] - Out.Points[N - (I > 0)];
            const Point Rise = Out.Points[N + (J + 1 < W ? C : 0)] - Out.Points[N - (J ? C : 0)];
            Point Face = Unit({Rise.Y * Along.Z - Rise.Z * Along.Y, Rise.Z * Along.X - Rise.X * Along.Z, Rise.X * Along.Y - Rise.Y * Along.X});
            if (Face.Z < 0)
                Face = Face * -1.f;
            Out.Normals[N] = Face;
            const Point To = Unit(At.Sun - P);
            float Shadow = 1, Reach = R.Peak * .035f;
            for (int K = 0; K < 18; ++K, Reach *= 1.24f)
            {
                const Point Q = P + To * Reach;
                Shadow = std::min(Shadow, 1.f - Clamp((Height(Q.X, Q.Y) - Q.Z) / (Reach * .09f + 6.f) + .3f));
                if (Shadow <= 0)
                    break;
            }
            const float Wide = R.Peak * .09f;
            const float Round = (Height(P.X + Wide, P.Y) + Height(P.X - Wide, P.Y) + Height(P.X, P.Y + Wide) + Height(P.X, P.Y - Wide)) * .25f;
            const float Hollow = Clamp(.86f + (P.Z - Round) / Wide * .75f + .16f * Worn[N], .28f, 1.15f);

            const float High = (P.Z - R.Ground) / Tall;
            const float Grain = Broken(P.X / R.Peak * 31, P.Y / R.Peak * 31 + P.Z / R.Peak * 23, R.Seed + 60, 4, .6f);
            const float Layer = Noise(P.Z / R.Peak * 46 + 1.4f * Grain, P.X / R.Peak * 1.3f, R.Seed + 66);
            Tone Rock = Mix({.115f, .108f, .112f}, {.285f, .258f, .235f}, Clamp(.55f * Grain + .5f * Layer - .05f));
            // Broken stone gathers under the walls.
            Rock = Mix(Rock, {.25f, .235f, .22f}, Smooth(.62f, .82f, Face.Z) * .6f);
            const float Rough = (Grain - .5f) * .3f;
            const float Green = (1.f - Smooth(R.Wood - .05f, R.Wood + .07f, High + Rough * .7f)) * Smooth(.45f, .66f, Face.Z + Rough * .4f);
            const float Leaf = Broken(P.X / R.Peak * 120, P.Y / R.Peak * 120, R.Seed + 70, 2);
            Rock = Mix(Rock, Mix({.013f, .040f, .026f}, {.046f, .115f, .044f}, Smooth(.3f, .75f, Leaf)), Green);
            // It holds where the slope lets it, longest in the gullies.
            const float Lies = Smooth(.33f, .55f, Face.Z - .11f * Worn[N] + Rough * .7f);
            const float White = Smooth(R.Snow - .05f, R.Snow + .09f, High + Rough * .55f - .05f * Worn[N]) * Lies;
            const Tone Skin = Mix(Rock, {.86f, .88f, .92f}, White);

            const float Lit = Clamp(Dot(Face, To) * 1.25f + .02f) * Shadow;
            const Tone Fill = At.Shade * ((.5f + .5f * Face.Z) * Hollow);
            Tone Dye = Skin * (At.Glare * Lit + Fill);
            // The air between, thicker in the valley and brighter toward the sun.
            const float Far = std::sqrt(P.X * P.X + P.Y * P.Y);
            const float Air = At.Haze * (Far / 62000.f + .75f * std::exp(-std::max(P.Z - R.Ground, 0.f) / (Tall * .1f)));
            const Tone Veil = Mix(At.Veil, Horizon[I], .25f + .75f * std::pow(Toward[I], 6.f));
            Out.Colors[N] = Mix(Dye, Veil, 1.f - std::exp(-Air));
        }
    });
    return Out;
}

// Everything far away as it is seen from the set, for water to mirror.
struct View
{
    int Wide = 1400, High = 420;
    float Left = -75, Right = 75, Down = -9, Top = 33;
    std::vector<Tone> Seen;
    std::vector<float> Skyline;

    void Fill(const Hour &At)
    {
        Seen.resize(size_t(Wide) * High);
        Skyline.assign(Wide, -90);
        for (int J = 0; J < High; ++J)
            for (int I = 0; I < Wide; ++I)
            {
                const float A = (Left + (Right - Left) * I / (Wide - 1.f)) * Pi / 180.f, E = (Down + (Top - Down) * J / (High - 1.f)) * Pi / 180.f;
                Seen[size_t(J) * Wide + I] = Heaven({std::cos(A) * std::cos(E), std::sin(A) * std::cos(E), std::sin(E)}, At);
            }
    }
    // From the farthest range to the nearest.
    void Add(const Peaks &P, const Range &R, float Eye)
    {
        for (int I = 0; I < Wide; ++I)
        {
            const float A = Left + (Right - Left) * I / (Wide - 1.f), U = (A - R.From) / (R.To - R.From) * (P.Columns - 1);
            if (U < 0 || U > P.Columns - 1.001f)
                continue;
            const int C = int(U);
            float Edge = -90;
            for (int J = 0; J < P.Rows; ++J)
            {
                const size_t N = size_t(J) * P.Columns + C;
                const Point Q = P.Points[N] * (1 - U + C) + P.Points[N + 1] * (U - C);
                const float E = std::atan2(Q.Z - Eye, std::sqrt(Q.X * Q.X + Q.Y * Q.Y)) * 180.f / Pi;
                const Tone Dye = Mix(P.Colors[N], P.Colors[N + 1], U - C);
                const float K = (High - 1.f) / (Top - Down);
                for (int L = std::max(0, int(std::ceil((Edge - Down) * K))); L <= std::min(High - 1, int((E - Down) * K)); ++L)
                    Seen[size_t(L) * Wide + I] = Dye;
                Edge = std::max(Edge, E);
            }
            Skyline[I] = std::max(Skyline[I], Edge);
        }
    }
    Tone At(float Angle, float Above) const
    {
        const float U = Clamp((Angle - Left) / (Right - Left)) * (Wide - 1.001f), V = Clamp((Above - Down) / (Top - Down)) * (High - 1.001f);
        const int I = int(U), J = int(V);
        const Tone *Q = &Seen[size_t(J) * Wide + I];
        return Mix(Mix(Q[0], Q[1], U - I), Mix(Q[Wide], Q[Wide + 1], U - I), V - J);
    }
};
} // namespace Highland
