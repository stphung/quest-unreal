#include "Depths.h"
#include "Async/ParallelFor.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "QuestTerrainArt.h"

namespace Cinema
{
namespace
{
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);

uint32 Mix(uint32 H)
{
    H ^= H >> 16;
    H *= 0x7feb352dU;
    H ^= H >> 15;
    H *= 0x846ca68bU;
    return H ^ (H >> 16);
}
double Part(uint32 H, int Shift) { return ((H >> Shift) & 1023) / 1023.; }
} // namespace

double Fractal(const V &P, int Octaves)
{
    double Sum = 0., Size = 1.;
    V Q = P;
    for (int I = 0; I < Octaves; ++I)
    {
        Sum += Size * FMath::PerlinNoise3D(Q);
        Q = V(Q.X * 1.62 - Q.Y * 1.23, Q.X * 1.23 + Q.Y * 1.62, Q.Z * 2.03) + V(5.3, 1.7, 9.1);
        Size *= .5;
    }
    return Sum;
}

Shard Split(const V &P)
{
    const int X = FMath::FloorToInt(P.X), Y = FMath::FloorToInt(P.Y), Z = FMath::FloorToInt(P.Z);
    double Best = 9., Next = 9.;
    uint32 Who = 0;
    V Middle = P;
    for (int K = -1; K <= 1; ++K)
        for (int J = -1; J <= 1; ++J)
            for (int I = -1; I <= 1; ++I)
            {
                const uint32 H = Mix(uint32(X + I) * 73856093U ^ uint32(Y + J) * 19349663U ^ uint32(Z + K) * 83492791U);
                const V C(X + I + .1 + .8 * Part(H, 0), Y + J + .1 + .8 * Part(H, 10), Z + K + .1 + .8 * Part(H, 20));
                // Blocks have flat sides, so distance is not quite round.
                const V D = (C - P).GetAbs();
                const double Far = .55 * D.GetMax() + .45 * D.Size();
                if (Far < Best)
                {
                    Next = Best;
                    Best = Far;
                    Who = H;
                    Middle = C;
                }
                else
                    Next = FMath::Min(Next, Far);
            }
    const uint32 H = Mix(Who + 77);
    const V Lean = V(Part(H, 0) - .5, Part(H, 10) - .5, Part(H, 20) - .35) * 1.7;
    return {Next - Best, 2. * Part(Mix(H), 5) - 1., (P - Middle) | Lean};
}

