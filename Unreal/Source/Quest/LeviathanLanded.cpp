#include "Cinema.h"
#include "Async/ParallelFor.h"
#include "Bestiary.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OpenSea.h"
#include "ProceduralMeshComponent.h"
#include "Scenery.h"

// The Storm Leviathan is landed, after ten times that it got away. A skiff in a
// storm, a line that holds, one leap right over the hero's head, and then a
// still morning with a hand on its brow. The creature is the one of the
// encounters in Leviathan.cpp, and so are the skiff and the sea.
namespace Cinema
{
namespace
{
constexpr double Tau = UE_DOUBLE_PI * 2.;
const V Up(0., 0., 1.);

// Where each view begins. Yield is when the fight goes out of it.
constexpr double Close = 4.3, Below = 7.7, Breach = 10.1, Under = 12.35, Fall = 14.2, Haul = 16.1, Yield = 18.5, Calm = 20.9, Touch = 23., Wide = 25.6, Rest = 29.4;
// The creature is about twenty-six meters long.
constexpr double Scale = 7.;
// It leaves the water this far from the skiff and dives as far behind it.
constexpr double Span = 1950., Peak = 1290., Over = 12.5, Pace = 1222.;

// From zero at A to one at B, whichever of them is larger.
double Slide(double A, double B, double X)
{
    return FMath::SmoothStep(0., 1., (X - A) / (B - A));
}

struct Flash
{
    double At, Power, Yaw, Seen; // Seen is one when the stroke itself is in the picture.
};
constexpr Flash Flashes[] = {{.75, .55, 118., 1.}, {2.75, 1., 62., 1.}, {6.1, .85, 40., 0.}, {9.55, .35, 200., 0.},
                             {10.95, 1.05, 70., 1.}, {12.0, .5, 112., 0.}, {12.95, .8, 5., 1.}, {14.75, .8, 205., 1.}, {17.2, 1., 158., 1.}};

double Glare(const Flash &F, double T)
{
    const double Age = T - F.At;
    if (Age < 0. || Age > 1.1)
        return 0.;
    // Several strokes run down the same way, one after another.
    const double Flicker = FMath::Max3(exp(-Age * 15.), .85 * exp(-FMath::Square((Age - .17) / .045)), .6 * exp(-FMath::Max(0., Age - .3) * 6.) * (Age > .3 ? 1. : 0.));
    return F.Power * Flicker;
}

struct Landed final : Film
{
    Mesh Hull{false}, Lit{false}, Dome{false};
    Tide Storm{205., 5200., 24., .8, 9, 5}, Still{13., 1500., 70., .7, 7, 11};
    TUniquePtr<Sheet> Water;
    TArray<Spout> Spouts;
    // The leap by the distance along it.
    static constexpr int Marks = 400;
    double Along[Marks + 1] = {};

    UProceduralMeshComponent *Boat = nullptr, *Glow = nullptr, *Halo = nullptr, *Sea = nullptr, *Sky = nullptr, *Mist = nullptr, *Rain = nullptr, *Stroke = nullptr;
    UMaterialInstanceDynamic *SeaSkin = nullptr, *SkySkin = nullptr, *StrokeSkin = nullptr, *Hide = nullptr;
    UPoseableMeshComponent *Beast = nullptr;
    UPointLightComponent *Lantern = nullptr, *Spark = nullptr;

    double Length() const override { return Rest; }
    const TCHAR *Title() const override { return TEXT("THE STORM LEVIATHAN"); }
    double TitleAt() const override { return Wide + .9; }
    double TitleX() const override { return 1096.; }
    TConstArrayView<Caption> Captions() const override
    {
        static constexpr Caption Lines[] = {{.9, 4., TEXT("Ten times it has slipped away.")},
                                            {16.7, 20., TEXT("This time, the line holds.")},
                                            {22.7, 25.5, TEXT("The storm goes quiet under your hand.")}};
        return Lines;
    }

