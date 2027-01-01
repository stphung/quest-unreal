#include "Gloves.h"

#include "Async/ParallelFor.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

// Skin, nails, leather, wool, bandage and plate for the hand in Hand.h. The
// skin is cast once for each hero and each kind of glove. Everything else is
// laid on it by walking out from the bone until the surface, so no plate can
// float and none can cut in.
namespace Meadow
{
namespace
{
using Hand::Bell;
using Hand::Clamp;
using Hand::Cross;
using Hand::Dot;
using Hand::Rad;
using Hand::Smooth;
using Hand::Unit;
using Hand::Vec;
using Hand::Weight;

V Out(const Vec &P) { return V(P.X, P.Y, P.Z); }
Vec In(const V &P) { return {P.X, P.Y, P.Z}; }

enum class EKind : uint8 { Bare, Glove, Gauntlet, Mitt, Wrap };

EKind KindOf(const Piece &Gloves)
{
    return Gloves.Is(TEXT("Gauntlets")) ? EKind::Gauntlet : Gloves.Is(TEXT("Mitts")) ? EKind::Mitt
           : Gloves.Is(TEXT("Handwraps")) ? EKind::Wrap : Gloves.Worn() ? EKind::Glove : EKind::Bare;
}

const Finish Tan(Grain::Leather, 0x7f4028), Thong(Grain::Rawhide, 0xbe7f48), Bark(Grain::Rawhide, 0x4b251d),
    Linen(Grain::WashedLinen, 0xcdad79), Fell(Grain::MilledWool, 0x8a5a37), Plate(Grain::Steel, 0x95b5c9),
    Blued(Grain::WornSteel, 0x385572), Bright(Grain::Steel, 0xc3dce7), Seam(Grain::Linen, 0x2a1712);

Finish Blend(const Finish &A, const Finish &B, double T)
{
    Finish C = A;
    const float K = float(Clamp(T));
    C.Color = FMath::Lerp(A.Color, B.Color, K);
    C.Roughness = FMath::Lerp(A.Roughness, B.Roughness, K);
    C.Metal = FMath::Lerp(A.Metal, B.Metal, K);
    return C;
}
} // namespace

struct Handwear::Sculpt
{
    const EKind Kind;
    const Hand::Skeleton S;
    const Hand::Flesh F;
    const double L, H; // The length of the hand, and the thickness of a plate.
    const Figure Body;
    Mesh Rest;
    TArray<Weight> Bound;
    // How the hand closes around a shaft, by its radius in tenths of a millimeter.
    struct Hold
    {
        Hand::Pose Of;
        Hand::Shaft Bar;
    };
    mutable TMap<int, Hold> Known;

    static Hand::Flesh::ECut Cut(EKind Kind)
    {
        using ECut = Hand::Flesh::ECut;
        return Kind == EKind::Mitt ? ECut::Mitt : Kind == EKind::Bare || Kind == EKind::Wrap ? ECut::Skin : ECut::Glove;
    }
    static double Pad(EKind Kind) { return Kind == EKind::Mitt ? .016 : Kind == EKind::Bare || Kind == EKind::Wrap ? 0. : .009; }

    Sculpt(const Outfit &Gear, bool Right)
        : Kind(KindOf(Gear.Gloves)), S(Palm(Gear.Body), Kind == EKind::Mitt ? .4 : Pad(Kind) > 0. ? 2. : 1.),
          F(S, Cut(Kind), Pad(Kind) * Palm(Gear.Body).Long, Kind == EKind::Bare ? Hand::Flesh::Bare : Hand::Flesh::Cuff), L(S.Of.Long), H(.0075 * L), Body(Gear.Body)
    {
        // A hand turns every way, so no light is painted on it.
        Rest.Sunlit = false;
        Skin();
        const Finish Edge = Bench::Binding(Gear.Gloves);
        switch (Kind)
        {
        case EKind::Bare:
        case EKind::Wrap:
        {
            // Match the skin channels in figure.py before adding cloth or rings.
            // The gear's full brush relief would make a hard seam at the wrist.
            const int Bed = Rest.Points.Num();
            Nails();
            for (int I = 0; I < Rest.Points.Num(); ++I)
            {
                Rest.LocalZ[I].Y = .06;
                if (I < Bed)
                {
                    Rest.Surface[I].X = .62;
                    Rest.Emission[I].X = .075;
                }
            }
            if (Kind == EKind::Wrap)
                Wraps();
            break;
        }
        case EKind::Glove: Leather(Gear.Gloves, Edge); break;
        case EKind::Gauntlet: Armor(Gear.Gloves, Edge); break;
        case EKind::Mitt: Wool(Edge); break;
        }
        if (Right && Gear.Ring.Worn())
            Ring(Gear.Ring);
    }

    const Hold &Grip(double Radius) const
    {
        const int Key = FMath::RoundToInt(Radius * 100.);
        if (const Hold *Old = Known.Find(Key))
            return *Old;
        Hold New;
        New.Bar = Hand::Held(F, Radius);
        New.Of = Radius > 0. ? Hand::Close(F, Radius) : Hand::Relaxed(Body == Figure::Aspen);
        return Known.Add(Key, New);
    }

  private:
    struct Knot
    {
        Vec P, Way; // Way is roughly outward.
        Finish Dye;
        Weight W;
    };

    void Add(const Vec &P, const Vec &N, const Finish &Dye, const Weight &W)
    {
        Rest.Vertex(Out(P), Out(N), Dye);
        Bound.Add(W);
    }

