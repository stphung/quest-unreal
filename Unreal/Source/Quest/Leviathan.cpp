#include "Meadow.h"
#include "QuestTerrainArt.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace Gale
{
using namespace Meadow;
const V Reef(0, -65100, 0), Up(0, 0, 1), East(0, 1, 0), Near(-1, 0, 0);
constexpr double TAU = 2 * UE_DOUBLE_PI;
const Finish Storm(Grain::Rock, 0x161d39, .93), Rock(Grain::Rock, 0x282443), Rim(Grain::Stone, 0x48455c),
    Brass(Grain::Bronze, 0xc37a3b), Gold(Grain::Gold, 0xffbb59), Oxide(Grain::Bronze, 0x164346),
    Beam(Grain::Wood, 0x75362d), Wood(Grain::Wood, 0x361b26), Copper(Grain::Bronze, 0x8d422c),
    Amber(Grain::Crystal, 0xff8d27, -1, -1, 3.4), Moon(0xb1e5fc, .86, 0, 1.16), White(0xe2ffff, .75, 0, 3.48),
    SprayBlue(Grain::Water, 0x44cdd6, .32, 0., .47), Surf(Grain::Water, 0x9aeadf, .46, 0., .56);

enum Layer
{
    Coast,
    Mist,
    Hull,
    Lantern,
    Waves,
    Spray,
    Clouds,
    Halo,
    Shadow,
    Thread,
    Count
};

double Ease(double T, double A, double B)
{
    return FMath::SmoothStep(A, B, T);
}
double Beat(double T, double A, double B, double C, double D)
{
    return Ease(T, A, B) * (1. - Ease(T, C, D));
}
double Loop(double X)
{
    return X - floor(X);
}
FLinearColor Mix(FLinearColor A, FLinearColor B, double T)
{
    return FMath::Lerp(A, B, float(T));
}

void Horizon(Mesh &M, Mesh &Fog, int Stage)
{
    FRandomStream R(179);
    // A low lantern tower on the lee shore. It remains a fixed point of
    // reference while the hull pitches and the light changes overnight.
    const bool Stars = Stage == 8, Dawn = Stage == 9 || Stage == 10;
    const Finish Zenith(Stars ? 0x101230 : Dawn ? 0x473464 : 0x15234a, .95, 0, .15);
    const Finish Glow(Stars ? 0x645888 : Dawn ? 0xff975a : 0x247392, .95, 0, .28);
    // Scud stretched by the crosswind. Shade the broad cloud banks into
    // the sky so the light breaks through in the gaps between the fronts.
    auto CloudsAt = [&](V P) {
        const double Y = P.Y, Z = P.Z;
        const double Wind = Z + .079 * Y + 11 * sin(Y * .014) + 8 * cos(Y * .0065);
        const double DeepCloud = .47 * sin(Y * .011 + Wind * .035) + .32 * cos(Wind * .084 + Y * .007) +
                                 .17 * sin(Y * .021 - Wind * .14) + .09 * sin(Y * .049 + Wind * .28);
        const double Body = Ease(DeepCloud, -.28, .48);
        const double Canopy = Ease(Z, -35, 331);
        const double Edge = Beat(DeepCloud, -.34, -.16, -.09, .05);
        const double Break = (1 - Ease(FMath::Abs(Y + 260.), 45, 400));
        const double Bank = (Stars ? .31 : Dawn ? .48 : .77) * (1 - .41 * Break) * Canopy;
        Finish HaloPaint = Zenith;
        HaloPaint.Color = Mix(Glow.Color, Zenith.Color, Ease(Z, -116, 329));
        HaloPaint.Color = Mix(HaloPaint.Color, Zenith.Color * .43, Body * Bank);
        HaloPaint.Color *= 1. + .33 * Edge * Bank + .089 * DeepCloud + .11 * Break;
        return HaloPaint;
    };
    for (int I = 0; I < 89; I++)
        for (int J = 0; J < 142; J++)
        {
            const double H = -216. + I * 8.5, Y = -1230. + J * 18.;
            M.Turf({1310, Y, H}, {1310, Y + 18, H}, {1310, Y + 18, H + 8.5}, {1310, Y, H + 8.5}, CloudsAt);
        }
    const V Orb(1185, Dawn ? -269. : -267., Stars ? 194. : Dawn ? 102. : 185.);
    if (Stars || Dawn)
    {
        M.Oval(Orb, {10, 59, 61}, Dawn ? Finish(0xff8d27, .86, 0, 3.4) : Moon, 54, true);
        Fog.Glow(Orb + Near * 30, East * 235, Up * 188, Finish(Dawn ? 0xff632f : 0x6b75ff, .9, 0, .51));
    }
    if (Stars)
        for (int I = 0; I < 91; I++)
        {
            const V P(1150, R.FRandRange(-880, 845), R.FRandRange(-50, 342));
            M.Oval(P, V(R.FRandRange(1.1, 2.6)), Moon, 5);
            if (I % 5 == 0)
                Fog.Glow(P + Near * 3, East * 11, Up * 14, Finish(0x9ad3ff, .9, 0, .9));
        }
    // Fractured basalt. Stagger the outcrops in depth and scale.
    for (int J = 0; J < 3; J++)
        for (int I = 0; I < 37; I++)
        {
            const double Y = -895. + 52 * I + R.FRandRange(-34, 38),
                         X = 1005. - J * 109. + R.FRandRange(-40, 50);
            const double H =
                (81 + 88 * sin(.0071 * Y + J) + R.FRandRange(24, 143)) * (Dawn ? .57 : .85) * (1. - .175 * J);
            if (J > 0 && Y < 55 && Y > -560)
                continue;
            // Outcrop leaves its tilted base open. Its highest rim can
            // rise by .35 * Rise. Bury it below even a 75 cm trough.
            const V Root(X, Y, -180);
            const double W = R.FRandRange(58, 149);
            const V Top(X + 29, Y + R.FRandRange(-94, 60), H);
            const double Width = W * R.FRandRange(.39, .72);
            const auto Stone = (J == 2 ? Storm : Rock).Shade((1.46 - .24 * J) * R.FRandRange(.78, 1.21));
            // The coastal shelf has a tilted, chipped lip. Keep its lower
            // edge under the waves and its peak at the original height.
            const double Rise = (Top.Z - Root.Z) / 1.71;
            Terra::Outcrop(M, FMath::Lerp(Root, Top, .79 / 1.71), {W, .5 * (W + Width), Rise}, Stone);
        }
    V Spire(685, -756, 154);
    M.Stem(Spire - Up * 203, Spire, 168, 71, Rock.As(Grain::Stone), 11);
    M.Stem(Spire, Spire + Up * 151, 41, 22, Rim, 13);
    for (int I = 0; I <= 3; I++)
    {
        V Q = Spire + Up * (I * 48.);
        M.Stem(Q, Q + Up * 8, 44. - 5 * I, 46. - 5 * I, Storm.As(Grain::Stone), 14);
        if (I < 3)
            M.Stem(Q + V(-40. + I * 6, 0, 19), Q + V(-38. + I * 6, 0, 34), 4, 5, Amber);
    }
    V Crown = Spire + Up * 154.;
    M.Stem(Crown, Crown + Up * 30, 22, 22, Amber, 32);
    M.Stem(Crown + Up * 30, Crown + Up * 80, 42, 2, Oxide, 12);
    for (int S = -1; S <= 1; ++S)
        M.Stem(Crown + East * S * 19 + Near * 18, Crown + East * S * 19 + Near * 18 + Up * 32, 2, 2, Storm.As(Grain::Iron));
    M.Stem(Crown + Up * 74, Crown + Up * 103, 3, 1, Brass);
    M.Tri(Crown + Up * 103, Crown + Up * 77, Crown + Up * 101 + East * 60, Copper, Near);
    Fog.Glow(Crown + Up * 14 + Near * 45, East * 86, Up * 90, Finish(0xff9221, .9, 0, .93));
    Fog.Glow({538, -360, 51}, East * 776, Up * 113,
             Finish(Dawn ? 0xdf7167 : 0x48a0dc, .9, 0, Dawn ? .24 : .19));
    Fog.Glow({772, -290., 90}, East * 470, Up * 173,
             Finish(Dawn ? 0xea9c87 : 0x59c3d3, .93, 0, Stars ? .11 : .23));
    Fog.Glow({549, -475., 44}, East * 272, Up * 87, Finish(Dawn ? 0xeba671 : 0x5ccbe2, .92, 0, .19));
    // A few arcing birds over the headland give the breach scale.
    for (int I = 0; I < 6; ++I)
    {
        const V P(943, -608 + I * 47, 206 + 31 * sin(.79 * I) + I * 5);
        for (int S : {-1, 1})
        {
            const double L = R.FRandRange(7, 18);
            const V Elbow = P + East * S * L * .64 + Up * L * .37;
            M.Tri(P - Up * 2, Elbow, P + Up * 3, Storm.As(Grain::Feather), Near);
            M.Tri(Elbow, Elbow - Up * 1.8, P + East * S * L + Up * L * .06, Storm.As(Grain::Feather), Near);
        }
    }
}

void Gunwale(Mesh &M, Mesh &Glow)
{
    // The warm deck fittings frame the near side of the storm.
    for (int I = 0; I < 10; ++I)
    {
        const double A = -1.2 + I * .22;
        const V P(157 * cos(A), 129 * sin(A), -28 - I * 2.);
        M.Block({P.X, P.Y, -14}, {90., 15., 75.}, I % 2 ? Wood : Beam, FRotator(0, 15, 0));
    }
    for (int J = 0; J < 7; ++J)
        M.Block({-125. + J * 43, -34, 53}, {20.5, 178, 6}, J % 2 ? Wood : Beam);
    for (int I : {-1, 1})
        for (int J = 0; J < 8; ++J)
        {
            const V P(-196 + J * 54, I * 133., 5);
            M.Block(P, {27.4, 11, 40}, Wood);
            M.Block(P + Up * 48, {28, 15, 9}, Beam);
            M.Block(P + Up * 57, {28, 11, 2.6}, Brass);
        }
    for (int I : {-1, 1})
    {
        V P(52, I * 113., 0);
        M.Stem(P, P + Up * 121, 18, 16, Wood, 13);
        for (int J : {62, 81, 100})
            M.Stem(P + Up * J, P + Up * (J + 9), 20, 20, Brass, 13);
        M.Stem(P + Up * 121, P + Up * 136, 18, 0, Copper);
    }
    const V Post(71, 47, 37);
    M.Stem(Post, Post + Up * 214, 16, 10, Beam, 13);
    for (double H : {58., 107., 152., 191.})
        M.Stem(Post + Up * H, Post + Up * (H + 9), 16, 16, Brass, 14);
    M.Stem(Post + Up * 184, Post + Up * 198 + East * 107, 9., 6., Copper, 10);
    M.Stem(Post + Up * 211, Post + Up * 231, 16, 1, Gold, 12);
    V Lamp = Post + Up * 161 + East * 77;
    M.Stem(Lamp, Lamp + Up * 38, 2, 3, Brass);
    M.Stem(Lamp - Up * 21, Lamp, 16, 17, Amber, 32);
    M.Stem(Lamp, Lamp + Up * 22, 23, 3, Oxide, 9);
    M.Stem(Lamp - Up * 29, Lamp - Up * 21, 17, 21, Brass, 9);
    for (int I = 0; I < 5; I++)
    {
        const V U(17 * cos(I * TAU / 5.), 17 * sin(I * TAU / 5.), 0);
        M.Stem(Lamp + U, Lamp + U - Up * 22, 1.7, 1.7, Copper);
    }
    Glow.Glow(Lamp + Near * 27 - Up * 10, East * 77, Up * 79, Finish(0xff8f22, .81, 0, .9));
    Glow.Glow(Lamp + Near * 27 - Up * 10, East * 172, Up * 170, Finish(0xff5322, .81, 0, .35));
}

struct Water
{
    double T;
    double Size;
    double Center;
    double Leap;
    int Chapter;
    // Two crossing swells with shorter ripples. Particles, the skiff
    // and the bow wave all sample this same moving waterline.
    double Tide(double X, double Y) const
    {
        const double Sea =
            sin(.0187 * X + .0068 * Y + T * 1.93) + .58 * sin(.0112 * X - .015 * Y + T * 1.57) +
            .33 * cos(.041 * X + .026 * Y + 4.71 * T) + .18 * sin(.091 * X + .012 * Y + T * 3.25);
        const double D = FMath::Sqrt(X * X + FMath::Square(.63 * (Y - Center)));
        const double Wake = Leap * FMath::Max(.0, 1. - D / 663) * sin(D * .047 - T * 8.);
        return Size * Sea + Wake * 21;
    }

    void Draw(UProceduralMeshComponent *Part, UMaterialInterface *Material) const
    {
        const bool First = Part->GetNumSections() == 0;
        constexpr int Rows = 178, Cols = 136, N = Rows * Cols;
        TArray<V> Vert, Normals;
        TArray<int32> Tris;
        TArray<FColor> Colors;
        TArray<FVector2D> Surface, Emissive, Rest;
        constexpr auto SeaFinish = Profile(Grain::Water);
        TArray<FProcMeshTangent> Tangents;
        Vert.Reserve(N);
        Normals.Reserve(N);
        Colors.Reserve(N);
        Surface.Reserve(N);
        Emissive.Reserve(N);
        Rest.Reserve(N);
        Tangents.Reserve(N);
        if (First)
            Tris.Reserve(6 * N);
        const FLinearColor Base = Finish(0x08223f).Color, Shallow = Finish(0x116681).Color,
                           Crest = Finish(0x61b6b3).Color, GoldPath = Finish(0xeb9c69).Color;
        for (int I = 0; I < Rows; I++)
        {
            for (int J = 0; J < Cols; J++)
            {
                const double X = -1640. + 15 * I, Y = -1054. + 17 * J;
                Vert.Add({X, Y, Tide(X, Y)});
                if (First && I && J)
                {
                    const int D = Vert.Num() - 1, B = D - Cols;
                    Tris.Append({B - 1, B, D - 1, D - 1, B, D});
                }
            }
        }
        for (int I = 0; I < Rows; I++)
            for (int J = 0; J < Cols; J++)
            {
                const int At = I * Cols + J;
                const V P = Vert[At];
                const auto DX = Vert[At + (I < Rows - 1 ? Cols : 0)] - Vert[At - (I ? Cols : 0)];
                const auto DY = Vert[At + (J < Cols - 1 ? 1 : 0)] - Vert[At - (J ? 1 : 0)];
                const V Normal = (DX ^ DY).GetSafeNormal();
                Normals.Add(Normal);
                Tangents.Emplace(DX.GetSafeNormal(), false);
                const bool Dawn = Chapter >= 9;
                const double Mood = Ease(P.X, -730, 800);
                const double Track =
                    Ease(1. - FMath::Abs((P.Y + 259) / 284 + Normal.Y), 0, 1) * Ease(Normal.X, -.11, .38);
                const double D = FMath::Sqrt(FMath::Square(P.X) + FMath::Square((P.Y - Center) * .59));
                const double Undertow = (1. - Ease(D, 52, 232)) * (Chapter == 1 ? .95 : .76);
                const double Foam = Ease(P.Z, Size * .49, Size * 1.99);
                auto Color = Mix(Base, Shallow, .06 + .37 * Mood + .32 * Foam);
                Color = Mix(Color, Crest, .15 * Foam);
                Color = Mix(Color, Dawn ? GoldPath : Crest, Track * (Dawn ? .56 : .183));
                Color *= 1 - Undertow;
                if (Chapter == 5 || Chapter == 7)
                {
                    // A thin, dispersing stain follows the wounded flank.
                    const double Wake = (P.Y - Center + 259) / 720.;
                    const double Ribbon = FMath::Abs(P.X + 143. - 25 * sin(Wake * 21 - T * 2.8) -
                                                     13 * sin(Wake * 36 - T * 5.27));
                    Color = Mix(Color, Finish(0x7b1b44).Color,
                                .71 * Beat(Wake, .0, .19, .52, .93) * (1 - Ease(Ribbon, 1., 54.)));
                }
                FColor Dye = Color.ToFColor(false);
                Dye.A = uint8(Grain::Water);
                Colors.Add(Dye);
                Surface.Emplace(SeaFinish.Roughness + .34 * Foam, SeaFinish.Metal);
                Emissive.Emplace(0., -SeaFinish.RepeatCm);
                // The grid only rises and falls. Its flat rest plane keeps
                // the ripples stationary under the travelling wave fronts.
                Rest.Emplace(P.X, P.Y);
            }
        if (First)
        {
            Part->CreateMeshSection(0, Vert, Tris, Normals, Surface, Emissive, Rest, {}, Colors, Tangents,
                                    false);
            Part->SetMaterial(0, Material);
        }
        else
            Part->UpdateMeshSection(0, Vert, Normals, Surface, Emissive, Rest, {}, Colors, Tangents);
    }

    // Curved curls and short, wind-sheared dashes of foam break up
    // the silhouette at the waterline. Nearer caps occlude the body.
    void Whitecaps(Mesh &M) const
    {
        FRandomStream R(467);
        for (int I = 0; I < 219; I++)
        {
            const double U = Loop(T * .33 + R.FRand()), X = R.FRandRange(-1420, 986) + 68 * U,
                         Y = R.FRandRange(-862, 860) + 59 * U;
            const double Length = R.FRandRange(15, 143) * sin(U * TAU * .5);
            const double Bright = R.FRand();
            const double Z = Tide(X, Y);
            if (Z < 2)
                continue;
            const V Start(X, Y, Z + 2);
            V Last = Start;
            for (int K = 1; K <= 5; K++)
            {
                double J = X + sin(K * .64) * 6, L = Y + Length * K * .2;
                const V To(J, L, Tide(J, L) + 3.);
                M.Stem(Last, To, 1.63 - .22 * K, 1.4 - .22 * K, Bright > .83 ? Surf : SprayBlue, 4);
                Last = To;
            }
        }
        for (int I = 0; I < 63; I++)
        {
            double U = Loop(R.FRand() + T * .677);
            double R0 = R.FRandRange(82, 231) + 68 * U;
            double A = R.FRandRange(0, TAU) + T * .203;
            double L = .22 * R.FRandRange(.44, 1.8);
            double W = sin(U * TAU * .5) * R.FRandRange(.9, 3.8);
            auto Crest = [&](double A0) {
                const double X = R0 * cos(A0), Y = Center + R0 * 1.74 * sin(A0);
                return V(X, Y, Tide(X, Y) + 3);
            };
            V Last = Crest(A);
            for (int J = 1; J <= 5; ++J)
            {
                const V Next = Crest(A + L * J / 5.);
                M.Stem(Last, Next, W * (1.1 - .18 * J), W * (1. - .18 * J), I % 3 ? Surf : SprayBlue, 4);
                Last = Next;
            }
        }
        if (Chapter == 1)
            return;
        for (int I = 0; I < 141; ++I)
        {
            const double U = Loop(R.FRand() + T * R.FRandRange(.85, 1.52)), D = R.FRandRange(-236, 206);
            const double Height = (17. + Leap * 161) * R.FRandRange(.127, 1.33);
            const double Carry = R.FRandRange(-84, 84), Z0 = R.FRandRange(-203, -60);
            const double R0 = R.FRandRange(.6, 3.5);
            auto Point = [&](double V0) {
                double X = Z0 - 82 * V0, Y = Center + D * 1.32 + Carry * V0;
                return V(X, Y, Tide(X, Y) + 4 * V0 * (1 - V0) * Height);
            };
            if (U < .066 || U > .93)
                continue;
            M.Stem(Point(U), Point(U + .054), R0 * (1 - U * .8), .14, I % 6 == 0 ? Moon : Surf, 4);
        }
    }
};

void Fork(Mesh &Arc, V U, V W, double Width, FRandomStream &R, int Level = 0)
{
    const int Parts = Level ? 8 : 17;
    V Last = U;
    for (int I = 1; I <= Parts; ++I)
    {
        const double F = double(I) / Parts;
        const V To = FMath::Lerp(U, W, F) + East * R.FRandRange(-27, 27) * sin(F * TAU * .5);
        Arc.Stem(Last, To, Width * (1.1 - F * .65), Width * (1.08 - F * .65), White, 4);
        if (!Level && (I == 6 || I == 10))
            Fork(Arc, To, To - Up * R.FRandRange(69, 176) + East * (I == 6 ? 112 : -134), Width * .45, R, 1);
        Last = To;
    }
}
void Squall(Mesh &Air, Mesh &Fog, double T, double Bolt, int Cycle, int Stage)
{
    if (Bolt > .01)
    {
        FRandomStream Lightning(47 + Cycle * 537 + Stage * 607);
        const V Target(701, Lightning.FRandRange(-471, -95), 60);
        Fork(Air, Target + Up * 438 + East * 137, Target, 2.73 * Bolt, Lightning);
        Fog.Glow(Target + Near * 39 + Up * 208, East * 390, Up * 361, Finish(0x609fea, .9, 0, .74 * Bolt));
    }
    FRandomStream Rain(442);
    if (Stage >= 8)
        return;
    for (int I = 0; I < 304; ++I)
    {
        const double X = Rain.FRandRange(-747, 427);
        const double F = Loop(T * Rain.FRandRange(.81, 1.11) + Rain.FRand());
        V P(X, Rain.FRandRange(-1301, 852) + 376 * F, 770 - 846 * F);
        const double L = Rain.FRandRange(11, 40);
        if (P.Z < 0)
            continue;
        Air.Tri(P, P + East * .95, P + V(0, L * .45, -L),
                Finish(I % 7 == 0 ? 0x7a94ac : 0x315770, .8, .11, .155), Near);
    }
}
} // namespace Gale