    static double Arc(double X) { return Peak * (1. - FMath::Square(X / Span)); }
    static constexpr double Far = 5200.;
    double Run(double X) const
    {
        const double At = FMath::Clamp((Far - X) / (2. * Far), 0., 1.) * Marks;
        const int I = FMath::Min(int(At), Marks - 1);
        return FMath::Lerp(Along[I], Along[I + 1], At - I);
    }
    double Back(double S) const
    {
        int Low = 0, High = Marks;
        while (High - Low > 1)
        {
            const int Mid = (Low + High) / 2;
            (Along[Mid] < S ? Low : High) = Mid;
        }
        return Far - 2. * Far * (Low + (S - Along[Low]) / (Along[High] - Along[Low])) / Marks;
    }
    // The leap runs toward -X. T is the time of the leap itself.
    FTransform Leap(double T, double A) const
    {
        const double X = Back(Run(-Pace * (T - Over)) - A);
        const double Sway = 90. * sin(X * .0021 + 1.) + 34. * sin(A * .0033 + T * 2.2);
        const V P(X, Sway + 40., Arc(X)), Ahead = V(-1., 0., 2. * Peak * X / (Span * Span)).GetSafeNormal();
        // It rolls over as it goes, and shows its belly to the sky at the end.
        const double Roll = FMath::Lerp(-16., 34., Slide(1500., -1700., X));
        const V Lift = FQuat(Ahead, FMath::DegreesToRadians(Roll)).RotateVector(V::VectorPlaneProject(Up, Ahead).GetSafeNormal());
        return FTransform(FMatrix(-Ahead ^ Lift, -Ahead, Lift, V::ZeroVector).ToQuat(), P);
    }
    static FTransform Frame(V P, V Tail, V Lift)
    {
        Tail.Normalize();
        Lift = V::VectorPlaneProject(Lift, Tail).GetSafeNormal();
        return FTransform(FMatrix(Tail ^ Lift, Tail, Lift, V::ZeroVector).ToQuat(), P);
    }
    // How far it has given up the fight, over the last haul.
    static double Spent(double T) { return Ease(T, Haul + 1.2, Calm - .3); }
    FTransform Way(double T, double A) const
    {
        const auto Swum = [&](TFunctionRef<V(double)> At, V Lift) {
            return Frame(At(A), At(A + 20.) - At(A - 20.), Lift);
        };
        if (T < Below)
            // Behind the skiff, half out of the water.
            return Swum([&](double B) {
                const double X = -3300. + 1080. * T - B;
                const double Bow = sin(X * .0021 + 1.4);
                return V(X, 2300. + 120. * sin(X * .0017), .75 * Storm.Level(X, 2300., T) - 300. + 110. * Bow);
            }, Up + V(0., -.24, 0.));
        if (T < Breach)
            // Right under it, and slow.
            return Swum([&](double B) {
                const double X = -1900. + 900. * (T - Below) - B;
                return V(X, 60. + 210. * sin(X * .0016 - T * .9), -560.);
            }, Up);
        if (T < Haul)
            return Leap(Flown(T), A);
        if (T < Calm)
        {
            const double Tired = Spent(T), Fight = 1. - Tired, Age = T - Haul;
            const double Near = FMath::Lerp(1180., 860., Ease(T, Haul, Calm - .6));
            return Swum([&](double B) {
                const double Tail = (B + 149. * Scale) / (300. * Scale);
                const double Rear = Fight * (170. + 90. * sin(Age * 2.5)) * Slide(.75, 0., Tail);
                const double Lash = Fight * (230. * sin(Age * 3.1 - Tail * 2.6) * (.3 + Tail)) + 60. * sin(Age * 1.1 - Tail * 3.);
                const double X = -Near - (B + 149. * Scale) * .985;
                return V(X, 70. + Lash, .5 * Storm.Level(X, 0., T) + 260. * (.2 + .8 * Fight) + 1.1 * Rear - 380. * Slide(.35, 1.15, Tail));
            }, Up + V(0., .3 * Fight * sin(Age * 2.2), 0.));
        }
        // At rest with its nose by the skiff. It breathes.
        return Swum([&](double B) {
            // The neck bends toward the skiff and the fins stay clear of it.
            const double Tail = (B + 149. * Scale) / (373. * Scale), Bend = FMath::Max(0., Tail - .17), Drift = 2700. * FMath::Pow(Bend, 1.5) / (1. + 1.4 * Bend);
            return V(622. + .8 * B - .6 * Drift, 819. + .6 * B + .8 * Drift, 16. + 9. * sin(T * .9) - 120. * Slide(.5, 1., Tail));
        }, Up);
    }
    // From below, the leap is seen again from its highest point and a little
    // slower. Then it falls into the sea.
    static double Flown(double T)
    {
        return T < Under ? T : T < Fall ? 11.62 + (T - Under) * .88 : 13.42 + (T - Fall);
    }