    // A piece of surface from a net of points. A loop meets itself.
    template <typename SampleAt> void Net(int Columns, int Rows, bool Loop, SampleAt Sample)
    {
        TArray<Knot> Knots;
        Knots.Init(Knot{{}, {}, Tan, {}}, Columns * Rows);
        ParallelFor(Columns * Rows, [&](int32 K) { Knots[K] = Sample(K % Columns, K / Columns); });
        const auto Near = [&](int I, int J) -> const Vec & {
            I = Loop ? (I < 0 ? Columns - 2 : I >= Columns ? 1 : I) : FMath::Clamp(I, 0, Columns - 1);
            return Knots[FMath::Clamp(J, 0, Rows - 1) * Columns + I].P;
        };
        // A rolled edge turns away from Way. Choose the winding once for
        // the whole piece, weighting each quad by its projected area.
        double Facing = 0.;
        for (int J = 1; J < Rows; ++J)
            for (int I = 1; I < Columns; ++I)
            {
                const Vec Area = Cross(Near(I, J) - Near(I - 1, J - 1), Near(I - 1, J) - Near(I, J - 1));
                Facing += Dot(Area, Knots[J * Columns + I].Way);
            }
        for (int J = 0; J < Rows; ++J)
        {
            // A rolled rim can use a different alloy from the plate.
            // Start the plate on the last row of the rim with its own
            // finish, keeping the dye, normals and finger weights continuous.
            if (J && Knots[J * Columns].Dye.Kind != Knots[(J - 1) * Columns].Dye.Kind)
            {
                const int Start = Rest.Points.Num() - Columns;
                for (int I = 0; I < Columns; ++I)
                {
                    const Knot &Edge = Knots[(J - 1) * Columns + I];
                    Finish Surface = Knots[J * Columns + I].Dye;
                    Surface.Color = Edge.Dye.Color;
                    Rest.Vertex(Rest.Points[Start + I], Rest.Normals[Start + I], Surface);
                    Bound.Add(Edge.W);
                }
            }
            for (int I = 0; I < Columns; ++I)
            {
                const Knot &K = Knots[J * Columns + I];
                Vec N = Cross(Near(I + 1, J) - Near(I - 1, J), Near(I, J + 1) - Near(I, J - 1));
                N = Hand::Length(N) < 1e-7 ? Unit(K.Way) : Unit(N) * (Facing < 0 ? -1. : 1.);
                Add(K.P, N, K.Dye, K.W);
                if (I && J)
                {
                    const int D = Rest.Points.Num() - 1, C = D - 1, B = D - Columns, A = B - 1;
                    if (Facing >= 0)
                        Rest.Indices.Append({A, C, B, B, C, D});
                    else
                        Rest.Indices.Append({A, B, C, B, D, C});
                }
            }
        }
    }

    // Walk out to the surface, but not into the next finger.
    Vec Lay(const Vec &From, const Vec &Way, double Lift, double Most = 1e9) const
    {
        const Vec P = F.Out(From, Way);
        return From + Way * (std::min(Hand::Length(P - From), Most) + Lift);
    }

