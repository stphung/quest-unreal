#include "Meadow.h"
#include "Gale.h"
#include "QuestTerrainArt.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OpenSea.h"

namespace Gale
{
using namespace Meadow;
const V Reef(0, -65100, 0), Up(0, 0, 1), East(0, 1, 0), Near(-1, 0, 0);
constexpr double TAU = 2 * UE_DOUBLE_PI;
const Finish Storm(Grain::Rock, 0x161d39, .93), Rock(Grain::Rock, 0x282443), Rim(Grain::Stone, 0x48455c),
    Brass(Grain::Bronze, 0xc37a3b), Gold(Grain::Gold, 0xffbb59), Oxide(Grain::Bronze, 0x164346),
    Beam(Grain::Wood, 0x75362d), Wood(Grain::Wood, 0x361b26), Copper(Grain::Bronze, 0x8d422c),
    Amber(Grain::Crystal, 0xff8d27, -1, -1, 3.4), Moon(0xb1e5fc, .86, 0, 1.16), White(0xe2ffff, .75, 0, 3.48);

enum Layer
{
    Coast,
    Mist,
    Hull,
    Lantern,
    Waves,
    Clouds,
    Halo,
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

struct Water : FGaleSwell
{
    void Draw(UProceduralMeshComponent *Part, UMaterialInterface *Material, const FTransform &Bob) const
    {
        const bool First = Part->GetNumSections() == 0;
        constexpr int Rows = 178, Cols = 136, N = Rows * Cols;
        TArray<V> Vert, Normals;
        TArray<int32> Tris;
        TArray<FColor> Colors;
        TArray<FVector2D> Drift;
        TArray<FProcMeshTangent> Tangents;
        Vert.Reserve(N);
        Normals.Reserve(N);
        Colors.Reserve(N);
        Drift.SetNumZeroed(N);
        Tangents.Reserve(N);
        if (First)
            Tris.Reserve(6 * N);
        for (int I = 0; I < Rows; I++)
        {
            for (int J = 0; J < Cols; J++)
            {
                const double X = -1640. + 15 * I, Y = -1054. + 17 * J;
                V P(X, Y, Tide(X, Y));
                // The bilge is inside the hull. Part the sea at the planks.
                if (X < -220. && Y < -430.)
                {
                    const V Local = Bob.InverseTransformPosition(Reef + P);
                    const double Inside = Cinema::Skiff::Inside(Local);
                    P.Z -= Ease(Inside, -4., 20.) * FMath::Max(0., Local.Z + 15.);
                }
                Vert.Add(P);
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
                // See sea.ush for what the four channels say.
                const double High = Ease(P.Z, Size * .2, Size * 2.1);
                double Foam = (Chapter == 1 ? .2 : .5) * Ease(P.Z, Size * 1.15, Size * 2.1), Light = 0., Shade = 0.;
                const double Across = P.X - Aside, Behind = P.Y - Center - 50.;
                const double Round = FMath::Sqrt(FMath::Square(Across / 118.) + FMath::Square(Behind / 350.));
                Foam += Torn * (.85 * exp(-FMath::Square((Round - 1.) / .3)) + .34 * exp(-FMath::Square((Round - 1.75) / .5)));
                if (Chapter == 1)
                {
                    // Broad at the shoulders, two fins and a tail that beats.
                    const double Along = (P.Y - Center + 190.) / 620.;
                    if (Along > -.1 && Along < 1.15)
                    {
                        const double Bend = Across - 26. * sin(T * 2. - Along * 5.8) * (.3 + Along);
                        const double Wide = 104. * FMath::Sqrt(FMath::Clamp(Along * 5., 0., 1.)) * (1. - .86 * Ease(Along, .3, .9)) +
                                            96. * Beat(Along, .93, 1.04, 1.05, 1.1);
                        const double Out = FMath::Clamp((FMath::Abs(Bend) - 60.) / 170., 0., 1.);
                        const double Fin = Ease(.07 * (1. - Out) - FMath::Abs(Along - .3 - .2 * Out), -.02, .03) * (1. - Ease(Out, .85, 1.));
                        Shade = FMath::Max(Ease(Wide - FMath::Abs(Bend), -34., 30.), Fin);
                        Light = .8 * Shade * (1. - .6 * Shade) * (.6 + .4 * sin(Along * 19. - T * 3.));
                    }
                }
                if (Chapter == 5 || Chapter == 7)
                {
                    // A thin, dispersing stain follows the wounded flank.
                    const double Wake = (P.Y - Center + 259) / 720.;
                    const double Ribbon = FMath::Abs(P.X + 143. - 25 * sin(Wake * 21 - T * 2.8) -
                                                     13 * sin(Wake * 36 - T * 5.27));
                    Light = .8 * Beat(Wake, .0, .19, .52, .93) * (1 - Ease(Ribbon, 1., 74.));
                    Shade = .8 * Light;
                }
                Colors.Add(FLinearColor(Foam, Light, Shade, High).GetClamped().ToFColor(false));
            }
        if (First)
        {
            Part->CreateMeshSection(0, Vert, Tris, Normals, Drift, {}, {}, {}, Colors, Tangents,
                                    false);
            Part->SetMaterial(0, Material);
        }
        else
            Part->UpdateMeshSection(0, Vert, Normals, Drift, {}, {}, {}, Colors, Tangents);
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
void Squall(Mesh &Air, Mesh &Fog, double Bolt, int Cycle, int Stage)
{
    if (Bolt > .01)
    {
        FRandomStream Lightning(47 + Cycle * 537 + Stage * 607);
        const V Target(701, Lightning.FRandRange(-471, -95), 60);
        Fork(Air, Target + Up * 438 + East * 137, Target, 2.73 * Bolt, Lightning);
        Fog.Glow(Target + Near * 39 + Up * 208, East * 390, Up * 361, Finish(0x609fea, .9, 0, .74 * Bolt));
    }
}

void Tether(Mesh &Line, V End, V Tug, double Stretch, double Fade)
{
    const Finish String = Moon.Woven(Grain::Cord);
    V Last = End;
    for (int I = 1; I <= 36; I++)
    {
        const double U = I / 36.;
        const double Slack = 13. + 36 * (1. - Stretch) + 32 * Fade;
        const V Next = FMath::Lerp(End, Tug, U) - Up * Slack * sin(U * TAU * .5);
        Line.Stem(Last, Next, 1.21, 1.21, String, 4);
        Last = Next;
    }
}
} // namespace Gale

bool Gale::PrepareShot(int Chapter, QuestAssets::TRequest<USkeletalMesh> &Creature)
{
    // The first encounter shows only the shadow painted into the water.
    if (Chapter == 1)
    {
        Creature.Reset();
        return true;
    }
    if (Creature.State() == QuestAssets::EState::Absent)
        Creature.Start(FSoftObjectPath(TEXT("/Game/Legends/StormLeviathan.StormLeviathan")));
    // Keep the current view and leave Quest ticking while the mesh loads.
    // A failed request has already logged its path. Allow the sea fallback.
    return Creature.State() != QuestAssets::EState::Pending;
}

void AMeadowHUD::StormScene()
{
    using namespace Gale;
    auto Page = Run.Object(TEXT("panel"));
    const Trials::View *Decision = nullptr;
    const bool Show = Page && Page->TryGetObjectField(TEXT("decision"), Decision) &&
                      (*Decision)->GetStringField(TEXT("mode")).StartsWith(TEXT("Leviathan"));
    if (!Show)
    {
        StormRequest.Reset();
        if (HuntStage >= 0)
        {
            if (LeviathanRig)
            {
                LeviathanRig->SetVisibility(false);
                Bestiary::ReleaseRig(LeviathanRig);
            }
            SampleGale(Reef, nullptr);
            for (auto &Part : GaleParts)
                Part->SetVisibility(false);
            for (auto &Lamp : GaleLights)
                Lamp->SetVisibility(false);
            if (!InFlight && !ShrineMotion.Open && !AtHome && !AtForge)
                SwitchSetCamera(RoadCamera);
            HuntStage = -1;
        }
        return;
    }
    // A missed catch has its own animation and no numbered encounter.
    int Chapter = 0;
    (*Decision)->TryGetNumberField(TEXT("level"), Chapter);
    if (!PrepareShot(Chapter, StormRequest))
        return;
    const FRotator Pitch(-14, 0, 0), Heading(0, 62, 0);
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
        // The scene of the landing shares these surfaces and the skiff. See OpenSea.h.
        const auto Coat = [this](const TCHAR *Path) { return UMaterialInstanceDynamic::Create(QuestAssets::Startup<UMaterialInterface>(GetWorld(), Path), this); };
        Mesh Boat(false), Light(false);
        Cinema::Skiff::BuildEncounter(Boat);
        const V Facing = Heading.UnrotateVector(-Pitch.Vector()), Beside = (Up ^ Facing).GetSafeNormal(), Over = (Facing ^ Beside).GetSafeNormal();
        for (const auto &[Size, Bright] : {TPair<double, float>(48., .6f), TPair<double, float>(150., .2f)})
            Light.Glow(Cinema::Skiff::Lantern + Facing * 14., Beside * Size, Over * Size, Finish(0xff8a2c, .81, 0, Bright));
        Boat.Apply(GaleParts[Hull], Surface);
        Light.Apply(GaleParts[Lantern], Haze);
        for (auto &Part : GaleParts)
            Part->SetWorldLocation(Reef);
        LeviathanRig = Bestiary::CreateRig(*Stage);
        GaleHide = Coat(TEXT("/Game/M_Hide.M_Hide"));
        GaleSea = Coat(TEXT("/Game/M_Sea.M_Sea"));
        GaleSea->SetVectorParameterValue(TEXT("Origin"), FLinearColor(Reef.X, Reef.Y, Reef.Z));
        for (int Part : {Waves, Clouds, Halo, Lantern})
            GaleParts[Part]->SetVisibleInRayTracing(false);
        for (int I = 0; I < 3; I++)
        {
            auto *Lamp = NewObject<UPointLightComponent>(Stage);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetCastShadows(false);
            Lamp->SetSourceRadius(I ? 141 : 9);
            // The wide ones only fill. Water would mirror them as bright patches.
            Lamp->SetSpecularScale(I ? .06f : 1.f);
            Lamp->SetAttenuationRadius(I ? 1090 : 336);
            Lamp->SetLightColor(I == 0   ? FLinearColor(1, .26, .04)
                                : I == 1 ? FLinearColor(.13, .59, 1)
                                         : FLinearColor(.51, .68, 1));
            Lamp->RegisterComponent();
            GaleLights.Add(Lamp);
        }
    }
    if (auto *Fish = StormRequest.Get(); Fish != LeviathanRig->GetSkinnedAsset())
    {
        if (Fish)
        {
            LeviathanRig->SetSkinnedAssetAndUpdate(Fish);
            for (int32 Slot = 0; Slot < LeviathanRig->GetNumMaterials(); ++Slot)
                LeviathanRig->SetMaterial(Slot, GaleHide);
        }
        else
            Bestiary::ReleaseRig(LeviathanRig);
    }
    if (HuntStage != Chapter)
    {
        for (auto &Part : GaleParts)
            Part->SetVisibility(true);
        for (auto &Lamp : GaleLights)
            Lamp->SetVisibility(true);
        HuntStart = Clock;
        HuntStage = Chapter;
        UE_LOG(LogTemp, Verbose, TEXT("Quest storm cut chapter %d at %.3f pending=%d mesh=%d"),
               Chapter, Clock, StormRequest.State() == QuestAssets::EState::Pending, LeviathanRig->GetSkinnedAsset() != nullptr);
        Mesh Skyline(false), Fog(false);
        Horizon(Skyline, Fog, Chapter);
        Skyline.Apply(GaleParts[Coast], Surface);
        Fog.Apply(GaleParts[Mist], Haze);
        SwitchSetCamera(GaleCamera);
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
    const double Center = (Hidden ? -470 + 210 * sin(Age * .93 - .6) : -374.) + 23 * sin(T * 1.56) - 21 * Leap + (Miss ? Fade * 360 : 0) + Sweep +
                          (Chapter == 6 ? -41 * Roll : 0.);
    // A second spray follows the flank as it rolls back onto the water.
    const double Slap = Finale ? .64 * Beat(T, 2.04, 2.23, 2.34, 2.84) : 0.;
    auto Waterline = Water{{Age, Chapter == 6 ? 19. : Tired ? 10. : 13., Center, Leap + Slap, Chapter}};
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
    const double Rise = Waterline.Tide(-660, -800);
    const auto Bob = FTransform(FRotator(2.9 * cos(Age * 2.1) + 6 * Shiver, Heading.Yaw, 1.7 * sin(Age * 2.4)),
                                Reef + V(-742, -948, 7 + Rise + 18 * Roll));
    for (int Index : {Hull, Lantern})
        GaleParts[Index]->SetWorldTransform(Bob);
    const int Cycle = FMath::FloorToInt(T / 3.93);
    const double Flash = (Chapter >= 8 || Hidden)
                             ? 0.
                             : Beat(Swing, .16, .23, .26, .45) + .67 * Beat(Swing, .4, .43, .472, .552) +
                                   Beat(Swing, .989, 1.035, 1.083, 1.28);
    GaleLights[0]->SetWorldLocation(Bob.TransformPosition(Cinema::Skiff::Lantern));
    GaleLights[0]->SetIntensity(6590 + 155 * cos(Age * 5.4));
    GaleLights[1]->SetWorldLocation(Reef + V(-174, -415, 393));
    GaleLights[1]->SetIntensity(18470 + 7740 * Leap);
    GaleLights[2]->SetWorldLocation(Reef + V(284, -324, 542));
    GaleLights[2]->SetIntensity(65012 + 363510 * Flash);
    // How much of the body is at the surface.
    Waterline.Aside = Orbit;
    Waterline.Torn = Hidden ? 0. : (Chapter == 2 ? .85 * Beat(Swing, .4, .85, 1.6, 2.3) : .5 + .5 * Leap) * Ease(T, .2, .9) * (1. - .9 * Fade) + Slap;
    const bool Daybreak = Chapter >= 9;
    const FLinearColor Gleam = Daybreak ? FLinearColor(1.f, .56f, .34f) * .9f : FLinearColor(.42f, .66f, .9f) * float(.5 + 1.1 * Flash);
    const V Toward = V(.82, -.35, Daybreak ? .2 : .42).GetSafeNormal();
    GaleSea->SetScalarParameterValue(TEXT("BreezeSeconds"), Age);
    GaleSea->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Toward.X, Toward.Y, Toward.Z));
    GaleSea->SetVectorParameterValue(TEXT("Light"), Gleam);
    GaleSea->SetVectorParameterValue(TEXT("Glass"), Daybreak ? FLinearColor(.05f, .16f, .17f) : FLinearColor(.04f, .34f, .42f));
    GaleSea->SetVectorParameterValue(TEXT("Deep"), Daybreak ? FLinearColor(.012f, .028f, .05f) : FLinearColor(.005f, .026f, .05f));
    GaleSea->SetVectorParameterValue(TEXT("Below"), Hidden ? FLinearColor(.3f, 2.4f, 3.4f) : FLinearColor(.34f, .012f, .05f));
    GaleSea->SetScalarParameterValue(TEXT("Rain"), Chapter < 8 ? .8 : 0.);
    GaleSea->SetScalarParameterValue(TEXT("Chop"), Tired ? .45 : .8);
    if (GaleHide)
    {
        GaleHide->SetScalarParameterValue(TEXT("BreezeSeconds"), Age);
        GaleHide->SetScalarParameterValue(TEXT("Storm"), (Tired ? .3 : .75) + .5 * Flash + .4 * Leap);
        GaleHide->SetScalarParameterValue(TEXT("Scale"), 2.16);
    }
    Waterline.Draw(GaleParts[Waves], GaleSea, Bob);
    Mesh SkyMesh(false), Lights(false), Line(false);
    SampleGale(Reef, &Waterline, Pitch.Quaternion(),
               Daybreak ? FLinearColor(.5f, .42f, .42f) : Gleam * .42f + FLinearColor(.06f, .08f, .1f));
    Squall(SkyMesh, Lights, Flash, Cycle, Chapter);