void AMeadowHUD::StormScene()
{
    using namespace Gale;
    auto Page = Run.Object(TEXT("panel"));
    const Trials::View *Decision = nullptr;
    const bool Show = Page && Page->TryGetObjectField(TEXT("decision"), Decision) &&
                      (*Decision)->GetStringField(TEXT("mode")).StartsWith(TEXT("Leviathan"));
    if (!Show)
    {
        if (HuntStage >= 0)
        {
            if (LeviathanRig)
                LeviathanRig->SetVisibility(false);
            for (auto &Part : GaleParts)
                Part->SetVisibility(false);
            for (auto &Lamp : GaleLights)
                Lamp->SetVisibility(false);
            if (!InFlight && !ShrineMotion.Open && !AtHome && !AtForge)
                PlayerOwner->SetViewTarget(RoadCamera);
            HuntStage = -1;
        }
        return;
    }
    // A missed catch has its own animation and no numbered encounter.
    int Chapter = 0;
    (*Decision)->TryGetNumberField(TEXT("level"), Chapter);
    const FRotator Pitch(-14, 0, 0);
    const V Eye = Reef + Up * 143 - Pitch.Vector() * 1760.;
    if (!GaleCamera)
    {
        GaleCamera = GetWorld()->SpawnActor<ACameraActor>(Eye, Pitch);
        auto *Lens = GaleCamera->GetCameraComponent();
        Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9.f);
        Lens->SetOrthoWidth(1600);
        Lens->SetAutoCalculateOrthoPlanes(false);
        Lens->SetOrthoNearClipPlane(5);
        Lens->SetOrthoFarClipPlane(3590);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 0;
        Lens->PostProcessSettings.BloomIntensity = .32;
        Lens->PostProcessSettings.VignetteIntensity = .46;
        for (int I = 0; I < Count; ++I)
            GaleParts.Add(MakePart(I == Hull));
        Mesh Boat(false), Light(false);
        Gunwale(Boat, Light);
        Boat.Apply(GaleParts[Hull], Surface);
        Light.Apply(GaleParts[Lantern], Haze);
        for (auto &Part : GaleParts)
            Part->SetWorldLocation(Reef);
        LeviathanRig = NewObject<UPoseableMeshComponent>(Stage);
        LeviathanRig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        LeviathanRig->SetLightingChannels(true, true, false);
        LeviathanRig->SetCastShadow(true);
        LeviathanRig->SetCastContactShadow(true);
        LeviathanRig->RegisterComponent();
        auto *Fish = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Legends/StormLeviathan.StormLeviathan"));
        if (Fish)
        {
            LeviathanRig->SetSkinnedAssetAndUpdate(Fish);
            for (int32 Slot = 0; Slot < LeviathanRig->GetNumMaterials(); ++Slot)
                LeviathanRig->SetMaterial(Slot, Surface);
        }
        for (int I = 0; I < 3; I++)
        {
            auto *Lamp = NewObject<UPointLightComponent>(Stage);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetCastShadows(false);
            Lamp->SetSourceRadius(I ? 141 : 37);
            Lamp->SetAttenuationRadius(I ? 1090 : 336);
            Lamp->SetLightColor(I == 0   ? FLinearColor(1, .26, .04)
                                : I == 1 ? FLinearColor(.13, .59, 1)
                                         : FLinearColor(.51, .68, 1));
            Lamp->RegisterComponent();
            GaleLights.Add(Lamp);
        }
    }
    if (HuntStage != Chapter)
    {
        for (auto &Part : GaleParts)
            Part->SetVisibility(true);
        for (auto &Lamp : GaleLights)
            Lamp->SetVisibility(true);
        HuntStart = Clock;
        HuntStage = Chapter;
        Mesh Skyline(false), Fog(false);
        Horizon(Skyline, Fog, Chapter);
        Skyline.Apply(GaleParts[Coast], Surface);
        Fog.Apply(GaleParts[Mist], Haze);
        PlayerOwner->SetViewTarget(GaleCamera);
    }
    const bool Miss = Chapter == 0, Hidden = Chapter == 1, Tired = Chapter >= 8, Finale = Chapter == 10;
    const bool Still = Reviewing && !AnimatedReview;
    const double Age = Still ? 1.056 : Clock - HuntStart;
    const double Pace = Finale ? .84 : Chapter == 9 ? .38 : Chapter == 8 ? .56 : Chapter == 6 ? 1.22 : 1.;
    const double T = Age * Pace;
    const double Swing = Loop(T / 3.93) * 3.93;
    const double Lunge = Finale || Miss ? T : Swing;
    // A glimpse, the first breach, a broad circling pass, a direct ram,
    // then progressively shorter dives. Only Quest advances the encounter.
    const double LungeEnd = Chapter == 2 ? 1.38 : Chapter == 6 ? 1.73 : 2.06;
    const double Stretch = Beat(Lunge, .19, .85, 1.02, LungeEnd);
    const double Bite = (Chapter == 2 || Chapter == 4 || Chapter == 7 || Chapter == 8 || Chapter == 9) ? 100.
                        : Lunge > .79 && Lunge < 1.72 ? Lunge - .79
                                                      : 100.;
    const double Fade = Finale ? Ease(T, 1.36, 3.16) : Miss ? Ease(T, 1.1, 1.78) : 0.;
    const double Fury = Chapter == 6 ? 1.3 : Chapter == 3 ? 1.14 : Tired && !Finale ? .41 : 1.;
    const double Leap = Hidden ? 0. : Stretch * Fury * (1 - Fade);
    const double Roll = Beat(Lunge, .78, 1.16, 1.23, 1.79) * (Chapter == 6 ? 1. : .18);
    const double Shiver = Roll * sin(T * 19.);
    const double Sweep = Chapter == 4 ? 119 * cos(T * 1.47) : Chapter == 7 ? 71 * sin(1.88 * T) : 0;
    const double Orbit = Chapter == 4 ? 98 * sin(T * 1.47) : Chapter == 6 ? -132 * Roll : 0;
    const double Center = -374 + 23 * sin(T * 1.56) - 21 * Leap + (Miss ? Fade * 360 : 0) + Sweep +
                          (Chapter == 6 ? -41 * Roll : 0.);
    // A second spray follows the flank as it rolls back onto the water.
    const double Slap = Finale ? .64 * Beat(T, 2.04, 2.23, 2.34, 2.84) : 0.;
    auto Waterline = Water{Age, Chapter == 6 ? 19. : Tired ? 10. : 13., Center, Leap + Slap, Chapter};
    const double Lens = (Chapter == 8 || Chapter == 4 ? 1.21
                         : Chapter == 2               ? 1.15
                         : Chapter == 9               ? 1.025
                         : Chapter == 6               ? 1.116
                                                      : 1.128) +
                        .025 * cos(T * 1.12) - .028 * Leap;
    GaleCamera->GetCameraComponent()->SetOrthoWidth(1600 * Lens);
    GaleCamera->SetActorLocationAndRotation(
        Eye + Up * (2.1 * sin(Age * 1.7) + 8 * Shiver + 15 * Leap) +
            East * (410 * (Lens - 1.) + 23 + Sweep * .45 + 3.1 * sin(T * 1.8)),
        FRotator(-14, 0, .53 * Shiver));
    const double Rise = Waterline.Tide(-672, -801);
    const auto Bob = FTransform(FRotator(1.7 * sin(Age * 2.4), -17, 2.9 * cos(Age * 2.1) + 6 * Shiver),
                                Reef + V(-663, -812, 7 + Rise + 18 * Roll));
    for (int Index : {Hull, Lantern})
        GaleParts[Index]->SetWorldTransform(Bob);
    const int Cycle = FMath::FloorToInt(T / 3.93);
    const double Flash = (Chapter >= 8 || Hidden)
                             ? 0.
                             : Beat(Swing, .16, .23, .26, .45) + .67 * Beat(Swing, .4, .43, .472, .552) +
                                   Beat(Swing, .989, 1.035, 1.083, 1.28);
    GaleLights[0]->SetWorldLocation(Bob.TransformPosition({36, 124, 191}));
    GaleLights[0]->SetIntensity(6590 + 155 * cos(Age * 5.4));
    GaleLights[1]->SetWorldLocation(Reef + V(-174, -415, 393));
    GaleLights[1]->SetIntensity(18470 + 7740 * Leap);
    GaleLights[2]->SetWorldLocation(Reef + V(284, -324, 542));
    GaleLights[2]->SetIntensity(65012 + 363510 * Flash);
    Waterline.Draw(GaleParts[Waves], Surface);
    Mesh WhiteFoam(false), SkyMesh(false), Lights(false), Occlusion(false), Line(false);
    Waterline.Whitecaps(WhiteFoam);
    Squall(SkyMesh, Lights, Age, Flash, Cycle, Chapter);

    // Start with the shadow of a swimming animal. The next encounter
    // reveals the eye, then the breach, the hook and the final slow roll.
    const bool Exists = LeviathanRig->GetSkinnedAsset() != nullptr;
    LeviathanRig->SetVisibility(!Hidden && Exists);
    if (Hidden)
    {
        const double Dark = -420 + 287 * sin(Age * .93);
        const double Pass = 27 * sin(Age * 1.26);
        for (int I = 0; I < 10; ++I)
            Occlusion.GroundShade(Pass + 21 * sin(Age * 2 - I * .64), Dark - 168 + I * 51., 141 - I * 6, 111,
                                  .67);
        for (int S : {-1, 1})
            Occlusion.GroundShade(Pass + 142 * S, Dark - 51, 88, 57, .71);
        Occlusion.GroundShade(Pass + 47 * sin(Age * 2.19), Dark + 342, 128, 57, .71);
    }
    if (!Hidden && Exists)
    {
        const double Scale = Chapter == 6 ? 2.28 : Chapter == 4 ? 2. : 2.16;
        const double Glimpse = Beat(Swing, .28, .79, 1.15, 1.89);
        const double Rest = Chapter == 8 ? -175. : Chapter == 9 ? -201. : -92.;
        const double SurfaceHeight =
            Chapter == 2   ? -473 + 267 * Glimpse
            : Chapter == 4 ? -191 + 18 * sin(2.2 * T)
            : Chapter == 5 ? -119 + 63 * Leap - 123 * Beat(Swing, 1.14, 1.5, 1.88, 2.45)
            : Chapter == 7 ? -174 + 42 * Leap - 97 * Beat(Swing, 1.57, 2.2, 2.29, 3.7)
            : Chapter == 6 ? -117 + 81 * Leap
                           : Rest + (Tired && !Finale ? 67. : 95.) * Leap;
        const double Lift = SurfaceHeight - (1 - Ease(T, 0, .83)) * 129. - (Miss ? 464 : 97) * Fade +
                            (Finale ? Fade * Waterline.Tide(Orbit, Center) * .58 : 0.);
        Bestiary::Cue Stroke{T - Fade * (T - 2.15),
                             Bite,
                             Chapter == 5 ? Lunge - .97 : 100.,
                             0.,
                             120.,
                             .07 * Chapter,
                             193.,
                             Scale};
        if (!Miss && !Finale && Tired)
            Stroke.HurtTime = 100;
        Bestiary::Animate(LeviathanRig, {TEXT("StormLeviathan"), 142., 193., 16.}, Stroke);
        auto Form = LeviathanRig->GetComponentTransform();
        // Tilt around the keel, not around the bound origin beneath it.
        const double Bank = Chapter == 4   ? -31. * sin(T * 1.47)
                            : Chapter == 6 ? -27. * Roll
                            : Chapter == 7 ? -14. * cos(T * 1.88)
                                           : 3. * sin(T * 1.45);
        const double Bend = Chapter == 2   ? 4 + 6 * Glimpse
                            : Chapter == 4 ? 3 * sin(3.1 * T)
                            : Chapter == 7 ? 7 * sin(T * 3.2) - 17 * Beat(Swing, 1., 1.76, 2.15, 3.3)
                            : Chapter == 6 ? 9 - 8 * Roll
                            : Chapter == 9 ? -4 + 4 * cos(3 * T)
                                           : Leap * 16 - 9 * Fade;
        const auto Cant =
            FRotator((1. - Fade) * (8 * sin(T * 1.47) + (Chapter == 4 ? -16 * cos(T * 1.47) : 0)) + 61 * Fade,
                     Bank * (1 - Fade), Bend)
                .Quaternion();
        const V Pivot(0, 0, 98 * Scale);
        Form.SetRotation(Cant * Form.GetRotation());
        const V Anim = Form.GetLocation();
        Form.SetLocation(Reef + V(Orbit, Center + Anim.Y - 193., Lift + Anim.Z) + Pivot -
                         Cant.RotateVector(Pivot));
        LeviathanRig->SetWorldTransform(Form);
        LeviathanRig->RefreshBoneTransforms();
        const auto Socket = [&](const TCHAR *Name) {
            return LeviathanRig->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace) - Reef;
        };
        const V LeftEye = Socket(TEXT("EyeNear"));
        Lights.Glow(LeftEye + V(-14, -6, 0), East * 54, Up * 42, Finish(0x21daff, .91, 0, .48 * (1 - Fade)));
        if (Chapter >= 5 || Miss)
        {
            const V Hook = Socket(TEXT("Hook"));
            const V Rod = Bob.TransformPosition({-28, 89, 116}) - Reef;
            const V End = Rod + V(57, 59, 198 - 22 * Roll);
            Line.Stem(Rod, End, 5, 2, Beam);
            Line.Stem(Rod, Rod + (End - Rod) * .39, 6, 4, Brass);
            Line.Stem(End - Up * 8, End + Up * 3, 2.4, 1.7, Gold);
            const V Tug = FMath::Lerp(End + V(127, 191, -258), Hook, Miss ? 1 - Ease(Fade, .33, .71) : 1.);
            V Last = End;
            for (int I = 1; I <= 36; I++)
            {
                const double U = I / 36.;
                const double Slack = 13. + 36 * (1. - Stretch) + 32 * Fade;
                const V Next = FMath::Lerp(End, Tug, U) - Up * Slack * sin(U * TAU * .5);
                Line.Stem(Last, Next, 1.21, 1.21, Moon, 4);
                Last = Next;
            }
            if (!Miss || Fade <= .32)
                Line.Oval(Hook, {4, 6, 5}, Amber);
        }
    }
    WhiteFoam.Apply(GaleParts[Spray], Surface);
    SkyMesh.Apply(GaleParts[Clouds], Surface);
    Lights.Apply(GaleParts[Halo], Haze);
    Occlusion.Apply(GaleParts[Shadow], ContactShade);
    GaleParts[Shadow]->SetWorldLocation(Reef + Up * 53);
    Line.Apply(GaleParts[Thread], Surface);
}