    void Skin()
    {
        const Finish &Light = Tone(Body).Light, &Deep = Tone(Body).Deep;
        Hand::Skin Cast;
        Cast.Cast(F, [](int Count, const auto &Job) { ParallelFor(Count, [&](int32 I) { Job(I); }); });
        TArray<Finish> Dyes;
        Dyes.Init(Light, int(Cast.Points.size()));
        ParallelFor(Dyes.Num(), [&](int32 I) {
            const Hand::Vertex &X = Cast.Points[I];
            const Vec &P = X.P;
            const double Fold = F.Crease(P);
            // Knuckles, and the pads and tips of the fingers.
            double Knuckle = 0., Tip = 0.;
            for (int D = 0; D < Hand::Digits; ++D)
            {
                for (int K = D ? 0 : 1; K < 3; ++K)
                    Knuckle = std::max(Knuckle, Bell(Hand::Length(P - S.Joint[D][K] - S.Up[D] * S.Radius[D][K]), 0., S.Radius[D][K] * (K ? .75 : .95)));
                Tip = std::max(Tip, Bell(Hand::Length(P - S.Joint[D][3]), 0., S.Radius[D][3] * 1.5));
            }
            Knuckle *= Hand::Mix(.40, 1., S.Of.Relief);
            const double Side = Smooth(-.2, .5, X.N.X); // The back of the hand has seen more sun.
            Finish Dye = Light;
            switch (Kind)
            {
            case EKind::Bare:
            case EKind::Wrap:
                Dye = Blend(Light, Deep, Smooth(-.04, .12, P.Y / L) * (.10 + .20 * Side + .30 * Knuckle * Side + .26 * Tip + .16 * (1. - Side) * Bell(P.Y / L, .22, .16) + .55 * Fold));
                Dye.Kind = Grain::Skin;
                // The forearm is painted from above, with the thumb up. The hand
                // begins in that paint and leaves it over the wrist.
                if (Kind == EKind::Bare)
                {
                    const double Turn = atan2(P.Z, P.X);
                    Dye = Dye.Shade(FMath::Lerp(1., .96 + .12 * sin(Turn) + .04 * cos(Turn), Smooth(.16, -.01, P.Y / L)));
                }
                break;
            case EKind::Glove:
                Dye = Blend(Tan.Shade(1.05), Bark, .10 + .42 * (1. - Side) + .7 * Fold);
                Dye = Blend(Dye, Thong, .30 * Knuckle * Side + .12 * Tip);
                break;
            case EKind::Gauntlet: Dye = Blend(Bark.Shade(1.15), Seam, .25 + .6 * Fold - .2 * Tip); break;
            case EKind::Mitt:
                Dye = Blend(Fell, Bark, .15 + .55 * (1. - Side) + .12 * sin(P.Y / L * 40. + 3. * sin(P.Z / L * 14.)));
                break;
            }
            Dyes[I] = Dye;
        });
        for (int I = 0; I < Dyes.Num(); ++I)
        {
            // Where bare skin sinks into the forearm it takes the same light.
            Vec N = Cast.Points[I].N;
            if (Kind == EKind::Bare)
            {
                N.Y *= 1. - Smooth(.0, -.03, Cast.Points[I].P.Y / L);
                if (Body == Figure::Rowan)
                {
                    // Meet the rounded corners at the end of the forearm.
                    // A normal from the end cap would draw a line around it.
                    const Vec &P = Cast.Points[I].P;
                    const double Size = L * (1. + .05 * Smooth(0., -.3 * L, P.Y));
                    const Vec Center{Hand::Clamp(P.X, -.0125 * Size, .0125 * Size), P.Y,
                                     Hand::Clamp(P.Z, -.057 * Size, .057 * Size)};
                    N = Hand::Mix(N, Unit(P - Center), Smooth(.055, -.04, P.Y / L) * Smooth(.2, 1.5, Hand::Length(P - Center)));
                }
            }
            Add(Cast.Points[I].P, Unit(N), Dyes[I], Cast.Points[I].W);
        }
        double Facing = 0.;
        for (size_t I = 0; I + 2 < Cast.Index.size(); I += 3)
        {
            const Hand::Vertex &A = Cast.Points[Cast.Index[I]], &B = Cast.Points[Cast.Index[I + 1]], &C = Cast.Points[Cast.Index[I + 2]];
            Facing += Dot(Cross(C.P - A.P, B.P - A.P), A.N);
        }
        for (size_t I = 0; I + 2 < Cast.Index.size(); I += 3)
            Rest.Indices.Append({Cast.Index[I], Cast.Index[I + (Facing < 0 ? 2 : 1)], Cast.Index[I + (Facing < 0 ? 1 : 2)]});
    }

    void Nails()
    {
        const Finish &Bed = Tone(Body).Nail, &Pale = Tone(Body).Tip;
        for (int D = 0; D < Hand::Digits; ++D)
        {
            const double R = S.Radius[D][3], Bone = Hand::Length(S.Joint[D][3] - S.Joint[D][2]);
            const Weight W = Hand::Rigid(D, 2);
            const double Half = Rad(D ? 56. : 60.), Root = Bone - 1.05 * R, End = Bone + R * (.62 + .15 * S.Of.Nail);
            constexpr int Nx = 13, Ny = 13;
            // The free edge is seen from below as well.
            for (const bool Under : {false, true})
                Net(Nx, Ny, false, [&](int I, int J) -> Knot {
                    // The rim extends a little beyond the bed in both directions.
                    // Clamping it to the bed would collapse all four corner quads.
                    const double U = FMath::Clamp((I - 1) / double(Nx - 3) * 2. - 1., -1.035, 1.035);
                    const double T = FMath::Clamp((J - 1) / double(Ny - 3), -.02, 1.02);
                    const bool Rim = I == 0 || J == 0 || I == Nx - 1 || J == Ny - 1;
                    const Vec Way = S.Up[D] * cos(U * Half) + S.Axis[D] * sin(U * Half);
                    // Round at the root and at the free edge.
                    const double From = Root + .55 * R * pow(FMath::Abs(U), 2.6), To = End - .34 * R * U * U;
                    const double Y = FMath::Lerp(From, To, T);
                    const Vec Mid = S.Joint[D][2] + S.Along[D] * (Root + .8 * R);
                    const double Flat = Hand::Length(F.Out(Mid, Way) - Mid);
                    // Aspen's short nails turn down slightly with the fingertip.
                    const double Curve = Body == Figure::Aspen ? .12 * Smooth(.53, 1., T) : 0.;
                    const double Lift = R * (.075 - .13 * pow(1. - T, 5.) - .10 * T * T - Curve - (Rim ? .16 : 0.) - .03 * pow(U, 6.));
                    const Vec P = S.Joint[D][2] + S.Along[D] * Y + Way * (Flat + Lift);
                    if (Under)
                        return {P - Way * (Rim ? 0. : .07 * R), -Way, Pale.Shade(.8), W};
                    const double Moon = 1. - Smooth(.16, .26, T + .10 * U * U);
                    return {P, Way, Rim ? Bed.Shade(.75) : Blend(Bed, Pale, FMath::Max(.55 * Moon, Smooth(.86, .93, T))), W};
                });
        }
    }

