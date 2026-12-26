// Puts the game's own hand through every pose, and between each two of them,
// without Unreal. Built and judged by check_hands.py. Exits with 1 when a
// finger enters another, the palm or the shaft, a joint bends too far, or the
// skin tears, has holes or loses flesh.
#include "../Source/Quest/Hand.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>

using namespace Hand;

namespace
{
int Failures = 0, Hands = 0;
bool Loud = false;

void Hold(bool Good, const std::string &Where, const char *What, double Value)
{
    if (!Good)
        ++Failures, std::printf("FAIL %s: %s (%.2f)\n", Where.c_str(), What, Value);
    else if (Loud)
        std::printf("     %s: %s (%.2f)\n", Where.c_str(), What, Value);
}

double Volume(const Skin &K, const std::vector<Vec> &P)
{
    double Sum = 0;
    for (size_t I = 0; I < K.Index.size(); I += 3)
        Sum += Dot(P[K.Index[I]], Cross(P[K.Index[I + 1]], P[K.Index[I + 2]])) / 6.;
    return std::abs(Sum);
}

struct Study
{
    std::string Name;
    Skeleton S;
    Flesh F;
    Skin K;
    double Still;

    Study(const std::string &Name, const Build &B, Flesh::ECut Cut, double Pad) : Name(Name), S(B, Cut == Flesh::ECut::Mitt ? .4 : Pad > 0. ? 1.5 : 1.), F(S, Cut, Pad)
    {
        K.Cast(F, .016 * B.Long);
        std::vector<Vec> P;
        for (const Vertex &V : K.Points)
            P.push_back(V.P);
        Still = Volume(K, P);
        Hold(K.Points.size() > 3000 && K.Points.size() < 12000, Name, "points in the skin", double(K.Points.size()));
        // Closed everywhere but at the forearm.
        std::map<std::pair<int, int>, int> Edges;
        for (size_t I = 0; I < K.Index.size(); I += 3)
            for (int E = 0; E < 3; ++E)
                ++Edges[{K.Index[I + E], K.Index[I + (E + 1) % 3]}];
        int Holes = 0;
        for (const auto &[Edge, Count] : Edges)
            Holes += !Edges.count({Edge.second, Edge.first}) && K.Points[Edge.first].P.Y > -.25 * B.Long;
        Hold(Holes == 0, Name, "the skin has holes", Holes);
    }

    void Try(const std::string &Label, const Pose &P, const Shaft *Bar)
    {
        ++Hands;
        const std::string Where = Name + ", " + Label;
        const Bones B(S, P);
        // Joints.
        for (int I = 0; I < Digits; ++I)
        {
            const Pose::Bend &J = P.Finger[I];
            Hold(J.Root >= -20 && J.Root <= RootLimit, Where, "a knuckle bends too far", J.Root);
            Hold(J.Mid >= -1 && J.Mid <= MidLimit, Where, "a middle joint bends too far", J.Mid);
            Hold(J.Tip >= -8 && J.Tip <= TipLimit, Where, "a tip bends too far", J.Tip);
        }
        // Fingers against each other and against the palm. Flesh gives a little.
        const double Give = -.011 * S.Of.Long;
        std::array<std::array<Vec, 4>, Digits> C;
        for (int I = 0; I < Digits; ++I)
            C[I] = Chain(S, B, I);
        double Worst = 9;
        std::string Pair;
        for (int I = 0; I < (F.Cut == Flesh::ECut::Mitt ? 1 : Digits); ++I)
            for (int J = I + 1; J < Digits; ++J)
                for (int A = 1; A < 3; ++A)
                    for (int M = 1; M < 3; ++M)
                        // Leather between two fingers is pressed flat.
                        if (const double D = Apart(S, C[I], I, A, C[J], J, M, I ? 0. : F.Pad * .5); D < Worst)
                            Worst = D, Pair = " " + std::to_string(I) + std::to_string(A) + "-" + std::to_string(J) + std::to_string(M);
        Hold(Worst > Give, Where + Pair, "one finger is inside another", Worst);
        Worst = 9;
        for (int I = Index; I <= Little; ++I)
            for (int A = 0; A <= 8; ++A)
                Worst = std::min(Worst, F.Palm(Mix(C[I][2], C[I][3], A / 8.)) - S.Radius[I][3]);
        Hold(Worst > Give * 1.6, Where, "a finger is inside the palm", Worst);
        // The skin keeps its body and isn't torn.
        std::vector<Vec> At(K.Points.size());
        Vec N;
        for (size_t I = 0; I < At.size(); ++I)
            At[I] = Move(S, B, K.Points[I].W, K.Points[I].P, K.Points[I].N, N);
        const double Body = Volume(K, At) / Still;
        Hold(Body > .90 && Body < 1.10, Where, "the hand loses or gains flesh", Body);
        double Long = 0;
        int Spot = 0;
        for (size_t I = 0; I < K.Index.size(); I += 3)
            for (int E = 0; E < 3; ++E)
                if (const double D = Length(At[K.Index[I + E]] - At[K.Index[I + (E + 1) % 3]]); D > Long)
                    Long = D, Spot = K.Index[I + E];
        const Vec Tear = K.Points[Spot].P * (1. / S.Of.Long);
        char Place[64];
        std::snprintf(Place, sizeof Place, " at %.2f %.2f %.2f", Tear.X, Tear.Y, Tear.Z);
        // Thick leather bridges more between two fingers.
        Hold(Long < .10 * S.Of.Long + F.Pad * 2.5, Where + Place, "the skin is torn", Long);
        if (!Bar)
            return;
        // The shaft lies in the hand and every finger is on it.
        double In = 9;
        for (size_t I = 0; I < At.size(); ++I)
        {
            const Vec D = At[I] - Bar->At;
            const double Gap = Length(D - Bar->Axis * Dot(D, Bar->Axis)) - Bar->Radius;
            if (Gap < In)
                In = Gap, Spot = int(I);
        }
        const Vec Cut = K.Points[Spot].P * (1. / S.Of.Long);
        std::snprintf(Place, sizeof Place, " at %.2f %.2f %.2f", Cut.X, Cut.Y, Cut.Z);
        // Leather and wool are pressed flat.
        Hold(In > -.030 * S.Of.Long - F.Pad, Where + Place, "the shaft cuts into the hand", In);
        double Gap = 9;
        Hold(In < .02 * S.Of.Long, Where, "the hand misses the shaft", In);
        for (int I = 0; I < (F.Cut == Flesh::ECut::Mitt ? 1 : Digits); ++I)
        {
            Gap = 9;
            for (int A = 1; A < 3; ++A)
                Gap = std::min(Gap, Bar->Gap(C[I][A], C[I][A + 1], S.Radius[I][A] + F.Pad, S.Radius[I][A + 1] + F.Pad));
            // Around a thin shaft the thumb lies on the fingers instead.
            for (int J = Index; J <= Ring && I == Thumb; ++J)
                for (int A = 1; A < 9; ++A)
                    Gap = std::min(Gap, std::max(0., Apart(S, C[I], I, 1 + A % 2, C[J], J, A / 3, F.Pad * .5)));
            Hold(Gap > -.012 * S.Of.Long && Gap < .02 * S.Of.Long, Where + " " + std::to_string(I), "a finger misses what the hand holds", Gap);
        }
    }

