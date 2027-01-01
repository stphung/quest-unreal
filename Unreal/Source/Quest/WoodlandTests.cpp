#include "QuestTerrainArt.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestWoodlandTest, "Quest.Environment.Woodland",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestWoodlandTest::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    using namespace Meadow::Terra;
    // Inspect the actual section and wind channel read by M_Verge.
    auto *Part = NewObject<UProceduralMeshComponent>();
    const V Foot(702., -36., 18.), Rise(0., 19., 240.);
    auto Grow = [&](FirDetail Detail, int Seed, bool Snow, bool Wind) {
        Mesh M(false);
        FirTree(M, Foot, Rise, 0x315c4b, Seed, Detail, .26, Snow, Wind);
        M.Apply(Part, nullptr);
        return Part->GetProcMeshSection(0);
    };
    for (FirDetail Detail : {FirDetail::Skyline, FirDetail::Stand, FirDetail::Specimen, FirDetail::Forked, FirDetail::Alpine})
    {
        const int Limit = Detail == FirDetail::Skyline ? 90 : Detail == FirDetail::Alpine ? 138
                        : Detail == FirDetail::Stand ? 550 : 1400;
        int Most = 0;
        for (int Seed = 0; Seed < 16; ++Seed)
        {
            const FProcMeshSection *Section = Grow(Detail, Seed, Seed % 2, true);
            if (!TestNotNull(TEXT("Tree emitted a mesh section"), Section))
                return false;
            const auto &Vertices = Section->ProcVertexBuffer;
            Most = FMath::Max(Most, int(Vertices.Num()));
            bool Anchored = false, Sway = false;
            for (const FProcMeshVertex &Point : Vertices)
            {
                if (Point.Position.ContainsNaN() || !Point.Normal.IsNormalized() || Point.UV3.ContainsNaN())
                {
                    AddError(TEXT("Invalid point, normal or wind weight"));
                    return false;
                }
                const double Height = Point.Position.Z - Foot.Z;
                if (Height <= 0.)
                {
                    Anchored = true;
                    TestTrue(TEXT("Root never sways"), Point.UV3.Y >= -1.);
                }
                if (Height > Rise.Z * .9 && Point.UV3.Y < -2.)
                    Sway = true;
            }
            TestTrue(TEXT("Root sits in the ground"), Anchored);
            TestTrue(TEXT("Breeze reaches the crown"), Sway);
            TestTrue(TEXT("Crown stays inside the planting envelope"),
                     Section->SectionLocalBox.Max.Z < Foot.Z + Rise.Z * 1.1);
        }
        TestTrue(TEXT("Bounded detail per tree"), Most <= Limit);
        AddInfo(FString::Printf(TEXT("Detail %d, peak %d vertices"), int(Detail), Most));
    }
    const auto Static = Grow(FirDetail::Stand, 31, false, false)->ProcVertexBuffer;
    TestFalse(TEXT("Settlement trees have no verge wind"), Static.ContainsByPredicate(
        [](const FProcMeshVertex &Point) { return Point.UV3.Y < -1.; }));
    const auto &Repeat = Grow(FirDetail::Stand, 31, false, false)->ProcVertexBuffer;
    if (!TestEqual(TEXT("Repeatable vertex count"), Repeat.Num(), Static.Num()))
        return false;
    for (int I = 0; I < Repeat.Num(); ++I)
        if (Repeat[I].Position != Static[I].Position || Repeat[I].Color != Static[I].Color)
        {
            AddError(TEXT("Same planting changed on return"));
            return false;
        }
    Mesh Oak(false);
    const V Bend = Foot + V(12., -43., 120.);
    Bole(Oak, Foot, Bend, Foot + Rise, 32., 0x643829, true);
    Buttress(Oak, Foot, BendPoint(Foot, Bend, Foot + Rise, .39), Foot + V(-106., 52., -11.), 27., 0x643829);
    const int Crown = Oak.FirstVertex();
    Canopy(Oak, Foot + Rise, V(85., 109., 49.), 0x417a38, .23);
    TestTrue(TEXT("Crown budget includes the fringe"), Oak.FirstVertex() - Crown <= 300);
    const int Close = Oak.FirstVertex();
    Canopy(Oak, Foot + Rise, V(13., 14., 7.), 0x417a38, -.21, true);
    TestTrue(TEXT("Close spray budget"), Oak.FirstVertex() - Close <= 1400);
    Oak.ScaleFinish(Close, 1. / 7.5);
    Oak.Apply(Part, nullptr);
    const FProcMeshSection *Tree = Part->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Oak emitted a mesh section"), Tree))
        return false;
    TestTrue(TEXT("Root toe runs below grade"), Tree->SectionLocalBox.Min.Z < Foot.Z - 9.);
    TestFalse(TEXT("Finite oak geometry"), Tree->ProcVertexBuffer.ContainsByPredicate(
        [](const FProcMeshVertex &Point) { return Point.Position.ContainsNaN() || !Point.Normal.IsNormalized(); }));
    bool Wax = false;
    for (int I = 0; I < Tree->ProcVertexBuffer.Num(); ++I)
    {
        const auto &Point = Tree->ProcVertexBuffer[I];
        const auto Kind = I < Crown ? Grain::Bark : Grain::Leaf;
        const double TileWidth = Profile(Kind).RepeatCm / (I < Close ? 1. : 7.5);
        if (Point.Color.A != uint8(Kind) || !FMath::IsNearlyEqual(double(Point.UV1.Y), -TileWidth, .001)
            || Point.UV0.Y != 0. || Point.UV0.X < .48 || Point.UV0.X > .95)
        {
            AddError(FString::Printf(TEXT("Tree vertex %d has grain %d, repeat %.3f, roughness %.3f, metal %.3f"),
                                     I, int(Point.Color.A), -Point.UV1.Y, Point.UV0.X, Point.UV0.Y));
            return false;
        }
        Wax |= I >= Close && Point.UV0.X < .66;
    }
    TestTrue(TEXT("Close crowns have individual waxed leaves"), Wax);
    // Test the sun side after projection onto the flattened crown.
    double Facing = 0., Area = 0.;
    for (int I = 0; I < Tree->ProcIndexBuffer.Num(); I += 3)
    {
        if (Tree->ProcIndexBuffer[I] < uint32(Close))
            continue;
        const auto &A = Tree->ProcVertexBuffer[Tree->ProcIndexBuffer[I]];
        if (A.UV0.X >= .66)
            continue;
        const auto &B = Tree->ProcVertexBuffer[Tree->ProcIndexBuffer[I + 1]];
        const auto &C = Tree->ProcVertexBuffer[Tree->ProcIndexBuffer[I + 2]];
        const V Cross = (C.Position - A.Position) ^ (B.Position - A.Position);
        Area += Cross.Size();
        if ((Cross | (A.Normal + B.Normal + C.Normal)) > 0.)
            Facing += Cross.Size();
    }
    TestTrue(TEXT("Leaf faces agree with the lighting normals"), Facing > .95 * Area);
    // The old road stream continues into flowers, rocks and other trees.
    FRandomStream A(312), B(312);
    Mesh M(false);
    for (int Samples : {11, 13, 19, 32, 48, 63})
    {
        Conifer(M, Foot, Rise, 0x315c4b, false, A, Samples);
        for (int I = 0; I < Samples; ++I)
            B.FRand();
        TestEqual(TEXT("Next planting is stable"), A.GetCurrentSeed(), B.GetCurrentSeed());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestGroveSurfaces, "Quest.Environment.GroveSurfaces",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestGroveSurfaces::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    auto *Part = NewObject<UProceduralMeshComponent>();
    for (int Zone : {1, 2})
        for (int Sub = 1; Sub <= 3; ++Sub)
        {
            Mesh Ground(false), Vista(false), Mist(false);
            Backdrop(Ground, Vista, Mist, Zone, Sub, false, false, 0, FString());
            for (Mesh *Layer : {&Ground, &Vista})
            {
                const bool Sunny = Zone == 1 && Sub == 1;
                const bool Far = Layer == &Vista;
                const FString Name = FString::Printf(TEXT("Grove %d.%d %s"), Zone, Sub, Far ? TEXT("vista") : TEXT("ground"));
                Layer->Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(Name, Section))
                    return false;
                const auto &Vertices = Section->ProcVertexBuffer;
                const auto &Indices = Section->ProcIndexBuffer;
                TSet<Grain> Found;
                int32 Wrong = 0, Mixed = 0, Detached = 0;
                bool Pinned = false, Tip = false;
                for (const auto &P : Vertices)
                {
                    const Grain Kind = Grain(P.Color.A);
                    // Keep the flat sky wash and the distant sun and cloud banks.
                    if (Far && Kind == Grain::Painted &&
                        (Sunny ? P.Position.X > 4300. && P.UV1.X > .30 : P.Position.X == 2250. && P.UV1.X > 1.))
                        continue;
                    Wrong += Kind >= Grain::Count || P.UV1.Y >= 0. || P.Position.ContainsNaN() ||
                             (Profile(Kind).Metal > .5f) != (P.UV0.Y > .5);
                    if (Far && !Sunny && P.UV3.Y <= -1.)
                    {
                        // A branch and its leaves must sample wind in the same space.
                        const V Rest(P.UV2.X, P.UV2.Y, P.UV3.X);
                        Detached += !Rest.Equals(P.Position, .001);
                        Pinned |= Kind == Grain::Bark && P.UV3.Y == -1.;
                        Tip |= Kind == Grain::Leaf && P.UV3.Y < -1.5;
                    }
                    Found.Add(Kind);
                }
                for (int I = 0; I + 2 < Indices.Num(); I += 3)
                {
                    const uint8 Role = Vertices[Indices[I]].Color.A;
                    Mixed += Vertices[Indices[I + 1]].Color.A != Role || Vertices[Indices[I + 2]].Color.A != Role;
                }
                TestEqual(Name + TEXT(" invalid physical vertices"), Wrong, 0);
                TestEqual(Name + TEXT(" triangles crossing finish IDs"), Mixed, 0);
                TestTrue(Name + TEXT(" bark and foliage"), Found.Contains(Grain::Bark) &&
                         Found.Contains(Sunny && Far ? Grain::Needles : Grain::Leaf));
                if (!Far)
                    TestTrue(Name + TEXT(" trail and stones"), Found.Contains(Grain::Soil) && Found.Contains(Grain::Rock));
                if (Far && !Sunny)
                {
                    TestEqual(Name + TEXT(" inconsistent wind coordinates"), Detached, 0);
                    TestTrue(Name + TEXT(" fixed joints and moving leaves"), Pinned && Tip);
                }
                if (Sunny && Far)
                    TestTrue(Name + TEXT(" keep and road"), Found.Contains(Grain::Stone) && Found.Contains(Grain::Soil));
                // The opening pullback can see past the old edge at X = -384 cm.
                if (Sunny && !Far)
                    for (int Y : {-450, 0, 450})
                        TestTrue(FString::Printf(TEXT("Opening foreground reaches below the frame at Y=%d"), Y),
                                 Vertices.ContainsByPredicate([Y](const FProcMeshVertex &P) {
                                     return P.Color.A == uint8(Grain::Grass) && P.Position.X <= -560. &&
                                            FMath::Abs(P.Position.Y - Y) < 17.;
                                 }));
                if (!Far && !(Zone == 1 && Sub == 3))
                    TestTrue(Name + TEXT(" grass at the verge"), Found.Contains(Grain::Grass));
                if (Zone == 2 && Sub == 3)
                    TestTrue(Name + TEXT(" silk and dew"), Found.Contains(Grain::Satin) && Found.Contains(Grain::Water));
            }
        }
    return true;
}
#endif