    // A plate over one bone or one joint. It starts and ends in a rolled edge.
    struct Lame
    {
        double Half = 95., Lift = 0., Dome = 0., Ridge = .8;
        bool Cap = false;
    };
    template <typename AxisAt> void Shell(AxisAt Core, const Weight &W, const Lame &K, const Finish &Metal, const Finish &Rim)
    {
        struct Row
        {
            double T, Lift, Light;
            bool Edge;
        };
        static constexpr Row Rows[] = {{0., -1.6, .3, true}, {0., .8, .7, true}, {.02, 1.35, 1.15, true}, {.07, 1.35, 1.1, true},
                                       {.10, .85, .5, false}, {.15, 1., .95, false}, {.28, 1., 1., false}, {.42, 1., 1.03, false},
                                       {.56, 1., 1.03, false}, {.70, 1., 1., false}, {.82, 1., 1., false}, {.93, 1.02, 1.06, false},
                                       {1., .7, .8, false}, {1., -1.6, .3, false}};
        constexpr int Ny = UE_ARRAY_COUNT(Rows), Nx = 21;
        Net(Nx, Ny, false, [&](int I, int J) -> Knot {
            const Row &R = Rows[J];
            const bool Hem = I == 0 || I == Nx - 1;
            // Leave space for the rolled side to meet the two end folds.
            const double U = FMath::Clamp((I - 1) / double(Nx - 3) * 2. - 1., -1.025, 1.025), A = U * Rad(K.Half);
            Vec From, Way;
            double Most = 1e9;
            const double T = Hem && J == 0 ? .012 : Hem && J == Ny - 1 ? .984 : R.T;
            Core(T, A, From, Way, Most);
            const double Crest = K.Ridge * Bell(A, 0., .20) + .55 * Bell(FMath::Abs(U), 1., .06);
            const double Lift = H * ((Hem ? -1.6 : R.Lift + (J > 3 && J < 12 ? Crest : .4 * Crest)) + K.Lift) +
                                K.Dome * sin(R.T * UE_DOUBLE_PI) * FMath::Square(cos(A * 80. / K.Half));
            const double Light = Hem ? .35 : R.Light * (.93 + .10 * cos(A) + .22 * Bell(A, 0., .10) * (R.Edge ? 0. : 1.));
            return {Lay(From, Way, Lift, Most), Way, (R.Edge ? Rim : Metal).Shade(Light), W};
        });
    }
    // Along the bone of a digit, from and to a distance past the joint.
    void Phalanx(int D, int K, double From, double To, const Weight &W, const Lame &Cut, const Finish &Metal, const Finish &Rim)
    {
        Shell([&, D, K, From, To](double T, double A, Vec &P, Vec &Way, double &Most) {
            const double R = S.Radius[D][K];
            Way = S.Up[D] * cos(A) + S.Axis[D] * sin(A);
            double Y = FMath::Lerp(From, To, T);
            if (Cut.Cap && T > .55)
            {
                // Over the end of the finger.
                const double B = Rad(78.) * (T - .55) / .45;
                Y = FMath::Lerp(From, To, .55) + (To - FMath::Lerp(From, To, .55)) * FMath::Min(1., (T - .55) / .2);
                Way = Way * cos(B) + S.Along[D] * sin(B);
            }
            P = S.Joint[D][K] + S.Along[D] * Y;
            Most = 1.42 * R + F.Pad;
        }, W, Cut, Metal, Rim);
    }

    void Armor(const Piece &Gloves, const Finish &Edge)
    {
        // The back of the hand. Each lame slides under the one behind it.
        const auto Across = [&](double From, double To, double Low, double High) {
            return [=, this](double T, double A, Vec &P, Vec &Way, double &Most) {
                const double Y = FMath::Lerp(From, To, T), Turn = FMath::Lerp(Low, High, .5 + .5 * A / Rad(90.));
                P = {-.010 * L, Y * L, (.020 + .02 * Y) * L};
                Way = {cos(Rad(Turn)), 0., sin(Rad(Turn))};
                Most = 1e9;
            };
        };
        Shell(Across(.33, .475, -84., 84.), Weight(), {90., 1.1, 0., 0.}, Plate, Bright);
        Shell(Across(.185, .355, -86., 74.), Weight(), {90., 2., 0., 0.}, Plate.Shade(.94), Bright);
        Shell(Across(.03, .21, -88., 66.), Weight(), {90., 2.9, 0., 0.}, Blued, Edge);
        for (int D = 0; D < Hand::Digits; ++D)
        {
            const auto &R = S.Radius[D];
            const double One = Hand::Length(S.Joint[D][1] - S.Joint[D][0]), Two = Hand::Length(S.Joint[D][2] - S.Joint[D][1]),
                         Three = Hand::Length(S.Joint[D][3] - S.Joint[D][2]);
            if (D)
            {
                // A boss on every knuckle rides halfway between hand and finger.
                Phalanx(D, 0, -1.15 * R[0], 1.35 * R[0], Hand::Rigid(D, -.5), {66., 1.7, .20 * R[0], .5}, Blued, Edge);
                Phalanx(D, 0, .95 * R[0], One - .45 * R[1], Hand::Rigid(D, 0), {88.}, Plate, Bright);
            }
            else
                Phalanx(D, 0, .42 * One, One - .45 * R[1], Hand::Rigid(D, 0), {84., .6}, Plate, Edge);
            Phalanx(D, 1, -1.0 * R[1], 1.0 * R[1], Hand::Rigid(D, .5), {92., 1.5, .13 * R[1], .5}, Blued, Edge);
            Phalanx(D, 1, .62 * R[1], Two - .42 * R[2], Hand::Rigid(D, 1), {92.}, Plate, Bright);
            Phalanx(D, 2, -.95 * R[2], .95 * R[2], Hand::Rigid(D, 1.5), {92., 1.4, .11 * R[2], .5}, Blued, Edge);
            Phalanx(D, 2, .60 * R[2], Three, Hand::Rigid(D, 2), {92., 0., 0., .8, true}, Plate, Bright);
        }
        Strap(-.012, .040, Bark, .8);
        if (Gloves.Rarity == TEXT("Epic") || Gloves.Rarity == TEXT("Legendary") || Gloves.Rarity == TEXT("God"))
            Gem(Gloves, Edge);
    }

