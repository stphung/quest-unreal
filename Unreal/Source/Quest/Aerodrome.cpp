#include "Meadow.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"

namespace
{
using Meadow::Finish;
using Meadow::Mesh;
using Meadow::V;
const V Up(0, 0, 1), Right(0, 1, 0), Near(-1, 0, 0), Isles(0, 25100, 125);
const Finish Obsidian(0x141935, .68, .23), Blue(0x184d71, .69, .29), Enamel(0x126974, .62, .32),
    Gold(0xf4ac38, .55, .53), Burnished(0x92512b, .61, .4), Silver(0xc7ddd6, .64, .36),
    Jade(0x53fbe2, .8, 0, 2), Hot(0xffc558, .74, .11, 1.7), Wine(0xb32232), Stone(0x454056);
double Unit(double Depth)
{
    return (1550. + Depth) * tan(19. * UE_DOUBLE_PI / 180.) / 800.;
}
V AtPixel(double U, double Y, double Depth = 0.)
{
    return Isles + V(Depth, (U - 800.) * Unit(Depth), (450. - Y) * Unit(Depth));
}

void Bird(Mesh &M)
{
    // The clockwork kestrel is two cells across, with the beak at its
    // leading edge and a hollow brass wheel at each wing bearing.
    M.Loft({{{0, -23, 1}, 3, 4}, {{0, -13, 1}, 9, 10}, {{0, 1, 0}, 12, 13}, {{0, 14, 0}, 8, 9}}, Blue, 16,
           true);
    M.Oval({0, 1, -4}, {10, 15, 9}, Finish(0xffac31, .61, .26, .64), 16);
    M.Oval({0, 11, 4}, {11, 11, 11}, Burnished, 14);
    M.Oval({0, 12, 5}, {11.7, 10.4, 9.5}, Finish(0xffbc4a, .57, .34, .54), 16);
    M.Oval({0, 11, 4}, {12.5, 10, 6}, Obsidian, 14);
    M.Stem({0, 18, 5}, {0, 29, 1}, 6, .5, Gold, 16);
    M.Stem({0, 18, 0}, {0, 26, 0}, 3, .2, Burnished, 15);
    // Pale inlay keeps the leading edge visible even against the spires.
    const Finish Inlay(0xffedb2, .68, .12, 1.12);
    M.Stem({-6, 17, 8}, {-1, 29, 1}, 1.33, .46, Inlay, 10);
    M.Stem({-8, 13, 12}, {-6, -3, 11}, 1.54, .67, Inlay, 11);
    for (int S : {-1, 1})
    {
        M.Oval({12. * S, 14, 5}, {2.6, 5, 4}, Silver, 12);
        M.Oval({14. * S, 14, 5}, {2, 3.7, 3.6}, Jade, 12);
        M.Stem({10. * S, 19, 8}, {10. * S, 0, 16}, 2.6, .1, Gold, 13);
        M.Stem({12. * S, 19, 9}, {10. * S, 0, 16}, 1.26, .37, Inlay, 10);
        V Axis(12. * S, -1, 0);
        M.Stem(Axis, Axis + V(4. * S, 0, 0), 6, 7, Burnished, 16);
        M.Oval(Axis + V(4. * S, 0, 0), {1, 6, 6}, Gold, 12);
        M.Oval(Axis + V(5. * S, 0, 0), {1, 3, 3}, Hot, 12);
    }
    for (int J = -1; J <= 1; ++J)
    {
        M.Stem({0, -12, 1}, {0, -31. + abs(J) * 4, J * 6.}, 4, 1, J ? Burnished : Hot, 13);
        M.Oval({0, -20, J * 4.}, {5, 6, 2}, Wine, 9);
    }
}
void Pinion(Mesh &M)
{
    M.Stem({0, 0, 0}, {-6, -13, 12}, 4, 3, Gold, 13);
    for (int J = 0; J < 4; ++J)
    {
        const V P(-2 - J * 1.3, -3 - 3. * J, 4 + 2. * J);
        const V Q = P + V(-7, -27 + 5. * J, 5 + 2.2 * J);
        M.Stem(P, Q, 5, .3, Obsidian, 11);
        M.Stem(P + Up * 2, Q + Up, 3, .2, J == 3 ? Hot : J == 0 ? Silver : Enamel, 13);
        M.Stem(P + Near * 3, Q + Near * 1.1, 1.36, .3, Gold, 10);
        M.Stem(P + Near * 3.18 + Up * 2.78, Q + Near * 1.2 + Up, 1.19, .31, Finish(0xffedbd, .72, .25, 1.02),
               11);
    }
}
void GateSpire(Mesh &M)
{
    // Local zero is the lip of a collision gate. The rest of the tower
    // grows away from it, so the same mesh works above and below the lane.
    M.Loft({{{0, 0, 3}, 21, 37}, {{0, 0, 33}, 21, 38}, {{0, 0, 70}, 18, 34}, {{0, 0, 590}, 18, 34}}, Obsidian,
           18);
    for (int J = 0; J < 10; ++J)
    {
        const double Z = 36 + J * 54;
        const Finish Tile = Finish(J % 3 == 0 ? 0x383951 : 0x394468, .74, .09);
        M.Loft({{{0, 0, Z}, 20, 37},
                {{0, 0, Z + 5}, 22, 38},
                {{0, 0, Z + 46}, 22, 38},
                {{0, 0, Z + 52}, 20, 37}},
               Tile, 12);
        M.Stem({0, 0, Z}, {0, 0, Z + 3}, 36, 36, Burnished, 18);
        for (int S : {-1, 1})
        {
            M.Block({-17, 22. * S, Z + 24}, {2, 4, 27}, Blue);
            M.Oval({-21, 20. * S, Z + 21}, {2, 2.8, 3.9}, Gold, 10);
        }
        if (J % 2 == 0)
            M.Oval({-25, 0, Z + 27}, {2, 4, 9}, Hot, 12);
    }
    M.Block({-20, 0, 290}, {4, 9, 284}, Burnished);
    M.Block({-24, 0, 290}, {2, 6, 284}, Blue);
    for (int S : {-1, 1})
    {
        M.Stem({-12, 31. * S, 25}, {-12, 31. * S, 574}, 6, 5, Stone, 12);
        M.Stem({-17, 31. * S, 38}, {-17, 31. * S, 571}, 1.7, 2, Gold, 11);
        M.HornCurve({-18, 26. * S, 12}, {-22, 31. * S, 50}, {-22, 36. * S, 82}, 9, Gold);
    }
    M.Loft({{{0, 0, .15}, 21, 42}, {{0, 0, 10}, 23, 42}, {{0, 0, 27}, 23, 41}, {{0, 0, 42}, 17, 34}}, Gold,
           16);
    M.Loft({{{0, 0, 8}, 24, 42}, {{0, 0, 23}, 24, 42}}, Burnished, 16);
    M.Loft({{{0, 0, 10}, 25, 42}, {{0, 0, 20}, 25, 42}}, Obsidian, 16);
    M.Loft({{{0, 0, 0}, 23, 42}, {{0, 0, 4}, 23, 42}}, Hot, 18);
    for (int I = -2; I <= 2; ++I)
        M.Oval({-24 + abs(I) * 2., I * 15., 15}, {3, 3, 3}, Gold, 11);
    M.Block({-26, 0, 23}, {4, 15, 15}, Gold, FRotator(0, 0, 45));
    M.Block({-30, 0, 23}, {3, 11, 11}, Obsidian, FRotator(0, 0, 45));
    M.Block({-33, 0, 23}, {2, 7, 7}, Finish(0xff5d21, .73, 0, 1.64), FRotator(0, 0, 45));
}

void Horizon(Mesh &M)
{
    // Sunset behind the air docks. A warm band sits directly on the flight line.
    for (int I = 0; I < 184; ++I)
    {
        const double T = I / 183.;
        Finish Paint(0xff9867, 1, 0, .68);
        const auto Sky = Finish(0x2466a3);
        Paint.Color = FMath::Lerp(Paint.Color, Sky.Color, float(FMath::SmoothStep(.42, .73, T)));
        const V P(6110, 0, -1520 + I * 17);
        M.Quad(P - Right * 3410, P + Right * 3410, P + Right * 3410 + Up * 18, P - Right * 3410 + Up * 18,
               Paint, Near);
    }
    M.Oval({5750, 1260, 279}, {51, 193, 193}, Finish(0xffdb81, .82, 0, 2.7), 50, true);
    FRandomStream Weather(63209);
    for (int J = 0; J < 17; ++J)
    {
        const V P(Weather.FRandRange(4690, 5190), Weather.FRandRange(-3000, 3000),
                  Weather.FRandRange(-340, 530));
        for (int K = -3; K <= 3; ++K)
        {
            const double H = 88 - 16 * abs(K);
            M.Oval(P + Up * Weather.FRandRange(-22, 14) + Right * 111 * K, {128, 203, H},
                   Finish(K % 2 ? 0xffddbb : 0xf6ded7, 1, 0, .62), 14, true);
        }
    }
    for (int Layer = 0; Layer < 3; ++Layer)
    {
        const double X = 4640 - 770 * Layer;
        auto Crest = [&](int I, int Depth) {
            const double S = I * 17.5 + Layer * 337 + Depth * 23;
            const double Peak =
                93 * sin(S * .00375) + 66 * sin(.0142 * S) + 38 * sin(S * .0211) + 18 * cos(S * .045);
            return V(X - Depth * 37, S - 3220 - Layer * 337,
                     (Peak - 111 * Layer + 49 - (Depth * 57. + Depth * Depth * 16.)) +
                         Weather.FRandRange(-12, 12));
        };
        TArray<V> Old;
        for (int I = 0; I < 355; ++I)
        {
            TArray<V> Section;
            for (int K = 0; K < 8; ++K)
                Section.Add(Crest(I, K));
            if (I)
                for (int K = 0; K < 7; ++K)
                {
                    const uint32 Edge = Layer == 0 ? 0xb8979c : Layer == 1 ? 0x907996 : 0x524d72;
                    const auto Paint = Finish(K == 0 && Layer < 2 ? 0xffccaf : Edge, .91, 0, .19);
                    M.Quad(Old[K], Section[K], Section[K + 1], Old[K + 1], Paint, Near);
                }
            Old = MoveTemp(Section);
        }
    }
}
void SkyKeep(Mesh &M, V P, double Radius, double Height, int Style)
{
    // Push the airborne keeps into the same cool haze as the mountain
    // layers. Reserve dark blue, bright brass and hard rims for obstacles.
    const Finish Wall(Style % 2 ? 0x977f89 : 0xa78f91, .91, 0, .32),
        Roof(Style % 2 ? 0x685883 : 0x536a88, .89, 0, .43), Trim(0xb59e8e, .87, .04, .34),
        Lantern(0xffdab0, .86, 0, .72);
    const V Top = P + Up * Height;
    M.Stem(P, Top, Radius, Radius * .89, Wall, 16);
    for (int J = 1; J < 4; ++J)
        M.Stem(Top - Up * J * 22, Top - Up * (J * 22 - 5), Radius, Radius, Trim, 16);
    for (int J : {-1, 1})
    {
        const V Q = Top + Near * Radius * .77 + Right * Radius * .47 * J;
        M.Block(Q - Up * 22, {5, 3.2, 11}, Lantern);
        M.Block(Q - Up * 54, {5, 2.6, 8}, Lantern);
    }
    M.Stem(Top - Up * 13, Top, Radius, Radius * 1.21, Trim, 16);
    const V Peak = Top + Up * (Radius * (2.2 + .54 * Style));
    M.Stem(Top, Peak, Radius * 1.46, 2, Roof, 14);
    M.Stem(Peak, Peak + Up * 32, 2.2, 1.4, Trim, 12);
    M.Oval(Peak + Up * 32, {4, 4, 4}, Lantern);
    M.Tri(Peak + Up * 29, Peak + Up * 14, Peak + V(0, -48, 17), Finish(0xab566b, .88, 0, .36), Near);
}
void Archipelago(Mesh &M, int Subject)
{
    FRandomStream Land(963 + Subject);
    const double R = Subject == 1 ? 166 : Subject == 2 ? 128 : 191;
    const Finish Cliff(0x797793, .89, 0, .37), Moss(0x71909d, .93, 0, .39),
        MeadowGreen(0x85a2a6, .93, 0, .37);
    M.Oval({0, 0, -23}, {97, R, 48}, Cliff, 26, true);
    for (int I = 0; I < 18; ++I)
    {
        const double A = I * 2 * UE_DOUBLE_PI / 18.;
        const V P(56 * cos(A), R * .78 * sin(A), -10 + Land.FRandRange(-19, 11));
        const double Length = Land.FRandRange(68, 145);
        M.Stem(P, P * .66 - Up * Length, Land.FRandRange(27, 53), 5,
               Finish(I % 2 ? 0x696e90 : 0x827c99, .94, 0, .39), 14);
        M.Oval(P + Up * 18, {39, 46, 27}, I % 3 ? Moss : MeadowGreen, 14, true);
        if (I % 4 == 0)
            M.Stem(P + Near * 15, P + Near * 14 - Up * Length, 2, 1, Gold);
    }
    M.Oval({0, 0, 16}, {89, R * .86, 31}, Moss, 29, true);
    for (int J = -8; J <= 8; J++)
    {
        const double U = J * .11;
        const V StoneCap(-92 + 58 * U * U, R * U, 10 + 6 * cos(11.4 * J));
        M.Oval(StoneCap, {16, 19, 17}, J % 3 ? Moss : MeadowGreen, 14, true);
        M.Oval(StoneCap + V(-4., 3, 10), {10, 15, 9}, MeadowGreen, 12, true);
    }
    if (Subject != 2)
    {
        const double DX = Subject ? 37. : -19.;
        M.Block({22, DX, 56}, {47, 68, 32}, Cliff);
        SkyKeep(M, {16, DX, 55}, 36., Subject ? 78. : 142., Subject);
        SkyKeep(M, {-15, DX - 56, 26}, 21., 108., 1);
        SkyKeep(M, {-31, DX + 59, 25}, 19., 78., 0);
        SkyKeep(M, {42, DX + 35, 43}, 22., 127., 0);
    }
    for (int J = 0; J < 18; ++J)
    {
        const V P(Land.FRandRange(-58, 62), Land.FRandRange(-R * .88, R * .88), 22);
        if (Subject != 2 && abs(P.Y) < 65)
            continue;
        const double H = Land.FRandRange(46, 101);
        M.Stem(P, P + Up * H, 4, 2, Burnished);
        for (int K = 0; K < 4; ++K)
        {
            const V Q = P + Up * (H * (.28 + .17 * K));
            M.Stem(Q, Q + Up * H * .43, (.22 - .03 * K) * H, 1,
                   Finish(K % 2 ? 0x5a758d : 0x66899c, .94, 0, .44), 14);
        }
    }
    // Drifting chips of the same rock under each keep. A split keel
    // and trailing creepers give the underside its own silhouette.
    for (int I = 0; I < 10; ++I)
    {
        const V P(Land.FRandRange(-47, 35), Land.FRandRange(-R * .83, R * .83), Land.FRandRange(-214, -115));
        const double Size = Land.FRandRange(3, 14);
        M.Stem(P, P - Up * Size * 1.9 + Right * Size * .34, Size, .77, Cliff, 8);
        M.Stem(P, P + Up * Size * .53, Size, Size * .5, 0x62576c, 8);
    }
    for (int I : {-1, 1})
    {
        V Bud(-53, I * R * .79, 15);
        for (int J = 0; J < (I > 0 ? 17 : 10); ++J)
        {
            V Stem = Bud + Right * (3.8 * sin(.74 * J)) - Up * 9.;
            M.Stem(Bud, Stem, 2.7, 2.3, Moss, 7);
            M.Stem(Bud, Stem + Right * (J % 2 ? 11 : -12) - Up * 6, 5., .2, J % 3 ? Moss : MeadowGreen, 8);
            Bud = Stem;
        }
    }
}
} // namespace