void Cliff(Mesh &M, int Columns, int Rows, TFunctionRef<V(double, double)> Sheet, const Rockface &Look, V Toward)
{
    struct Grain
    {
        V Place, Normal;
        Finish Dye{0};
    };
    TArray<Grain> Field;
    Field.SetNum(Columns * Rows);
    // Turn the sheet over if it looks away.
    const V Mid = Sheet(.5, .5), Slope = (Sheet(.51, .5) - Sheet(.49, .5)) ^ (Sheet(.5, .51) - Sheet(.5, .49));
    const double Side = (Slope | (Toward - Mid)) < 0. ? -1. : 1.;
    const V Shift(Look.Seed * 13.7, Look.Seed * 7.3, Look.Seed * 3.9);
    ParallelFor(Rows, [&](int J) {
        for (int I = 0; I < Columns; ++I)
        {
            const double U0 = I / (Columns - 1.), W = J / (Rows - 1.), U = Side < 0. ? 1. - U0 : U0;
            const V P = Sheet(U, W);
            const double Du = U > .5 ? -.002 : .002, Dw = W > .5 ? -.002 : .002;
            const V N = ((Sheet(U + Du, W) - P) ^ (Sheet(U, W + Dw) - P)).GetSafeNormal(1.e-20, Up) * Side * FMath::Sign(Du * Dw);
            const double Rough = Look.Rough ? Look.Rough(P) : 1.;
            // Noise runs along its own axes. Turned away from those of the wall,
            // it leaves no pattern of squares.
            const V Q(.36 * P.X - .80 * P.Y + .48 * P.Z, .48 * P.X + .60 * P.Y + .64 * P.Z, -.80 * P.X + .60 * P.Z);
            const V Bent = P + V(FMath::PerlinNoise3D(Q / 310. + Shift), FMath::PerlinNoise3D(Q / 290. - Shift), FMath::PerlinNoise3D(Q / 330. + Shift * 2.)) * FMath::Max(70., .55 * Look.Block);
            const double Broad = Fractal(Q / (Look.Block * 3.6) + Shift, 3);
            const Shard Big = Split(Bent / V(Look.Block, Look.Block, Look.Block * .72) + Shift);
            const Shard Small = Split(Bent / (Look.Block * .31) + Shift * 1.7);
            // The heat takes a broader way than the crack itself.
            const double Hot2 = exp(-FMath::Square(Big.Edge * 5.));
            const double Crack = exp(-Big.Edge * 15.), Fissure = exp(-Small.Edge * 11.);
            double Ledge = 0.;
            if (Look.Bed > 0.)
            {
                // Hard beds stand out over soft ones, with a shadow below.
                const double T = P.Z / Look.Bed + 1.1 * FMath::PerlinNoise3D(Q / 900. + Shift) + .9 * FMath::PerlinNoise1D(P.Z / (2.7 * Look.Bed) + Look.Seed) + 100.;
                const double F = FMath::Frac(T), Hard = Part(Mix(uint32(FMath::FloorToInt(T)) + Look.Seed), 3);
                Ledge = (FMath::SmoothStep(0., .16, F) * (1. - .75 * FMath::SmoothStep(.72, 1., F)) - .45) * (.5 + Hard);
            }
            const double Grit = Fractal(P / (Look.Block * .11) + Shift, 3);
            const double Out = Look.Depth * Rough *
                               (.95 * Broad + .46 * Big.Step + .30 * Big.Slant - .42 * Crack + .15 * Small.Step + .13 * Small.Slant - .12 * Fissure +
                                .46 * Ledge + .10 * Grit);
            const V At = P + N * Out;
            // Light finds the hollows less. Fresh faces are paler than old ones.
            const double Hollow = FMath::Clamp(.80 + .20 * Ledge + .17 * Big.Step + .12 * Small.Step - .42 * Crack - .24 * Fissure + .14 * Grit, .30, 1.2);
            const double Tone = FMath::Clamp(.42 + .26 * Big.Step + .18 * Small.Step + .35 * Broad + .20 * Grit, 0., 1.);
            Finish Dye = Meadow::Terra::Blend(Look.Dark, Look.Pale, Tone).Shade(Hollow);
            if (Look.Heat)
            {
                const auto Hot = Look.Heat(P, FMath::Max(Hot2, .6 * Fissure));
                Dye = Heated(Dye, Hot.X, Hot.Y);
            }
            Field[J * Columns + I] = {At, N, Dye};
        }
    });
    auto At = [&](int I, int J) -> const V & { return Field[FMath::Clamp(J, 0, Rows - 1) * Columns + FMath::Clamp(I, 0, Columns - 1)].Place; };
    M.Patch(Columns, Rows, [&](int I, int J) -> Mesh::PatchSample {
        const Grain &G = Field[J * Columns + I];
        const V N = ((At(I + 1, J) - At(I - 1, J)) ^ (At(I, J + 1) - At(I, J - 1))).GetSafeNormal(1.e-12, G.Normal);
        return {G.Place, (N | G.Normal) < -.4 ? -N : N, G.Dye};
    });
}

