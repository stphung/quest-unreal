#include "Meadow.h"
#include "Preferences.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HavenKit.h"
#include "HavenMap.h"
#include "NiagaraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace Hearth
{
const V District(0, -45300, 0);
const Finish Brass(Grain::Bronze, 0xe39134), Shale(Grain::Rock, 0x41465a), Slate(Grain::Rock, 0x62788c),
    Iron(Grain::Iron, 0x343646), Stone(Grain::Rock, 0x928b82);
V Land(Trials::P Pin)
{
    return V((450 - Pin.Y) / sin(FMath::DegreesToRadians(Angle)), Pin.X - 800, 0);
}
// The village is viewed obliquely from the south. Keep the canopy
// broken into groups, with warmer branch tips facing the high sun.
void Pine(Mesh &M, V O, double S, int Seed, double Clearance)
{
    const double Lean = .084 * sin(3.81 * Seed);
    const V Axis = Z + East * Lean;
    const Finish Dye = Terra::Blend(0x143633, 0x528359, .44 + .16 * cos(1.23 * Seed)).As(Grain::Needles);
    // Choose once at planting time. Tall trees fill more of a room's view
    // even from the second row. Turning the camera mustn't change the crown.
    const bool Close = Clearance < 2.5 * S;
    const auto Detail = Close ? Terra::FirDetail::Forked : Terra::FirDetail::Stand;
    Terra::FirTree(M, O, Axis * S, Dye, Seed, Detail, Close ? .31 : .347, false, false);
}

// Stone flags are beveled along the direction of each path. The chipped
// corners and dark grout still read when a path is only twenty pixels wide.
void Paver(Mesh &M, V P, V Along, V Across, double X, double Y, Finish Dye)
{
    const double Key = P.X * .139 + P.Y * .083;
    M.Patch(9, 3, [&](int I, int J) -> Mesh::PatchSample {
        if (J == 2)
            return {P + Z * 2.61, Z, Dye.Shade(1.13)};
        const int K = I % 8;
        const double A = .21 + .14 * cos(3.6 * K + Key);
        const double B = .24 + .11 * sin(2.9 * K + Key);
        const double U = (K < 2 || K > 5 ? 1. : -1.) * (K == 1 || K == 2 || K == 5 || K == 6 ? 1. - A : 1.);
        const double W = (K < 4 ? -1. : 1.) * (K == 0 || K == 3 || K == 4 || K == 7 ? 1. - B : 1.);
        const V Corner = Along * (U * X) + Across * (W * Y);
        const V N = (Along * U + Across * W + Z * (J ? 5.6 : .76)).GetSafeNormal();
        return {P + Corner * (J ? .84 : 1.) + Z * (J ? 2.46 : .11), N, Dye.Shade(J ? 1.03 : .48)};
    });
}

void Lane(Mesh &M, V A, V B, FRandomStream &R)
{
    const V Run = B - A, Along = Run.GetSafeNormal(), Across = (Run ^ Z).GetSafeNormal();
    const int Steps = FMath::Max(1, FMath::RoundToInt(Run.Size() / 13.));
    auto At = [&](double T) { return A + Run * T + Across * (sin(Trials::Tau * T) * 5.); };
    // A dark bed of earth with a worn grassy edge visible behind the
    // stones. Its ends tuck under the circular foundations of both rooms.
    M.Patch(7, Steps + 1, [&](int I, int J) -> Mesh::PatchSample {
        const double T = J / double(Steps);
        const double Width = 18. + 1.11 * sin(.034 * Run.Y + J);
        const double Verge = FMath::SmoothStep(1.34, 3., FMath::Abs(I - 3.));
        const V P = At(T) + Across * ((I - 3) * Width / 3.) - Z * (Verge * 2.8);
        return {P, Z, Terra::Blend(0x614236, 0x43553c, Verge).As(Grain::Soil)};
    });
    for (int K = 0; K < Steps; ++K)
    {
        const V L = At(K / double(Steps)), Q = At((K + 1.) / Steps);
        const V Mid = (L + Q) * .5;
        if ((Mid - A).SizeSquared() < 52. * 52. || (Mid - B).SizeSquared() < 52. * 52.)
            continue;
        const V U = (Q - L).GetSafeNormal(), W = (U ^ Z).GetSafeNormal();
        const double H = (Q - L).Size() * .479;
        const Finish Stonework = Terra::Blend(0x756356, 0xb49670, R.FRandRange(.12, .86)).As(Grain::Stone);
        if (K % 3)
            Paver(M, Mid + W * R.FRandRange(-1.33, 1.33), U, W, H, R.FRandRange(8.6, 11.4), Stonework);
        else
            for (int S : {-1, 1})
                Paver(M, Mid + W * (5.4 * S), U, W, H, 5.11, Stonework.Shade(S > 0 ? .81 : 1.14));
    }
}

void Landscape(Mesh &M, const Trials::List &Rooms)
{
    // The split rails live on the ground mesh, outside Structure's scope.
    TGuardValue<bool> Cuts(M.FinishCuts, true);
    const int32 First = M.FirstVertex();
    FRandomStream R(3864), Trail(1742), Brush(3276);
    M.Block({0, 0, -28}, {766, 1060, 21}, Finish(Grain::Soil, 0x112d33));
    auto Nearest = [](V P) {
        double D = 1.e10;
        for (const auto &Node : Plot)
            D = FMath::Min(D, (P - Land(Node)).SizeSquared());
        return sqrt(D);
    };
    auto Turf = [](double X, double Y) {
        return -2.8 + 1.54 * cos(.019 * X) * sin(.024 * Y) + .56 * cos(.053 * Y - .032 * X);
    };
    // Near the buildings the grass has worn back into ochre. Deep cool
    // green shades the forest edge and the footings under the terraces.
    M.Patch(93, 89, [&](int I, int J) -> Mesh::PatchSample {
        const double X = (I - 46) * 14.6, Y = J * 15. - 902.;
        const V P(X, Y, Turf(X, Y));
        const double Distance = Nearest(P);
        const double Clearing = FMath::SmoothStep(59., 134., Distance);
        const double Edge = FMath::SmoothStep(118., 246., Distance);
        const double Sun = .43 + .15 * cos(Y * .019) * sin(X * .011) + .22 * cos(X * .032 + Y * .01) +
                           .13 * sin(Y * .051 + X * .042) + .072 * cos(.089 * Y - .037 * X);
        Finish Grass = Terra::Blend(0x25463c, 0x77964b, Sun);
        Grass = Terra::Blend(0x605339, Grass, .43 + .57 * Clearing);
        Grass = Terra::Blend(Grass, 0x192f32, Edge * .86);
        const V Normal(Turf(X - .5, Y) - Turf(X + .5, Y), Turf(X, Y - .5) - Turf(X, Y + .5), 1.);
        Grass = Grass.As(Grain::Grass);
        Grass.RepeatScale = 2.4f;
        return {P, Normal.GetSafeNormal(), Grass.Shade(.62 + .38 * FMath::SmoothStep(54., 83., Distance))};
    });
    TArray<TPair<V, V>> Roads;
    for (int I = 0; I < Rooms.Num() && I < Count; I++)
    {
        const auto View = Rooms[I]->AsObject();
        const V P = Land(Plot[I]);
        // Carry the terrace down to the slope. Individual footing stones
        // sit just proud of the bank, with their low edges buried in turf.
        M.Stem(P - Z * 6, P + Z * 2, 66, 57, Hue::Soil, 48, true);
        const Drum Bank{Side(P - Z * 5.), 65., 57., 7.};
        const double Span = Turn * Bank.Mean() / 32.;
        for (int J = 0; J < 32; ++J)
        {
            const double Key = I * 32. + J, Start = (J + .37 * I) * Span;
            const Finish Foot = Terra::Blend(Shale, Stone, .31 + Vary(Key, .16));
            Block(M, Bank, Start + .17, Start + Span - .17, 0., 7. + Vary(Key, .34), 1.6, Foot, Key);
        }
        for (auto &Link : View->GetArrayField(TEXT("parents")))
        {
            const int Previous = Link->AsNumber();
            if (Previous < 0 || Previous >= Count)
                continue;
            const V From = Land(Plot[Previous]);
            Roads.Emplace(From, P);
            Lane(M, From, P, Trail);
        }
    }
    auto Roadside = [&](V O, double Gap) {
        for (const auto &Track : Roads)
            if (FMath::PointDistToSegment(O, Track.Key, Track.Value) < Gap)
                return true;
        return false;
    };
    // Low split rails pick out the edges of the clearing. Place them
    // beyond the engraved room labels and keep every route unobstructed.
    auto Rail = [&](Trials::P A, Trials::P B, int Phase) {
        const V Begin = Land(A), End = Land(B);
        const V Side = ((End - Begin) ^ Z).GetSafeNormal();
        V Last;
        bool HasPost = false;
        for (int I = 0; I < 5; ++I)
        {
            const double T = I / 4., Wobble = sin(Phase + 3.7 * I);
            V Foot = FMath::Lerp(Begin, End, T) + Side * (8. * sin(T * UE_DOUBLE_PI) + Wobble);
            if (Roadside(Foot, 28.) || Nearest(Foot) < 95.)
            {
                HasPost = false;
                continue;
            }
            Foot.Z = Turf(Foot.X, Foot.Y) - 1.4;
            const V Cap = Foot + Z * (18. + Wobble * 2.3) + East * Wobble;
            const Finish Bark(Grain::Bark, 0x5c3d2d), Cut(Grain::Wood, 0x9f7646);
            Pole(M, Foot, Cap, 3.6, 2.87, Bark, 12);
            M.Stem(Cap, Cap + Z * .5, 2.9, 2.55, Cut, 12, true);
            M.Stem(Cap - Z * 2.4, Cap - Z * .8, 3.27, 3.17, Iron, 12, true);
            if (HasPost)
                for (double H : {7., 14.})
                {
                    const V Lift = Z * H;
                    Timber(M, Last + Lift, Foot + Lift, Side, 1.55, 1.9, H < 10. ? Hue::Oak : Cut, I + H);
                    M.Oval(Foot + Lift + Side * 3.1, V(.76), Brass, 6, true);
                }
            if (!I)
            {
                const Finish Glass(Grain::Crystal, 0xffad45, -1, -1, 1.13);
                Lathe(M, Cap, Z, {{3., 0., Iron}, {4.6, 2., Iron}, {4.6, 3., Brass}, {3.5, 3., Glass},
                                  {3.9, 11., Glass}, {5.5, 11., Brass}, {5.5, 12., Iron}, {1., 16., Iron}, {0., 18., Brass}}, 12);
                for (const V &N : {South, East, -South, -East})
                    M.Stem(Cap + N * 3.6 + Z * 3., Cap + N * 4. + Z * 11., .47, .47, Iron, 6, true);
            }
            Terra::Outcrop(M, Foot + Side * 5., {6., 8., 4.}, Slate, .53);
            Last = Foot;
            HasPost = true;
        }
    };
    Rail({139., 283.}, {227., 216.}, 1);
    Rail({733., 172.}, {821., 184.}, 2);
    Rail({841., 194.}, {912., 251.}, 4);
    Rail({969., 584.}, {901., 681.}, 5);
    Rail({115., 590.}, {208., 669.}, 7);
    for (int I = 0; I < 384; ++I)
    {
        const double U = R.FRandRange(-42., 1120.), VY = R.FRandRange(-36., 953.);
        V O = Land({U, VY});
        const double Near = Nearest(O);
        const bool Far = U < 51. || U > 1013. || VY < 117. || VY > 812.;
        const double Height = Far ? R.FRandRange(68., 134.) : R.FRandRange(35., 69.);
        if ((Far && Near > 146.) || (Near > 116. && I % 6 == 0 && !Roadside(O, 43.)))
            Pine(M, O - Z * 4., Height, I, Near);
        else if (Near > 84. && I % 3 == 0 && !Roadside(O, 29.))
        {
            const double W = R.FRandRange(5., 15.);
            const Finish Rock = Terra::Blend(Shale, Stone, R.FRandRange(.14, .57));
            Terra::Outcrop(M, O - Z * 4., V(1.02, 1.27, .94) * W, Rock, .52);
            Terra::Outcrop(M, O + V(-.48, 1.13, -.1) * W - Z * 3., V(.73, .68, .58) * W, Rock, .36);
        }
    }
    // Seed clumps beside the worn part of each path. Follow the paving bend,
    // keeping the tread and the terraces clear.
    for (const auto &Track : Roads)
    {
        const V Run = Track.Value - Track.Key, Side = (Run ^ Z).GetSafeNormal();
        for (int J = 0; J < Run.Size() / 4.; ++J)
        {
            const double T = Chance(J + Track.Key.Y), Sign = J % 2 ? 1. : -1.;
            V P = Track.Key + Run * T + Side * (5. * sin(Turn * T) + Sign * (14. + 7. * Chance(J * 3.)));
            if (Nearest(P) < 64.)
                continue;
            P.Z = Turf(P.X, P.Y);
            if (J % 4)
                Tuft(M, P, 3. + Chance(J) * 4., Tint(Finish(Grain::Grass, 0x87a04c), J, .3), J);
            else
                M.Oval(P, V(2.1, 2.7, 1.6) * (.65 + Chance(J)), Tint(Stone, J), 5, true);
        }
    }
    for (int I = 0; I < 457; ++I)
    {
        const double X = Brush.FRandRange(-487., 478.), Y = Brush.FRandRange(-818., 284.);
        const V P(X, Y, Turf(X, Y) - 1.);
        if (Nearest(P) < 69. || Roadside(P, 22.))
            continue;
        const double H = Brush.FRandRange(5., 13.);
        const Finish Moss = Terra::Blend(0x4f7738, 0x98ae43, Brush.FRandRange(.06, .93)).As(Grain::Leaf);
        const double Heading = I * 4.1;
        for (int K = 0; K < 6; ++K)
        {
            const double A = Heading + K * 2.4;
            const V Out(cos(A), sin(A), 0.);
            const V Axis = Out * (.78 * H) + Z * H * (.44 + .28 * cos(K * 3.49));
            Terra::Broadleaf(M, P, Axis, H * .14, H * .08, Moss);
        }
        if (I % 7 == 1)
        {
            // Pockets of meadow flowers, small enough to stay subordinate
            // to the room gems even at the edge of the dark wood.
            const Finish Bloom(Grain::Leaf, I % 3 == 0 ? 0xaf8cc6 : I % 3 == 1 ? 0xffbd50 : 0xe2cca6, .89, 0., .26);
            for (int J = 0; J < 4; ++J)
            {
                const double A = Heading + J * 2.41, Reach = J * 2.91;
                const V Root = P + V(cos(A), sin(A), 0.) * Reach;
                const V Head = Root + V(.7, cos(A), .72 * H + 2.3 * sin(A));
                M.Tri(Root - East * 1.3, Root + East * 1.3, Head, Moss, South);
                for (int K = 0; K < 5; ++K)
                {
                    const double Petal = A + K * Turn / 5.;
                    Terra::Broadleaf(M, Head, V(cos(Petal), sin(Petal), .4) * 2.6, .87, .22, Bloom.Shade(.79 + .13 * J));
                }
                M.Oval(Head + Z * .58, {.86, .86, .69}, Finish(Grain::Leaf, 0xffbb36), 6, true);
            }
        }
    }
    M.ScaleFinish(First, 1. / 7.5);
}

// The shared sea material reads foam, reflected light, shadow and translucency
// from RGBA. Bake the shore and moorings once when the dock changes tier.
void VillageDetails::AddWater(UProceduralMeshComponent *Part) const
{
    constexpr int Sides = 112, Rings = 36;
    TArray<V> Points, Normals;
    TArray<int32> Triangles;
    TArray<FVector2D> Drift;
    TArray<FColor> Dyes;
    TArray<FProcMeshTangent> Tangents;
    auto Point = [&](V P) {
        const double R = P.Size2D();
        const double Shore = FMath::SmoothStep(32., 49., R);
        const V Local = P - Boat;
        const double Hull = FMath::Sqrt(FMath::Square((Local | Keel) * .4) + FMath::Square(Local | (Keel ^ Z))) - 6.;
        double Gap = FMath::Max(0., Hull);
        for (const V &Pile : Piles)
            Gap = FMath::Min(Gap, FMath::Max(0., V::Dist2D(Pile, P) - 1.65));
        const double Wake = FMath::Exp(-.30 * Gap);
        const double Ripple = Wake * cos(Gap * 2.2);
        const double Edge = FMath::SmoothStep(45., 49., R);
        const double Shade = FMath::Max(Wake, FMath::SmoothStep(0., 17., P.X) * (1. - FMath::SmoothStep(21., 48., FMath::Abs(P.Y - 13.))));
        const double Caustic = .5 + .25 * sin(.39 * P.X + .46 * P.Y) + .25 * cos(.71 * P.X - .12 * P.Y);
        const double Foam = (.52 * Edge + .62 * Wake) * (.65 + .35 * Caustic);
        const double Light = (.22 + .22 * Shore + .31 * Ripple) * (.7 + .3 * Caustic) * (1. - .73 * Shade);
        Dyes.Add(FLinearColor(Foam, Light, Shade, .36 + .28 * Shore + .18 * Ripple).GetClamped().ToFColor(false));
        Points.Add(P + Z * (6.6 + .16 * Ripple + .05 * sin(P.X + .27 * P.Y)));
        const double Slope = .08 * cos(P.X + .27 * P.Y);
        Normals.Add((Z - V(Slope, Slope * .27, 0.) - P.GetSafeNormal2D() * (.08 * Edge)).GetSafeNormal());
        Tangents.Emplace(1.f, 0.f, 0.f);
        // Rest is world position minus drift. Restore the full-size ripple scale.
        Drift.Emplace(-6.5 * P.X, -6.5 * P.Y);
    };
    Point(V::ZeroVector);
    for (int J = 1; J <= Rings; ++J)
        for (int I = 0; I < Sides; ++I)
        {
            const double A = Turn * I / Sides;
            Point(V(cos(A), sin(A), 0.) * (49.5 * J / Rings));
            const int Here = 1 + (J - 1) * Sides + I, Next = Here + 1 - (I + 1 == Sides ? Sides : 0);
            if (J == 1)
                Triangles.Append({0, Next, Here});
            else
                Triangles.Append({Here - Sides, Next, Here, Here - Sides, Next - Sides, Next});
        }
    Part->CreateMeshSection(1, Points, Triangles, Normals, Drift, {}, {}, {}, Dyes, Tangents, false);
    auto *Sea = QuestAssets::Startup<UMaterialInterface>(Part->GetWorld(), TEXT("/Game/M_Sea.M_Sea"));
    if (!ensure(Sea))
        return;
    auto *Pond = Part->CreateDynamicMaterialInstance(1, Sea);
    Pond->SetVectorParameterValue(TEXT("Deep"), FLinearColor(.012f, .083f, .13f));
    Pond->SetVectorParameterValue(TEXT("Glass"), FLinearColor(.09f, .56f, .53f));
    Pond->SetVectorParameterValue(TEXT("Below"), FLinearColor(.12f, .72f, .81f));
    Pond->SetVectorParameterValue(TEXT("Sun"), FLinearColor(.78f, .14f, .6f));
    Pond->SetVectorParameterValue(TEXT("Light"), FLinearColor(1.f, .87f, .72f));
    Pond->SetScalarParameterValue(TEXT("Chop"), .32f);
}

#if !UE_BUILD_SHIPPING
Doorstep &Caller()
{
    static Doorstep Now;
    return Now;
}
#endif
} // namespace Hearth

