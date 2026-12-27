#include "Meadow.h"
#include "Preferences.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HavenKit.h"
#include "HavenMap.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace Hearth
{
const V District(0, -45300, 0);
const Finish Trunk(0x633223), Brass(0xe39134, .51, .49), Shale(0x41465a), Slate(0x62788c), Iron(0x222436, .66, .36), Stone(0x928b82);
V Land(Trials::P Pin)
{
    return V((450 - Pin.Y) / sin(FMath::DegreesToRadians(Angle)), Pin.X - 800, 0);
}
// The village is viewed obliquely from the south. Keep the canopy
// broken into groups, with warmer branch tips facing the high sun.
void Pine(Mesh &M, V O, double S, int Seed)
{
    const double Lean = .084 * sin(3.81 * Seed);
    const V Axis = Z + East * Lean;
    M.Stem(O - Z * 5., O + Axis * (S * .69), S * .061, S * .023, Trunk, 7);
    for (int J = 0; J < 4; ++J)
    {
        const double Base = .12 + .178 * J;
        const double Radius = S * (.357 - J * .052);
        const V Tip = O + Axis * (S * (Base + .453));
        const Finish Foliage = Terra::Blend(0x143633, 0x528359, .16 * J + .11 * cos(1.23 * Seed));
        M.Patch(17, 4, [&](int I, int K) -> Mesh::PatchSample {
            if (K == 3)
                return {Tip, Z, Foliage.Shade(1.24)};
            const double A = (I % 16) * Trials::Tau / 16. + J * .71 + Seed * 1.33;
            const V N(cos(A), sin(A), 0.);
            const double Reach = 1. + .086 * sin(3. * A + Seed) + (I % 2 ? -.114 : .069);
            const double Bow = .039 * sin(5. * A - Seed) - (I % 2 ? 0. : .046);
            const V P = O + Axis * (S * (Base + K * .104 + Bow * (1. - K * .33)));
            const double R = Radius * (K == 0 ? Reach : K == 1 ? .74 : .44);
            const double T = .79 + .17 * K + .093 * cos(7.6 * A);
            return {P + N * R, (N + Z * (.27 + K * .39)).GetSafeNormal(), Foliage.Shade(T)};
        });
    }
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
        return {P, Z, Terra::Blend(0x614236, 0x43553c, Verge)};
    });
    for (int K = 0; K < Steps; ++K)
    {
        const V L = At(K / double(Steps)), Q = At((K + 1.) / Steps);
        const V Mid = (L + Q) * .5;
        if ((Mid - A).SizeSquared() < 52. * 52. || (Mid - B).SizeSquared() < 52. * 52.)
            continue;
        const V U = (Q - L).GetSafeNormal(), W = (U ^ Z).GetSafeNormal();
        const double H = (Q - L).Size() * .479;
        const Finish Stonework = Terra::Blend(0x756356, 0xb49670, R.FRandRange(.12, .86));
        if (K % 3)
            Paver(M, Mid + W * R.FRandRange(-1.33, 1.33), U, W, H, R.FRandRange(8.6, 11.4), Stonework);
        else
            for (int S : {-1, 1})
                Paver(M, Mid + W * (5.4 * S), U, W, H, 5.11, Stonework.Shade(S > 0 ? .81 : 1.14));
    }
}

