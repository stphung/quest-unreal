#include "Challenges.h"

namespace Trials
{
namespace
{
const C Silk = Dye(0xffd391), Gilt = Dye(0xc78e4e), String = Dye(0x78493d), Midnight = Dye(0x071120);

void Filament(Board &B, P O, int Id, double R, C Ink)
{
    auto Point = [&](double X, double Y) { return O + P(X, Y) * R; };
    auto Fil = [&](P X, P Y, double Width = .12) { B.Stroke(O + X * R, O + Y * R, Ink, R * Width); };
    const C Edge = Mix(Ink, Ivory, .68), Core = Mix(Ink, Midnight, .48);
    B.Light(O, 1.35 * R, 1.41 * R, A(Ink, .19));
    switch (Id)
    {
    case 0: // A split flame
        for (int S : {-1, 1})
        {
            B.Tri(Point(-.65 * S, .42), Point(0, .92), Point(0, -.5), Ink, Core, Edge);
            B.Tri(Point(-.65 * S, .42), Point(-.62 * S, -.28 * S), Point(.295 * S, -1), Ink, Core, Edge);
        }
        B.Gem(Point(.03, .35), R * .32, R * .62, Silk);
        B.Gem(Point(-.08, .57), R * .21, R * .39, Ivory);
        break;
    case 1: // Reflection
        for (int D : {1, -1})
        {
            B.Tri(Point(-.87, 0), Point(0, D * 1.02), Point(0, 0), Ink, Edge, Core);
            B.Tri(Point(0, 0), Point(0, D * 1.02), Point(.87, 0), Core, Ink, Edge);
        }
        B.Gem(O, R * .37, R * .59, Midnight);
        B.Star(O, R * .36, Ivory);
        break;
    case 2:
        for (int Arm = 0; Arm < 3; Arm++)
        {
            P V = O;
            for (int I = 1; I <= 25; I++)
            {
                const double U = I / 25.;
                P W = O + Ray(Tau * (Arm / 3. + U * .69)) * R * (.17 + .82 * U);
                B.Stroke(V, W, Mix(Edge, Ink, U), R * (.26 - .205 * U));
                V = W;
            }
        }
        B.Disc(O, R * .21, Midnight, 14);
        break;
    case 3:
        B.Quad(Point(-.54, -.73), Point(.72, -.73), Point(.47, .71), Point(-.79, .71), Ink);
        for (int I : {-1, 1})
        {
            Fil({-.71, .68 * I}, {.7, .68 * I}, .22);
            B.Disc(Point(.69, .68 * I), R * .16, Core, 12);
        }
        for (int I = -1; I <= 1; I++)
            B.Stroke(Point(-.41 - .05 * I, .235 * I), Point(.3 - .05 * I, .235 * I), Core, R * .088);
        break;
    case 4:
        B.Disc(O, R * .86, Ink);
        B.Disc(Point(.31, -.28), R * .76, Midnight);
        B.Star(Point(.4, -.19), R * .32, Edge);
        break;
    case 5:
        B.Disc(Point(0, -.28), .47 * R, Ink);
        B.Quad(Point(-.45, -.32), Point(.45, -.32), Point(.57, .42), Point(-.57, .42), Ink);
        Fil({-.73, .46}, {.73, .46}, .18);
        for (double Y : {-.81, .73})
            B.Disc(Point(0, Y), R * .15, Edge, 14);
        for (int I : {0, 1})
            B.Arc(O, .85 * R, (I - .17) * Tau * .5, (I + .08) * Tau * .5, Edge, .105 * R, 12);
        break;
    case 6:
        B.Star(O, R * .92, Ink);
        B.Star(Point(-.56, -.61), R * .32, Edge);
        B.Star(Point(.53, .62), R * .30, Silk);
        B.Star(O, R * .4, Ivory);
        break;
    case 7:
        for (int S : {-1, 1})
        {
            B.Ellipse(Point(.31 * S, 0), R * .47, R * .86, Ink, 20);
            B.Ellipse(Point(.31 * S, 0), R * .31, R * .65, Midnight, 20);
            Fil({.25 * S, .26}, {.46 * S, -.26}, .09);
        }
        break;
    case 8:
        for (double X : {-.33, .63})
        {
            B.Ellipse(Point(X - .28, .53 - .2 * X), R * .342, R * .24, Ink, 20);
            Fil({X, .53 - .2 * X}, {X, -.67 - .2 * X});
        }
        Fil({-.4, -.58}, {.71, -.82}, .25);
        break;
    case 9:
        B.Gem(O, R * .79, R, Ink);
        B.Gem(O, R * .61, R * .77, Core);
        B.Gem(O, R * .34, R * .54, Silk);
        B.Star(O, R * .33, Ivory);
        break;
    case 10:
        for (int I = -1; I <= 1; ++I)
        {
            P V = Point(.52 * I, -.41 * I);
            B.Disc(V, R * .426, Core, 18);
            B.Ring(V, R * .386, Ink, R * .113, 18);
            B.Star(V, R * .182, Ivory);
        }
        break;
    case 11:
        for (int S : {1, -1})
        {
            B.Disc(Point(.39 * S, -.29), R * .446, Ink);
            B.Tri(Point(.808 * S, -.141), Point(0, .92), Point(-.07 * S, -.44), Ink, Core, Ink);
        }
        B.Star(O, R * .42, Edge);
        break;
    default: // Woven Reality, or a pattern
        for (int I = 0; I < 3; I++)
        {
            const double T = B.Idle * .12 + I * Tau / 3.;
            for (int J = 0; J < 40; J++)
            {
                auto Thread = [&](double U) {
                    return O + (Ray(T) * cos(U) + Ray(T + Tau * .25) * sin(U) * .42) * R;
                };
                B.Stroke(Thread(Tau * J / 40.), Thread(Tau * (J + 1.) / 40.), I % 2 ? Edge : Ink, R * .086);
            }
        }
        B.Star(O, .34 * R, Ivory);
        break;
    }
}

P Socket(int I, int Count)
{
    return {482. + 574. * I / FMath::Max(1, Count - 1), 108.};
}

void LoomScene(Board &B)
{
    B.Fade(0, 0, 1600, 900, Dye(0x142238, .978), Dye(0x070d19, .99));
    B.Light({852, 137}, 1030, 578, Dye(0x3b4185, .19), 62);
    B.Light({174, 517}, 426, 501, Dye(0x199b96, .114), 41);
    B.Light({1190, 646}, 620, 418, Dye(0x8565be, .096), 41);
    // The warps pass under the frame, tied to brass pins.
    for (int I = 0; I < 82; I++)
    {
        double X = 62. + I * 12.5;
        B.Line(X, 188, X, 765, A(Silk, I % 4 ? .022 : .056), 1.1);
        if (I % 4 == 0)
        {
            B.Gem({X, 170}, 3, 5, Gilt);
            B.Line(X, 172, X, 197, A(Gilt, .44), 1.3);
            B.Gem({X, 769}, 3, 5, Brass);
        }
    }
    const P Hub(564, 466);
    for (int I = 1; I <= 4; ++I)
        B.Ring(Hub, 71 * I, A(Silk, .09), 1.3, 112);
    for (int I = 0; I < 36; I++)
    {
        const P V = Ray(Tau * I / 36.);
        B.Stroke(Hub + V * 274, Hub + V * 284, A(Silk, .16), I % 3 ? 1.3 : 2.7);
        if (I % 3 == 0)
            B.Stroke(Hub + V * 284, Hub + Ray(Tau * (I + 15) / 36.) * 284, A(Silk, .053), 1.15);
    }
    for (int I = 1; I <= 170; I++)
    {
        P Q(81 + FMath::Frac(157.7391 * I) * 963., 194 + FMath::Frac(13.52 * I + cos(8.127 * I)) * 536.);
        const double F = .54 + .41 * sin(B.Idle * .92 + I);
        B.Star(Q, (I % 7 ? 1.6 : 3.1) * F, A(Silk, F * .55));
    }
    for (int S : {-1, 1})
    {
        double X = 561 + S * 520;
        B.Line(X, 160, X, 777, Coal, 9);
        B.Line(X, 160, X, 777, Gilt, 4);
        B.Line(X - .86, 161, X - .86, 777, Silk, 1);
        for (double Y : {161., 778.})
        {
            B.Gem({X, Y}, 12, 21, Midnight);
            B.Gem({X, Y}, 9, 16, Gilt);
            B.Gem({X, Y}, 5, 9, Silk);
            B.Line(X - S * 40, Y, X, Y, Silk, 1.6);
        }
        for (int I = 0; I < 3; I++)
        {
            B.Gem({X, 441. + I * 27.}, 7, 12, Midnight);
            B.Gem({X, 441. + I * 27.}, 4, 9, Gilt);
        }
    }
    B.Line(48, 159, 1073, 159, Gilt);
    B.Line(48, 777, 1073, 777, Gilt);
    B.Fade(1117, 76, 429, 699, Dye(0x1c3142, .92), Dye(0x0a121f, .99));
    B.Frame(1117, 76, 429, 699, Gilt);
    B.Line(65, 795, 1538, 795, A(Gilt, .71), 1.7);
    B.Gem({800, 795}, 9, 6, Silk);
    B.Medal({78, 75}, 39, Gilt);
    Filament(B, {78, 75}, -1, 26, Sea);
    B.Text(TEXT("Loom of Worlds"), 142, 63, 40, Ivory);
    const int Step = B.N(TEXT("activePattern")), Count = B.L(TEXT("trail")).Num();
    const FString Pattern = Step >= Count ? TEXT("THE ETERNAL WEAVE")
                                          : FString::Printf(TEXT("PATTERN   %d   /   %d"), Step + 1, Count);
    B.Text(Pattern, 143, 107, 17, Silk, false, true, 275, 102);
    // Node readings come from Quest's rolling rate tracker. Edge labels
    // show the flow assigned by the graph and can have different values.
    B.Text(TEXT("Node output   ·   20s rolling average"), 769, 137, 16, Mute, true, false, 574);
    B.Text(TEXT("SHUTTLES"), 716, 57, 16, Mute, false, true, 148, 115);
    B.Text(FString::Printf(TEXT("%.0f / %.0f"), B.N(TEXT("shuttles")), B.N(TEXT("capacity"))), 903, 57, 24,
           Ivory, true);
    if (B.N(TEXT("warp")) > 1.)
        B.Text(FString::Printf(TEXT("%.0fx"), B.N(TEXT("warp"))), 1024, 57, 19, Sea, true);
    for (int I = 0; I < Count; I++)
    {
        const P At = Socket(I, Count);
        const double X = At.X, Y = At.Y;
        const bool Done = B.L(TEXT("trail"))[I]->AsBool();
        if (I > 0)
            B.Line(X - 21, Y, X, Y, Done ? Gilt : String, 2);
        B.Gem({X, Y}, 9, 10, Midnight);
        B.Gem({X, Y}, 7, 8, Done || Step == I ? Gilt : Dye(0x475268));
        B.Gem({X, Y}, 4, 5, Done ? Silk : Midnight);
        if (Step == I)
        {
            B.Light({X, Y}, 26, 30, A(Sea, .4));
            B.Star({X, Y}, 10, Sea);
        }
    }
}

P Anchor(double X, double Y)
{
    return {148 + (X - .12) * 1180, 141 + Y * 620};
}
P Location(const View &V)
{
    P At = Anchor(V->GetNumberField(TEXT("x")), V->GetNumberField(TEXT("y")));
    // The last two gauges of Grand Harmony need room above the controls.
    // Move the endpoint of each incoming thread with the pattern.
    if (V->GetStringField(TEXT("kind")) == TEXT("pattern"))
        At.Y -= FMath::Max(0, V->GetArrayField(TEXT("requirements")).Num() - 6) * 34.;
    return At;
}

struct Strand
{
    TArray<P> Points;
    TOptional<P> Detour;
    double Size = 0;
    P Slide(double T) const
    {
        double D = T * Size;
        for (int I = 1; I < Points.Num(); I++)
        {
            double S = (Points[I] - Points[I - 1]).Size();
            if (D <= S)
                return FMath::Lerp(Points[I - 1], Points[I], D / FMath::Max(.001, S));
            D -= S;
        }
        return Points.Last();
    }
};

constexpr double ThreadHeight(double DX, double Y, double NodeY)
{
    // Quest interpolates long edges through intervening columns. A waypoint
    // can land on a shuttle. Clear its 28-unit disc and the thread's glow.
    constexpr double Clearance = 36;
    const double DY = Y - NodeY;
    if (DX * DX + DY * DY >= Clearance * Clearance)
        return Y;
    // Prefer the side without a caption unless the top rail is in the way.
    return NodeY - 64 >= 180 ? NodeY - 64 : NodeY + 84;
}

// The Void Condenser (12) and Ember Spindle (27) both bypass Echo Glass.
// Leave room for the moving thread and its selected rate label above the rim.
static_assert(ThreadHeight(0, 426.2, 451) <= 451 - 44, "Void Distillation clips Echo Glass");
static_assert(ThreadHeight(0, 451, 451) <= 451 - 44, "Everything Flows crosses Echo Glass");
static_assert(ThreadHeight(0, 203, 203) >= 203 + 80, "Pass below the top node and its caption");
static_assert(ThreadHeight(0, 413.8, 451) == 413.8 && ThreadHeight(206.5, 451, 451) == 451,
              "Leave clear waypoints alone");

Strand ThreadPath(const View &E, const TMap<int, P> &At)
{
    Strand Path;
    TArray<P> Stops{At.FindRef(E->GetIntegerField(TEXT("from")))};
    for (auto &K : E->GetArrayField(TEXT("via")))
    {
        const P Via = Anchor(K->AsArray()[0]->AsNumber(), K->AsArray()[1]->AsNumber());
        P &Stop = Stops.Add_GetRef(Via);
        for (const auto &Node : At)
        {
            Stop.Y = ThreadHeight(Via.X - Node.Value.X, Via.Y, Node.Value.Y);
            if (Stop.Y != Via.Y)
            {
                Path.Detour = Stop;
                break;
            }
        }
    }
    Stops.Add(At.FindRef(E->GetIntegerField(TEXT("to"))));
    Path.Points.Add(Stops[0]);
    for (int I = 1; I < Stops.Num(); ++I)
    {
        P Start = Stops[I - 1], End = Stops[I];
        for (int J = 1; J <= 26; J++)
        {
            double T = J / 26.;
            P Q(FMath::Lerp(Start.X, End.X, T), FMath::Lerp(Start.Y, End.Y, Smooth(T)));
            Path.Size += (Q - Path.Points.Last()).Size();
            Path.Points.Add(Q);
        }
    }
    return Path;
}

// Watch the completed sockets on the page. The graph can already show
// the next recipe, and a full gauge alone doesn't mean it was woven.
void Woven(Board &B)
{
    auto &Seen = B.History;
    const auto &Trail = B.L(TEXT("trail"));
    if (Seen.PreviousBoard != Seen.Last)
    {
        if (Seen.PreviousBoard)
        {
            const auto &Old = Seen.PreviousBoard->GetArrayField(TEXT("trail"));
            for (int I = FMath::Min(Old.Num(), Trail.Num()) - 1; I >= 0; --I)
                if (!Old[I]->AsBool() && Trail[I]->AsBool())
                {
                    Seen.Pulse = B.Now;
                    Seen.Gain = I;
                    break;
                }
        }
        Seen.PreviousBoard = Seen.Last;
    }
    const double Age = B.Now - Seen.Pulse;
    if (B.Idle == 0. || Age >= 1.76 || !Trail.IsValidIndex(Seen.Gain) || !Trail[Seen.Gain]->AsBool()) return;

    // Three fibres wind together as they leave the loom and settle in
    // the finished socket. Paint below the controls and their readings.
    const P End = Socket(Seen.Gain, Trail.Num());
    const double Draw = Smooth(Age / 1.14);
    const double Fade = 1. - Smooth((Age - .84) / .48);
    for (const auto &Item : B.L(TEXT("nodes")))
    {
        const auto V = Item->AsObject();
        if (V->GetStringField(TEXT("kind")) != TEXT("pattern")) continue;
        const P Start = Location(V);
        const P Across = (End - Start).GetSafeNormal();
        const P Normal(-Across.Y, Across.X);
        for (int J = 0; J < 3; ++J)
        {
            const C Ink = J == 0 ? Silk : J == 1 ? Sea : Ivory;
            auto Point = [&](double U) {
                const double Bow = sin(U * Tau * .5);
                const double Twist = sin(U * Tau * 3. + J * Tau / 3. - Age * 6.);
                return FMath::Lerp(Start, End, U) + Normal * (Bow * (33. + 16. * Twist));
            };
            const double From = Smooth((Age - .48) / .88);
            P Last = Point(From);
            for (int I = 1; I <= 42; ++I)
            {
                const double F = I / 42.;
                const P Next = Point(FMath::Lerp(From, Draw, F));
                B.Stroke(Last, Next, A(Ink, F * Fade * .18), 8.);
                B.Stroke(Last, Next, A(Ink, F * Fade), 2.6);
                Last = Next;
            }
            B.Light(Last, 26., 25., A(Ink, Fade * .35));
            B.Star(Last, 7. * Fade, Ink);
        }
        break;
    }
    const double Lit = Smooth((Age - .84) / .26) * (1. - Smooth((Age - 1.17) / .59));
    B.Light(End, 63., 36., A(Silk, .55 * Lit));
    B.Ring(End, 8. + 18. * Smooth((Age - 1.) / .72), A(Silk, .84 * Lit), 1.6);
    B.Star(End, 19. * Lit, Ivory);
}

void Threads(Board &B)
{
    TMap<int, P> At;
    for (auto &Value : B.L(TEXT("nodes")))
    {
        const auto V = Value->AsObject();
        At.Add(V->GetIntegerField(TEXT("id")), Location(V));
    }
    TArray<TPair<P, FString>> Labels;
    auto Lay = [&](P Q, FString Txt) {
        for (auto &K : Labels)
            if (FMath::Abs(Q.Y - K.Key.Y) < 23 && FMath::Abs(Q.X - K.Key.X) < 75)
                Q.Y += 26;
        Labels.Add({Q, Txt});
    };
    for (auto &Value : B.L(TEXT("edges")))
    {
        const auto E = Value->AsObject();
        const bool Selected = E->GetIntegerField(TEXT("from")) == B.N(TEXT("selected"), -1) ||
                              E->GetIntegerField(TEXT("to")) == B.N(TEXT("selected"), -1);
        const C Ink = Mix(Dye(E->GetIntegerField(TEXT("color"))), Ivory, .18);
        const double Rate = E->GetNumberField(TEXT("rate"));
        Strand Curve = ThreadPath(E, At);
        const double Width = Selected ? 3.25 : 2.45;
        const double Opacity = Rate <= 0 ? .32 : Selected ? 1 : .84;
        for (int Pass = 0; Pass < 3; Pass++)
        {
            C Thread = Pass == 0 ? A(Coal, .85) : Pass == 1 ? A(Ink, Opacity * .143) : A(Ink, Opacity);
            for (int I = 1; I < Curve.Points.Num(); I++)
                B.Stroke(Curve.Points[I - 1], Curve.Points[I], Thread,
                         Width + (Pass == 0   ? 4.
                                  : Pass == 1 ? 9.
                                              : .0));
        }
        if (Rate > 0.)
        {
            double Max = FMath::Max(1., E->GetNumberField(TEXT("maxRate")));
            for (int I = 0; I < 3; I++)
            {
                double Phase = E->GetNumberField(TEXT("phase")) + I / 3.;
                double T =
                    FMath::Frac(Phase + FMath::Min(.095, (B.Now - B.History.Change) *
                                                             (.14 + .21 * FMath::Min(1., Rate / Max))));
                P Q = Curve.Slide(T), V = (Q - Curve.Slide(T - .013)).GetSafeNormal();
                B.Light(Q, 16, 16, A(Ink, .52));
                B.Stroke(Q - 10 * V, Q, Ink, 4);
                B.Disc(Q, 3.1, Ivory, 10);
            }
        }
        bool Label = false;
        if (E->TryGetBoolField(TEXT("showLabel"), Label) ? Label : Selected && Rate > .5)
        {
            FString Caption;
            if (!E->TryGetStringField(TEXT("rateLabel"), Caption))
                Caption = FString::Printf(TEXT("%.1f/hr"), Rate);
            // The midpoint after a bend can sit on another thread (Everything Flows).
            Lay(Curve.Detour.IsSet() ? *Curve.Detour : Curve.Slide(.51), Caption);
        }
    }
    Woven(B);
    for (auto &Pair : Labels)
    {
        P Q = Pair.Key;
        B.Box(Q.X - 32, Q.Y - 11, 64, 22, A(Coal, .925));
        B.Text(Pair.Value, Q.X, Q.Y, 14, Ivory, true, true, 61);
    }
}
void Node(Board &B, const View &V, bool Sparse)
{
    const FString Tag = V->GetStringField(TEXT("kind")), Glow = V->GetStringField(TEXT("highlight"));
    const bool Pattern = Tag == TEXT("pattern"), Selected = V->GetBoolField(TEXT("selected"));
    const bool Highlight = !Glow.IsEmpty(), Bright = Selected || Glow == TEXT("A") || Glow == TEXT("B");
    const bool Dim = B.B(TEXT("highlighted")) && !Highlight;
    const C Ink = Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .14);
    const C Edge = Highlight ? Dye(V->GetIntegerField(TEXT("highlightColor"))) : Selected ? Silk : Ink;
    P Q = Location(V);
    const double R = Pattern ? 49. : Sparse ? 44. : 23.;
    if (Pattern)
    {
        B.Light(Q, 106, 240, A(Edge, .11));
        for (int I : {-1, 1})
            for (int J : {-1, 1})
            {
                B.Tri(Q + P(I * 70, 0), Q + P(0, J * 114), Q + P(I * 49, J * 27), A(Edge, .082));
                B.Stroke(Q + P(I * 68, 0), Q + P(0, J * 114), A(Edge, .42), 1.2);
            }
        B.Ring(Q, R + 9, A(Edge, .34), 2, 48);
        for (int I = 0; I < 12; I++)
            B.Gem(Q + Ray(I * Tau / 12. + .17 * B.Idle) * (R + 9), 3, 4, Edge);
    }
    if (Bright)
        B.Light(Q, R * 3.9, R * 2.4, A(Edge, .245 + .041 * sin(4 * B.Idle)));
    B.Disc(Q, R + 5, Midnight, 48);
    B.Ring(Q, R + 1.5, Dim ? A(Edge, .44) : Edge, Selected ? 4 : 2.2, 48);
    B.Disc(Q, R - 2, Mix(Ink, Midnight, .893), 36);
    if (Bright)
    {
        for (int I : {-1, 1})
        {
            B.Gem(Q + P(I * (R + 11 + 2 * sin(B.Idle * 4)), 0), 6, 10, Edge);
            B.Gem(Q + P(I * (R + 11 + 2 * sin(B.Idle * 4)), 0), 3, 6, Ivory);
        }
        B.Arc(Q, R + 6, Tau * .537, Tau * .966, A(Edge, .85), 1.7);
    }
    if (!Pattern)
    {
        double F = V->GetNumberField(TEXT("fill"));
        B.Ring(Q, R - 3.5, Midnight, 2.2, 44);
        B.Arc(Q, R - 3.5, -Tau * .25, (F - .25) * Tau, V->GetBoolField(TEXT("busy")) ? Silk : Ink, 2.2, 44);
    }
    Filament(B, Q, V->GetIntegerField(TEXT("resourceId")), R * .696, Ink);
    if (V->GetBoolField(TEXT("busy")))
        B.Arc(Q, R + 6, B.Now * 2, B.Now * 2 + 1.5, Silk, 2.5);
    double Width = Pattern ? 177 : Sparse ? 197 : 168;
    double Mid = Q.Y + R + 16.5;
    const View *Building = nullptr;
    const FString Mode = B.S(TEXT("mode"));
    if (!(B.D.TryGetObjectField(TEXT("build"), Building) && Building && Building->IsValid()) && Mode != TEXT("blocked"))
        B.Pick(TEXT("nodes"), V->GetIntegerField(TEXT("id")), 0, Q.X - Width * .5, Q.Y - R - 4, Width, 2 * R + 47);
    B.Box(Q.X - Width * .5, Mid - 13, Width, 39, A(Midnight, .952));
    if (Selected)
    {
        B.Fade(Q.X - Width * .5, Mid - 13, Width, 39, A(Edge, .19), A(Edge, .034));
        B.Line(Q.X - Width * .5, Mid - 13, Q.X + Width * .5, Mid - 13, Edge, 1.8);
    }
    // Fade inactive machinery while keeping the stalled output legible.
    // Printing the figures before the dark wash hid the warning color.
    if (Dim)
    {
        B.Disc(Q, R + 5, A(Midnight, .47));
        B.Box(Q.X - Width * .5, Mid - 13, Width, 39, A(Midnight, .34));
    }
    B.Text(V->GetStringField(TEXT("name")), Q.X, Mid - 1, Pattern ? 20 : 17,
           Dim ? A(Mute, .82) : Bright ? Ivory : Mix(Ivory, Ink, .3), true, true, Width - 7);
    FString Stat = V->GetStringField(TEXT("status"));
    if (!Pattern)
    {
        FString Badge = V->GetIntegerField(TEXT("tier")) > 0
                            ? FString::Printf(TEXT("S%d  ·  T%d"), V->GetIntegerField(TEXT("index")),
                                              V->GetIntegerField(TEXT("tier")))
                            : FString::Printf(TEXT("Lv %d"), V->GetIntegerField(TEXT("level")));
        Stat = Badge + TEXT("   /   ") + Stat;
    }
    const C StatusInk = V->GetBoolField(TEXT("stalled")) ? Mix(Ruby, Ivory, .32) : Mix(Ink, Ivory, .34);
    B.Text(Stat, Q.X, Mid + 17, 15.5, StatusInk, true, false, Width - 6);
    if (Highlight)
    {
        const P Mark = Q + P(R * .83, -R * .68);
        B.Disc(Mark, 13, Midnight, 16);
        B.Ring(Mark, 12, Edge, 2, 16);
        B.Text(Glow.Right(1), Mark.X, Mark.Y, 15, Bright ? Ivory : Mute, true);
    }
    if (Pattern)
    {
        const auto &Reqs = V->GetArrayField(TEXT("requirements"));
        double Y = Mid + 57;
        for (int I = 0; I < Reqs.Num(); I++)
        {
            auto Row = Reqs[I]->AsObject();
            const C Color = Dye(Row->GetIntegerField(TEXT("color")));
            const bool On = Row->GetBoolField(TEXT("met"));
            Filament(B, {Q.X - 65, Y}, Row->GetIntegerField(TEXT("resourceId")), 11, Color);
            FString Reading;
            if (!Row->TryGetStringField(TEXT("reading"), Reading))
                Reading = FString::Printf(TEXT("%.1f / %.1f"), Row->GetNumberField(TEXT("rate")),
                                          Row->GetNumberField(TEXT("required")));
            constexpr double ReadingX = 5, ReadingWidth = 97, GemX = 67, GemRadius = 5;
            static_assert(GemX - GemRadius - (ReadingX + ReadingWidth * .5) >= 8,
                          "Grand Harmony needs a gap after a full-width reading");
            B.Text(Reading, Q.X + ReadingX, Y, 16, On ? Green : Ruby, true, true, ReadingWidth);
            B.Gem({Q.X + GemX, Y}, GemRadius, 7, On ? Green : Ruby);
            B.Gauge(Q.X - 46, Y + 13, 102, 2.7, Row->GetNumberField(TEXT("fill")), Color);
            Y += 34;
        }
    }
}
void Detail(Board &B)
{
    const FString Mode = B.S(TEXT("mode"));
    const bool Alarm = Mode == TEXT("blocked") || Mode == TEXT("demolish");
    const bool Recipe = Mode == TEXT("recipe");
    const bool Pattern = Mode == TEXT("pattern") || Mode == TEXT("eternal");
    const bool Select = Mode == TEXT("sourceA") || Mode == TEXT("sourceB");
    const auto &Rows = B.L(TEXT("rows"));
    const bool Dense = Pattern && Rows.Num() >= 5;
    const View *BuildPtr = nullptr;
    B.D.TryGetObjectField(TEXT("build"), BuildPtr);
    const View Build = BuildPtr ? *BuildPtr : nullptr;
    const double X = 1144, W = 374;
    const FString Caption = Alarm                     ? TEXT("ATTENTION")
                            : Recipe                  ? TEXT("SHUTTLE RECIPES")
                            : Select                  ? TEXT("SELECT INPUTS")
                            : Mode == TEXT("confirm") ? TEXT("CONFIRM CONSTRUCTION")
                            : Pattern                 ? TEXT("PATTERN")
                                                      : Mode.ToUpper();
    B.Text(Caption, 1331, 116, 16, Alarm ? Ruby : Silk, true, true, W, 153);
    B.Text(B.S(TEXT("title")), 1331, 158, 27, Ivory, true, true, W);
    if (Alarm)
    {
        P Center(1331, 351);
        for (int I : {-1, 1})
            B.Arc(Center, 78, I > 0 ? .156 : 3.3, I > 0 ? 2.985 : 6.12, A(Gilt, .72), 1.7);
        B.Light(Center, 177, 183, A(Ruby, .188));
        B.Gem(Center, 53, 79, Brass);
        B.Gem(Center, 49, 74, Midnight);
        B.Text(TEXT("!"), 1331, 351, 66, Ruby, true);
        B.Wrap(B.S(TEXT("subtitle")), X + 13, 512, 23, Ivory, W - 26, 34);
        return;
    }
    B.Text(B.S(TEXT("subtitle")), 1331, 193, 20, Mute, true, false, W);
    B.Rule(X, 223, W);
    double Y = 251;
    if (Build && (Recipe || Select))
    {
        if (Recipe)
        {
            const auto &Tiers = Build->GetArrayField(TEXT("tiers"));
            for (int I = 0; I < Tiers.Num(); I++)
            {
                const int Tier = Tiers[I]->AsNumber();
                double CX = 1331 + 104. * (I - (Tiers.Num() - 1.) * .5);
                bool Active = Tier == Build->GetIntegerField(TEXT("tier"));
                B.Box(CX - 47, Y - 16, 94, 31, Active ? Dye(0x76522e) : Midnight);
                B.Text(FString::Printf(TEXT("Tier %d"), Tier), CX, Y, 17, Active ? Ivory : Mute, true);
                B.Pick(TEXT("weights"), 0, I, CX - 47, Y - 16, 94, 31);
            }
            Y += 38;
        }
        const auto &Items = Build->GetArrayField(TEXT("items"));
        B.Scrolling();
        const double Pitch = Recipe ? 57. : FMath::Min(68., 315. / FMath::Max(1, Items.Num()));
        for (auto &Line : Items)
        {
            auto V = Line->AsObject();
            const bool Pick = V->GetBoolField(TEXT("selected")), On = V->GetBoolField(TEXT("checked"));
            C Ink = Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .18);
            double H = Pitch - 5, M = Y + H * .5;
            B.Fade(X, Y, W, H, Pick ? Dye(0x414056) : Dye(0x192532), Pick ? Dye(0x2e3044) : Dye(0x0c1421));
            if (Pick)
            {
                B.Box(X, Y, 3, H, Silk);
                B.Focus({X + W * .5, M}, W, H, Silk);
            }
            B.Pick(Recipe ? TEXT("recipes") : TEXT("sources"), V->GetIntegerField(TEXT("index")), 0, X, Y, W, H,
                   Recipe ? TEXT("") : TEXT("SpaceBar"));
            Filament(B, {X + 30, M}, V->GetIntegerField(TEXT("resourceId")), FMath::Min(19., Pitch * .32),
                     Ink);
            B.Text(V->GetStringField(TEXT("label")), X + 60, M - 9, 18.5, Pick ? Ivory : Mute, false, true,
                   W - 89);
            B.Text(V->GetStringField(TEXT("value")), X + 60, M + 11, 16,
                   V->GetBoolField(TEXT("enabled")) ? Ink : Mix(Ruby, Ivory, .26), false, false, W - 84);
            if (!Recipe)
            {
                B.Gem({X + W - 22, M}, 12, 14, On ? Sea : Gilt);
                B.Gem({X + W - 22, M}, 9, 11, Midnight);
                if (On)
                    B.Gem({X + W - 22, M}, 6, 8, Sea);
            }
            Y += Pitch;
        }
        if (Items.Num() == 0)
        {
            B.Text(TEXT("No sources available"), 1331, Y + 19, 19, Ruby, true);
            Y += 49;
        }
        if (Items.Num() < Build->GetIntegerField(TEXT("total")))
        {
            B.Text(FString::Printf(TEXT("%d / %d"), Build->GetIntegerField(TEXT("cursor")) + 1,
                                   Build->GetIntegerField(TEXT("total"))),
                   1331, Y + 12, 15, Mute, true);
            Y += 26;
        }
        B.Rule(X, Y + 9, W);
        Y += 43;
    }
    else if (!Dense)
    {
        const auto Selected = B.N(TEXT("selected"), -1);
        int Id = Build ? Build->GetIntegerField(TEXT("output")) : -1;
        C Ink = Silk;
        for (auto &Item : B.L(TEXT("nodes")))
        {
            const auto V = Item->AsObject();
            if (V->GetIntegerField(TEXT("id")) != Selected)
                continue;
            Id = V->GetIntegerField(TEXT("resourceId"));
            Ink = Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .1);
        }
        const P Center(1331, Y + 39);
        B.Light(Center, 175, 106, A(Ink, .139));
        for (int S : {-1, 1})
        {
            for (int I = 0; I < 3; I++)
            {
                B.Line(1331 + 53 * S, Center.Y + I * 7 - 7, 1331 + S * (I == 1 ? 160 : 120),
                       Center.Y + I * 7 - 7, A(Gilt, .58), 1.1);
            }
            B.Gem(Center + P(S * 123, 0), 7, 12, Gilt);
            B.Gem(Center + P(S * 123, 0), 3.5, 7, Silk);
        }
        B.Ring(Center, 50, Gilt, 1.8, 52);
        B.Ring(Center, 44, A(Ink, .39), 1, 52);
        Filament(B, Center, Id, 35, Ink);
        Y += 130;
        if (!B.S(TEXT("progressLabel")).IsEmpty())
        {
            B.Text(B.S(TEXT("progressLabel")), 1331, Y - 13, 20, Ivory, true, true, W);
            B.Gauge(X, Y + 8, W, 8, B.N(TEXT("progress")), Ink);
            Y += 57;
        }
    }
    else
    {
        // Trade the decorative crest for a ledger when a pattern has
        // many requirements. Keep the clock, all rates and the story.
        B.Text(B.S(TEXT("progressLabel")), 1331, Y, 20, Ivory, true, true, W);
        B.Gauge(X, Y + 21, W, 8, B.N(TEXT("progress")), Silk);
        Y += 70;
    }
    const auto &Narrative = B.S(TEXT("flavor"));
    double Gap = FMath::Min(Pattern ? 54. : 64.,
                            (Narrative.IsEmpty() ? 757. - Y : 602. - Y) / FMath::Max(1, Rows.Num()));
    for (auto &Row : Rows)
    {
        auto V = Row->AsObject();
        const C Ink = Mix(Dye(V->GetIntegerField(TEXT("color"))), Ivory, .19);
        if (Dense)
        {
            B.Text(V->GetStringField(TEXT("label")), X, Y, 17, Ivory, false, true, 122);
            B.Text(V->GetStringField(TEXT("value")), X + 129, Y, 17, Ink, false, true, W - 129);
            B.Line(X, Y + Gap * .5, X + W, Y + Gap * .5, A(Gilt, .22), 1.);
        }
        else if (Pattern)
        {
            B.Text(V->GetStringField(TEXT("label")), X, Y - 6, 16, Mute, false, true, W, 59);
            B.Text(V->GetStringField(TEXT("value")), X, Y + 16, 19.7, Ink, false, true, W);
        }
        else
        {
            B.Text(V->GetStringField(TEXT("label")), X, Y, 17, Mute, false, false, 156);
            B.Text(V->GetStringField(TEXT("value")), X + 166, Y, 18, Ink, false, true, 206);
        }
        if (!Pattern)
            B.Line(X, Y + Gap * .5, X + W, Y + Gap * .5, A(Gilt, .26), 1.2);
        Y += Gap;
    }
    if (!Narrative.IsEmpty())
    {
        Y = FMath::Min(611., Y + 6);
        B.Rule(X, Y, W);
        B.Wrap(Narrative, X, Y + 27, 17.25, Mute, W, 22.45);
    }
}
} // namespace

void Board::Weave()
{
    LoomScene(*this);
    Threads(*this);
    for (auto &V : L(TEXT("nodes")))
        Node(*this, V->AsObject(), L(TEXT("nodes")).Num() == 2);
    Detail(*this);
    Hints();
}
} // namespace Trials
