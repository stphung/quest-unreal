#include "FishingKit.h"
#include "Forging.h"

namespace Meadow::Angling
{
Carry::Carry(bool Seen, bool Leaving, double Travel)
{
    auto Ease = [&](double A, double B) { return FMath::SmoothStep(A, B, Travel); };
    // Stop the timber on the boards before letting go. On the way back the
    // wrist follows the hinge all the way up before taking the weight.
    Bend = !Seen ? 0.
           : Leaving ? Ease(SetRod, TakePail - .006) * (1 - Ease(LiftPail, .482))
                     : Ease(.525, .654) * (1 - Ease(.664, PoleUp));
    Weight = !Seen ? 0. : Leaving ? Ease(SetRod, TakePail) : 1. - Ease(PutDown, .715);
    Rest = Leaving ? 1. - Ease(LiftPail, .472) : Ease(.526, PutDown);
    const double Open = Leaving ? 1. - Ease(TakePail, LiftPail) : Ease(PutDown, .729);
    Fold = FQuat(V(1, 0, 0), Open * .955);
}

void BuildBucket(Mesh &Pail, Mesh &Bail)
{
    const V Up(0, 0, 1), X(1, 0, 0);
    const Finish Steel = Forging::BlueSteel, Lip = Forging::Steel, Gilt = Forging::Brass;
    const Finish Edge = Forging::Gilt, Oak(Grain::Wood, 0x9c4f26), End(Grain::Wood, 0x562b1e);
    const Finish Black = Forging::Oxide;
    // Split oak staves, with a dark interior, worn edges and two raised hoops.
    // A ring has an open bore. A capped cylinder would cover the water.
    for (int I = 0; I < 48; ++I)
    {
        const double A = I * UE_DOUBLE_PI / 24., B = (I + 1) * UE_DOUBLE_PI / 24.;
        const V D(cos(A), sin(A), 0), E(cos(B), sin(B), 0), N = (D + E).GetSafeNormal();
        auto Ring = [&](double Z, double R, double Top, double Outer, Finish Paint, V Face) {
            Pail.Quad(D * R + Up * Z, E * R + Up * Z, E * Outer + Up * Top, D * Outer + Up * Top,
                      Paint, Face);
        };
        const Finish Board = Oak.Shade(.83 + .28 * sin((I / 3) * 26.5) + .11 * (I % 3));
        Ring(0, 27, 3, 29, End, N);
        Ring(3, 29, 54, 36, Board, N);
        if (I % 3 == 0)
        {
            Pail.Quad(D * 29.6 + Up * 4, D * 29.6 + Up * 4 + (E - D) * 10.,
                      D * 36.3 + Up * 54 + (E - D) * 8., D * 36.3 + Up * 54, End, N);
        }
        if (I % 3 == 1)
            Pail.Tri(D * 31 + Up * 15, D * 34.7 + Up * 42, D * 32.7 + (E - D) * 10. + Up * 28,
                     Board.Shade(1.54), N);
        Ring(3, 29.6, 5, 31, Black, N);
        Ring(5, 31, 11, 31.7, Steel, N);
        Ring(11, 31.7, 12.6, 30.4, Lip, Up);
        Ring(42, 34.6, 43, 36.3, Black, N);
        Ring(43, 36.3, 51, 37.3, Steel, N);
        Ring(51, 37.3, 52.7, 36.4, Lip, Up);
        Ring(52.7, 36.4, 55, 36.4, Gilt, N);
        Ring(55, 36.4, Rim, 35.3, Edge, Up);
        Ring(Rim, 35.3, Rim, Bore, Gilt, Up);
        Ring(Rim, Bore, Water - 4, Bore - 1.4, End.Shade(.64), -N);
        Pail.Tri(D * Bore + Up * Water, E * Bore + Up * Water, Up * Water,
                 Finish(Grain::Water, 0x246d7a, .22, 0., .18), Up);
        if (I % 9 < 5)
            Ring(Water + .13, 28, Water + .13, 30.7, Finish(Grain::Water, 0x7dd4ca, .35, 0., .39), Up);
        if (I % 6 == 0)
            for (int J : {0, 1})
                Pail.Oval(N * (J ? 36.6 : 31.3) + Up * (J ? 47 : 8), {1.8, 1.8, 1.8}, Gilt, 8);
        Pail.Tri(D * 27, E * 27, V::ZeroVector, End, -Up);
    }

    // Hammered pivot plates, a bent iron hoop and a wrapped hand grip.
    for (int S : {-1, 1})
    {
        const V Out = X * S;
        Pail.Stem(Pivot + Out * 32, Pivot + Out * 37, 8., 7., Steel, 16);
        Pail.Stem(Pivot + Out * 37, Pivot + Out * 41, 5.3, 4.1, Gilt, 16);
        Pail.Stem(Pivot + Out * 41, Pivot + Out * 42.3, 3.3, 2.3, Edge, 12);
        V P = Out * 38;
        for (int I = 1; I <= 14; ++I)
        {
            const double A = I * UE_DOUBLE_PI / 28.;
            const V Q = Out * (10 + 28 * cos(A)) + Up * (Rise * sin(A));
            Bail.Stem(P, Q, 2.15, 2.15, Lip, 8);
            P = Q;
        }
        Bail.Stem(Out * 10 + Up * Rise, Out * 13 + Up * Rise, 4.7, 3.8, Gilt, 12);
    }
    Bail.Stem(Up * Rise - X * 10, Up * Rise + X * 10, 4.7, 4.7, Finish(Grain::Leather, 0x562b1e), 12);
    for (int I = -2; I <= 2; ++I)
        Bail.Stem(Up * Rise + X * (4 * I - 1.6), Up * Rise + X * (4 * I + 1.6), 4.9, 4.9, Finish(Grain::Leather, 0x9c4f26), 12);
}
} // namespace Meadow::Angling