void Breaks(Mesh &M, int Fine, int Rows, TFunctionRef<V(double, double)> Skin, V Home, V Through, double Narrow, double Block, Finish Stone,
            TFunctionRef<double(double Deep)> Arrives)
{
    const V Way = Through.GetSafeNormal();
    for (int K = 0; K < 4; ++K)
    {
        TArray<V> Places, Outs;
        TArray<Finish> Dyes;
        for (int J = 0; J < Rows; ++J)
            for (int I = 0; I < Fine; ++I)
            {
                const double T = I / (Fine - 1.), Deep = J / (Rows - 1.);
                const V P = K == 0 ? Skin(T, 0.) : K == 1 ? Skin(1., T) : K == 2 ? Skin(1. - T, 1.) : Skin(0., 1. - T);
                const V Flat = V::VectorPlaneProject(P, Way), Out = Flat.GetSafeNormal();
                const V At = P - Flat * (Narrow * Deep) + Through * Deep;
                const Shard S = Split((At + Home) / Block);
                const double Grit = Fractal((At + Home) / (Block * .45), 3);
                // Whole at the face and at the back, so that both still meet it.
                const double Free = FMath::SmoothStep(0., .22, Deep) * (1. - FMath::SmoothStep(.86, 1., Deep));
                Places.Add(At + Out * (Free * Block * (.26 * S.Step + .30 * S.Slant - .34 * exp(-S.Edge * 9.) + .16 * Grit)));
                Outs.Add(Out);
                const double Hot2 = FMath::Clamp(.34 + .20 * S.Step + .46 * exp(-S.Edge * 7.) + .20 * Grit, .06, .92);
                Dyes.Add(Heated(Stone.Shade(.8 + .3 * S.Step + .3 * Grit), Hot2, Arrives(Deep)));
            }
        auto At = [&](int I, int J) -> const V & { return Places[FMath::Clamp(J, 0, Rows - 1) * Fine + FMath::Clamp(I, 0, Fine - 1)]; };
        M.Patch(Fine, Rows, [&](int I, int J) -> Mesh::PatchSample {
            const V N = ((At(I + 1, J) - At(I - 1, J)) ^ (At(I, J + 1) - At(I, J - 1))).GetSafeNormal(1.e-12, Outs[J * Fine + I]);
            return {At(I, J), (N | Outs[J * Fine + I]) < -.2 ? -N : N, Dyes[J * Fine + I]};
        });
    }
}

namespace
{
// Six sheets around a cube, bulged and worn by the same function so that they
// meet.
template <typename Shape> void Lump(Mesh &M, int Fine, Finish Stone, Shape At)
{
    for (int K = 0; K < 3; ++K)
        for (int S : {-1, 1})
        {
            auto Corner = [&](double U, double W) {
                V P = V::ZeroVector;
                P[K] = S;
                P[(K + 1) % 3] = S * (2. * U - 1.);
                P[(K + 2) % 3] = 2. * W - 1.;
                return P;
            };
            M.Patch(Fine, Fine, [&](int I, int J) -> Mesh::PatchSample {
                const double U = I / (Fine - 1.), W = J / (Fine - 1.), E = .35 / Fine;
                Finish Dye = Stone;
                const V P = At(Corner(U, W), &Dye);
                const V N = ((At(Corner(U + E, W), nullptr) - At(Corner(U - E, W), nullptr)) ^ (At(Corner(U, W + E), nullptr) - At(Corner(U, W - E), nullptr)));
                return {P, N.GetSafeNormal(1.e-12, Up), Dye};
            });
        }
}
} // namespace

void Ashlar(Mesh &M, V Middle, V X, V Y, V Z, Finish Stone, int Seed, int Fine)
{
    // Its faces look outward only if the three sides go around the right way.
    if (((X ^ Y) | Z) < 0.)
        X = -X;
    const double Least = FMath::Min3(X.Size(), Y.Size(), Z.Size());
    const uint32 H = Mix(uint32(Seed) * 911U + 17);
    const double Tone = .80 + .36 * Part(H, 0), Bow = Part(H, 10);
    const V Off(Part(H, 3) * 50., Part(H, 13) * 50., Seed * .37);
    Lump(M, Fine, Stone, [&](V C, Finish *Dye) {
        // Corners are worn round. The faces keep the marks of the chisel.
        V R = C;
        for (int I = 0; I < 3; ++I)
        {
            const double A = FMath::Abs(R[I]);
            R[I] = FMath::Sign(R[I]) * FMath::Min(A, 1.);
        }
        const double Ends = FMath::Max(0., R.GetAbs().X + R.GetAbs().Y + R.GetAbs().Z - FMath::Max3(FMath::Abs(R.X), FMath::Abs(R.Y), FMath::Abs(R.Z)) - 1.4);
        const V Q = Off + R * 1.3;
        const double Worn = FMath::PerlinNoise3D(Q) * .6 + FMath::PerlinNoise3D(Q * 3.1) * .35;
        const V P = Middle + X * R.X + Y * R.Y + Z * R.Z;
        const V Out = (X * R.X + Y * R.Y + Z * R.Z).GetSafeNormal();
        if (Dye)
            *Dye = Stone.Shade(Tone * (1. + .22 * Worn) * (1. - .30 * Ends));
        return P + Out * (Least * (.10 * Worn - .16 * Ends + .03 * Bow));
    });
}