void AMeadowHUD::FlightScene()
{
    const auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *View = nullptr;
    const bool Active = Panel && Panel->TryGetObjectField(TEXT("board"), View) &&
                        (*View)->GetStringField(TEXT("kind")) == TEXT("FlappyBird");
    if (!Active)
    {
        if (InFlight)
        {
            PlayerOwner->SetViewTarget(RoadCamera);
            for (auto &Part : FlightParts)
                Part->SetVisibility(false);
        }
        InFlight = false;
        return;
    }
    const auto &Field = **View;
    if (!FlightCamera)
    {
        FlightCamera = GetWorld()->SpawnActor<ACameraActor>(Isles + Near * 1550, FRotator::ZeroRotator);
        auto *Lens = FlightCamera->GetCameraComponent();
        auto *Road = RoadCamera->GetCameraComponent();
        Lens->SetFieldOfView(38);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->PostProcessSettings = Road->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 1550;
        Lens->PostProcessSettings.DepthOfFieldFstop = 3.7;
        Lens->PostProcessSettings.BloomIntensity = .27;
        for (int I = 0; I < 7; ++I)
        {
            auto *Part = MakePart(I < 3);
            Part->SetLightingChannels(true, I < 3, false);
            Mesh Built(I < 3);
            if (I == 0)
                Bird(Built);
            else if (I == 1 || I == 2)
                Pinion(Built);
            else if (I == 3)
                Horizon(Built);
            else
                Archipelago(Built, I - 4);
            Built.Apply(Part, Surface);
            FlightParts.Add(Part);
        }
    }
    if (!InFlight)
    {
        for (auto &Part : FlightParts)
            Part->SetVisibility(true);
        PlayerOwner->SetViewTarget(FlightCamera);
        InFlight = true;
    }
    const double Travelled = Field.GetNumberField(TEXT("scroll"));
    FlightParts[3]->SetWorldLocation(Isles + Right * (-129 * sin(Travelled * .013)));
    for (int I = 0; I < 3; ++I)
    {
        const double X = 1180 - I * 260.;
        const double U = FMath::Fmod(2150. + I * 717. - FMath::Fmod(Travelled * 3.29, 2150.), 2150.) - 280.;
        FlightParts[4 + I]->SetWorldLocation(AtPixel(U, 510 + I * 46 + 16 * sin(Clock * .71 + I), X));
    }

    const double CW = 1420. / Field.GetNumberField(TEXT("w"));
    const double CH = 558. / Field.GetNumberField(TEXT("h"));
    const double X = 90 + (Field.GetNumberField(TEXT("x")) + 1) * CW;
    const double Y = 172 + (Field.GetNumberField(TEXT("y")) + .5) * CH;
    const double Pitch = FMath::Clamp(Field.GetNumberField(TEXT("velocity")) * 54., -26., 22.);
    const FQuat Torso = FRotator(0, 0, Pitch).Quaternion();
    const V BirdPos = AtPixel(X, Y, -4);
    const double ModelScale = Unit(-4) * CW / 28.;
    FlightParts[0]->SetWorldTransform(FTransform(Torso, BirdPos, V(ModelScale)));
    double WingPhase = Field.GetNumberField(TEXT("flap"));
    const double Beat =
        Field.GetBoolField(TEXT("waiting")) ? sin(Clock * 6.) : 1. - 2. * sin(UE_DOUBLE_PI * WingPhase);
    for (int S : {-1, 1})
    {
        auto *Wing = FlightParts[S < 0 ? 1 : 2].Get();
        const V Joint = BirdPos + Torso.RotateVector(V(11 * S, -4., 1.) * ModelScale);
        const FRotator Fold(24 + 12 * S * Beat, 0, -22 + 51 * Beat);
        Wing->SetWorldTransform(FTransform(Torso * Fold.Quaternion(), Joint, V(-S, 1, 1) * ModelScale));
    }
    const auto &Pipes = Field.GetArrayField(TEXT("gates"));
    const int First = 7;
    // Each gate pair has two spires and two small enamel insets. Reuse
    // the meshes when Quest retires a gate. Only the authoritative passed
    // bit turns its amber seals to jade.
    constexpr int PartsPerGate = 4;
    while (FlightParts.Num() < First + Pipes.Num() * PartsPerGate)
    {
        auto *Part = MakePart(true);
        Part->SetLightingChannels(true, true, false);
        Mesh Built;
        if ((FlightParts.Num() - First) % PartsPerGate < 2)
            GateSpire(Built);
        else
        {
            Built.Block({-36, 0, 23}, {1.5, 7.5, 7.5}, Jade, FRotator(0, 0, 45));
            Built.Block({-38, -1.5, 25}, {.8, 3, 3}, Finish(0xd8fff1, .83, 0, 1.63), FRotator(0, 0, 45));
        }
        Built.Apply(Part, Surface);
        FlightParts.Add(Part);
    }
    for (int I = First; I < FlightParts.Num(); ++I)
    {
        auto *Part = FlightParts[I].Get();
        const int PairIndex = (I - First) / PartsPerGate;
        const bool Inset = (I - First) % PartsPerGate >= 2;
        Part->SetVisibility(Pipes.IsValidIndex(PairIndex) &&
                            (!Inset || Pipes[PairIndex]->AsArray()[3]->AsBool()));
        if (!Part->IsVisible())
            continue;
        const auto &GateState = Pipes[PairIndex]->AsArray();
        const bool Above = (I - First) % 2 == 0;
        const double Position = 90 + CW * GateState[0]->AsNumber();
        const double Lip = 172 + CH * GateState[Above ? 1 : 2]->AsNumber();
        const double TowerScale = Unit(0) * CW * Field.GetNumberField(TEXT("gateWidth")) / 84.;
        Part->SetWorldTransform(
            FTransform(FRotator(0, 0, Above ? 0 : 180), AtPixel(Position, Lip), V(.45, 1., 1.) * TowerScale));
    }
}