    // Fit a small piece made in Traveler.cpp, which faces -X, onto the hand.
    void Mount(const Mesh &Small, V Middle, double Scale, const Vec &Place, const Vec &Face, const Vec &Along, const Weight &W)
    {
        const Vec Side = Cross(Along, Face);
        const int Base = Rest.Points.Num();
        const auto Turn = [&](const V &P) { return Face * -P.X + Along * P.Y + Side * P.Z; };
        for (int I = 0; I < Small.Points.Num(); ++I)
        {
            Rest.Points.Add(Out(Place + Turn((Small.Points[I] - Middle) * Scale)));
            Rest.Normals.Add(Out(Turn(Small.Normals[I])));
            Bound.Add(W);
        }
        Rest.Surface.Append(Small.Surface);
        Rest.Emission.Append(Small.Emission);
        Rest.LocalXY.Append(Small.LocalXY);
        Rest.LocalZ.Append(Small.LocalZ);
        Rest.Colors.Append(Small.Colors);
        Rest.Tangents.Append(Small.Tangents);
        // -X to the face, Y along and Z to the side keep the hand of the frame.
        const bool Flip = Dot(Cross(Turn(V(1, 0, 0)), Turn(V(0, 1, 0))), Turn(V(0, 0, 1))) < 0;
        for (int I = 0; I < Small.Indices.Num(); I += 3)
            Rest.Indices.Append({Base + Small.Indices[I], Base + Small.Indices[I + (Flip ? 2 : 1)], Base + Small.Indices[I + (Flip ? 1 : 2)]});
    }

    void Gem(const Piece &Gloves, const Finish &Edge)
    {
        Mesh Small;
        Small.Sunlit = false;
        Bench::Jewel(Small, V::ZeroVector, 3.2, 4.2, Bench::Stone(Gloves), Edge);
        const Vec Up{1, 0, 0};
        Mount(Small, V::ZeroVector, .0155 * L, F.Out({0, .265 * L, .025 * L}, Up, H * 3.3), Up, {0, 0, 1}, Weight());
    }

    void Ring(const Piece &Item)
    {
        Mesh Small;
        Small.Sunlit = false;
        Bench::Signet(Small, Item);
        // Its band runs along Y in Traveler.cpp, around a finger 3.3 thick.
        // A mitt leaves only the thumb free for it.
        const int D = Kind == EKind::Mitt ? int(Hand::Thumb) : int(Hand::Ring), K = D == Hand::Thumb ? 1 : 0;
        const Vec Mid = Hand::Mix(S.Joint[D][K], S.Joint[D][K + 1], D == Hand::Thumb ? .5 : .60);
        const double Reach = Hand::Length(F.Out(Mid, S.Axis[D]) - Mid) + (Kind == EKind::Gauntlet ? 1.6 * H : .1 * H);
        const double Top = Hand::Length(F.Out(Mid, S.Up[D]) - Mid);
        Mount(Small, V(-7, 1, -2.35), Reach / 3.12, Mid + S.Up[D] * (Top - Reach + (Kind == EKind::Gauntlet ? 2. * H : 0.)), S.Up[D], S.Along[D], Hand::Rigid(D, K));
    }

    // Cloth or leather once around the wrist or the palm.
    template <typename Middle> void Band(Middle Centre, const Vec &Along, const Vec &Up, const Vec &Side, double Width, double Thick, double Most,
                                         const Finish &Dye, const Finish &Hem, double Weave)
    {
        static constexpr double Rows[][3] = {{-.5, -.8, .4}, {-.5, .55, .75}, {-.44, 1., 1.}, {-.34, .92, .8}, {-.2, 1., 1.}, {0., 1.12, 1.05},
                                             {.2, 1., 1.}, {.34, .92, .8}, {.44, 1., 1.}, {.5, .55, .75}, {.5, -.8, .4}};
        const int32 First = Rest.FirstVertex();
        constexpr int Around = 49, Ny = UE_ARRAY_COUNT(Rows);
        Net(Around, Ny, true, [&](int I, int J) -> Knot {
            const double A = (I % (Around - 1)) * 2. * UE_DOUBLE_PI / (Around - 1);
            const Vec Way = Up * cos(A) + Side * sin(A);
            const Vec From = Centre(A) + Along * (Rows[J][0] * Width);
            const double Crease = 1. + Weave * (.35 * sin(3. * A + J) + .25 * sin(7. * A - .8 * J));
            const Vec P = Lay(From, Way, Thick * Rows[J][1] * Crease, Most);
            const bool Lip = J < 3 || J > Ny - 4;
            return {P, Way, (Lip ? Hem : Dye).Shade(Rows[J][2] * (1. + Weave * .10 * sin(11. * A + 2. * J))), Hand::Bind(S, P, Kind == EKind::Mitt)};
        });
        if (Dye.Kind == Grain::WashedLinen && Hem.Kind == Dye.Kind)
            Rest.WrapGrain(First, Around, Ny);
    }
    void Strap(double From, double To, const Finish &Dye, double Thick)
    {
        Band([&](double) { return Vec{-.006 * L, .5 * (From + To) * L, 0}; }, {0, 1, 0}, {1, 0, 0}, {0, 0, 1}, (To - From) * L, H * Thick, 1e9, Dye, Dye.Shade(.7), 0.);
    }