void Rubble(Mesh &M, V Middle, V Size, Finish Stone, int Seed, double Heat, int Fine)
{
    const V Off(Seed * 3.17, Seed * 1.31, Seed * 7.7);
    Lump(M, Fine, Stone, [&](V C, Finish *Dye) {
        const V Round = C.GetSafeNormal();
        const V R = FMath::Lerp(C, Round * 1.25, .48);
        const Shard S = Split(R * .85 + Off);
        const double Rough = .20 * S.Step + .26 * S.Slant - .10 * exp(-S.Edge * 10.) + .10 * Fractal(R * 2.3 + Off, 3);
        if (Dye)
            *Dye = Heated(Stone.Shade(FMath::Clamp(.86 + .8 * Rough, .4, 1.3)), Heat * (.5 + .5 * exp(-S.Edge * 6.)), 0.);
        return Middle + Size * (R * (1. + Rough));
    });
}

void Chain(Mesh &M, V From, V To, double Slack, double Link, Finish Iron)
{
    const V Span = To - From;
    const int Count = FMath::Max(2, int(Span.Size() / (Link * 1.45)));
    auto At = [&](double T) { return From + Span * T - Up * (Slack * 4. * T * (1. - T)); };
    const V Over = (Span ^ (FMath::Abs(Span.GetSafeNormal().Z) > .9 ? V(1., 0., 0.) : Up)).GetSafeNormal();
    for (int K = 0; K < Count; ++K)
    {
        const V A = At(K / double(Count)), B = At((K + 1.) / Count), Along = (B - A).GetSafeNormal();
        const V Flat = K % 2 ? Over : (Over ^ Along).GetSafeNormal(), Thick = (Flat ^ Along).GetSafeNormal(), Mid = (A + B) * .5;
        constexpr int Round = 24, Sides = 9;
        auto Path = [&](double T) {
            const double C = cos(T), S = sin(T);
            return Mid + Along * (Link * (.42 * C + .50 * FMath::Sign(C) * FMath::Min(1., FMath::Abs(C) * 2.5))) + Flat * (Link * .52 * S);
        };
        M.Patch(Round + 1, Sides + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double T = I * Tau / Round, R = J * Tau / Sides;
            const V Way = (Path(T + .05) - Path(T - .05)).GetSafeNormal(), Out = (Thick ^ Way).GetSafeNormal();
            const V N = Out * cos(R) + Thick * sin(R);
            return {Path(T) + N * (Link * .155), N, Iron.Shade(.82 + .3 * sin(T * 2. + K))};
        });
    }
}