    // What the creature does to the sea.
    Ripple Stir(double T, double X, double Y, const TArray<FTransform> &Spine, const FTransform &Craft) const
    {
        Ripple R;
        const double Now = T >= Breach && T < Haul ? Flown(T) : T;
        const auto Ring = [&](double CX, double CY, double Born, double Size) {
            const double Age = Now - Born;
            if (Age < 0.)
                return;
            const double D = FMath::Sqrt(FMath::Square(X - CX) + FMath::Square(Y - CY)), Front = 260. + 900. * Age;
            R.Lift += Size * exp(-FMath::Square((D - Front) / 260.)) * exp(-Age * .55) * FMath::Min(1., Age * 5.);
            R.Lift -= .7 * Size * exp(-FMath::Square(D / 330.)) * Swell(Age, 0., .4, .6, 1.9);
            R.Foam += 1.05 * Slide(Front + 130., Front - 260., D) * exp(-Age * .24) * (.55 + .45 * Slide(0., Front, D));
        };
        if (T >= Breach && T < Haul)
        {
            // The sea is pushed up before it breaks.
            const double D = FMath::Square(X - Span) + FMath::Square(Y - 130.);
            R.Lift += 330. * Swell(Now, 9.95, 10.42, 10.45, 11.3) * exp(-D / FMath::Square(520.));
            Ring(Span - 150., 130., 10.08, 90.);
            Ring(-Span, 0., 13.45, 190.);
        }
        if (Spine.Num())
        {
            // Close to the body the water is torn up, or shows what is under it.
            double Best = 1.e9, Deep = 0.;
            double Tail = 0.;
            for (int I = 1; I < Spine.Num(); ++I)
            {
                const V A = Spine[I - 1].GetLocation(), B = Spine[I].GetLocation();
                const double DX = B.X - A.X, DY = B.Y - A.Y;
                const double U = FMath::Clamp(((X - A.X) * DX + (Y - A.Y) * DY) / FMath::Max(1., DX * DX + DY * DY), 0., 1.);
                const double D = FMath::Square(X - A.X - U * DX) + FMath::Square(Y - A.Y - U * DY);
                if (D < Best)
                    Best = D, Tail = (I - 1 + U) / (Spine.Num() - 1.), Deep = FMath::Lerp(A.Z, B.Z, U);
            }
            const double D = FMath::Sqrt(Best);
            const double Girth = Scale * (Tail < .3 ? FMath::Lerp(16., 43., Ease(Tail, 0., .22)) : FMath::Lerp(43., 6., Ease(Tail, .3, .93)) + 26. * Swell(Tail, .88, .95, .99, 1.02));
            // The fins sweep back and end in a point.
            const double Out = FMath::Clamp((D - Girth * .7) / (Scale * 62.), 0., 1.);
            const double Fins = Slide(75., -60., (FMath::Abs(Tail - .33 - .17 * Out) - .07 * (1. - Out)) * 373. * Scale) * Slide(1., .8, Out);
            if (T >= Below && T < Breach)
            {
                const double Shape = FMath::Max(Slide(130., -110., D - Girth), Fins);
                R.Shade = Shape * .98;
                const double Beat = .55 + .45 * sin(Tail * 21. - T * 5.);
                R.Light = (.62 * Beat * exp(-FMath::Square(D / 46.)) + .55 * exp(-FMath::Square((D - Girth * .8) / 30.)) * FMath::Max(0., sin(Tail * 47. - T * 4.) * sin(Tail * 13. + 1.))) * Ease(Tail, .02, .1);
                R.Light += 1.15 * Shape * (1. - Shape) * (.55 + .45 * Beat) + .16 * Shape;
                // Two eyes.
                const V E = Spine[0].TransformPosition(V(0., 50. * Scale, 0.));
                const V Off = Spine[0].InverseTransformPosition(V(X, Y, E.Z));
                R.Light += .95 * exp(-(FMath::Square(FMath::Abs(Off.X) - 38. * Scale) + FMath::Square(Off.Y - 50. * Scale)) / 1900.);
            }
            else if (T < Calm)
            {
                const double Skin = FMath::Abs(Deep) / (Girth + 60.);
                R.Foam += .9 * (1. - FMath::Min(1., Skin)) * exp(-FMath::Max(0., D - Girth) / 150.);
            }
            else
                R.Foam += .16 * exp(-FMath::Abs(D - Girth * .9) / 26.) * (.5 + .5 * sin(X * .03));
        }
        // The hull keeps the sea out and pushes it aside.
        const V Local = Craft.InverseTransformPosition(V(X, Y, Craft.GetLocation().Z));
        const double In = Skiff::Inside(Local);
        if (In > -160.)
        {
            const double Rough = T < Calm ? 1. : .12;
            R.Foam += Rough * .8 * exp(-FMath::Max(0., -In) / 34.) * (.45 + .55 * Slide(-100., 300., Local.X));
            R.Lift -= 95. * Slide(-1., 7., In);
        }
        return R;
    }

    FTransform Craft(double T) const
    {
        if (T >= Calm)
        {
            FTransform F = Still.Float(V::ZeroVector, 180., 210., 90., T);
            F.AddToTranslation(Up * 2.);
            return F;
        }
        const double Now = T >= Breach && T < Haul ? Flown(T) : T;
        FTransform F = Storm.Float(V::ZeroVector, T < Haul ? 0. : 180., 300., 150., Now);
        // The wave from the fall lifts the bow and passes under.
        const double Hit = Now - 13.45 - 1.35;
        if (T >= Under && T < Haul)
        {
            const double Surge = Swell(Hit, 0., .55, .7, 1.7);
            F.AddToTranslation(Up * (150. * Surge));
            F.SetRotation(FRotator(17. * Swell(Hit, .4, 1., 1., 1.8) - 15. * Swell(Hit, 0., .4, .5, 1.), 0., 5. * Surge).Quaternion() * F.GetRotation());
        }
        // The line drags the bow down.
        const double Pull = T < Breach ? 2.6 : T >= Haul ? 4.5 * (1. - .7 * Spent(T)) : 0.;
        F.SetRotation(F.GetRotation() * FRotator(-Pull, 0., 0.).Quaternion());
        F.AddToTranslation(Up * 5.);
        return F;
    }

