#include "Challenges.h"

namespace Trials
{
namespace
{
C Crystal(int Value)
{
    // Deep blue quarried glass through to a pearl at the heart of the forge.
    const uint32 Grades[] = {0x304051, 0x437097, 0x368c95, 0x50974c, 0x9f7a45, 0xb95034,
                             0xbf3675, 0x8348b9, 0x267bee, 0x00afa0, 0xe8871f, 0xffde8c};
    return Dye(Grades[FMath::Clamp(FMath::FloorLog2(uint32(FMath::Max(1, Value))), 0u, 11u)]);
}

void Prism(Board &B, P Q, int Value, double R, double Burst = 0.)
{
    const C Ink = Crystal(Value);
    const C Shadow = Mix(Ink, Coal, .8), Mid = Mix(Ink, Night, .43);
    const C Gleam = Mix(Ink, Ivory, .54);
    const P Corners[] = {{-.73, -1}, {.73, -1}, {1, -.73}, {1, .73},
                         {.73, 1},   {-.73, 1}, {-1, .73}, {-1, -.73}};
    auto Facet = [&](int J) { return Corners[J % 8] * R; };
    for (int I = 0; I < 8; ++I)
    {
        const P U = Facet(I), V = Facet(I + 1);
        const C Top = I == 0 || I == 7 ? Gleam : I == 1 || I == 6 ? Ink : Mid;
        B.Tri(Q, Q + U, Q + V, Shadow, I == 0 || I == 7 ? Ink : Mid, Mid);
        B.Tri(Q + U, Q + V, Q + V * .80, Top, Ink, Shadow);
        B.Tri(Q + U, Q + U * .8, Q + V * .8, Top, Shadow, Ink);
        B.Stroke(Q + U, Q + V, Mix(Top, Ivory, I < 2 ? .44 : .04), R * .039);
        B.Stroke(Q + U * .80, Q + V * .80, Shadow, R * .033);
        B.Stroke(Q + U * .74, Q + V * .74, A(Gleam, .32), 1.1);
    }
    B.Light(Q + P(0, -.62) * R, R * .87, R * .42, A(Ink, .57));
    B.Light(Q + P(0, .44) * R, R * .61, R * .45, A(Ink, .27));
    for (int U : {-1, 1})
    {
        const P Tip = Q + P(0, U * .72 * R);
        B.Tri(Tip - P(R * .28, 0), Tip + P(R * .28, 0), Tip + P(0, -U * .15 * R), Mid, Gleam, Ink);
        B.Gem(Tip, .089 * R, .147 * R, Value >= 64 ? Sun : Gleam);
    }
    if (Value >= 64)
        B.Star(Q + P(-.72, -1.) * R, R * (.15 + .075 * cos(5. * B.Idle + Q.X)), Ivory);
    if (Burst > 0)
        B.Light(Q, 1.5 * R, 1.5 * R, A(Gleam, .52 * Burst));
    const FString Number = FString::FromInt(Value);
    B.Text(Number, Q.X, Q.Y, Number.Len() > 2 ? .79 * R : .91 * R, Ivory, true, true, 1.51 * R);
}

void Obelisk(Board &B, P Base, C Ink, double Power)
{
    const C Shade = Mix(Ink, Coal, .78);
    for (int Sign : {-1, 1})
    {
        const P U = Base + P(0, Sign * 201), V = Base + P(0, Sign * 86);
        B.Quad(V + P(-16, 0), V + P(16, 0), U + P(8, 0), U - P(8, 0), Shade);
        B.Tri(U + P(-10, 0), U + P(10, 0), U + P(0, Sign * 56), Brass, Sun, Brass);
        B.Gem(V, 26, 65, Shade);
        B.Gem(U, 8, 29, Brass);
        for (int I : {-1, 1})
        {
            B.Stroke(V + P(16 * I, 0), U + P(8 * I, 0), Brass, 2.5);
            B.Tri(V + P(12 * I, 0), V + P(33 * I, -Sign * 48), V + P(18 * I, Sign * 5), Brass, Sun, Shade);
        }
        for (int J = 0; J < 5; ++J)
            B.Gem(Base + P(0, Sign * (90 + 20 * J)), 4, 8, J % 2 ? Brass : Ink);
    }
    B.Light(Base, 106, 203, A(Ink, .22 + Power * .24));
    B.Ring(Base, 59, Brass, 2, 60);
    for (int I = 0; I < 8; ++I)
    {
        const double U = I * Tau / 8 + B.Idle * .36;
        B.Arc(Base, 51, U - .28, U + .28, I % 2 ? Brass : Sun, 1.8, 6);
        B.Gem(Base + Ray(U) * 59, 4, 7, Sun);
    }
    const double T = B.Idle * 1.24;
    const P O = Base + P(0, 8 * sin(T * 2));
    for (int J = 0; J < 8; ++J)
    {
        double U = T + J * Tau / 8;
        if (sin(U + Tau / 16) > 0)
            continue;
        const P Start = O + P(34 * cos(U), 10 * sin(U)),
                End = O + P(34 * cos(U + Tau / 8), 10 * sin(U + Tau / 8));
        C Edge = Mix(Ink, Ivory, J % 3 ? .16 : .67);
        B.Tri(O - P(0, 65), Start, End, Ivory, Edge, Ink);
        B.Tri(O + P(0, 65), Start, End, Ink, Shade, Edge);
    }
    B.Star(O - P(0, 65), 6 + 3 * sin(T * 4), Ivory);
}
} // namespace
void Board::Tiles()
{
    const auto &After = L(TEXT("grid")), &Before = L(TEXT("before"));
    const int Rows = After.Num(), Target = N(TEXT("target"));
    const double Phase = N(TEXT("sliding")), Ticks = N(TEXT("slideTicks"));
    const double Step = 578. / Rows, X = 251., Y = 167.;
    auto Center = [&](int R, int J) { return P(X + (J + .5) * Step, Y + (R + .5) * Step); };
    auto Index = [&](const List &PairValue) {
        return int(PairValue[0]->AsNumber()) * Rows + int(PairValue[1]->AsNumber());
    };
    Accent = Dye(0xffb665);
    Header(TEXT("The crystal foundry"));
    Side(FString::Printf(TEXT("Forge a %d shard."), Target),
         TEXT("Slide the whole board. Equal shards fuse in pairs. Leave room for the new shard after each "
              "slide."));
    // Rust commits the new board at the start of a slide. Until the
    // shards meet, the side counters describe the board actually in view.
    const int Stage = FMath::RoundToInt(Phase * Ticks);
    const auto &Display = Stage > 0 ? Before : After;
    int High = 0, Empty = 0;
    for (const auto &LineCells : Display)
        for (const auto &Tile : LineCells->AsArray())
        {
            const int Value = Tile->AsNumber();
            High = FMath::Max(High, Value);
            if (!Value)
                ++Empty;
        }
    if (History.PreviousBoard != History.Last)
    {
        const auto &Prior = History.PreviousBoard;
        const bool Sliding = Prior && Prior->GetNumberField(TEXT("sliding")) > 0.;
        // Read the merged destinations directly. A score delta across
        // two snapshots can also contain earlier slides in a replay.
        auto MergeValue = [&](const List &Merges) {
            int Points = 0;
            for (const auto &V : Merges)
            {
                const int Cell = Index(V->AsArray());
                Points += int(After[Cell / Rows]->AsArray()[Cell % Rows]->AsNumber());
            }
            return Points;
        };
        if (Stage)
        {
            History.SpawnCell = INDEX_NONE;
            History.MergeTime = -10;
            History.MergedPoints = MergeValue(L(TEXT("merges")));
        }
        if (!Stage && Sliding)
        {
            // A tile first appears in a previously empty cell on the
            // committed board. Never roll a spawn or infer its value.
            const auto &Old = Prior->GetArrayField(TEXT("grid"));
            for (int I = 0; I < Rows; ++I)
                for (int J = 0; J < Rows; ++J)
                    if (!Old[I]->AsArray()[J]->AsNumber() && After[I]->AsArray()[J]->AsNumber())
                    {
                        History.SpawnCell = I * Rows + J;
                        History.SpawnTime = Now;
                    }
        }
        const bool FirstFlash = N(TEXT("flash")) > 0. && (!Prior || !Prior->GetNumberField(TEXT("flash")));
        if (!Stage && (Sliding || FirstFlash))
        {
            // Use the slide's destination list if the one-tick flash was
            // skipped between frames. A stationary flash never retriggers.
            const auto &Merges = Sliding ? Prior->GetArrayField(TEXT("merges")) : L(TEXT("merges"));
            if (!Merges.IsEmpty())
            {
                History.MergedPoints = MergeValue(Merges);
                History.MergeTime = Now;
                for (const auto &V : Merges)
                    History.Ages.Add(Index(V->AsArray()), Now);
            }
        }
        History.PreviousBoard = History.Last;
    }
    const int ShownScore = int(N(TEXT("score"))) - (Stage ? History.MergedPoints : 0);
    const double Spark = 1. - Smooth((Now - History.MergeTime) / .51);
    const C Ember = Dye(0xf5602e);
    const C Active = Crystal(High);
    for (int Sign : {-1, 1})
        Obelisk(*this, {540. + Sign * 385, 455}, Active, Spark);
    Fade(X - 10, Y - 10, 598, 598, Dye(0x5f3b2b), Dye(0x31202d));
    Box(X - 6, Y - 6, 590, 590, Coal);
    Frame(X - 10, Y - 10, 598, 598);
    for (int I = 0; I < Rows; ++I)
        for (int J = 0; J < Rows; ++J)
        {
            P Q = Center(I, J);
            const double R = Step * .485;
            Fade(Q.X - R, Q.Y - R, R * 2, R * 2, Dye(0x151522), Dye(0x352634));
            for (int K = 0; K < 4; ++K)
                Stroke(Q + Ray(Tau / 4 * K) * 31, Q + Ray(Tau / 4 * (K + 1)) * 31, A(Brass, .19), 1.4);
            Gem(Q, 8, 13, Dye(0x63402d));
        }
    // A move contains the merged value for both paths. Only the pre-slide
    // grid tells us which two shards the player actually saw.
    if (History.Values.FindRef(-1) != Stage)
    {
        History.Values.Add(-1, Stage);
        History.Ages.Add(-1, Now);
    }
    const double Sub = FMath::Clamp((Now - History.Ages.FindRef(-1)) / TickSeconds, 0., 1.);
    const double T = Smooth(1. - Phase + Sub / Ticks);
    TMap<int, int> Routes;
    if (Stage > 0)
        for (const auto &V : L(TEXT("paths")))
        {
            const auto &Move = V->AsArray();
            Routes.Add(Index(Move[0]->AsArray()), Index(Move[1]->AsArray()));
        }
    // A single normalized trail fits every moving path, regardless of length or direction.
    TArray<FVector4> Trail;
    if (!Routes.IsEmpty() && Particles)
        Trail = Particles(Emitter::FusionTrail, 0, float(T));
    const double SpawnAge = (Now - History.SpawnTime) / .37;
    for (int Pass = 0; Pass < 2; ++Pass)
        for (int Row = 0; Row < Rows; ++Row)
            for (int Col = 0; Col < Rows; ++Col)
            {
                const int Source = Row * Rows + Col;
                const int Value = Display[Row]->AsArray()[Col]->AsNumber();
                if (!Value || bool(Pass) != Routes.Contains(Source))
                    continue;
                P Q = Center(Row, Col);
                double Lift = 0.;
                if (const auto *Dest = Routes.Find(Source))
                {
                    const P End = Center(*Dest / Rows, *Dest % Rows);
                    P M = FMath::Lerp(Q, End, T);
                    if (End != Q)
                    {
                        for (const auto &Mark : Trail)
                            Stroke(FMath::Lerp(Q, End, Mark.X), FMath::Lerp(Q, End, Mark.Y),
                                   A(Crystal(Value), Mark.W), Step * Mark.Z);
                        Lift = sin(T * UE_DOUBLE_PI) * .026;
                    }
                    Q = M;
                }
                const double Burst = !Stage && History.Ages.Contains(Source)
                                         ? 1. - Smooth((Now - History.Ages.FindRef(Source)) / .25)
                                         : 0.;
                const bool New = Source == History.SpawnCell && SpawnAge >= 0. && SpawnAge < 1.;
                const double Grow = New ? 1. - Smooth(SpawnAge * 2.5) : 0.;
                Prism(*this, Q, Value, Step * (.442 + Lift + .044 * Burst - .088 * Grow), Burst);
                if (New)
                {
                    const double Energy = 1. - Smooth(SpawnAge);
                    Ring(Q, Step * (.34 + .15 * Smooth(SpawnAge)), A(Sea, .9 * Energy), 2.8);
                    if (Particles)
                        for (const auto &Mark : Particles(Emitter::FusionSpawn, 0, float(SpawnAge)))
                            Star(Q + P(Mark.X, Mark.Y) * Step, Mark.Z, Ivory);
                }
            }
    for (int I = 0; I < Rows * Rows; ++I)
        if (History.Ages.Contains(I))
        {
            const double Age = (Now - History.Ages.FindRef(I)) / .37;
            if (Age > 1.)
                continue;
            const P Q = Center(I / Rows, I % Rows);
            if (Particles)
            {
                const auto Stars = Particles(Emitter::FusionMerge, I, float(Age));
                for (int J = 0; J < Stars.Num(); ++J)
                {
                    const auto &Mark = Stars[J];
                    Star(Q + P(Mark.X, Mark.Y), Mark.Z, J % 3 ? Sun : Ivory);
                }
            }
            Ring(Q, 51 + Age * 52, A(Sun, .59 * (1. - Age)), 3. * (1. - Age));
        }
    Text(TEXT("SCORE"), 964, 39, 16, Mute, false, true, 124, 116);
    Text(FString::FromInt(ShownScore), 962, 80, 30 + 4 * Spark, Sun, false, true, 98);
    if (Spark > 0 && History.MergedPoints > 0)
        Text(FString::Printf(TEXT("+%d"), History.MergedPoints), 1102, 69 - 13 * (1 - Spark), 23,
             A(Green, FMath::Min(1., 2 * Spark)), true, true, 93);
    Text(TEXT("HIGHEST"), 1160, 422, 16, Mute, true, true, 145, 115);
    Text(TEXT("TARGET"), 1405, 422, 16, Mute, true, true, 145, 115);
    Prism(*this, {1160, 517}, High, 63);
    Prism(*this, {1405, 517}, Target, 63);
    for (int J = 0; J < 3; ++J)
    {
        const P Q(1260 + J * 18, 517);
        const C Hot = A(Accent, .38 + .58 * FMath::Max(0., sin(Idle * 5 - J * 1.7)));
        Stroke(Q + P(-6, -10), Q + P(3, 0), Hot, 4);
        Stroke(Q + P(-6, 10), Q + P(3, 0), Hot, 4);
    }
    Rule(1074, 623, 414);
    Mark(1074, 662, 415, TEXT("Empty spaces"), FString::FromInt(Empty), Empty ? Ivory : Ruby);
    Gauge(1075, 696, 410, 10, double(Empty) / (Rows * Rows), Empty > 2 ? Sea : Ember);
    if (S(TEXT("outcome")).IsEmpty())
        Text(Stage              ? TEXT("Sliding")
             : N(TEXT("flash")) ? TEXT("Fusing")
                                : TEXT("Ready to slide"),
             1282, 744, 19, Accent, true);
    // Swipe over the shards, or click the side to slide them to.
    if (!Stage && N(TEXT("flash")) <= 0.)
        Field(251, 167, 578, 578, QuestControls::FTarget::EKind::Swipe, {540, 456});
    const bool Locked = Stage || N(TEXT("flash")) > 0.;
    Keys({{TEXT("Arrows"), TEXT("Slide")}}, Locked ? TArray<FString>{TEXT("Arrows")} : TArray<FString>{});
}
} // namespace Trials