void AMeadowHUD::HavenScene()
{
    using namespace Hearth;
    const auto Panel = Run.Object(TEXT("panel"));
    const Trials::View *State = nullptr;
    const Trials::List *Rooms = nullptr;
    const bool Active = Panel && Panel->TryGetObjectField(TEXT("haven"), State) &&
                        (*State)->TryGetArrayField(TEXT("rooms"), Rooms) && Rooms->Num() == Count;
    if (!Active)
    {
        if (AtHome)
        {
            if (!InFlight && !ShrineMotion.Open && !AtDeep)
                SwitchSetCamera(RoadCamera);
            for (auto &Part : HomeParts)
                Part->SetVisibility(false);
            SampleVents({}, FQuat::Identity);
            HomeFlames->SetVisibility(false);
            HomeLight->SetVisibility(false);
        }
        AtHome = false;
        return;
    }
    if (!HomeCamera)
    {
        const FRotator Pitch(-Angle, 0, 0);
        HomeCamera = GetWorld()->SpawnActor<ACameraActor>(District - Pitch.Vector() * 1150., Pitch);
        auto *Lens = HomeCamera->GetCameraComponent();
        Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
        Lens->bConstrainAspectRatio = true;
        Lens->SetAspectRatio(16.f / 9);
        Lens->SetOrthoWidth(1600.f);
        Lens->SetAutoCalculateOrthoPlanes(false);
        Lens->SetOrthoNearClipPlane(8);
        Lens->SetOrthoFarClipPlane(2450);
        Lens->PostProcessSettings = RoadCamera->GetCameraComponent()->PostProcessSettings;
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = 0;
        Lens->PostProcessSettings.BloomIntensity = .29;
        HomeLight = NewObject<UPointLightComponent>(Stage);
        HomeLight->SetMobility(EComponentMobility::Movable);
        HomeLight->SetCastShadows(false);
        HomeLight->SetSourceRadius(42);
        HomeLight->SetAttenuationRadius(218);
        HomeLight->RegisterComponent();
        HomeParts.Add(MakePart(false));
        Mesh Base(false);
        Landscape(Base, *Rooms);
        Base.Apply(HomeParts[0], Surface);
        HomeParts[0]->SetWorldLocation(District);
        HomeTiers.Init(-1, Count);
        HomeTimes.Init(-20.f, Count);
        // The same material as in the scenes, with nothing left to imagine.
        auto *Coat = QuestAssets::Startup<UMaterialInterface>(GetWorld(), TEXT("/Game/M_Vision.M_Vision"));
        for (int I = 0; I < Count; ++I)
        {
            HomeParts.Add(MakePart());
            auto *Own = UMaterialInstanceDynamic::Create(Coat, this);
            Own->SetScalarParameterValue(TEXT("Dream"), 0.f);
            Own->SetScalarParameterValue(TEXT("Height"), 100000.f);
            Own->SetScalarParameterValue(TEXT("Lamps"), 1.f);
            HomeCoats.Add(Own);
        }
        HomeVents.SetNum(Count);
        HomeFlames = MakePart(false);
        HomeFlames->SetWorldLocation(District);
        HomeAir->SetWorldLocation(District);
    }
    if (!AtHome)
    {
        for (auto &Part : HomeParts)
            Part->SetVisibility(true);
        HomeFlames->SetVisibility(true);
        HomeLight->SetVisibility(true);
        SwitchSetCamera(HomeCamera);
    }
    Mesh Fires(false);
    TArray<VentCue> Sources;
    const bool Calm = QuestPreferences::ReducedMotion();
    const float PreviousWind = HomeWind.Previous(Clock, !AtHome);
    const FRotationMatrix Frame(HomeCamera->GetActorRotation());
    for (int I = 0; I < Count; ++I)
    {
        const auto Room = (*Rooms)[I]->AsObject();
        int Tier = Room->GetIntegerField(TEXT("tier"));
#if !UE_BUILD_SHIPPING
        if (Caller().Tier >= 0)
            Room->SetNumberField(TEXT("tier"), Tier = Caller().Tier);
#endif
        auto *Part = HomeParts[I + 1].Get();
        const bool Rebuilt = Tier != HomeTiers[I];
        if (Rebuilt)
        {
            Mesh HallGeometry(false);
            HomeVents[I].Reset();
            VillageDetails Map;
            Structure(HallGeometry, Room, &HomeVents[I], &Map);
            HallGeometry.Apply(Part, HomeCoats[I]);
            if (!Map.Piles.IsEmpty())
                Map.AddWater(Part);
            if (AtHome && Tier > HomeTiers[I])
                HomeTimes[I] = Clock;
            HomeTiers[I] = Tier;
        }
        const double T = Trials::Smooth((Clock - HomeTimes[I]) / .48);
        const double Size = Tier > 0 ? 1. : Room->GetBoolField(TEXT("unlocked")) ? .88 : .77;
        const V O = District + Land(Plot[I]);
        // The vents sit on the building even while a new tier springs up.
        const V RoomScale(Size, Size, Size * (.56 + .44 * T + .24 * sin(T * UE_DOUBLE_PI)));
        Part->SetWorldTransform(FTransform(FQuat::Identity, O, RoomScale));
        HomeCoats[I]->SetScalarParameterValue(TEXT("PreviousBreezeSeconds"), Rebuilt ? Clock : PreviousWind);
        HomeCoats[I]->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
        if (Tier > 0 && Part->GetNumSections() > 1)
            if (auto *Pond = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(1)))
            {
                Pond->SetVectorParameterValue(TEXT("Origin"), FLinearColor(O.X, O.Y, O.Z));
                Pond->SetScalarParameterValue(TEXT("BreezeSeconds"), Calm ? 0.f : Clock * .48f);
            }
        const FTransform Here(FQuat::Identity, Land(Plot[I]), RoomScale);
        for (const Vent &From : HomeVents[I])
        {
            const bool IsFire = From.Kind == Vent::EKind::Fire || From.Kind == Vent::EKind::Forge;
            const VentCue Cue(From, Here, Calm && IsFire ? 0. : Clock, T);
            Cue.Illuminate(Fires, Frame.GetUnitAxis(EAxis::Y), Frame.GetUnitAxis(EAxis::Z));
            if (Cue.Emits())
                Sources.Add(Cue);
        }
        if (Room->GetBoolField(TEXT("selected")))
        {
            HomeLight->SetWorldLocation(O + V(-72, -27, 115));
            HomeLight->SetIntensity((I == 13 ? 1870 : 3580) + 120 * sin(Clock * 4) + 5300 * (1 - T));
            HomeLight->SetLightColor(Room->GetBoolField(TEXT("unlocked")) ? FLinearColor(1, .69, .34)
                                                                          : FLinearColor(.46, .73, 1.));
        }
    }
    SampleVents(Sources, HomeCamera->GetActorQuat());
    Fires.Apply(HomeFlames, Haze, WorldFire);
    AtHome = true;