    void Run(std::initializer_list<double> Shafts)
    {
        const std::pair<const char *, Pose> Table[] = {{"relaxed", Relaxed()}, {"open", Open()},     {"spread", Spread()}, {"point", Pointing()},
                                                       {"pinch", Pinch()},     {"cradle", Cradle()}, {"fist", Fist()}};
        std::vector<std::pair<std::string, Pose>> All(std::begin(Table), std::end(Table));
        for (double Radius : Shafts)
        {
            const Pose P = Close(F, Radius);
            const Shaft Bar = Held(F, Radius);
            const std::string Label = "grip " + std::to_string(Radius).substr(0, 4);
            Try(Label, P, &Bar);
            All.push_back({Label, P});
        }
        for (size_t I = 0; I < All.size(); ++I)
            for (size_t J = I; J < All.size(); ++J)
                for (double T : {.25, .5, .75})
                {
                    const std::string Label = I == J ? All[I].first : All[I].first + " to " + All[J].first + " " + std::to_string(int(T * 100));
                    Try(Label, Fit(F, Blend(All[I].second, {{T, All[J].second}})), nullptr);
                    if (I == J)
                        break;
                }
    }
};
} // namespace

int main(int Count, char **Words)
{
    Loud = Count > 1 && !std::strcmp(Words[1], "--all");
    Build Rowan, Aspen;
    Rowan.Long = 33.6;
    Aspen.Long = 27.4;
    Aspen.Wide = .93;
    Aspen.Thick = .92;
    // Weapon, spear, rod, bucket and the lever of the ship.
    for (const auto &Cut : {std::make_tuple("bare", Flesh::ECut::Skin, 0.), std::make_tuple("gloved", Flesh::ECut::Glove, .009), std::make_tuple("in mitts", Flesh::ECut::Mitt, .016)})
    {
        Study(std::string("Rowan ") + std::get<0>(Cut), Rowan, std::get<1>(Cut), std::get<2>(Cut) * Rowan.Long).Run({4.15, 3.5, 4.8, 2.4});
        Study(std::string("Aspen ") + std::get<0>(Cut), Aspen, std::get<1>(Cut), std::get<2>(Cut) * Aspen.Long).Run({2.5, 3.5, 4.8, 2.4});
    }
    std::printf("%d problems\n", Failures);
    if (!Failures)
        std::printf("Hands stay whole and hold on in %d poses.\n", Hands);
    return Failures ? 1 : 0;
}
