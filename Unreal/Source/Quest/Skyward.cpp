#include "Challenges.h"

namespace Trials
{
void Board::Clockwork(P Center, double Size, double Angle, double Flap)
{
    // The brass body spans exactly two columns of the flight lane. Flexible
    // feathers and the wake have a lighter edge to separate them from the hull.
    auto At = [&](double X, double Y) { return Center + (Ray(Angle) * X + Ray(Angle + Tau / 4) * Y) * Size; };
    const C BrassDark = Dye(0x66321d), Enamel = Dye(0x1c4857), Pale = Dye(0xffeba0), Copper = Dye(0xf09627);
    const double Beat = sin(Flap * Tau * .84 - 1.25);
    for (int I = -1; I <= 1; ++I)
    {
        const P Tip = At(-34 - 5 * (I == 0), I * 7 + 2 * Beat);
        Tri(At(-12, -7), At(-16, 8), Tip, Enamel, Coal, Ruby);
        Stroke(At(-20, 2 * I), Tip, Copper, 1.8 * Size);
    }
    Ellipse(Center, 23.5 * Size, 14 * Size, Coal);
    Ellipse(Center, 21 * Size, 12 * Size, BrassDark);
    Ellipse(At(1, -3), 19 * Size, 9 * Size, Copper);
    Ellipse(At(2, -5), 17 * Size, 6 * Size, Pale);
    Tri(At(18, -4), At(30, 0), At(14, 6), Coal);
    Tri(At(19, -2), At(28, 0), At(14, 3), Pale);
    Disc(At(10, -4), 11 * Size, Coal);
    Disc(At(10, -4), 9 * Size, Enamel);
    Disc(At(12, -5), 5.5 * Size, Sun);
    Disc(At(13, -5), 3.9 * Size, Sea);
    Disc(At(14, -6), 1.7 * Size, Ivory);
    Stroke(At(1, -15), At(20, -9), Coal, 6 * Size);
    Stroke(At(0, -16), At(20, -10), Sun, 3.2 * Size);
    for (int I = 2; I >= 0; --I)
    {
        const P Tip = At(-23 - 5 * I, (-7 - 19 * Beat) * (1 - .17 * I) + I * 5);
        const P Base = At(0, 2 + I * 2);
        const P Mid = At(-15, -8 - 8 * Beat + I * 5);
        Tri(Base, Mid, Tip, Enamel);
        Tri(Base, Tip, Mid + P(0, 6 * Size), Dye(0x1e8296));
        Stroke(Mid, Tip, Coal, 5 * Size);
        Stroke(Mid, Tip, Sun, 2.5 * Size);
        Stroke(Base, Mid, Copper, 3 * Size);
    }
    const P Hinge = At(-3, 3);
    Disc(Hinge, 8 * Size, Coal);
    Disc(Hinge, 6.5 * Size, Sun);
    Disc(Hinge, 4.3 * Size, BrassDark);
    Disc(Hinge, 2.4 * Size, Pale);
}

void Board::Skyward()
{
    Accent = Dye(0x82e3e1);
    const double W = 1420, H = 558, X = 90, Y = 172;
    const double CW = W / N(TEXT("w")), CH = H / N(TEXT("h"));
    const double Scroll = N(TEXT("scroll"));
    Header(TEXT("The clockwork bird"));
    const C Stone = Dye(0x242a47);
    for (int J : {-1, 1})
    {
        const double T = J < 0 ? Y : Y + H - CH;
        Fade(X, T, W, CH, J < 0 ? Stone : Coal, J < 0 ? Coal : Stone);
        const double Border = J < 0 ? Y + CH : Y + H - CH;
        Line(X, Border, X + W, Border, Brass, 3);
        for (int I = 0; I < 53; ++I)
        {
            const double U = X + I * CW - FMath::Fmod(Scroll, 1.) * CW;
            Tri({U - 7, Border + J * 12}, {U + 7, Border + J * 12}, {U, Border + J * 5}, A(Brass, .67));
        }
    }
    const double Rise = N(TEXT("velocity"));
    const bool Wait = B(TEXT("waiting"));
    const P Bird(X + (N(TEXT("x")) + 1) * CW, Y + (N(TEXT("y")) + .5) * CH);
    for (int I = 1; I <= 13; ++I)
    {
        const P Tail = Bird + P(-25 - 8 * I, -I * Rise * 7 + 3 * sin(21 * Now - I * .7));
        Star(Tail, (14 - I) * .33, A(Sun, 1 - I / 14.));
    }
    // A short downwash follows the mechanical wing stroke. Its duration
    // comes from the game's flap timer so buffering an input cannot fire it.
    const double Flap = N(TEXT("flap"));
    if (Flap > 0. && !Wait)
    {
        for (int I = 0; I < 3; ++I)
        {
            const P Q = Bird + P(-21 - I * 10, 11 + (1. - Flap) * (29 - I * 5));
            const P V(-6 - I * 2, 13 - I * 2);
            Stroke(Q, Q + V, A(Ivory, .72 * Flap), 1.9);
            Star(Q + V, 3.4 * Flap, A(Sun, Flap));
        }
    }
    Light(Bird, 73, 52, A(Sun, .09 + .11 * Flap));
    const double Crash = Now - History.Lost;
    if (Crash < .41)
    {
        const C Edge = A(Ruby, .49 * (1. - Smooth(Crash / .41)));
        Fade(X, Y, W, 82, Edge, A(Ruby, 0));
        Fade(X, Y + H - 82, W, 82, A(Ruby, 0), Edge);
    }
    if (Now - History.Pulse < .53)
    {
        const double T = Smooth((Now - History.Pulse) / .53);
        for (int I = 0; I < 12; ++I)
            Star(Bird + Ray(Tau * I / 12) * (30 + 47 * T), 8 * (1 - T), Ivory);
    }
    Box(0, Y, X, H, Night);
    Box(X + W, Y, X, H, Night);
    Frame(X, Y, W, H, Brass);
    Text(TEXT("GATES"), 910, 43, 15, Mute, false, true, 120, 130);
    Text(FString::Printf(TEXT("%.0f / %.0f"), N(TEXT("score")), N(TEXT("target"))), 910, 81, 29, Sun);
    Text(TEXT("RETRIES"), 1060, 43, 15, Mute, false, true, 125, 130);
    Lives(1071, 82);
    if (Wait)
    {
        Fade(X, Y + H - 147, W, 117, A(Night, 0), A(Night, .86));
        const bool Retry = N(TEXT("lives")) < N(TEXT("maxLives"));
        const FString Prompt = Retry ? TEXT("Flight interrupted. Take off again.")
                                    : TEXT("Fly between the brass gates");
        Text(Prompt, 800, Y + H - 80, 26, Ivory, true);
        Keys({{TEXT("Space / Up"), Retry ? TEXT("Retry") : TEXT("Take flight")}});
    }
    else
        Keys({{TEXT("Space / Up"), TEXT("Flap")}});
    Gauge(X, 760, W, 6, N(TEXT("score")) / N(TEXT("target")), Sun);
}
} // namespace Trials