    void Draft() override
    {
        double Sum = 0.;
        for (int I = 0; I <= Marks; ++I)
        {
            const double X = Far - 2. * Far * I / Marks, Step = 2. * Far / Marks;
            if (I)
                Sum += FMath::Sqrt(Step * Step + FMath::Square(Arc(X) - Arc(X + Step)));
            Along[I] = Sum;
        }
        Water = MakeUnique<Sheet>();
        Skiff::Build(Hull, Lit);
        constexpr int Round = 72, High = 40;
        Dome.Patch(Round + 1, High + 1, [&](int I, int J) -> Mesh::PatchSample {
            const double A = -Tau * I / Round, E = UE_DOUBLE_PI * (J / double(High) - .5);
            const V Out(cos(E) * cos(A), cos(E) * sin(A), sin(E));
            return {Out * SkyRadius, -Out, Finish(0xffffff)};
        });
        const auto Add = [&](V From, V Speed, double At, double Until, double Wide, double Wild, double Size, double Life, int Count) {
            Spouts.Add({From, Speed, At, Until, Wide, Wild, Size, Life, Count, 100 + Spouts.Num() * 37});
        };
        // The bow hits a sea now and then.
        for (double At : {1.5, 3.5, 5.15, 6.6, 8.6})
        {
            Add(V(300., -30., 26.), V(120., -190., 430.), At, At + .3, 80., 190., 34., 1.3, 150);
            Add(V(280., 60., 26.), V(60., 230., 380.), At + .04, At + .34, 70., 180., 32., 1.2, 120);
        }
        for (double At : {16.5, 17.7})
        {
            Add(V(-300., -40., 26.), V(-90., -210., 390.), At, At + .3, 80., 190., 32., 1.2, 130);
            Add(V(-300., 50., 26.), V(-90., 210., 370.), At + .05, At + .3, 80., 190., 32., 1.2, 110);
        }
        // The leap out of the sea, and the fall back into it.
        Add(V(Span + 60., 130., 0.), V(-260., 0., 1500.), 10.24, 11.05, 330., 420., 190., 2.4, 420);
        Add(V(Span + 60., 130., 0.), V(-200., 0., 800.), 10.12, 11.6, 430., 760., 150., 2., 520);
        Add(V(-Span - 40., 20., 0.), V(260., 0., 1750.), 13.42, 14.2, 280., 520., 230., 2.6, 520);
        Add(V(-Span - 40., 20., 0.), V(200., 0., 900.), 13.42, 14.8, 480., 1000., 180., 2.2, 560);

        StormCues Cue;
        for (const Flash &F : Flashes)
            Cue.Bolts.Add(F.At);
        Cue.Close = Close, Cue.Below = Below, Cue.Breach = Breach, Cue.Under = Under, Cue.Fall = Fall, Cue.Haul = Haul, Cue.Yield = Yield, Cue.Calm = Calm, Cue.Touch = Touch, Cue.Wide = Wide;
        StormScore(Sound, Rest + 4.2, Cue);
    }

    void Raise(Set &Stage) override
    {
        const FTransform Here = FTransform::Identity;
        Mesh None(false);
        Boat = Stage.Put(Hull, Set::EPaint::Solid, true, Here);
        Glow = Stage.Put(Lit, Set::EPaint::Solid, false, Here);
        Halo = Stage.Put(None, Set::EPaint::Glow, false, Here);
        Sea = Stage.Put(None, Set::EPaint::Water, false, Here);
        Sea->ClearAllMeshSections();
        Sky = Stage.Put(Dome, Set::EPaint::Heaven, false, Here);
        Mist = Stage.Put(None, Set::EPaint::Spray, false, Here);
        Rain = Stage.Put(None, Set::EPaint::Glow, false, Here);
        Stroke = Stage.Put(None, Set::EPaint::Trail, false, Here);
        SeaSkin = Stage.Skin(Sea);
        SkySkin = Stage.Skin(Sky);
        StrokeSkin = Stage.Skin(Stroke);
        for (auto *Part : {Mist, Rain, Halo, Stroke})
            Part->SetVisibleInRayTracing(false);
        Beast = Stage.Beast(TEXT("/Game/Legends/StormLeviathan.StormLeviathan"));
        Hide = Cast<UMaterialInstanceDynamic>(Beast->GetMaterial(0));
        Lantern = Stage.Lamp(V::ZeroVector, 1500., FLinearColor(1.f, .52f, .18f), true);
        Lantern->SetSourceRadius(6.f);
        Spark = Stage.Lamp(V::ZeroVector, 900., FLinearColor(.42f, .78f, 1.f), false);
    }