    // Start with the shadow of a swimming animal. The next encounter
    // reveals the eye, then the breach, the hook and the final slow roll.
    const bool Exists = LeviathanRig->GetSkinnedAsset() != nullptr;
    LeviathanRig->SetVisibility(!Hidden && Exists);
    if (!Hidden && Exists)
    {
        const double Scale = Chapter == 6 ? 2.28 : Chapter == 4 ? 2. : 2.16;
        const double Glimpse = Beat(Swing, .28, .85, 1.6, 2.4);
        const double Rest = Chapter == 8 ? -175. : Chapter == 9 ? -201. : -92.;
        const double SurfaceHeight =
            Chapter == 2   ? -473 + 296 * Glimpse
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
        // The pose is already set for this picture. Setting it again would tell
        // the renderer that nothing moved, and edges would be ragged.
        LeviathanRig->SetWorldTransform(Form);
        const auto Socket = [&](const TCHAR *Name) {
            return LeviathanRig->GetBoneLocation(Name) - Reef;
        };
        const V LeftEye = Socket(TEXT("EyeNear"));
        Lights.Glow(LeftEye + V(-14, -6, 0), East * 54, Up * 42, Finish(0x21daff, .91, 0, .48 * (1 - Fade)));
        if (Chapter >= 5 || Miss)
        {
            const V Hook = Socket(TEXT("Hook"));
            const V Rod = Bob.TransformPosition(Cinema::Skiff::RodRest) - Reef;
            const V End = Rod + V(57, 59, 198 - 22 * Roll);
            Line.Stem(Rod, End, 5, 2, Beam);
            Line.Stem(Rod, Rod + (End - Rod) * .39, 6, 4, Brass);
            Line.Stem(End - Up * 8, End + Up * 3, 2.4, 1.7, Gold);
            const V Tug = FMath::Lerp(End + V(127, 191, -258), Hook, Miss ? 1 - Ease(Fade, .33, .71) : 1.);
            Tether(Line, End, Tug, Stretch, Fade);
            if (!Miss || Fade <= .32)
                Line.Oval(Hook, {4, 6, 5}, Amber);
        }
    }
    SkyMesh.Apply(GaleParts[Clouds], Surface);
    Lights.Apply(GaleParts[Halo], Haze);
    Line.Apply(GaleParts[Thread], Surface);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestGaleSurfaces, "Quest.Environment.GaleSurfaces",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestGaleSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    // The landing sends hull, flame and bilge to three independent meshes.
    // Use the encounter's wave phase on both sides of this comparison.
    Mesh Hull(false), Lit(false), Wash(false), Encounter(false);
    Cinema::Skiff::Build(Hull, Lit);
    Cinema::Skiff::Bilge(Wash, -1.4, -.6, 1.3, 0.);
    Cinema::Skiff::BuildEncounter(Encounter);
    const auto SectionFor = [](Mesh &Source) {
        auto *Part = NewObject<UProceduralMeshComponent>();
        Source.Apply(Part, nullptr);
        return Part->GetProcMeshSection(0);
    };
    const auto *Deck = SectionFor(Hull), *Flame = SectionFor(Lit), *Pool = SectionFor(Wash);
    auto *After = NewObject<UProceduralMeshComponent>();
    Encounter.Apply(After, nullptr);
    const auto *B = After->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Landing hull"), Deck) || !TestNotNull(TEXT("Landing flame"), Flame) ||
        !TestNotNull(TEXT("Landing bilge"), Pool) || !TestNotNull(TEXT("Encounter skiff"), B))
        return false;
    const int32 Dry = Deck->ProcIndexBuffer.Num() + Flame->ProcIndexBuffer.Num();
    if (!TestEqual(TEXT("Landing flame corners"), Flame->ProcIndexBuffer.Num(), 3 * (80 + 48)) ||
        !TestEqual(TEXT("Landing bilge corners"), Pool->ProcIndexBuffer.Num(), 3 * 2 * 53 * 14) ||
        !TestEqual(TEXT("Skiff corners"), B->ProcIndexBuffer.Num(), Dry + Pool->ProcIndexBuffer.Num()))
        return false;
    int32 Board = 0, Spark = 0;
    int32 Changes = 0, Wrong = 0, Wax = 0, Cork = 0, Bilge = 0, Pail = 0, Fire = 0;
    for (int32 I = 0; I < B->ProcIndexBuffer.Num(); ++I)
    {
        const auto &E = B->ProcVertexBuffer[B->ProcIndexBuffer[I]];
        // The encounter folds the two flame cores in before the cargo and
        // appends the wash. Keep an independent cursor in each landing part.
        const bool Wet = I >= Dry, Burning = E.UV1.X >= 7.;
        const auto *Part = Wet ? Pool : Burning ? Flame : Deck;
        const int32 Corner = Wet ? I - Dry : Burning ? Spark++ : Board++;
        if (!Part->ProcIndexBuffer.IsValidIndex(Corner))
        {
            AddError(TEXT("Skiff flame or cargo moved to the wrong component"));
            return false;
        }
        const auto &L = Part->ProcVertexBuffer[Part->ProcIndexBuffer[Corner]];
        Changes += L.Position != E.Position || L.Normal != E.Normal || L.Color.R != E.Color.R ||
                   L.Color.G != E.Color.G || L.Color.B != E.Color.B || L.UV1.X != E.UV1.X ||
                   L.UV2 != E.UV2 || L.UV3.X != E.UV3.X;
        const Grain Old = Grain(L.Color.A), Now = Grain(E.Color.A);
        if (Wet)
        {
            ++Bilge;
            Wrong += Old != Grain::Painted || L.UV1.Y < 0. || Now != Grain::Water || E.UV0.Y != 0. ||
                     E.UV1.Y != -Profile(Grain::Water).RepeatCm || E.UV0.X < Profile(Grain::Water).Roughness;
        }
        else if (Burning)
        {
            ++Fire;
            Wrong += Old != Grain::Painted || Now != Old || L.UV1.Y < 0. || E.UV0.Y != 0. ||
                     L.UV0 != E.UV0 || L.UV1 != E.UV1 || L.UV3 != E.UV3;
        }
        else if (Old == Now)
            Changes += Old == Grain::Painted || L.UV0 != E.UV0 || L.UV1 != E.UV1 || L.UV3 != E.UV3;
        else
        {
            Wrong += E.UV0.Y != 0. || E.UV1.Y >= 0.;
            if (Old == Grain::Painted && Now == Grain::Bone)
            {
                ++Wax;
                Wrong += L.UV1.Y < 0. || L.UV0 != E.UV0 || E.UV1.Y != -Profile(Grain::Bone).RepeatCm;
            }
            else if (Old == Grain::Painted && Now == Grain::Bark)
            {
                ++Cork;
                Wrong += L.UV1.Y < 0. || L.UV0 != E.UV0 || E.UV1.Y != -.125 * Profile(Grain::Bark).RepeatCm;
            }
            else if (Old == Grain::Wood && Now == Grain::Water)
            {
                ++Pail;
                Wrong += E.Position.Z != Cinema::Skiff::Floor + 19. ||
                         E.UV1.Y != -Profile(Grain::Water).RepeatCm || E.UV0.X != Profile(Grain::Water).Roughness;
            }
            else
                ++Wrong;
        }
    }
    TestEqual(TEXT("Skiff shape, dyes, light and unaffected finishes"), Changes, 0);
    TestEqual(TEXT("Skiff assignment errors"), Wrong, 0);
    TestEqual(TEXT("Candle wax corners"), Wax, 3 * 4 * 12);
    TestEqual(TEXT("Seven cork floats"), Cork, 3 * 7 * 9 * 8);
    TestEqual(TEXT("Water between planks"), Bilge, 3 * 2 * 53 * 14);
    TestEqual(TEXT("Water up to the bucket wall"), Pail, 3 * 20);
    TestEqual(TEXT("Only the two flame cores remain painted"), Fire, 3 * (80 + 48));

    for (double Fade : {0., 1.})
    {
        Mesh Line(false);
        Gale::Tether(Line, V(30., 60., 190.), V(147., 251., -68.), 1. - Fade, Fade);
        Line.Apply(After, nullptr);
        const auto *Section = After->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Leviathan line"), Section))
            return false;
        TestEqual(TEXT("All 36 line segments"), Section->ProcIndexBuffer.Num(), 3 * 36 * 4 * 4);
        int32 Bad = 0;
        FColor Tint = Gale::Moon.Color.ToFColor(false);
        Tint.A = uint8(Grain::Cord);
        for (const auto &P : Section->ProcVertexBuffer)
            Bad += P.Color != Tint || P.UV0.Y != 0. || P.UV1.X != Gale::Moon.Glow ||
                   P.UV1.Y != -Profile(Grain::Cord).RepeatCm;
        TestEqual(TEXT("Nonmetallic cord keeps its luminous dye"), Bad, 0);
    }
    return true;
}
#endif