void Lantern(Mesh &Metal, Mesh &Glass)
{
    const Finish Iron(0x3b342e, .48, .8, 0.), Brass(0xa4803f, .38, .85, 0.);
    auto Lathe = [&](std::initializer_list<FVector2D> Row, Finish Dye, int Sides) {
        const TArray<FVector2D> Line(Row);
        for (int K = 0; K + 1 < Line.Num(); ++K)
            Metal.Patch(Sides + 1, 2, [&](int I, int J) -> Mesh::PatchSample {
                const double A = I * Tau / Sides;
                const auto &P = Line[K + J];
                const FVector2D D = Line[K + 1] - Line[K];
                const V Out(cos(A), sin(A), 0.);
                return {Out * P.X + Up * P.Y, (Out * -D.Y + Up * D.X).GetSafeNormal(), Dye};
            });
    };
    // The ring, the hood with its chimney, and the foot with the oil.
    constexpr int Round = 28, Sides = 8;
    Metal.Patch(Round + 1, Sides + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double T = I * Tau / Round, R = J * Tau / Sides;
        const V Out(cos(T), 0., sin(T)), N = Out * cos(R) + V(0., 1., 0.) * sin(R);
        return {V(0., 0., -6.5) + Out * 6.5 + N * .62, N, Iron};
    });
    Lathe({{0., -12.}, {2.4, -12.6}, {3.2, -14.4}, {3.0, -16.8}, {4.4, -17.6}, {9.2, -21.6}, {9.9, -22.8}, {9.2, -23.4}, {0., -23.4}}, Brass, 28);
    Lathe({{0., -44.}, {8.8, -44.}, {9.6, -45.}, {9.4, -46.2}, {8.6, -47.}, {9.2, -51.}, {8., -53.4}, {0., -53.8}}, Brass, 28);
    Lathe({{0., -43.6}, {2.4, -43.4}, {2.2, -40.6}, {.9, -40.}, {0., -40.}}, Iron, 14);
    for (int K = 0; K < 4; ++K)
    {
        const double A = (K + .5) * Tau / 4.;
        const V Out(cos(A) * 8.6, sin(A) * 8.6, 0.);
        Metal.Stem(Out + Up * -23.2, Out + Up * -44.4, .55, .55, Iron, 8);
        const V Next(cos(A + Tau / 4.) * 8.8, sin(A + Tau / 4.) * 8.8, 0.);
        for (double Z : {-28.5, -39.})
            Metal.Stem(Out * 1.02 + Up * Z, Next * 1.0 + Up * Z, .3, .3, Iron, 6);
    }
    // The glass glows a little all over, like any lamp that has been used.
    Glass.Oval(V(0., 0., -34.), V(6.9, 6.9, 10.4), Finish(0xffa040, 1., 0., .9), 18, true);
}

// People.
int Player::Index(const TCHAR *Name) const
{
    return Bones.IndexOfByPredicate([Name](const Bone &B) { return B.Name == Name; });
}

void Player::Cast(UPoseableMeshComponent *Body)
{
    Rig = Body;
    Bones.Reset();
    const auto *Asset = Body ? ::Cast<USkeletalMesh>(Body->GetSkinnedAsset()) : nullptr;
    if (!Asset)
        return;
    const auto &Frame = Asset->GetRefSkeleton();
    for (int I = 0; I < Frame.GetNum(); ++I)
    {
        const int Parent = Frame.GetParentIndex(I);
        const FTransform Local = Frame.GetRefBonePose()[I];
        Bones.Add({Frame.GetBoneName(I), Parent, Parent < 0 ? Local : Local * Bones[Parent].Rest, FTransform::Identity});
    }
    // Importers do not agree on which way is ahead. The toes tell. From here on
    // it is +Y.
    const int Foot = Index(TEXT("FootR")), Toe = Index(TEXT("ToeR"));
    if (Foot < 0 || Toe < 0)
        return;
    const FTransform Ahead(FRotator(0., 90. - FMath::RoundToDouble((Head(Toe) - Head(Foot)).Rotation().Yaw / 90.) * 90., 0.));
    for (Bone &B : Bones)
        B.Rest = B.Rest * Ahead;
}

// Turn a bone about its own joint, and carry it along with its parent.
void Player::Turn(int I, const FQuat &By, V Shift)
{
    if (I < 0)
        return;
    const V Joint = Head(I);
    const FTransform Own(By, Joint - By.RotateVector(Joint) + Shift);
    const int Parent = Bones[I].Parent;
    Bones[I].Now = Parent < 0 ? Own : Own * Bones[Parent].Now;
}