    void Play(double T, Shot &Out) override
    {
        const bool Away = T < 0.;
        const double Held = Away ? -T : 0.;
        if (Away)
            T = Held;
        const bool Dawn = !Away && T >= Calm;
        const double Now = !Away && T >= Breach && T < Haul ? Flown(T) : T;
        const Tide &Swells = Dawn ? Still : Storm;
        const FTransform Hulled = Craft(Away ? 0. : T);
        const FTransform Craft = Away ? Storm.Float(V::ZeroVector, 0., 300., 150., T) : Hulled;

        // The hero stands on the floor of the skiff and gives with the sea.
        Actor &Hero = Out.Hero;
        const double Boatways = T >= Haul ? 180. : 0.;
        const auto Aboard = [&](double X, double Y, double Z) { return Craft.TransformPosition(V(X, Y, Z)); };
        Hero.Feet = Away ? V(0., 0., -9000.) : Aboard(6., 0., Skiff::Floor);
        Hero.Heading = Boatways;
        const FQuat Tilt = Craft.GetRotation() * FRotator(0., Boatways, 0.).Quaternion().Inverse();
        Hero.Deck = FQuat::Slerp(FQuat::Identity, Tilt, .7).Rotator();
        Hero.Stow = 1.;
        Hero.Gale = Dawn ? .5 : 1.55;

        Lens &Cam = Out.Camera;
        Mood &Light = Out.Light;
        const double Sway = 3. * sin(T * 1.9) + 1.6 * sin(T * 3.1 + 1.);

        // Lightning.
        double Power = 0., Yaw = 60., Shown = 0.;
        int Which = 0;
        if (!Dawn)
            for (int I = 0; I < UE_ARRAY_COUNT(Flashes); ++I)
            {
                const double P = Away ? .7 * Glare(Flashes[I], FMath::Fmod(T, 23.)) : Glare(Flashes[I], T);
                if (P > Power)
                    Power = P, Yaw = Flashes[I].Yaw, Shown = Flashes[I].Seen, Which = I;
            }
        const V Bolt = FRotator(0., Yaw, 0.).RotateVector(V(1., 0., .34)).GetSafeNormal();
        // Between the strokes there is the paler sky to one side.
        const V Pale = V(.45, .8, .5).GetSafeNormal();
        const V Toward = Dawn ? V(-.36, .92, .17).GetSafeNormal() : Power > .06 ? V(Bolt.X, Bolt.Y, .62).GetSafeNormal() : Pale;
        const FLinearColor Beam = Dawn ? FLinearColor(1.f, .62f, .34f) : FMath::Lerp(FLinearColor(.5f, .68f, .8f), FLinearColor(.72f, .83f, 1.f), float(FMath::Min(1., Power * 4.)));
        const FRotator Shine = (-Toward).Rotation();
        Light.SunYaw = Shine.Yaw;
        Light.SunPitch = Shine.Pitch;
        Light.Sun = Dawn ? 7.5 : 1.5 + 15. * Power;
        Light.SunTint = Beam;
        Light.Sky = Dawn ? 1.15 : 2.6 + 3.2 * Power;
        Light.Air = Dawn ? FLinearColor(.62f, .42f, .33f) : FLinearColor(.055f, .08f, .1f) * float(1. + 4. * Power);
        Light.Veil = Dawn ? 3000. : 900.;
        Light.Density = Dawn ? .05 : .13;
        Light.Haze = Dawn ? .5 : .82;
        Light.Face = Dawn ? .5 : .35;
        Light.Rim = Dawn ? 2.6 : 2.2 + 4. * Power;
        Light.RimTint = Dawn ? FLinearColor(1.f, .66f, .4f) : FLinearColor(.55f, .78f, 1.f);
        Light.Bounce = 0.;
        Light.Fill = 0.;
        Light.Bloom = .34 + .3 * Power;
        Light.Vignette = .5;
        Light.Shadows = 5200.;
        Out.Heaven = Dawn ? 1 : 0;

        // The fight for the line.
        double Tug = .5 + .5 * sin(T * 4.3) * sin(T * 1.7 + .6);
        Hero.Rod = Dawn ? 0. : 1.;
        Hero.Strain = .74 + .22 * Tug;
        Hero.Haul = .5 + .22 * sin(T * 1.7);
        Hero.Lean = -9. - 4. * Tug;
        Hero.Crouch = 7. + 4. * Tug;
        Hero.Crank = 9. * T;

        double Jaw = .1, Spread = .4, Stormy = .8 + .9 * Power;
        double Gain = 0.; // Rain.
        V Look(1., 0., 0.);
        if (Away)
        {
            Cam.Eye = V(-2600., -3900., 420. + 20. * sin(T * .3));
            Cam.Target = V(900. + 120. * sin(T * .06), 2600., 520.);
            Cam.View = 46.;
            Cam.Stop = 11.;
            Gain = .8;
        }
        else if (T < Close)
        {
            const double S = Ease(T, -.6, Close + .4);
            Cam.Eye = V(-420. + 230. * S, -1750. + 260. * S, 380. - 60. * S + .55 * Storm.Level(-400., -1400., T) + Sway * 2.);
            Cam.Target = V(150., 260., 120. + .35 * Craft.GetLocation().Z);
            Cam.View = 50.;
            Cam.Focus = 1750.;
            Cam.Stop = 9.;
            Gain = 1.;
            Out.Dark = 1. - Ease(T, 0., .9);
        }
        else if (T < Below)
        {
            Out.Cut = 1;
            const double S = (T - Close) / (Below - Close);
            Hero.Haul = .42 + .5 * Swell(T, 4.9, 5.7, 6., 6.9);
            Hero.Crank = 9. * T - 26. * Ease(T, 5.9, 7.5) * 1.6;
            Hero.Strain = .8 + .24 * Tug;
            Hero.Nod = -4.;
            Cam.Eye = Aboard(322. - 30. * S, 335. - 24. * S, 168. + 6. * S) + V(0., 0., Sway * .5);
            Cam.Target = Aboard(40., 0., 168.);
            Cam.View = 43.;
            Cam.Stop = 3.2;
            Gain = 1.;
        }
        else if (T < Breach)
        {
            // From high above. For a moment nothing pulls.
            Out.Cut = 2;
            const double S = Ease(T, Below, Breach), Loose = Ease(T, 8., 8.7);
            Hero.Strain = FMath::Lerp(.9, .05, Loose);
            Hero.Haul = FMath::Lerp(.6, .2, Loose);
            Hero.Lean = FMath::Lerp(-9., 5., Loose);
            Hero.Nod = 16. * Loose;
            Hero.Look = -14. * Loose;
            Hero.Slack = 90. * Loose;
            Cam.Eye = V(-90. + 60. * S, -560., 3000. - 260. * S);
            Cam.Target = V(-90. + 60. * S, 50., 0.);
            Cam.View = 50.;
            Cam.Stop = 9.;
            Cam.Roll = 5. - 9. * S;
            Gain = .7;
        }
        else if (T < Under)
        {
            Out.Cut = 3;
            Hero.Strain = .25;
            Hero.Haul = .3 + .5 * Ease(T, 10.5, 11.2);
            Hero.Lean = -12. * Ease(T, 10.8, 12.);
            Hero.Nod = -24. * Ease(T, 10.5, 11.8);
            Hero.Slack = 140.;
            const double S = Ease(T, Breach, Under + .5);
            Cam.Eye = V(560. - 330. * S, -4300. + 260. * S, 260. + 60. * S);
            Cam.Target = V(480. - 420. * S, 100., 560. + 110. * S);
            Cam.View = 56.;
            Cam.Focus = 4300.;
            Cam.Stop = 11.;
            Jaw = .8;
            Spread = 1.;
            Gain = .9;
        }
        else if (T < Fall)
        {
            Out.Cut = 4;
            const double S = Ease(T, Under, Fall);
            Hero.Strain = .2;
            Hero.Haul = .75;
            Hero.Lean = -15.;
            Hero.Nod = -34.;
            Hero.Slack = 160.;
            Cam.Eye = Aboard(-262., 46. - 12. * S, 92.) + V(0., 0., Sway * .4);
            Cam.Target = Aboard(60., -8., 262. + 60. * S);
            Cam.View = 76.;
            Cam.Focus = 900.;
            Cam.Stop = 9.;
            Jaw = .55;
            Spread = 1.;
            Gain = .9;
        }
        else if (T < Haul)
        {
            // It comes down behind, and the sea it moves arrives.
            Out.Cut = 5;
            const double S = Ease(T, Fall, Haul), Turn = Ease(T, Fall - .4, Fall + .8);
            Hero.Heading = 180. * Turn;
            Hero.Deck = FQuat::Slerp(FQuat::Identity, Craft.GetRotation(), .7).Rotator();
            Hero.Strain = FMath::Lerp(.15, 1.05, Ease(T, 15., 15.35));
            Hero.Haul = .2 + .6 * Ease(T, 15.1, 15.9);
            Hero.Lean = FMath::Lerp(3., -14., Ease(T, 15., 15.6));
            Hero.Slack = 150. * (1. - Ease(T, 14.9, 15.1));
            Cam.Eye = Aboard(400. + 30. * S, -235., 208.) + V(0., 0., Sway);
            Cam.Target = Aboard(-300., 10., 190. + 40. * (1. - S));
            Cam.View = 54.;
            Cam.Focus = 800.;
            Cam.Stop = 6.;
            Jaw = .4;
            Spread = 1.;
            Gain = 1.;
        }
        else if (T < Yield)
        {
            Out.Cut = 6;
            const double S = Ease(T, Haul, Yield + .4);
            Hero.Haul = .35 + .6 * Ease(FMath::Fmod(T - Haul, 1.2), .1, .9);
            Hero.Strain = .98 + .1 * Tug;
            Hero.Lean = -7. - 11. * Hero.Haul;
            Hero.Crouch = 13.;
            Hero.Crank = 13. * T;
            Cam.Eye = Aboard(-310. + 40. * S, 150. - 20. * S, 226.) + V(0., 0., Sway);
            Cam.Target = FMath::Lerp(Aboard(420., -20., 170.), Way(T, -110. * Scale).GetLocation(), .55);
            // Both of them stay in the picture when the bow drops.
            Cam.Target.Z = FMath::Lerp(Aboard(420., -20., 190.).Z, Cam.Target.Z, .35);
            Cam.View = 62.;
            Cam.Focus = 420.;
            Cam.Stop = 7.;
            Jaw = .75 + .25 * sin((T - Haul) * 2.9);
            Spread = .9;
            Gain = 1.;
        }
        else if (T < Calm)
        {
            Out.Cut = 7;
            const double S = Ease(T, Yield, Calm);
            Hero.Haul = .55 + .42 * Ease(T, Yield, Calm - .8);
            Hero.Strain = 1.05 - .4 * Ease(T, Calm - 1.2, Calm);
            Hero.Lean = -17. + 7. * Ease(T, Calm - 1.2, Calm);
            Hero.Crouch = 14. - 6. * S;
            Hero.Crank = 15. * T;
            Cam.Eye = Aboard(400. - 34. * S, 325., 262.) + V(0., 0., Sway * .7);
            Cam.Target = Aboard(98., -10., 156.);
            Cam.View = 52.;
            Cam.Stop = 7.;
            Jaw = .5 * (1. - Spent(T));
            Gain = 1. - .6 * S;
            Out.Dark = Ease(T, Calm - .35, Calm);
        }
        else
        {
            Hero.Feet = Aboard(-6., -46., Skiff::Floor);
            Hero.Heading = 82.;
            Hero.Gather = .5;
            const double Hand = Ease(T, 22., Touch);
            Hero.Reach = Hand;
            Hero.Palm = V(20., 134., 122.);
            Hero.Lean = 3. + 9. * Hand;
            Hero.Nod = 7. * Ease(T, 21.4, 22.6);
            Hero.Crouch = 0.;
            Hero.Strain = 0.;
            Jaw = .03;
            Spread = .1;
            const double Runs = Swell(T, Touch, Touch + .25, Touch + .9, Wide + .4);
            Stormy = .16 + .1 * sin(T * 1.1) + .75 * Runs;
            Out.Dark = 1. - Ease(T, Calm, Calm + .7);
            if (T < Wide)
            {
                Out.Cut = 8;
                const double S = Ease(T, Calm, Wide + .5);
                Cam.Eye = V(445. - 50. * S, -400. + 40. * S, 240. - 14. * S + Sway * .3);
                Cam.Target = V(132., 110., 146.);
                Cam.View = 58.;
                Cam.Stop = 4.5;
            }
            else
            {
                Out.Cut = 9;
                const double S = Ease(T, Wide - .4, Rest + 3.);
                Cam.Eye = V(1880. + 560. * S, -1560. - 740. * S, 290. + 220. * S);
                Cam.Target = V(430. - 40. * S, 520., 470. + 90. * S);
                Cam.View = 46.;
                Cam.Focus = 2900.;
                Cam.Stop = 12.;
            }
        }
        // Never in a wave.
        if (Out.Cut == 0 || Out.Cut == 3)
            Cam.Eye.Z = FMath::Max(Cam.Eye.Z, Storm.Level(Cam.Eye.X, Cam.Eye.Y, Now) + 150.);
        // The body of a leap that lands next to you.
        const double Shock = Out.Cut == 5 ? 9. * Swell(T, 14.95, 15.1, 15.2, 16.) : Out.Cut == 3 ? 4. * Swell(T, 10.4, 10.6, 10.9, 11.8) : 0.;
        Cam.Eye += V(0., sin(T * 53.) * Shock, sin(T * 67. + 1.) * Shock);
        Look = Cam.Target - Cam.Eye;

        // The creature.
        TArray<FTransform> Spine;
        if (!Away)
        {
            for (int I = 0; I <= 26; ++I)
                Spine.Add(Way(T, Scale * FMath::Lerp(-149., 224., I / 26.)));
            const Bestiary::Swim How{Scale, T, Jaw, .5 * Power, Dawn ? .2 + .3 * sin(T * .9) : .5, Spread, Dawn ? .15 : 1., Dawn ? 1. : 0.};
            Bestiary::Lay(Beast, [&](double A) {
                FTransform P = Way(T, A);
                P.AddToTranslation(District);
                return P;
            }, How);
            Hero.Line = Beast->GetBoneLocationByName(TEXT("Hook"), EBoneSpaces::WorldSpace) - District;
        }
        Beast->SetVisibility(!Away && !(T >= Below && T < Breach));
        Hide->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        Hide->SetScalarParameterValue(TEXT("Storm"), Stormy);
        Hide->SetScalarParameterValue(TEXT("Scale"), Scale);
        Hide->SetScalarParameterValue(TEXT("Wet"), Dawn ? .75 : 1.);

        // The sea and the sky.
        const V Middle = Away ? V(-600., -900., 0.) : V::ZeroVector;
        Water->Draw(Sea, Sea->GetMaterial(0), Swells, Middle, Now, Dawn ? 0. : .7, [&](double X, double Y) { return Stir(Away ? 0. : T, X, Y, Spine, Craft); });
        const FLinearColor Sunlight = Beam * float(Light.Sun);
        SeaSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), Now);
        SeaSkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Toward.X, Toward.Y, Toward.Z));
        SeaSkin->SetVectorParameterValue(TEXT("Light"), Dawn ? Sunlight * .22f : Beam * float(.27 + 1.3 * Power));
        SeaSkin->SetVectorParameterValue(TEXT("Glass"), Dawn ? FLinearColor(.016f, .036f, .032f) : FLinearColor(.05f, .42f, .40f));
        // Seen from straight above, the sea shows its own color.
        SeaSkin->SetVectorParameterValue(TEXT("Deep"), Out.Cut == 2 ? FLinearColor(.03f, .15f, .175f) : FLinearColor(.004f, .017f, .024f));
        SeaSkin->SetScalarParameterValue(TEXT("Rain"), Gain);
        SeaSkin->SetScalarParameterValue(TEXT("Chop"), Dawn ? .28 : 1.);
        SeaSkin->SetVectorParameterValue(TEXT("Below"), FLinearColor(.18f, .75f, 1.f) * float(3.2 + 3. * Power));
        SkySkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
        SkySkin->SetScalarParameterValue(TEXT("Storm"), Dawn ? 0. : 1.);
        SkySkin->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Toward.X, Toward.Y, Toward.Z));
        SkySkin->SetVectorParameterValue(TEXT("Light"), Dawn ? Beam * 1.1f : FLinearColor(.4f, .5f, .6f));
        const double Beyond = Dawn ? .8 * FMath::Max(Glare({Wide + 1.1, 1., 0., 0.}, T), Glare({Wide + 3.6, .6, 0., 0.}, T)) : Power;
        const V Strikes = Dawn ? V(-.8, .3, .12).GetSafeNormal() : Bolt;
        SkySkin->SetVectorParameterValue(TEXT("Bolt"), FLinearColor(Strikes.X, Strikes.Y, Strikes.Z, Beyond));

        // The skiff and its lantern, which swings.
        const FTransform At(Craft.GetRotation(), Craft.GetLocation() + District);
        Boat->SetWorldTransform(At);
        Glow->SetWorldTransform(At);
        Halo->SetWorldTransform(At);
        const double Burn = (Dawn ? .4 : 1.) * (1. + .07 * sin(T * 9.) + .05 * sin(T * 15.7));
        // A little inboard. Closer to its post, half the sea would lie in shadow.
        Lantern->SetWorldLocation(At.TransformPosition(Skiff::Lantern + V(-24., 0., -4.)));
        Lantern->SetIntensity(15000. * Burn);
        Lantern->SetCastShadows(!Away && (Out.Cut == 1 || Out.Cut >= 4) && !Dawn);
        {
            Mesh M(false);
            const V Sight = Craft.InverseTransformPosition(Cam.Eye) - Skiff::Lantern;
            const V Across = (Sight ^ Up).GetSafeNormal(), Rise = (Across ^ Sight).GetSafeNormal();
            M.Glow(Skiff::Lantern + Sight.GetSafeNormal() * 14., Across * 46., Rise * 46., Finish(0xff9a3a, 1., 0., float(.5 * Burn)));
            M.Glow(Skiff::Lantern + Sight.GetSafeNormal() * 14., Across * 150., Rise * 150., Finish(0xff7a28, 1., 0., float((Dawn ? .03 : .09) * Burn)));
            M.Apply(Halo, Halo->GetMaterial(0));
        }

        Weather(T, Now, Gain, Power, Shown, Which, Out, Look, Bolt, Craft, Away);
        // What passes from the creature into the hand.
        const double Runs = Dawn ? Swell(T, Touch, Touch + .12, Touch + .7, Touch + 2.1) : 0.;
        Spark->SetWorldLocation(District + V(30., 113., 128.));
        Spark->SetIntensity(5200. * Runs * (.65 + .35 * sin(T * 47.) * sin(T * 31.)));
    }

    void Weather(double T, double Now, double Gain, double Power, double Shown, int Which, const Shot &Out, V Look, V Bolt, const FTransform &Craft, bool Away)
    {
        const V Eye = Out.Camera.Eye;
        const FLinearColor Pale = FLinearColor(.105f, .14f, .165f) + FLinearColor(.75f, .88f, 1.f) * float(1.25 * Power);
        Mesh Drops(false), Fine(false), Fire(false);
        if (Gain > 0.)
            Pour(Fine, T, Eye, Look, V(190., -260., 0.), Out.Cut == 2 ? 300 : int(1050 * Gain), Pale * 1.7f);
        Fine.Apply(Rain, Rain->GetMaterial(0));
        if (!Away && T < Calm)
        {
            for (const Spout &S : Spouts)
                Throw(Drops, S, Now, Eye, Pale);
            if (T >= Breach && T < Haul)
                Shed(Drops, Now, Eye, Pale);
        }
        Drops.Apply(Mist, Mist->GetMaterial(0));
        double Bright = Shown * Power;
        if (Bright > .03)
        {
            const Flash &F = Flashes[Which];
            const int Beat = T - F.At < .1 ? 0 : T - F.At < .27 ? 1 : 2;
            const V Foot = FMath::Lerp(V::ZeroVector, V(Eye.X, Eye.Y, 0.), .6) + V(Bolt.X, Bolt.Y, 0.).GetSafeNormal() * 26000.;
            Fork(Fire, Foot + V(-1800. + 900. * Beat, 2400., 15000.), Foot, Eye, 40., 300 + 17 * Which + (Beat == 2 ? 1 : 0));
        }
        else if (T >= Touch && T < Touch + 2.3)
        {
            // Little sparks run over the skin and into the glove.
            Bright = Swell(T, Touch, Touch + .1, Touch + .8, Touch + 2.2);
            FRandomStream Pick(int(T * 19.) * 7 + 3);
            const V Palm(20., 133., 122.);
            for (int I = 0; I < 5; ++I)
            {
                const V From = Palm + V(Pick.FRandRange(-120.f, 120.f), Pick.FRandRange(4.f, 22.f), Pick.FRandRange(-10.f, 70.f));
                Fork(Fire, From, Palm + V(Pick.FRandRange(-6.f, 6.f), -4., Pick.FRandRange(-5.f, 7.f)), Eye, .22, Pick.RandRange(1, 9000));
            }
        }
        Fire.Apply(Stroke, Stroke->GetMaterial(0));
        StrokeSkin->SetScalarParameterValue(TEXT("Power"), Bright);
        StrokeSkin->SetScalarParameterValue(TEXT("BreezeSeconds"), T);
    }

    // The sea runs off the body for the whole way of the leap.
    void Shed(Mesh &M, double Now, V Eye, FLinearColor Light) const
    {
        FRandomStream Pick(4242);
        for (int I = 0; I < 6800; ++I)
        {
            const double Born = Pick.FRandRange(10.4f, 15.2f), A = Scale * Pick.FRandRange(-135.f, 205.f), Round = Pick.FRandRange(-1.3f, 1.3f), Late = Pick.FRand();
            const V Wild(Pick.FRandRange(-1.f, 1.f), Pick.FRandRange(-1.f, 1.f), Pick.FRandRange(-1.f, .6f));
            const double Age = Now - Born, Life = 1.05 + .5 * Late;
            if (Age <= 0. || Age > Life)
                continue;
            const FTransform F = Leap(Born, A);
            const double Tail = (A / Scale + 149.) / 373., Girth = Scale * (Tail < .3 ? 34. : FMath::Lerp(36., 6., (Tail - .3) / .7));
            const V Start = F.TransformPosition(V(Girth * sin(Round), 0., -Girth * .8 * cos(Round)));
            if (Start.Z < 0.)
                continue;
            const V Speed = (Leap(Born + .02, A).GetLocation() - F.GetLocation()) / .02 * .55 + Wild * 150.;
            const V P = Start + Speed * Age - Up * (490.5 * Age * Age), Going = Speed - Up * (981. * Age);
            if (P.Z < -40.)
                continue;
            const V Sight = (P - Eye).GetSafeNormal();
            const V Long = V::VectorPlaneProject(Going, Sight).GetSafeNormal();
            const double U = Age / Life, Size = (2.6 + 9. * U) * (.6 + .6 * Late * Late), Clear = Slide(90., 420., (P - Eye).Size());
            M.Puff(P, (Long ^ Sight) * Size, Long * (Size * 3.4), Light * float(.8 + .4 * Late), float((1. - U * U) * .85 * Clear), float(Late * 9.));
        }
    }
};
} // namespace

static const Billing LeviathanBilling(TEXT("Leviathan"), TEXT("The Storm Leviathan is landed"), TEXT("Something pulls at the line."),
                                      []() -> TSharedRef<Film, ESPMode::ThreadSafe> { return MakeShared<Landed, ESPMode::ThreadSafe>(); });
} // namespace Cinema