#if !UE_BUILD_SHIPPING
    auto *Lens = HomeCamera->GetCameraComponent();
    const Doorstep &Now = Caller();
    const bool Near = Now.Room >= 0 && Now.Room < Count;
    const FRotator Sight(-(Near ? Now.Pitch : Angle), Near ? Now.Heading : 0., 0.);
    const V Seen = Near ? District + Land(Plot[Now.Room]) + V(0, 0, 56) : District;
    HomeCamera->SetActorLocationAndRotation(Seen - Sight.Vector() * (Near ? Now.Reach : 1150.), Sight);
    Lens->SetProjectionMode(Near ? ECameraProjectionMode::Perspective : ECameraProjectionMode::Orthographic);
    Lens->SetFieldOfView(50.f);
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
#include "GameplayAssetTests.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestHavenSurfaces, "Quest.Environment.HavenSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestHavenSurfaces::RunTest(const FString &Parameters)
{
    using namespace Hearth;
    FTestWorldWrapper World;
    if (!QuestAssets::PrimeTestWorld(World, *this))
        return false;
    auto *Part = NewObject<UProceduralMeshComponent>(World.GetTestWorld());
    // The saved parent can pass Data Validation while a runtime builder still
    // supplies plain paint or invalid positions. Read what the GPU will use.
    auto Inspect = [&](const FString &Name, Mesh &Made) {
        Made.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        TSet<Grain> Found;
        if (!TestNotNull(Name, Section))
            return Found;
        int32 Invalid = 0, Mixed = 0, Metals = 0;
        const auto &Vertices = Section->ProcVertexBuffer;
        const auto &Faces = Section->ProcIndexBuffer;
        for (const auto &P : Vertices)
        {
            const auto Kind = Grain(P.Color.A);
            Found.Add(Kind);
            Metals += (Meadow::Profile(Kind).Metal > .5f) != (P.UV0.Y > .5);
            Invalid += Kind >= Grain::Count || !(P.UV1.Y < 0.) || P.Position.ContainsNaN() || P.Normal.ContainsNaN() ||
                       P.UV0.ContainsNaN() || P.UV1.ContainsNaN() || P.UV2.ContainsNaN() || P.UV3.ContainsNaN();
        }
        for (int32 I = 0; I + 2 < Faces.Num(); I += 3)
        {
            const uint8 Kind = Vertices[Faces[I]].Color.A;
            Mixed += Vertices[Faces[I + 1]].Color.A != Kind || Vertices[Faces[I + 2]].Color.A != Kind;
        }
        TestEqual(Name + TEXT(" vertices with missing finishes or non-finite geometry"), Invalid, 0);
        TestEqual(Name + TEXT(" triangles crossing finish IDs"), Mixed, 0);
        TestEqual(Name + TEXT(" vertices with the wrong metallic response"), Metals, 0);
        return Found;
    };

    // A cut end must sample the same piece of timber as the long faces.
    // Use an oblique axis so default world Z cannot pass on an upright post.
    const V Foot(14., -21., 6.), Head(36., 11., 19.);
    const V Along = (Head - Foot).GetSafeNormal();
    auto CheckGrain = [&](const TCHAR *Name, Mesh &Made) {
        const auto Found = Inspect(Name, Made);
        if (!TestTrue(Name, Found.Contains(Grain::Wood)))
            return;
        int32 Wrong = 0;
        for (const auto &P : Part->GetProcMeshSection(0)->ProcVertexBuffer)
            if (P.Color.A == uint8(Grain::Wood))
                Wrong += !FMath::IsNearlyEqual(P.UV3.X, P.Position | Along, .0001);
        TestEqual(FString(Name) + TEXT(" vertices across the grain"), Wrong, 0);
    };
    Mesh Brace(false), Post(false), Seat(false);
    Brace.FinishCuts = Post.FinishCuts = Seat.FinishCuts = true;
    Timber(Brace, Foot, Head, Z, 1.5, 2., Hue::Oak);
    Pole(Post, Foot, Head, 1.5, 1., Hue::Oak);
    Chunk(Seat, Side(Foot, Along, (Along ^ Z).GetSafeNormal()), 2., .6, 5., Hue::Timber, 3.);
    CheckGrain(TEXT("Haven brace"), Brace);
    CheckGrain(TEXT("Haven post"), Post);
    CheckGrain(TEXT("Haven seat"), Seat);

    // Turned shafts and hewn braces use different vertex layouts.
    for (bool Smooth : {false, true})
    {
        Mesh Shaft(false);
        Shaft.FinishCuts = true;
        Shaft.Stem(Foot, Head, 1.5, 1., Hue::Oak, 8, Smooth);
        CheckGrain(Smooth ? TEXT("Turned handle") : TEXT("Hewn handle"), Shaft);
    }

    // A colour borrowed from a banner must not turn a structural part into cloth.
    // Check opposite faces, including the mortar behind the raised blocks.
    for (int Hand : {-1, 1})
    {
        Mesh Wall(false);
        Wall.FinishCuts = true;
        const Side Face = Side(Foot, South * Hand).Spin(31.);
        Masonry(Wall, Face, -24., 24., 0., 29., 6., 9., 1.5, Hue::Stone, 3., {{-6., 6., 0., 19.}});
        Door(Wall, Face.At(0., 0., 1.4), 11.5, 19.5, Hue::Teal, Hue::Stone, Hue::Copper, 62.);
        Pane Light;
        Light.Shutters = true;
        Light.Trim = Hue::Cream;
        Light.Shutter = Hue::Crimson;
        Window(Wall, Face.At(15., 8., 1.), Light, 86., Palette{true});
        const auto Roles = Inspect(TEXT("Painted joinery"), Wall);
        TestFalse(TEXT("No linen in boards, shutters or trim"), Roles.Contains(Grain::Linen));
        TestTrue(TEXT("Timber, straps and fittings"), Roles.Contains(Grain::Wood) &&
                 Roles.Contains(Grain::Iron) && Roles.Contains(Grain::Bronze));
        bool Mortar = false, Raised = false;
        int32 Shifted = 0;
        for (const auto &P : Part->GetProcMeshSection(0)->ProcVertexBuffer)
            if (P.Color.A == uint8(Grain::Stone))
            {
                const double Depth = (P.Position - Foot) | Face.Out;
                Mortar |= Depth < -.1 && FMath::IsNearlyZero(P.Position.Z - Foot.Z, .001);
                Raised |= Depth > .5;
                Shifted += !V(P.UV2.X, P.UV2.Y, P.UV3.X).Equals(P.Position, .0001);
            }
        TestTrue(TEXT("Continuous mortar at the foot and raised stone"), Mortar && Raised);
        TestEqual(TEXT("Masonry projection stays continuous"), Shifted, 0);
    }

    Mesh Thatch(false);
    Thatch.FinishCuts = true;
    Tiles(Thatch, [&](double U, double T, double D) { return V(U, T * 32., T * 24. + D); },
          [](double) { return TPair<double, double>(-12., 12.); }, [](double) { return 3.1; },
          Tiling{}, Hue::Straw.As(Grain::Bark), 61.);
    const auto Roof = Inspect(TEXT("Bedroom thatch"), Thatch);
    TestTrue(TEXT("Thatch keeps its fibrous finish"), Roof.Contains(Grain::Bark) && !Roof.Contains(Grain::Stone));

    // A joint in a turned fitting runs around the post at one height. A
    // per-triangle majority gives the two halves of each quad different metals.
    Mesh Cuff(false);
    Cuff.FinishCuts = true;
    Lathe(Cuff, V::ZeroVector, Z, {{3., 0., Hue::Oak}, {4., 2., Hue::Iron}, {4., 4., Hue::Iron}}, 12);
    const auto CuffKinds = Inspect(TEXT("Turned iron cuff"), Cuff);
    TestTrue(TEXT("Both sides of the joint"), CuffKinds.Contains(Grain::Wood) && CuffKinds.Contains(Grain::Iron));
    for (const auto &P : Part->GetProcMeshSection(0)->ProcVertexBuffer)
        if (!TestTrue(TEXT("A whole ring at the joint"), P.Color.A == uint8(Grain::Iron) ?
                      P.Position.Z >= 1. : P.Position.Z <= 1.))
            break;

    Mesh Banner(false);
    Banner.FinishCuts = true;
    Drape(Banner, Side(V::ZeroVector), 12., 29., Hue::Azure, Crest::Crown);
    const auto BannerKinds = Inspect(TEXT("Hanging standard"), Banner);
    TestTrue(TEXT("Satin, bound edges and gold finials"), BannerKinds.Contains(Grain::Satin) &&
             BannerKinds.Contains(Grain::Braid) && BannerKinds.Contains(Grain::Gold));
    for (const auto &P : Part->GetProcMeshSection(0)->ProcVertexBuffer)
        if (!TestTrue(TEXT("No gold plate on the hanging cloth"),
                      P.Position.Z > -1. || P.Color.A != uint8(Grain::Gold)))
            break;

    auto HasProfile = [](const FProcMeshVertex &P, Grain Kind) {
        const auto Expected = Meadow::Profile(Kind);
        return P.Color.A == uint8(Kind) && FMath::Abs(P.UV0.X - Expected.Roughness) < .001 &&
               FMath::Abs(P.UV0.Y - Expected.Metal) < .001 && FMath::Abs(P.UV1.Y * 7.5 + Expected.RepeatCm) < .001;
    };
    auto CheckRoof = [&](const FString &Name, const auto &Room, Grain Kind, int32 VertexCount, auto OnRoof) {
        auto Read = [&](Grain Expected) {
            TArray<FColor> Dyes;
            const auto *Section = Part->GetProcMeshSection(0);
            if (!TestNotNull(Name, Section))
                return Dyes;
            int32 Wrong = 0;
            for (const auto &P : Section->ProcVertexBuffer)
                if (OnRoof(P.Position))
                {
                    Dyes.Emplace(P.Color.R, P.Color.G, P.Color.B);
                    Wrong += !HasProfile(P, Expected);
                }
            TestEqual(Name + TEXT(" roof vertices"), Dyes.Num(), VertexCount);
            TestEqual(Name + TEXT(" incorrect roof profiles"), Wrong, 0);
            return Dyes;
        };
        const auto VillageDyes = Read(Kind);
        Mesh Discovery(false);
        Structure(Discovery, Room);
        Discovery.Apply(Part, nullptr);
        TestTrue(Name + TEXT(" keeps the discovery dye"), VillageDyes == Read(Grain::Linen));
    };

    const TCHAR *Names[] = {TEXT("Hearthstone"), TEXT("Armory"), TEXT("TrainingYard"), TEXT("TrophyHall"),
                            TEXT("Watchtower"), TEXT("AlchemyLab"), TEXT("WarRoom"), TEXT("Bedroom"),
                            TEXT("Garden"), TEXT("Library"), TEXT("FishingDock"), TEXT("Workshop"),
                            TEXT("Vault"), TEXT("StormForge")};
    static_assert(UE_ARRAY_COUNT(Names) == Count);
    Trials::List Rooms;
    for (const TCHAR *Id : Names)
    {
        auto Room = MakeShared<FJsonObject>();
        Room->SetStringField(TEXT("id"), Id);
        Trials::List Parents;
        if (Rooms.Num())
            Parents.Add(MakeShared<FJsonValueNumber>(Rooms.Num() - 1));
        Room->SetArrayField(TEXT("parents"), Parents);
        Rooms.Add(MakeShared<FJsonValueObject>(Room));
        const bool Dock = FString(Id) == TEXT("FishingDock");
        const int MaxTier = Dock ? 4 : FString(Id) == TEXT("StormForge") ? 1 : 3;
        for (int Tier = MaxTier; Tier >= 0; --Tier)
        {
            const FString Name = FString::Printf(TEXT("%s tier %d"), Id, Tier);
            Room->SetNumberField(TEXT("tier"), Tier);
            Mesh Made(false);
            VillageDetails Map;
            TArray<Vent> Vents;
            Structure(Made, Room, &Vents, &Map);
            const FString RoomId(Id);
            const bool Pair = RoomId == TEXT("Hearthstone") || RoomId == TEXT("AlchemyLab");
            const bool Single = RoomId == TEXT("Armory") || RoomId == TEXT("Bedroom") ||
                                RoomId == TEXT("Workshop") || RoomId == TEXT("StormForge");
            int32 Sources = 0;
            for (const auto &From : Vents)
                Sources += VentCue(From, FTransform::Identity, 0., 1.).Emits();
            TestEqual(Name + TEXT(" particle sources"), Sources, Tier == 0 ? 0 : Pair ? 2 : Single ? 1 : 0);
            const auto Found = Inspect(Name, Made);
            if (RoomId == TEXT("WarRoom"))
            {
                TestTrue(Name + TEXT(" map candle wax"), Found.Contains(Grain::Bone));
                TestEqual(Name + TEXT(" rawhide drum head"), Found.Contains(Grain::Rawhide), Tier >= 3);
            }
            if (RoomId == TEXT("Garden"))
                TestFalse(Name + TEXT(" timber gate and fence use no linen"), Found.Contains(Grain::Linen));
            TestTrue(Name + TEXT(" masonry"), Found.Contains(Grain::Stone));
            TestEqual(Name + TEXT(" live pond"), !Map.Piles.IsEmpty(), Dock && Tier > 0);
            if (Dock)
            {
                TestTrue(Name + TEXT(" moorings, canvas and hardware"),
                         Found.Contains(Grain::Cord) && Found.Contains(Grain::Canvas) && Found.Contains(Grain::Iron));
                if (Tier > 0)
                {
                    Map.AddWater(Part);
                    const auto *Water = Part->GetProcMeshSection(1);
                    TestTrue(Name + TEXT(" shared water surface"), Water && Water->ProcIndexBuffer.Num() > 0 &&
                             Part->GetMaterial(1) && Part->GetMaterial(1)->GetMaterial()->GetFName() == TEXT("M_Sea"));
                }
                else
                    TestTrue(Name + TEXT(" still plan"), Found.Contains(Grain::Water) &&
                             (!Part->GetProcMeshSection(1) || Part->GetProcMeshSection(1)->ProcIndexBuffer.IsEmpty()));
            }
            // These dyes are also used on banners. Identify the actual roof
            // geometry and keep the discovery version on its original finish.
            if (RoomId == TEXT("Armory") && Tier > 1)
            {
                const Cone Cap{Side(V(17., -28., 51.6)), 15., 27., .11};
                CheckRoof(Name, Room, Grain::Stone, 29 * 9, [&](V Position) {
                    const V Q = Position - Cap.F.O;
                    const double T = Q.Z / Cap.Tall;
                    return T >= -.0001 && T <= 1.0001 && FMath::Abs(8. * T - FMath::RoundToInt(8. * T)) < .0001 &&
                           FMath::Abs(Q.Size2D() + .4 - Cap.Reach(T)) < .0001;
                });
            }
            if (RoomId == TEXT("Vault"))
                CheckRoof(Name, Room, Grain::Bronze, 33 * 9, [](V Position) {
                    const V Q = (Position - V(14., 0., 55.6)) / V(17., 21., 15.);
                    return Q.Z >= -.0001 && FMath::Abs(Q.SizeSquared() - 1.) < .0001;
                });
            if (RoomId == TEXT("TrainingYard"))
            {
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                const int32 Targets = Tier > 1 ? 3 : 2;
                int32 Corners = 0, Red = 0, White = 0, Wrong = 0;
                for (uint32 I : Section->ProcIndexBuffer)
                {
                    const auto &P = Section->ProcVertexBuffer[I];
                    if (P.Color.A != uint8(Grain::Feather))
                        continue;
                    ++Corners;
                    Wrong += !HasProfile(P, Grain::Feather);
                    FColor RGB = P.Color;
                    RGB.A = 255;
                    Red += RGB == Hue::Crimson.Color.ToFColor(false);
                    White += RGB == Hue::Cream.Color.ToFColor(false);
                }
                // One red arrow and two white, with three vanes per shaft.
                const int32 PerDye = Targets * 3 * 2 * 3;
                TestEqual(Name + TEXT(" arrow vane corners"), Corners, 3 * PerDye);
                TestEqual(Name + TEXT(" incorrect fletching"), Wrong, 0);
                if (Tier > 0)
                {
                    TestEqual(Name + TEXT(" red vanes"), Red, PerDye);
                    TestEqual(Name + TEXT(" white vanes"), White, 2 * PerDye);
                }
                Mesh Discovery(false);
                Structure(Discovery, Room);
                Discovery.Apply(Part, nullptr);
                const auto *Held = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Held))
                    return false;
                TestFalse(Name + TEXT(" discovery keeps its original vanes"),
                          Held->ProcVertexBuffer.ContainsByPredicate([](const auto &P) {
                              return P.Color.A == uint8(Grain::Feather);
                          }));
            }
            if (Found.Contains(Grain::WashedLinen))
                TestTrue(Name + TEXT(" bound flag edges"), Found.Contains(Grain::Braid));
        }
    }
    // Split the sprays beside a room and keep the distant stand on its smaller mesh.
    Mesh CloseFir(false), FarFir(false);
    Pine(CloseFir, Foot, 120., 167, 208.);
    Pine(FarFir, Foot, 120., 167, 420.);
    TestTrue(TEXT("Nearby fir has finer boughs"), CloseFir.Triangles().Num() > 2 * FarFir.Triangles().Num());
    const auto Crown = Inspect(TEXT("Nearby fir"), CloseFir);
    TestTrue(TEXT("Fir retains bark and needles"), Crown.Contains(Grain::Bark) && Crown.Contains(Grain::Needles));

    Mesh Base(false);
    Landscape(Base, Rooms);
    TestTrue(TEXT("Bounded village ground and canopy"), Base.Triangles().Num() / 3 < 230000);
    const auto Ground = Inspect(TEXT("Haven landscape"), Base);
    for (Grain Kind : {Grain::Grass, Grain::Soil, Grain::Stone, Grain::Rock, Grain::Bark, Grain::Wood, Grain::Needles})
        TestTrue(FString::Printf(TEXT("Ground finish %d"), int32(Kind)), Ground.Contains(Kind));
    return true;
}
#endif