// Two bones that reach for a place, with the joint between them toward Pole.
void Player::Limb(const FString &Upper, const FString &Lower, V End, V Pole)
{
    const int A = Index(*Upper), B = Index(*Lower);
    const int C = Bones.IndexOfByPredicate([B](const Bone &Child) { return Child.Parent == B; });
    if (A < 0 || B < 0 || C < 0)
        return;
    const FTransform &Trunk = Bones[Bones[A].Parent].Now;
    const V Root = Trunk.TransformPosition(Head(A)), U = Trunk.TransformVector(Head(B) - Head(A)), W = Trunk.TransformVector(Head(C) - Head(B));
    const double La = U.Size(), Lb = W.Size();
    const V Way = (End - Root).GetSafeNormal();
    const double D = FMath::Clamp((End - Root).Size(), FMath::Abs(La - Lb) + .5, (La + Lb) * .9985);
    const double Along = (La * La + D * D - Lb * Lb) / (2. * D);
    const V Aside = V::VectorPlaneProject(Pole, Way).GetSafeNormal();
    const V Joint = Root + Way * Along + Aside * FMath::Sqrt(FMath::Max(0., La * La - Along * Along)), Tip = Root + Way * D;
    const FQuat Ta = FQuat::FindBetweenVectors(U, Joint - Root) * Trunk.GetRotation();
    Bones[A].Now = FTransform(Ta, Root - Ta.RotateVector(Head(A)));
    const FQuat Tb = FQuat::FindBetweenVectors(Ta.RotateVector(Head(C) - Head(B)), Tip - Joint) * Ta;
    Bones[B].Now = FTransform(Tb, Joint - Tb.RotateVector(Head(B)));
}