void Landscape(Mesh &M, const Trials::List &Rooms)
{
    FRandomStream R(3864), Trail(1742), Brush(3276);
    M.Block({0, 0, -28}, {766, 1060, 21}, Finish(0x112d33));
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
        return {P, Z, Grass.Shade(.62 + .38 * FMath::SmoothStep(54., 83., Distance))};
    });
    TArray<TPair<V, V>> Roads;
    for (int I = 0; I < Rooms.Num() && I < Count; I++)
    {
        const auto View = Rooms[I]->AsObject();
        const V P = Land(Plot[I]);
        M.Stem(P - Z * 6, P + Z * 2, 66, 57, Finish(0x504642), 36);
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
            const Finish Bark(0x5c3d2d, .91, 0., .083), Cut(0x9f7646, .84, 0., .11);
            M.Stem(Foot, Cap, 3.6, 2.87, Bark, 5);
            M.Stem(Cap, Cap + Z * 2., 3.1, 1., Cut, 5);
            if (HasPost)
                for (double H : {7., 14.})
                    M.Stem(Last + Z * H, Foot + Z * H, 1.83, 1.83, H < 10. ? Bark : Cut, 4);
            if (!I)
            {
                M.Stem(Cap + Z, Cap + Z * 5., 4., 3., Iron, 6);
                M.Stem(Cap + Z * 5., Cap + Z * 13., 3.7, 4.3, Finish(0xffad45, .82, 0., 1.13), 6);
                M.Stem(Cap + Z * 13., Cap + Z * 18., 6., 1., Brass, 6);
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
            Pine(M, O - Z * 4., Height, I);
        else if (Near > 84. && I % 3 == 0 && !Roadside(O, 29.))
        {
            const double W = R.FRandRange(5., 15.);
            const Finish Rock = Terra::Blend(Shale, Stone, R.FRandRange(.14, .57));
            Terra::Outcrop(M, O - Z * 4., V(1.02, 1.27, .94) * W, Rock, .52);
            Terra::Outcrop(M, O + V(-.48, 1.13, -.1) * W - Z * 3., V(.73, .68, .58) * W, Rock, .36);
        }
    }
    for (int I = 0; I < 457; ++I)
    {
        const double X = Brush.FRandRange(-487., 478.), Y = Brush.FRandRange(-818., 284.);
        const V P(X, Y, Turf(X, Y) - 1.);
        if (Nearest(P) < 69. || Roadside(P, 22.))
            continue;
        const double H = Brush.FRandRange(5., 13.);
        const Finish Moss = Terra::Blend(0x4f7738, 0x98ae43, Brush.FRandRange(.06, .93));
        const double Heading = I * 4.1;
        for (int K = 0; K < 6; ++K)
        {
            const double A = Heading + K * 2.4;
            const V Out(cos(A), sin(A), 0.), Side = (Out ^ Z) * H * .19;
            const V Rib = P + Out * (.36 * H) + Z * (.53 * H);
            const V End = P + Out * (.78 * H) + Z * H * (.44 + .28 * cos(K * 3.49));
            M.Tri(P, Rib - Side, End, Moss.Shade(.73), Z);
            M.Tri(P, Rib + Side, End, Moss.Shade(1.21), Z);
        }
        if (I % 7 == 1)
        {
            // Pockets of meadow flowers, small enough to stay subordinate
            // to the room gems even at the edge of the dark wood.
            const Finish Bloom(I % 3 == 0 ? 0xaf8cc6 : I % 3 == 1 ? 0xffbd50 : 0xe2cca6, .89, 0., .26);
            for (int J = 0; J < 4; ++J)
            {
                const double A = Heading + J * 2.41, Reach = J * 2.91;
                const V Root = P + V(cos(A), sin(A), 0.) * Reach;
                const V Head = Root + V(.7, cos(A), .72 * H + 2.3 * sin(A));
                M.Tri(Root - East * 1.3, Root + East * 1.3, Head, Moss, South);
                M.Oval(Head, {1.96, 2.17, 1.76}, Bloom.Shade(.79 + .13 * J), 5, true);
            }
        }
    }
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
                PlayerOwner->SetViewTarget(RoadCamera);
            for (auto &Part : HomeParts)
                Part->SetVisibility(false);
            HomeSmoke->SetVisibility(false);
            HomeSparks->SetVisibility(false);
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
        auto *Coat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Vision.M_Vision"));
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
        HomeSmoke = MakePart(false);
        HomeSparks = MakePart(false);
        for (auto *Part : {HomeSmoke.Get(), HomeSparks.Get()})
            Part->SetWorldLocation(District);
    }
    if (!AtHome)
    {
        for (auto &Part : HomeParts)
            Part->SetVisibility(true);
        HomeSmoke->SetVisibility(true);
        HomeSparks->SetVisibility(true);
        HomeLight->SetVisibility(true);
        PlayerOwner->SetViewTarget(HomeCamera);
    }
    Mesh Fumes(false), Fires(false);
    const bool Calm = QuestPreferences::ReducedMotion();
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
        if (Tier != HomeTiers[I])
        {
            Mesh HallGeometry(false);
            HomeVents[I].Reset();
            Structure(HallGeometry, Room, &HomeVents[I]);
            HallGeometry.Apply(Part, HomeCoats[I]);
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
        HomeCoats[I]->SetScalarParameterValue(TEXT("BreezeSeconds"), Clock);
        const FTransform Here(FQuat::Identity, Land(Plot[I]), RoomScale);
        for (const Vent &From : HomeVents[I])
        {
            const bool IsFire = From.Kind == Vent::EKind::Fire || From.Kind == Vent::EKind::Forge;
            Exhale(Fumes, Fires, From, Here, Calm && IsFire ? 0. : Clock, Frame.GetUnitAxis(EAxis::Y), Frame.GetUnitAxis(EAxis::Z), T);
        }
        if (Room->GetBoolField(TEXT("selected")))
        {
            HomeLight->SetWorldLocation(O + V(-72, -27, 115));
            HomeLight->SetIntensity((I == 13 ? 1870 : 3580) + 120 * sin(Clock * 4) + 5300 * (1 - T));
            HomeLight->SetLightColor(Room->GetBoolField(TEXT("unlocked")) ? FLinearColor(1, .69, .34)
                                                                          : FLinearColor(.46, .73, 1.));
        }
    }
    Fumes.Apply(HomeSmoke, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Smoke.M_Smoke")));
    Fires.Apply(HomeSparks, Haze, WorldFire);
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