    // A sewn line on the surface, through these points inside the hand.
    template <typename Line> void Sew(int Count, Line Path, double Radius, const Finish &Dye)
    {
        TArray<Vec> P, N;
        for (int I = 0; I < Count; ++I)
        {
            Vec From, Way;
            Path(I / double(Count - 1), From, Way);
            P.Add(Lay(From, Way, .25 * Radius));
            N.Add(Way);
        }
        constexpr int Around = 7;
        Net(Around, Count, true, [&](int I, int J) -> Knot {
            const double A = (I % (Around - 1)) * 2. * UE_DOUBLE_PI / (Around - 1);
            const Vec Run = Unit(P[FMath::Min(J + 1, Count - 1)] - P[FMath::Max(J - 1, 0)]), Side = Unit(Cross(Run, N[J]));
            const Vec Way = N[J] * cos(A) + Side * sin(A);
            const double R = J == 0 || J == Count - 1 ? .2 * Radius : Radius;
            // Each stitch is a small bead.
            return {P[J] + Way * (R * (J % 2 ? 1. : .72)), Way, Dye.Shade(J % 2 ? 1.1 : .62), Hand::Bind(S, P[J], Kind == EKind::Mitt)};
        });
    }

    void Leather(const Piece &, const Finish &Edge)
    {
        // Three lines on the back run to the knuckles.
        for (int D : {1, 2, 3})
            Sew(33, [&, D](double T, Vec &From, Vec &Way) {
                const Vec A = Hand::Mix(S.Joint[D][0], S.Joint[D + 1][0], .5);
                From = {0, FMath::Lerp(.16 * L, A.Y - .03 * L, T), FMath::Lerp(A.Z * .52, A.Z, T)};
                Way = {1, 0, 0};
            }, .0042 * L, Thong);
        // A seam along both sides of every finger.
        for (int D = 0; D < Hand::Digits; ++D)
            for (int Side : {-1, 1})
                Sew(41, [&, D, Side](double T, Vec &From, Vec &Way) {
                    const double Bone = Hand::Length(S.Joint[D][3] - S.Joint[D][0]), Y = FMath::Lerp(D ? .055 * L : .11 * L, Bone, T);
                    const double B = Rad(74.) * Smooth(.88, 1., T);
                    From = S.Joint[D][0] + S.Along[D] * Y;
                    Way = S.Axis[D] * (Side * cos(B)) + S.Along[D] * sin(B);
                }, .0034 * L, Seam.Woven(Grain::Braid).Shade(1.7));
        // The strap that closes the glove.
        Strap(.0, .062, Bark, 1.);
        Mesh Small;
        Small.Sunlit = false;
        Bench::Jewel(Small, V::ZeroVector, 2.6, 2.6, Edge.Shade(.8), Edge);
        const Vec Up{1, 0, 0};
        Mount(Small, V::ZeroVector, .0115 * L, F.Out({0, .031 * L, .02 * L}, Up, H * 1.1), Up, {0, 0, 1}, Weight());
    }

    void Wool(const Finish &Edge)
    {
        // The two halves are laced together around the edge.
        const auto Rim = [&](double T, Vec &From, Vec &Way) {
            const double A = FMath::Lerp(-12., 192., T);
            From = {.004 * L, (T < .5 ? FMath::Lerp(.20, .80, FMath::Min(1., T * 2.6)) : FMath::Lerp(.80, .40, FMath::Clamp((T - .62) * 2.6, 0., 1.))) * L, .010 * L};
            const double Turn = Rad(T < .385 ? -90. : T > .62 ? 90. : FMath::Lerp(-90., 90., (T - .385) / .235));
            Way = {0, cos(Turn), sin(Turn)};
        };
        Sew(95, Rim, .0075 * L, Thong);
        Strap(.01, .085, Bark, 1.4);
        // Rawhide crosses on the back.
        for (int I = 0; I < 3; ++I)
            for (int Side : {-1, 1})
                Sew(15, [&, I, Side](double T, Vec &From, Vec &Way) {
                    From = {0, (.19 + .085 * I + .085 * T) * L, (.012 + Side * (T - .5) * .10) * L};
                    Way = {1, 0, 0};
                }, .0062 * L, I == 1 ? Edge.Shade(.8) : Thong);
    }