void Player::Pose(const Stance &Now)
{
    if (!Rig || Bones.IsEmpty())
        return;
    const V X(1., 0., 0.), Y(0., 1., 0.); // Aside to the left, and ahead.
    auto Tip = [&](double Degrees) { return FQuat(X, FMath::DegreesToRadians(-Degrees)); };
    auto Yaw = [&](double Degrees) { return FQuat(Up, FMath::DegreesToRadians(Degrees)); };
    auto Side = [&](double Degrees) { return FQuat(Y, FMath::DegreesToRadians(Degrees)); };
    Place = FTransform(FRotator(0., Now.Heading - 90., 0.), District + Now.Feet);
    for (int I = 0; I < Bones.Num(); ++I)
        Bones[I].Now = Bones[I].Parent < 0 ? FTransform::Identity : Bones[Bones[I].Parent].Now;
    auto Follow = [&](int From) {
        for (int I = From; I < Bones.Num(); ++I)
            Bones[I].Now = Bones[I].Parent < 0 ? FTransform::Identity : Bones[Bones[I].Parent].Now;
    };
    const double Cycle = Now.Steps * Tau, Swing = Now.Walk * cos(Cycle - .16), Breath = sin(Now.Clock * 1.55 + Now.Feet.Y * .03);
    const double Weight = (1. - Now.Walk) * sin(Now.Clock * .43 + Now.Feet.X * .02);
    const int Pelvis = Index(TEXT("Pelvis")), Spine = Index(TEXT("Spine")), Chest = Index(TEXT("Chest")), Neck = Index(TEXT("Neck")), Skull = Index(TEXT("Head"));
    // Parents come before their children in every figure.
    Turn(Pelvis, Yaw(5. * Swing + .25 * Now.Twist) * Side(1.2 * Weight), V(1.7 * Weight + 1.8 * Now.Walk * sin(Cycle) - Now.Sway.Y, Now.Sway.X, -2.6 + Now.Sway.Z - Now.Crouch - Now.Walk * (1.6 + 2.3 * cos(2. * Cycle - .47))));
    Follow(Pelvis + 1);
    Turn(Spine, Yaw(-5. * Swing + .35 * Now.Twist) * Tip(.45 * Now.Lean + 1.6 * Now.Walk) * Side(-1.2 * Weight));
    Turn(Chest, Yaw(-4. * Swing + .40 * Now.Twist) * Tip(.55 * Now.Lean + 1.4 * Now.Walk - .9 * Now.Breath * Breath));
    Turn(Neck, Yaw(.4 * Now.Look + 2. * Swing) * Tip(.35 * Now.Nod - .5 * Now.Lean + .5 * Now.Breath * Breath));
    Turn(Skull, Yaw(.6 * Now.Look + 2. * Swing) * Tip(.65 * Now.Nod - .3 * Now.Lean) * Side(Now.Tilt));
    // The lids and the jaw hang on the head.
    for (const TCHAR *Name : {TEXT("Blink"), TEXT("Focus"), TEXT("Jaw")})
        Turn(Index(Name), FQuat::Identity);
    const double Shut = FMath::Max(Now.Eyes, FMath::Pow(FMath::Max(0., sin(Now.Clock * 1.37 + 1.)), 90.));
    Turn(Index(TEXT("Blink")), FQuat::Identity, V(0., 0., -3.4 * Shut));
    Turn(Index(TEXT("Jaw")), Tip(-9. * Now.Jaw));

    double Knee[2] = {};
    for (int K : {0, 1})
    {
        const bool Right = K == 0;
        const double S = Right ? -1. : 1.;
        const FString End = Right ? TEXT("R") : TEXT("L");
        const int Thigh = Index(*(TEXT("Thigh") + End)), Calf = Index(*(TEXT("Calf") + End)), Foot = Index(*(TEXT("Foot") + End)), Toe = Index(*(TEXT("Toe") + End));
        // The same stride as the hero, so that a boot stays where it lands.
        const double T = FMath::Frac(Now.Steps + (Right ? .5 : 0.) + 100.), Lift = FMath::Max(0., 2. * T - 1.), Arc = sin(UE_DOUBLE_PI * Lift);
        const double Reach = T < .5 ? 1. - 4. * T : -1. + 2. * FMath::SmoothStep(0., 1., Lift);
        const double Roll = Now.Walk * Arc * (7. + 22. * cos(UE_DOUBLE_PI * Lift)) * -1.;
        const V Still = Head(Foot) + V(0., Right ? -5. : 7., 0.);
        const V Ankle = FMath::Lerp(Still, V(Head(Foot).X * .72, Head(Foot).Y + 31. * Reach, Head(Foot).Z + Arc * (15. + 3. * cos(UE_DOUBLE_PI * Lift))), Now.Walk);
        Limb(TEXT("Thigh") + End, TEXT("Calf") + End, Ankle, V(.20 * S * -1., 1., 0.));
        const FQuat Sole = Yaw((Right ? 7. : -7.) * (1. - .6 * Now.Walk)) * Tip(-Roll);
        const V Joint = Bones[Calf].Now.TransformPosition(Head(Foot));
        Bones[Foot].Now = FTransform(Sole, Joint - Sole.RotateVector(Head(Foot)));
        Turn(Toe, Tip(-14. * Now.Walk * FMath::Max(0., -Reach) * (T < .5)));
        const V Down = Bones[Thigh].Now.TransformVector(Head(Calf) - Head(Thigh));
        Knee[K] = FMath::RadiansToDegrees(FMath::Atan2(Down.Y, -Down.Z));
    }
    // The coat gives way to the knees and swings after them.
    for (int K : {0, 1})
    {
        const TCHAR *End = K ? TEXT("L") : TEXT("R");
        const double Air = Now.Wind * (5. + 4. * sin(Now.Clock * 3.1 + K) + 2. * sin(Now.Clock * 7.3 + 2. * K)), Lag = 2.6 * Now.Walk * sin(Cycle * 2. - 1.2 + K);
        Turn(Index(*FString::Printf(TEXT("SkirtF%s"), End)), Tip(-FMath::Max(1.5, .92 * Knee[K]) - Lag * .5 + .5 * Air));
        Turn(Index(*FString::Printf(TEXT("SkirtB%s"), End)), Tip(-FMath::Min(-1.5, .8 * Knee[K] - 2.) + Lag + Air));
    }
    for (int K : {0, 1})
    {
        const bool Right = K == 0;
        const double S = Right ? -1. : 1.;
        const FString End = Right ? TEXT("R") : TEXT("L");
        const int Collar = Index(*(TEXT("Clavicle") + End)), Arm = Index(*(TEXT("Arm") + End)), Fore = Index(*(TEXT("Forearm") + End)), Palm = Index(*(TEXT("Hand") + End));
        const Stance::Hand &Hand = Right ? Now.Right : Now.Left;
        const V Goal = Place.InverseTransformPosition(District + Hand.At);
        const double Lift = Hand.On * FMath::Clamp((Goal.Z - 150.) / 60., 0., 1.);
        // Deep breath lifts the shoulders too.
        Turn(Collar, Side(-S * (13. * Lift + 1.7 * (Now.Breath - .4) * Breath)));
        // Hanging arms swing against the legs.
        const double Way = Right ? 1. : -1.;
        Turn(Arm, Tip(-17. * Way * Swing - 2.) * Side(S * 3.));
        Turn(Fore, Tip(-13. - 9. * Now.Walk - 6. * Way * Swing));
        const V Loose = Bones[Fore].Now.TransformPosition(Head(Palm));
        const V Wrist = FMath::Lerp(Loose, Goal, Hand.On);
        const V Pole = FMath::Lerp(V(S * .35, -1., -.45), V(S * (.8 + .02 * Hand.Elbow), -.35, -1. + .02 * Hand.Elbow), Hand.On);
        Limb(TEXT("Arm") + End, TEXT("Forearm") + End, Wrist, Pole);
        const V Line = Bones[Fore].Now.TransformVector(Head(Palm) - Head(Fore)).GetSafeNormal();
        const FQuat Roll(Line, FMath::DegreesToRadians(Hand.Roll * Hand.On)), Half(Line, FMath::DegreesToRadians(.45 * Hand.Roll * Hand.On));
        const V Joint = Bones[Fore].Now.TransformPosition(Head(Palm)), Elbow = Bones[Fore].Now.TransformPosition(Head(Fore));
        const FQuat Skin = Half * Bones[Fore].Now.GetRotation();
        Bones[Fore].Now = FTransform(Skin, Elbow - Skin.RotateVector(Head(Fore)));
        FQuat Turned = Roll * Half.Inverse() * Skin;
        const V Over = Turned.RotateVector(X);
        Turned = FQuat(Over, FMath::DegreesToRadians(S * 0. + Hand.Bend * Hand.On)) * Turned;
        Bones[Palm].Now = FTransform(Turned, Joint - Turned.RotateVector(Head(Palm)));
    }
    Rig->SetWorldTransform(Place);
    Rig->BoneSpaceTransforms.SetNum(Bones.Num());
    TArray<FTransform> Posed;
    Posed.SetNum(Bones.Num());
    for (int I = 0; I < Bones.Num(); ++I)
    {
        Posed[I] = Bones[I].Rest * Bones[I].Now;
        const int Parent = Bones[I].Parent;
        Rig->BoneSpaceTransforms[I] = Parent < 0 ? Posed[I] : Posed[I].GetRelativeTransform(Posed[Parent]);
    }
    Rig->MarkRefreshTransformDirty();
}

