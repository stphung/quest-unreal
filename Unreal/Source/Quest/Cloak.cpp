#include "Cloak.h"
#include "Meadow.h"
#include "Preferences.h"
#include "Components/PoseableMeshComponent.h"
#if !UE_BUILD_SHIPPING
#include "ClearanceStudy.h"
#endif

namespace Meadow
{
namespace
{
using Cloth::Vec;
constexpr int Wide = 25, Long = 19, Tail = 13, Strand = 7;

Vec To(const FVector &P)
{
    return {float(P.X), float(P.Y), float(P.Z)};
}
FVector From(const Vec &P)
{
    return FVector(P.X, P.Y, P.Z);
}
Cloth::Frame To(const FTransform &T)
{
    Cloth::Frame F;
    F.P = To(T.GetLocation());
    F.X = To(T.GetUnitAxis(EAxis::X));
    F.Y = To(T.GetUnitAxis(EAxis::Y));
    F.Z = To(T.GetUnitAxis(EAxis::Z));
    return F;
}

// Lay the triangles that are drawn into a relief of the back.
void Measure(Cloth::Relief &Relief, const UProceduralMeshComponent *Part, float Low, float High)
{
    Relief.Clear(Low, High);
    // The component is a constant here only because nothing about it changes.
    const auto *Section = const_cast<UProceduralMeshComponent *>(Part)->GetProcMeshSection(0);
    if (!Section)
        return;
    const auto &Points = Section->ProcVertexBuffer;
    const auto &Index = Section->ProcIndexBuffer;
    for (int I = 0; I + 2 < Index.Num(); I += 3)
    {
        const Vec A = To(Points[Index[I]].Position), B = To(Points[Index[I + 1]].Position), C = To(Points[Index[I + 2]].Position);
        const float Size = FMath::Max3(Length(B - A), Length(C - A), Length(C - B));
        const int N = FMath::Clamp(int(Size / (Cloth::Relief::Cell * .7f)) + 1, 1, 40);
        for (int U = 0; U <= N; ++U)
            for (int V = 0; U + V <= N; ++V)
                Relief.Mark(A + (B - A) * (float(U) / N) + (C - A) * (float(V) / N));
    }
    Relief.Finish();
}

// A smooth curve through every thread, for a finer mesh than the grid.
struct Curve
{
    int At[4];
    float By[4];
    Curve(double Place, int Count)
    {
        const int I = FMath::Clamp(int(Place), 0, Count - 2);
        const float T = float(Place - I), T2 = T * T, T3 = T2 * T;
        for (int K = 0; K < 4; ++K)
            At[K] = FMath::Clamp(I + K - 1, 0, Count - 1);
        By[0] = -.5f * T3 + T2 - .5f * T;
        By[1] = 1.5f * T3 - 2.5f * T2 + 1.f;
        By[2] = -1.5f * T3 + 2.f * T2 + .5f * T;
        By[3] = .5f * T3 - .5f * T2;
    }
};
} // namespace

void Cloak::Tailor(const Outfit &Gear, UProceduralMeshComponent *Cape, const UProceduralMeshComponent *Chest,
                   const UProceduralMeshComponent *Legs)
{
    Fabric.Clear();
    Measure(Fabric.Torso, Chest, 80, 215);
    Measure(Fabric.Skirt, Legs, 50, 140);
    const Physique &Body = Build(Gear.Body);
    const CapePattern Shape(Gear.Armor);
    const double Frame = Body.Girth;
    const double Size = Body.LongHair ? .93 : 1., Top = Body.Cape.Z - 5.;
    // Gather the cape along the shoulders and down a little to each side.
    const double Span = 27.5 * Frame, Gather = 2.6 * Frame;
    std::vector<Vec> Seam;
    for (int I = 0; I < Wide; ++I)
    {
        const double S = 1. - 2. * I / (Wide - 1.);
        const double X = Span * S, Z = Top - 6.5 * S * S;
        double Back = Fabric.Torso.At(X, Z);
        for (int K = 1; Back >= Cloth::Relief::Open && K < 8; ++K)
            Back = Fabric.Torso.At(X, Z - 3. * K);
        if (Back >= Cloth::Relief::Open)
            Back = Body.Cape.Y;
        Seam.push_back(To(FVector(X, Back - 1.6 - Gather * (1. + cos(S * 5. * UE_DOUBLE_PI)), Z)));
    }
    Girth = Frame;
    Waist = 38. * Frame;
    Hem = Waist + 44. * Frame * Shape.Fan;
    Fabric.Weave(Wide, Long, Seam, 1.f, [&](int I, int J) {
        const double S = 1. - 2. * I / (Wide - 1.), T = J / (Long - 1.);
        // A hem that has seen the road, longer at both corners.
        const double Length = 145. * Shape.Drop * Size * (.97 + .05 * S * S + .018 * sin(S * 13.) + .014 * sin(S * 23.));
        return To(FVector(S * FMath::Lerp(Waist, Hem, T), 0., -Length * T));
    });
    for (int K = 0; K < Shape.Silks; ++K)
    {
        // Two scarf ends, knotted at the nape and lighter than the cape.
        const double Z = Top + 4. - 5. * K, Reach = (115. - 26. * K) * Shape.Fan * Size;
        const double X = (K ? 5. : -7.) * Frame;
        const std::vector<Vec> Knot{Fabric.Torso.Knot(To(FVector(X, Body.Cape.Y, Z)))};
        Fabric.Weave(1, Tail, Knot, K ? 3.6f : 4.4f, [&](int, int J) { return Vec{0, 0, float(-Reach * J / (Tail - 1.))}; });
    }
    Hair = -1;
    if (Body.LongHair)
    {
        Hair = int(Fabric.Panels.size());
        Fabric.Weave(1, Strand, {Vec{0, -16.4f, 184}}, .4f, [](int, int J) { return Vec{0, 0, float(-Mane * J / (Strand - 1.))}; });
        Fabric.Panels[Hair].Over = 2.5f;
        Fabric.Panels[Hair].Grip = 7;
    }
    Dye.Reset();
    if (auto *Section = Cape->GetProcMeshSection(0))
        for (const FProcMeshVertex &Vertex : Section->ProcVertexBuffer)
            Dye.Add(Vertex.Color);
    New = true;
    Due.Reset();
}

void Cloak::Follow(double Clock, const Cloth::Wearer &Body, Cloth::Air Wind, const Vec &Nape)
{
    if (Hair >= 0)
        Fabric.Panels[Hair].Seam[0] = Body.Chest.In(Nape);
    if (New)
        Fabric.Settle(Body, Wind);
    else
        Fabric.Step(Due.Get(Clock - Seen), Body, Wind);
    New = false;
    Due.Reset();
    Seen = Clock;
}

#if !UE_BUILD_SHIPPING
void Cloak::Examine(const Cloth::Wearer &Body, double Milliseconds)
{
    if (Fabric.Panels.empty())
        return;
    const Cloth::Panel &P = Fabric.Panels[0];
    Corner.Add(From(Body.Chest.In(Fabric.Points[P.At(P.Columns / 4, P.Rows - 1)])));
    Deepest = FMath::Max(Deepest, Fabric.Depth(Body));
    Spent += Milliseconds;
}

void Cloak::Report() const
{
    if (Corner.IsEmpty())
        return;
    FVector Middle = FVector::ZeroVector;
    for (const FVector &At : Corner)
        Middle += At / Corner.Num();
    double Sway = 0;
    for (const FVector &At : Corner)
        Sway += FVector::DistSquared(At, Middle) / Corner.Num();
    Sway = FMath::Sqrt(Sway);
    UE_LOG(LogTemp, Display, TEXT("Quest cloak swayed %.1f cm, %.1f cm off the body at its closest, %.2f ms a picture in %d pictures"),
           Sway, -Deepest, Spent / Corner.Num(), Corner.Num());
    if (!(Sway > .5 && Sway < 80.))
        UE_LOG(LogTemp, Error, TEXT("Quest cloak does not move like cloth. It swayed %.1f cm"), Sway);
    if (!(Deepest < 1.))
        UE_LOG(LogTemp, Error, TEXT("Quest cloak went %.1f cm into the hero"), Deepest);
}
#endif

Vec Cloak::Lock(double Below) const
{
    const Curve C(Below / Mane * (Strand - 1), Strand);
    Vec Sum;
    for (int K = 0; K < 4; ++K)
        Sum += Fabric.Points[Fabric.Panels[Hair].At(0, C.At[K])] * C.By[K];
    return Sum;
}

// The folds that are too fine for the grid. They deepen where the cloth is
// pressed together, open where it is pulled wide, and wander down to the hem.
void Cloak::Pleat(TArray<Vec> &Cape, TArray<float> &Shades) const
{
    constexpr int Columns = CapePattern::Columns, Rows = CapePattern::Rows, Reach = 5;
    const TArray<Vec> Before = Cape;
    const Vec *Smooth = Before.GetData();
    Shades.SetNumUninitialized(Cape.Num());
    Vec *Out = Cape.GetData();
    float *Shade = Shades.GetData();
    const float Time = float(FMath::Fmod(Seen, 2. * UE_DOUBLE_TWO_PI * 10.));
    for (int J = 0; J < Rows; ++J)
    {
        const float T = float(CapePattern::Down(J)), Deep = (1.3f + 3.1f * T) * FMath::SmoothStep(0.f, .12f, T) * Girth;
        const float Flat = 2.f * (Waist + (Hem - Waist) * T) / (Columns - 1);
        const float Sway = .4f * FMath::Sin(6.1f * T - 2.1f * Time), Skew = .8f * FMath::Sin(5.f * T), Fade = FMath::SmoothStep(0.f, .2f, T);
        for (int I = 0; I < Columns; ++I)
        {
            const int L = FMath::Max(I - Reach, 0), R = FMath::Min(I + Reach, Columns - 1), K = J * Columns;
            const float Open = Length(Smooth[K + R] - Smooth[K + L]) / (Flat * (R - L));
            const float Slack = .42f + .85f * FMath::Sqrt(FMath::Max(0.f, 1.f - Open * Open));
            const Vec Across = Smooth[K + FMath::Min(I + 1, Columns - 1)] - Smooth[K + FMath::Max(I - 1, 0)];
            const Vec Down = Smooth[FMath::Min(J + 1, Rows - 1) * Columns + I] - Smooth[FMath::Max(J - 1, 0) * Columns + I];
            const float S = 1.f - I / 28.f, Edge = FMath::SmoothStep(0.f, 4.f, float(FMath::Min(I, Columns - 1 - I)));
            const float Wander = .75f * FMath::Sin(3.4f * T - 1.3f * Time + 2.f * S) + Sway;
            const float Wave = FMath::Sin(14.2f * S + Skew + Wander) +
                               .38f * FMath::Sin(25.f * S - 1.6f * T - .7f * Wander);
            const float Size = Deep * Slack * (.35f + .65f * Edge);
            // Always outward, so that a fold never dips into the back.
            Out[K + I] = Smooth[K + I] + Unit(Cross(Across, Down)) * (Size * (.62f + .5f * Wave));
            Shade[K + I] = 1.f + (.42f * Wave - .30f) * FMath::Min(1.f, .45f + Slack) * Fade * Edge;
        }
    }
}

void Cloak::Draw(UProceduralMeshComponent *Part) const
{
    if (Fabric.Panels.empty() || !Dye.Num())
        return;
    const Cloth::Frame Home = To(Part->GetComponentTransform());
    TArray<FVector> Points, Normals;
    TArray<FProcMeshTangent> Tangents;
    TArray<FColor> Colors;
    Points.Reserve(Dye.Num());
    Normals.Reserve(Dye.Num());
    Tangents.Reserve(Dye.Num());
    Colors.Reserve(Dye.Num());
    const auto Turned = [&](const Vec &V) { return FVector(Dot(V, Home.X), Dot(V, Home.Y), Dot(V, Home.Z)); };
    TArray<Vec> Fine, Bands, Soft;
    TArray<float> Shades;
    for (int N = 0; N < (Hair < 0 ? int(Fabric.Panels.size()) : Hair); ++N)
    {
        const Cloth::Panel &P = Fabric.Panels[N];
        const int Columns = N ? CapePattern::SilkColumns : CapePattern::Columns, Rows = N ? CapePattern::SilkRows : CapePattern::Rows;
        // Ease the last corners out of the grid. The threads keep theirs.
        Soft.SetNumUninitialized(P.Columns * P.Rows);
        for (int J = 0; J < P.Rows; ++J)
            for (int I = 0; I < P.Columns; ++I)
            {
                const Vec &At = Fabric.Points[P.At(I, J)];
                Vec Sum = At * 4.f;
                float Weight = 4.f;
                auto Near = [&](int U, int V) {
                    if (U >= 0 && U < P.Columns && V >= 0 && V < P.Rows)
                    {
                        Sum += Fabric.Points[P.At(U, V)];
                        Weight += 1.f;
                    }
                };
                if (J && I && I < P.Columns - 1 && J < P.Rows - 1)
                {
                    Near(I - 1, J);
                    Near(I + 1, J);
                    Near(I, J - 1);
                    Near(I, J + 1);
                }
                Soft[J * P.Columns + I] = Sum * (1.f / Weight);
            }
        Bands.SetNumUninitialized(P.Columns * Rows);
        for (int J = 0; J < Rows; ++J)
        {
            const Curve C((N ? J / (Rows - 1.) : CapePattern::Down(J)) * (P.Rows - 1), P.Rows);
            for (int I = 0; I < P.Columns; ++I)
            {
                Vec Sum;
                for (int K = 0; K < 4; ++K)
                    Sum += Soft[C.At[K] * P.Columns + I] * C.By[K];
                Bands[J * P.Columns + I] = Sum;
            }
        }
        Fine.SetNumUninitialized(Columns * Rows);
        if (P.Columns == 1)
        {
            // A ribbon turns slowly about its thread, and tapers to a point.
            const Vec Edge = Home.X * .18f - Home.Y * .7f + Home.Z * .7f;
            for (int J = 0; J < Rows; ++J)
            {
                const float T = J / (Rows - 1.f), Width = .4f + (1.f - T * T) * 9.f;
                const Vec Along = Unit(Bands[FMath::Min(J + 1, Rows - 1)] - Bands[FMath::Max(J - 1, 0)]);
                const Vec Flat = Unit(Edge - Along * Dot(Edge, Along));
                const float Turn = .75f * T * FMath::Sin(4.6f * T - float(FMath::Fmod(Seen * 1.9, UE_DOUBLE_TWO_PI)) + 2.f * N);
                const Vec Side = Flat * FMath::Cos(Turn) + Cross(Along, Flat) * FMath::Sin(Turn);
                for (int I = 0; I < Columns; ++I)
                    Fine[J * Columns + I] = Bands[J] + Side * (Width * (I / (Columns - 1.f) - .5f)) +
                                            Cross(Along, Side) * (Width * .16f * FMath::Square(I / (Columns - 1.f) * 2.f - 1.f));
            }
        }
        else
            for (int I = 0; I < Columns; ++I)
            {
                const Curve C(double(I) * (P.Columns - 1) / (Columns - 1), P.Columns);
                for (int J = 0; J < Rows; ++J)
                {
                    Vec Sum;
                    for (int K = 0; K < 4; ++K)
                        Sum += Bands[J * P.Columns + C.At[K]] * C.By[K];
                    Fine[J * Columns + I] = Sum;
                }
            }
        if (!N)
            Pleat(Fine, Shades);
        const Vec *Row = Fine.GetData();
        for (int J = 0; J < Rows; ++J, Row += Columns)
            for (int I = 0; I < Columns; ++I)
            {
                const Vec Across = Row[FMath::Min(I + 1, Columns - 1)] - Row[FMath::Max(I - 1, 0)];
                const Vec Down = Row[I + (J + 1 < Rows ? Columns : 0)] - Row[I - (J ? Columns : 0)];
                Points.Add(Turned(Row[I] - Home.P));
                Normals.Add(Turned(Unit(Cross(Across, Down))));
                Tangents.Emplace(Turned(Unit(Across)), false);
                FColor Color = Dye[Points.Num() - 1];
                if (!N)
                {
                    const float Light = Shades[J * Columns + I];
                    Color.R = uint8(FMath::Min(255.f, Color.R * Light));
                    Color.G = uint8(FMath::Min(255.f, Color.G * Light));
                    Color.B = uint8(FMath::Min(255.f, Color.B * Light));
                }
                Colors.Add(Color);
            }
    }
    static const TArray<FVector2D> Same;
    Part->UpdateMeshSection(0, Points, Normals, Same, Same, Same, Same, Colors, Tangents);
}
} // namespace Meadow