    void Wraps()
    {
        const Vec Y{0, 1, 0}, X{1, 0, 0}, Z{0, 0, 1};
        // Over the wrist, around the palm behind the knuckles, and once
        // between thumb and finger. Later turns lie on the earlier ones.
        const double Turns[][4] = {{-.055, .018, .4, .86}, {.010, -.022, 1.9, 1.0}, {.075, .026, .2, .92},
                                   {.395, .020, 1.1, .97}, {.335, -.024, 2.7, .88}, {.440, -.012, 2.2, 1.04}};
        int Order = 0;
        for (const auto &K : Turns)
            Band([&](double A) { return Vec{-.012 * L, (K[0] + K[1] * sin(A + K[2])) * L, .010 * L}; }, Y, X, Z, .082 * L,
                 H * (1. + .35 * (Order++ % 3)), .215 * L, Linen.Shade(K[3]), Linen.Shade(K[3] * .72), 1.);
        // The diagonal runs from the wrist to the web.
        Band([&](double A) { return Vec{-.012 * L, (.235 - .17 * sin(A + .25)) * L, -.004 * L}; }, Y, X, Z, .076 * L, H * 1.9, .175 * L,
             Linen.Shade(.95), Linen.Shade(.68), 1.);
        for (int D = 1; D < Hand::Digits; ++D)
        {
            const double Bone = Hand::Length(S.Joint[D][1] - S.Joint[D][0]), R = S.Radius[D][0];
            for (int K : {0, 1})
                Band([&, D, K](double A) { return S.Joint[D][0] + S.Along[D] * (Bone * (.50 + .20 * K) + .10 * R * sin(A + K * 2.)); }, S.Along[D], S.Up[D], S.Axis[D],
                     .26 * Bone, H * (.75 + .3 * K), 1.3 * R, Linen.Shade(.9 + .1 * K - .03 * D), Linen.Shade(.66), 1.);
        }
        const double Bone = Hand::Length(S.Joint[0][1] - S.Joint[0][0]);
        for (int K : {0, 1, 2})
            Band([&, K](double A) { return S.Joint[0][0] + S.Along[0] * (Bone * (.60 + .20 * K) + .006 * L * sin(A + K)); }, S.Along[0], S.Up[0], S.Axis[0],
                 .058 * L, H * (.8 + .25 * K), .092 * L, Linen.Shade(.88 + .07 * K), Linen.Shade(.66), 1.);
    }
};

Handwear::Handwear(const Outfit &Gear, bool Right) : Right(Right)
{
    // Dressing happens on every page of the roster, and few pages change the
    // gloves. Keep the last few hands.
    struct Old
    {
        Piece Gloves, Ring;
        Figure Body;
        TSharedPtr<const Sculpt> Made;
    };
    static TArray<Old> Shelf;
    const Piece Ring = Right ? Gear.Ring : Piece();
    for (const Old &One : Shelf)
        if (One.Gloves == Gear.Gloves && One.Ring == Ring && One.Body == Gear.Body)
            Shape = One.Made;
    if (!Shape)
    {
        Shape = MakeShared<Sculpt>(Gear, Right);
        if (Shelf.Num() >= 8)
            Shelf.RemoveAt(0);
        Shelf.Add({Gear.Gloves, Ring, Gear.Body, Shape});
    }
    Pose(0., 0., {});
}

void Handwear::Pose(double Radius, double Held, const Cinema::Fingers &Film, double Uncurl)
{
    Held = FMath::Clamp(Held, 0., 1.);
    if (FMath::Abs(Radius - AskedRadius) < .02 && FMath::Abs(Held - AskedHeld) < .002 &&
        Uncurl == AskedUncurl && !FMemory::Memcmp(&Film, &Asked, sizeof Film))
        return;
    AskedRadius = Radius;
    AskedHeld = Held;
    AskedUncurl = Uncurl;
    Asked = Film;
    Stale = true;
    // Something that a film puts in an empty hand is as thin as a lever.
    const Sculpt::Hold Empty = Shape->Grip(0.), Bar = Shape->Grip(Held > 0. && Radius > 0. ? Radius : 2.4);
    const Hand::Pose Base = Held <= 0. ? Empty.Of : Held >= 1. ? Bar.Of : Hand::Mix(Empty.Of, Bar.Of, Held);
    const double Others = FMath::Max(0., Film.Open) + FMath::Max(0., Film.Spread) + FMath::Max(0., Film.Point) + FMath::Max(0., Film.Pinch) +
                          FMath::Max(0., Film.Cradle) + FMath::Max(0., Film.Fist) + FMath::Max(0., Film.Relax) + FMath::Max(0., Film.Reach);
    const double All = Others + FMath::Max(0., Film.Grip);
    Shut = Held * (1. - FMath::Min(1., All)) + FMath::Max(0., Film.Grip) / FMath::Max(1., All);
    Now = All <= 0. ? Base
                    : Hand::Blend(Base, {{Film.Open, Hand::Open()}, {Film.Spread, Hand::Spread()}, {Film.Point, Hand::Pointing()}, {Film.Pinch, Hand::Pinch()},
                                         {Film.Cradle, Hand::Cradle()}, {Film.Fist, Hand::Fist()}, {Film.Grip, Bar.Of},
                                         {Film.Relax, Empty.Of}, {Film.Reach, Hand::Reaching()}});
    if (Uncurl > 0.)
    {
        // The thumb must straighten on its own side of the shaft. Moving
        // directly to its relaxed direction takes its tip through the wood.
        Hand::Pose Loose = Hand::Open();
        const auto Aside = Hand::Turn::About({0, 1, 0}, Rad(18.)) * Hand::Turn::About({0, 0, 1}, Rad(12.));
        Loose.Reach = Aside * Bar.Of.Reach;
        Loose.Face = Aside * Bar.Of.Face;
        const auto ThumbFirst = Hand::Mix(Now, Loose, Smooth(0., .55, Uncurl));
        Now = Hand::Mix(Now, Loose, Uncurl);
        Now.Reach = ThumbFirst.Reach;
        Now.Face = ThumbFirst.Face;
    }
    if (Uncurl > 0.)
        Now = Hand::Fit(Shape->F, Now);
    // Fit keeps the thumb clear as the fingers pass. Ease out that
    // correction as the fingers settle onto the shaft, so the last
    // fraction of closure cannot drop it all at once.
    else if (Shut < 1.)
    {
        const Hand::Pose Clear = Hand::Fit(Shape->F, Now);
        Now = Shut <= .8 ? Clear : Hand::Mix(Clear, Now, Smooth(.8, 1., Shut));
    }
    At = Hand::Mix(Empty.Bar.At, Bar.Bar.At, Shut);
    Slant = atan2(Bar.Bar.Axis.Y, Bar.Bar.Axis.Z) * Shut;
}

double Handwear::Girth(const Mesh &Weapon, const V &Shaft, double Along)
{
    // Cut it across under each finger. One thick ring or a gap decides nothing.
    const V Axis = Shaft.GetSafeNormal();
    TArray<double> Cuts;
    for (int J = -2; J <= 2; ++J)
    {
        double Far = 0.;
        for (int I = 0; I + 2 < Weapon.Indices.Num(); I += 3)
            for (int E = 0; E < 3; ++E)
            {
                const V &A = Weapon.Points[Weapon.Indices[I + E]], &B = Weapon.Points[Weapon.Indices[I + (E + 1) % 3]];
                const double Da = (A | Axis) - Along - 2.2 * J, Db = (B | Axis) - Along - 2.2 * J;
                if ((Da < 0.) == (Db < 0.))
                    continue;
                const V P = FMath::Lerp(A, B, Da / (Da - Db));
                const double Out = (P - Axis * (P | Axis)).Size();
                if (Out < 7.)
                    Far = FMath::Max(Far, Out);
            }
        if (Far > 0.)
            Cuts.Add(Far);
    }
    Cuts.Sort();
    return Cuts.Num() ? Cuts[Cuts.Num() / 2] : 0.;
}

V Handwear::Wrist() const
{
    const Vec P = Hand::Turn::About({1, 0, 0}, Slant) * -At;
    return V(Right ? -P.X : P.X, P.Y, P.Z);
}

void Handwear::Bend(const V &Forearm)
{
    const Vec Way = Hand::Turn::About({1, 0, 0}, -Slant) * Unit(Vec{Right ? -Forearm.X : Forearm.X, Forearm.Y, Forearm.Z});
    if (Dot(Way, Arm) < cos(Rad(Shape->Body == Figure::Rowan ? .1 : .8)))
    {
        Arm = Way;
        Bent = true;
    }
}

void Handwear::Move(TConstArrayView<int32> Source)
{
    const Mesh &Rest = Shape->Rest;
    const int Count = Source.IsEmpty() ? Rest.Points.Num() : Source.Num();
    Points.SetNumUninitialized(Count, EAllowShrinking::No);
    Normals.SetNumUninitialized(Count, EAllowShrinking::No);
    Tangents.SetNum(Count, EAllowShrinking::No);
    Hand::Bones Set(Shape->S, Now);
    Set.Arm = Hand::Turn::Between({0, 1, 0}, Arm);
    const Hand::Turn Level = Hand::Turn::About({1, 0, 0}, Slant);
    // Anatomy::Flesh turns the level hand back along the forearm. Undo
    // the grip's slant here because the whole hand is levelled below.
    if (Shape->Body == Figure::Rowan)
        Set.Arm = Level.Back() * Hand::Turn::Between({0, 1, 0}, Level * Arm);
    const double Side = Right ? -1. : 1.;
    ParallelFor(TEXT("Hand"), Count, 512, [&](int32 I) {
        const int32 K = Source.IsEmpty() ? I : Source[I];
        Vec N;
        const Vec P = Level * (Hand::Move(Shape->S, Set, Shape->Bound[K], In(Rest.Points[K]), In(Rest.Normals[K]), N) - At);
        N = Level * N;
        Points[I] = V(Side * P.X, P.Y, P.Z);
        Normals[I] = V(Side * N.X, N.Y, N.Z);
        V Tangent, Axis;
        Normals[I].FindBestAxisVectors(Tangent, Axis);
        Tangents[I] = FProcMeshTangent(Tangent, false);
    });
}

Mesh Handwear::Still()
{
    Move();
    Mesh Copy = Shape->Rest;
    Copy.Points = Points;
    Copy.Normals = Normals;
    Copy.Tangents = Tangents;
    if (Right)
        for (int I = 0; I + 2 < Copy.Indices.Num(); I += 3)
            Swap(Copy.Indices[I + 1], Copy.Indices[I + 2]);
    return Copy;
}

void Handwear::Show(UProceduralMeshComponent *Part, UMaterialInterface *Material)
{
    // The forearm only acts on points with a positive Stub weight.
    // A turn of the wrist must not reskin and upload every finger.
    Mesh Palm = Still();
    Mesh Wrist = Palm.TakeTriangles([&](int32 I) { return Shape->Bound[I].Stub > 0.f; }, Sections);
    Palm.ApplySection(Part, Material, 0);
    Wrist.ApplySection(Part, Material, 1);
    Stale = Bent = false;
}

void Handwear::Update(UProceduralMeshComponent *Part)
{
    if (!Stale && !Bent)
        return;
    TRACE_CPUPROFILER_EVENT_SCOPE(QuestHero_GloveSections);
    for (int32 S = Stale ? 0 : 1; S < 2; ++S)
    {
        if (Sections[S].IsEmpty())
            continue;
        Move(Sections[S]);
        Part->UpdateMeshSection(S, Points, Normals, {}, {}, {}, {}, {}, Tangents);
    }
    Stale = Bent = false;
}
} // namespace Meadow