namespace
{
// Where Tools/captain.py puts the bar in a closed hand.
const V Wrist(45., 12., 95.);
}
V Player::Grip(bool Right) const
{
    const int I = Index(Right ? TEXT("HandR") : TEXT("HandL"));
    if (I < 0)
        return V::ZeroVector;
    const double S = Right ? -1. : 1.;
    const V Along = V(S * 5., 13., -39.).GetSafeNormal(), In = V::VectorPlaneProject(V(-S, 0., 0.), Along).GetSafeNormal();
    return Place.TransformPosition(Bones[I].Now.TransformPosition(V(S * Wrist.X, Wrist.Y, Wrist.Z) + (Along * 12.9 + In * 1.6) * 1.26)) - District;
}
V Player::Bar(bool Right) const
{
    const int I = Index(Right ? TEXT("HandR") : TEXT("HandL"));
    return I < 0 ? V(1., 0., 0.) : Place.TransformVector(Bones[I].Now.TransformVector(V(0., .95, .3))).GetSafeNormal();
}
V Player::Eyes() const
{
    const int I = Index(TEXT("Head"));
    return I < 0 ? V::ZeroVector : Place.TransformPosition(Bones[I].Now.TransformPosition(V(0., 27., 217.))) - District;
}
} // namespace Cinema