// The solved body of this picture, wherever the stage has put it. Everything
// here is read from the placed parts, so a scene only has to pose the hero.
void AMeadowHUD::DrapeCloak(const Cloth::Sling &Strap)
{
#if !UE_BUILD_SHIPPING
    const double Began = FPlatformTime::Seconds();
#endif
    const auto Space = EBoneSpaces::WorldSpace;
    const auto Joint = [&](const TCHAR *Bone) { return Meadow::To(HeroRig->GetBoneLocationByName(Bone, Space)); };
    const double Girth = Hero().Girth;
    Cloth::Wearer Wearer;
    Wearer.Strap = Strap;
    Wearer.Chest = Meadow::To(Body->GetComponentTransform());
#if !UE_BUILD_SHIPPING
    // In a rear fitting the weapon has latched. Check the actual component
    // against the cloth constraint, in the same frame the solver uses.
    if (Reviewing && Wearer.Strap.Weight == 1.f)
    {
        const auto Grip = Wearer.Chest.In(Meadow::To(Sword->GetComponentLocation()));
        const float Miss = Cloth::Length(Grip - Wearer.Strap.Hook);
        if (Miss > .01f)
            UE_LOG(LogTemp, Error, TEXT("Stowed weapon missed the cloak hook by %.3f cm"), Miss);
    }
#endif
    Wearer.Hips = Meadow::To(Legs->GetComponentTransform());
    for (const TCHAR *Side : {TEXT("Lead"), TEXT("Rear")})
    {
        const FString Name(Side);
        const auto Hip = Joint(*(Name + TEXT("Thigh"))), Knee = Joint(*(Name + TEXT("Calf"))), Heel = Joint(*(Name + TEXT("Foot")));
        Wearer.Add(Hip, Knee, 13.5f * Girth);
        Wearer.Add(Knee, Heel, 11.5f * Girth);
    }
    const auto Elbow = Joint(TEXT("Forearm")), Hand = Joint(TEXT("Grip"));
    // The spear hand comes around the edge of the cape to the sling.
    const bool Outside = Strap.Pressure > 0 && Appearance && Appearance->Weapon.Is(TEXT("Spear")) &&
                         Wearer.Chest.In(Hand).Y < 0.f;
    Wearer.Add(Joint(TEXT("SwordArm")), Elbow, 9.f * Girth);
    Wearer.Add(Elbow, Hand, 8.f * Girth, Outside);
    Wearer.Add(Joint(TEXT("GuardArm")), Joint(TEXT("GuardForearm")), 9.f * Girth);
    Wearer.Add(Joint(TEXT("GuardForearm")), Joint(TEXT("GuardGrip")), 8.f * Girth);
    Cloth::Air Wind;
    Wind.Seconds = Swaying();
    Wind.Calm = QuestPreferences::ReducedMotion();
    // A gate and four walls keep out most of the wind, not all of it.
    if (!Staged && (OnLocation ? LastScene : FromScene).Z == 2)
        Wind.Shelter = .62f;
    if (Staged)
    {
        Wind.Shelter = float(Staged->Gale);
        Wind.Gust = Meadow::To(Staged->Gust);
    }
    const bool Mane = Hero().LongHair;
    Cape.Follow(Swaying(), Wearer, Wind, Mane ? Joint(TEXT("Hair2")) : Cloth::Vec());
    if (Mane)
    {
        // Point the two loose lengths of the hair down its strand.
        FVector Down, Above = HeroRig->GetBoneLocationByName(TEXT("Hair2"), Space) - HeroRig->GetBoneLocationByName(TEXT("Hair1"), Space);
        double Below = 0;
        for (const TCHAR *Length : {TEXT("Hair2"), TEXT("Hair3")})
        {
            FTransform Bone = HeroRig->GetBoneTransformByName(Length, Space);
            if (!Below)
                Down = Bone.InverseTransformVectorNoScale(HeroRig->GetBoneLocationByName(TEXT("Hair3"), Space) - Bone.GetLocation());
            Below += Down.Size() + (Below ? 2. : 0.);
            FVector Aim = Meadow::From(Cape.Lock(FMath::Min(Below, Meadow::Cloak::Mane))) - Bone.GetLocation();
            // In a drop it streams out level. It never stands on end.
            Aim.Z = FMath::Min(Aim.Z, -1. - .15 * Aim.Size2D());
            // A thick head of hair bends in a curve and never in a crease.
            const FQuat Bend = FQuat::FindBetweenVectors(Above, Aim);
            Above = Aim = FQuat::Slerp(FQuat::Identity, Bend, FMath::Min(1., FMath::DegreesToRadians(38.) / FMath::Max(Bend.GetAngle(), .01))) * Above;
            Bone.SetRotation(FQuat::FindBetweenVectors(Bone.TransformVectorNoScale(Down), Aim) * Bone.GetRotation());
            HeroRig->SetBoneTransformByName(Length, Bone, Space);
        }
    }
    // The skin and the rigid pieces change in the same picture.
    HeroRig->RefreshBoneTransforms();
    Scarf->SetWorldTransform(Body->GetComponentTransform());
    Cape.Draw(Scarf);
#if !UE_BUILD_SHIPPING
    static const bool Examined = FParse::Param(FCommandLine::Get(), TEXT("QuestCheck")) || FParse::Param(FCommandLine::Get(), TEXT("QuestCloak"));
    if (Examined)
        Cape.Examine(Wearer, (FPlatformTime::Seconds() - Began) * 1000.);
    static const bool CheckFit = FParse::Param(FCommandLine::Get(), TEXT("QuestClearance"));
    if (CheckFit && Reviewing && Appearance && ReviewFrame > 0)
    {
        static ClearanceStudy::Study Fitting;
        Fitting.Trace(ReviewFrame, Swaying(), Cape.Threads().Restarts, *Appearance, Strap.Weight, HeroRig, Scarf,
                      LedHands && LedHands->Armed <= .5 ? nullptr : Sword.Get(), Headgear,
                      Vambrace, OffHand, Shoulder, GuardShoulder);
    }
#endif
#if QUEST_DEBUG_MENU
    LookClose();
    NoteJoints();
#endif
}
