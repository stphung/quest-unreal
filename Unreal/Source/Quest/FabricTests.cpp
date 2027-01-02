#include "MeadowMesh.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Cinema.h"
#include "Cloak.h"
#include "Gloves.h"
#include "Harness.h"
#include "Smithy.h"
#include "Tunic.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSteelTest, "Quest.Environment.SharedSteel",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestSteelTest::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    // Read the finished sections, including the corners split at metal seams.
    // A steel selector alone cannot detect a corner carrying iron's roughness.
    const auto Steel = Profile(Grain::Steel);
    const auto Gold = Profile(Grain::Gold);
    auto Check = [&](const TCHAR *Name, Mesh &Model, bool Anvil) {
        auto *Part = NewObject<UProceduralMeshComponent>();
        Model.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section))
            return;
        int32 Regular = 0, Ground = 0, Wrong = 0, Trim = 0, WrongTrim = 0;
        for (const auto &P : Section->ProcVertexBuffer)
        {
            if (P.Color.A == uint8(Grain::Gold))
            {
                // Epic armor overrides the polish. The anvil uses ordinary gold.
                ++Trim;
                if (P.UV0.X != (Anvil ? Gold.Roughness : .28f) || P.UV0.Y != Gold.Metal || P.UV1.Y != -Gold.RepeatCm)
                    ++WrongTrim;
            }
            if (P.Color.A != uint8(Grain::Steel))
                continue;
            if (P.UV0.Y == Steel.Metal && P.UV0.X == Steel.Roughness && P.UV1.Y == -Steel.RepeatCm)
                ++Regular;
            else if (Anvil && P.UV0.Y == Steel.Metal && P.UV0.X == .4f && P.UV1.Y == -Steel.RepeatCm * .32f)
                ++Ground;
            else
                ++Wrong;
        }
        TestTrue(FString::Printf(TEXT("%s uses shared steel"), Name), Regular > 0);
        TestEqual(FString::Printf(TEXT("%s steel corners with another finish"), Name), Wrong, 0);
        TestTrue(FString::Printf(TEXT("%s has gold trim"), Name), Trim > 0);
        TestEqual(FString::Printf(TEXT("%s gold corners with another finish"), Name), WrongTrim, 0);
        if (Anvil)
            TestTrue(TEXT("The anvil face keeps its shorter repeat and local polish"), Ground > 0);
        AddInfo(FString::Printf(TEXT("%s vertices: %d steel, %d ground steel, %d gold"), Name, Regular, Ground, Trim));
    };
    Outfit Gear;
    Gear.Armor = Piece{TEXT("Plate Mail"), TEXT("Epic")};
    Gear.Weapon = Piece{TEXT("Greatsword"), TEXT("Epic")};
    Traveler Hero(Gear);
    Check(TEXT("Plate Mail"), Hero.Chest, false);
    // The last cells of a quillon or rivet close at a point. Find
    // complete cells by their shared diagonal even beside those tips.
    auto Bevels = [&](const TCHAR *Name, Mesh &Model, bool Guard) {
        auto *Part = NewObject<UProceduralMeshComponent>();
        Model.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section))
            return;
        const auto &Indices = Section->ProcIndexBuffer;
        const auto Corner = [&](int I) -> const FProcMeshVertex & {
            return Section->ProcVertexBuffer[Indices[I]];
        };
        int Cells = 0, Split = 0;
        TSet<Grain> Found;
        for (int I = 0; I + 5 < Indices.Num(); I += 3)
        {
            // Outside the blade and socket, only the swept guard extends
            // past 20 cm on either side of Rowan's greatsword.
            if (Guard && FMath::Abs(Corner(I).Position.Y) <= 20.)
                continue;
            if (Corner(I + 1).Position != Corner(I + 3).Position || Corner(I + 2).Position != Corner(I + 5).Position)
                continue;
            ++Cells;
            Found.Add(Grain(Corner(I).Color.A));
            Split += Corner(I).Color.A != Corner(I + 3).Color.A;
        }
        TestTrue(Name, Cells > 300 && Found.Contains(Grain::Gold) &&
                 Found.Contains(Grain::Iron) && Found.Contains(Grain::WornSteel));
        TestEqual(FString::Printf(TEXT("%s bevels split diagonally"), Name), Split, 0);
    };
    // The first hip shield follows the coat and the three riding-tab strips.
    // Its brushed return and edge both need a complete band, on hide as well as metal.
    for (const TCHAR *Model : {TEXT("Leather Armor"), TEXT("Plate Mail")})
    {
        Outfit Set;
        Set.Armor = Piece{Model, TEXT("Epic")};
        const bool Hide = Set.Armor.Is(TEXT("Leather Armor"));
        const Grain Field = Hide ? Grain::Leather : Grain::WornSteel;
        const Grain Edge = Hide ? Grain::Rawhide : Grain::Gold;
        Traveler Fitted(Set);
        auto *Part = NewObject<UProceduralMeshComponent>();
        Fitted.Legs.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        constexpr int First = 6 * ((Tunic::Width - 1) * (Tunic::Height - 1 + 6) + 22 * 18);
        const int Ring = 5 * (Hide ? 8 : 9);
        if (!TestNotNull(Model, Section) ||
            !TestTrue(Model, Section->ProcIndexBuffer.Num() >= First + 3 * 31 * Ring))
            return false;
        double Low = 1., High = 0.;
        int Wrong = 0;
        for (int I = 0; I < 3 * 31 * Ring; ++I)
        {
            const int Course = I / (6 * Ring);
            const auto &P = Section->ProcVertexBuffer[Section->ProcIndexBuffer[First + I]];
            const Grain Kind = Course >= 4 && Course < 9 ? Edge : Field;
            Wrong += P.Color.A != uint8(Kind) || P.UV0.Y != Profile(Kind).Metal ||
                     P.UV1.Y != -Profile(Kind).RepeatCm || P.UV0.X < .35f || P.UV0.X > .94f;
            if (Course == 12)
            {
                Low = FMath::Min(Low, P.UV0.X);
                High = FMath::Max(High, P.UV0.X);
            }
        }
        TestEqual(FString::Printf(TEXT("%s complete brushed panel courses"), Model), Wrong, 0);
        TestTrue(FString::Printf(TEXT("%s keeps the local polish across the field"), Model), High - Low > .055);
    }

    Mesh Breast(false);
    Harness::Cuirass(Breast, Gear.Armor, Finish(Grain::Steel, 0x95b5c9), Bench::Binding(Gear.Armor));
    Bevels(TEXT("Cuirass"), Breast, false);
    Bevels(TEXT("Greatsword guard"), Hero.Weapon, true);

    Mesh Anvil(true);
    Temper::Anvil(Anvil);
    Check(TEXT("Anvil"), Anvil, true);

    // The scale pattern has a dark turn at both sides, a bound lip and
    // two faces either side of the ridge. The last course closes the lip.
    for (Figure Body : {Figure::Aspen, Figure::Rowan})
    {
        Outfit Set;
        Set.Body = Body;
        Set.Armor = Piece{TEXT("Scale Mail"), Body == Figure::Aspen ? TEXT("Epic") : TEXT("Common")};
        Traveler Fitted(Set);
        const Finish Edge = Bench::Binding(Set.Armor);
        auto Plates = [&](const TCHAR *Name, Mesh &Model, bool Shoulder) {
            auto *Part = NewObject<UProceduralMeshComponent>();
            Model.Apply(Part, nullptr);
            const auto *Section = Part->GetProcMeshSection(0);
            if (!TestNotNull(Name, Section))
                return;
            const auto &Indices = Section->ProcIndexBuffer;
            const auto Corner = [&](int I) -> const FProcMeshVertex & { return Section->ProcVertexBuffer[Indices[I]]; };
            // The hip starts after the coat, welt, riding tab and eight-sided
            // backing. The shoulder plates follow the last dark linen recess.
            constexpr int Coat = (Tunic::Width - 1) * (Tunic::Height - 1 + 6) + 22 * 18;
            int Start = Shoulder ? 0 : 6 * Coat + 3 * (8 * 5 * 31);
            if (Shoulder)
                for (int I = 0; I < Indices.Num(); ++I)
                    if (Corner(I).Color.A == uint8(Grain::Linen))
                        Start = I + 1;
            constexpr int Size = 6 * 14 * 14;
            const int Count = Shoulder ? 8 : 7;
            if (!TestTrue(Name, Start > 0 && Start + Count * Size <= Indices.Num()))
                return;
            int Split = 0, Wrong = 0;
            for (int J = 0; J < Count; ++J)
            {
                int Turn = 0, Lip = 0, Patina = 0, Teal = 0;
                for (int K = 0; K < Size; ++K)
                {
                    const int I = Start + J * Size + K;
                    const auto &P = Corner(I);
                    const Grain Kind = Grain(P.Color.A);
                    const auto Metal = Profile(Kind);
                    Split += P.Color.A != Corner(I - K % 6).Color.A;
                    Wrong += P.UV0.Y != Metal.Metal || P.UV1.Y != -Metal.RepeatCm;
                    Turn += Kind == Grain::Iron && P.UV0.X == Metal.Roughness;
                    Lip += Kind == Edge.Kind && P.UV0.X == Edge.Roughness;
                    Patina += Kind == Grain::Bronze && P.UV0.X == Metal.Roughness;
                    Teal += Kind == Grain::Steel && P.UV0.X == .35f;
                }
                // The two lowest plates alone use the quality-specific binding.
                Wrong += Turn != 6 * 28 || Teal != 6 * 65 || Lip != (J < 2 ? 6 * 38 : 0)
                         || Patina != 6 * (J < 2 ? 65 : 103);
            }
            TestEqual(FString::Printf(TEXT("%s diagonal finishes"), Name), Split, 0);
            TestEqual(FString::Printf(TEXT("%s black return, lip and polished flanks"), Name), Wrong, 0);
        };
        Plates(TEXT("Shoulder scales"), Fitted.Shoulder, true);
        Plates(TEXT("Hip scales"), Fitted.Legs, false);
    }

    // Turned and fluted bands change alloy along a row or a column. A
    // per-triangle majority can leave every triangle valid but put a row
    // of sawteeth down the whole band. Read both faces of each cell.
    auto Bands = [&](const TCHAR *Name, Mesh &Model, int First, int Count, std::initializer_list<Grain> Expected) {
        auto *Part = NewObject<UProceduralMeshComponent>();
        Model.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section) ||
            !TestTrue(Name, Section->ProcIndexBuffer.Num() >= 6 * (First + Count)))
            return;
        const auto Corner = [&](int I) -> const FProcMeshVertex & {
            return Section->ProcVertexBuffer[Section->ProcIndexBuffer[I]];
        };
        int Split = 0, Wrong = 0;
        TSet<Grain> Found;
        for (int I = 6 * First; I < 6 * (First + Count); I += 6)
        {
            const Grain Kind = Grain(Corner(I).Color.A);
            const auto Metal = Profile(Kind);
            Found.Add(Kind);
            bool Mixed = false;
            for (int J = 0; J < 6; ++J)
            {
                const auto &P = Corner(I + J);
                Mixed |= Grain(P.Color.A) != Kind;
                Wrong += P.UV0.X != Metal.Roughness || P.UV0.Y != Metal.Metal || P.UV1.Y != -Metal.RepeatCm;
            }
            Split += Mixed;
        }
        TestEqual(FString::Printf(TEXT("%s cells split diagonally"), Name), Split, 0);
        TestEqual(FString::Printf(TEXT("%s corners with another finish"), Name), Wrong, 0);
        TestEqual(FString::Printf(TEXT("%s finish count"), Name), Found.Num(), int(Expected.size()));
        for (Grain Kind : Expected)
            TestTrue(Name, Found.Contains(Kind));
    };
    // Each drawn link has 14 by 5 cells. Work back from the first link
    // to the lip on both sides of a coif and on the fitted arm and hip.
    auto MailEdge = [&](const TCHAR *Name, Mesh &Model, Finish Edge, int Links, int Curtains, bool Sleeve) {
        auto *Part = NewObject<UProceduralMeshComponent>();
        Model.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section))
            return;
        const auto &Indices = Section->ProcIndexBuffer;
        const auto Vertex = [&](int I) -> const FProcMeshVertex & { return Section->ProcVertexBuffer[Indices[I]]; };
        const auto Is = [&](int I, Grain Kind) { return Vertex(I).Color.A == uint8(Kind); };
        const int Length = 6 * 14 * 5 * Links;
        constexpr int Row = 6 * 22, Lining = 7 * Row, Band = 6 * 40;
        int Found = 0, Wrong = 0;
        for (int I = Lining + (Sleeve ? 11 * Band : 0); I + Length <= Indices.Num(); I += 3)
        {
            if (!Is(I - 3, Grain::Iron) || !Is(I, Grain::Steel))
                continue;
            int End = I;
            while (End < I + Length && Is(End, Grain::Steel))
                ++End;
            if (End != I + Length)
                continue;
            ++Found;
            const int Start = I - Lining;
            const auto CheckCourse = [&](int K, Grain Kind) {
                const auto &P = Vertex(K);
                const auto Metal = Profile(Kind);
                const float Polish = Kind == Edge.Kind ? Edge.Roughness : Metal.Roughness;
                Wrong += !Is(K, Kind) || P.UV0.X != Polish || P.UV0.Y != Metal.Metal || P.UV1.Y != -Metal.RepeatCm;
            };
            for (int K = 0; K < Lining; ++K)
                CheckCourse(Start + K, K < Row ? Edge.Kind : Grain::Iron);
            if (Sleeve)
                for (int K = 0; K < 11 * Band; ++K)
                    CheckCourse(Start - 11 * Band + K, K >= 6 * Band && K < 8 * Band ? Edge.Kind : Grain::WornSteel);
            I = End - 3;
        }
        TestEqual(FString::Printf(TEXT("%s complete link curtains"), Name), Found, Curtains);
        TestEqual(FString::Printf(TEXT("%s lining and rolled edge corners"), Name), Wrong, 0);
    };
    for (Figure Body : {Figure::Aspen, Figure::Rowan})
    {
        Outfit Set;
        Set.Body = Body;
        const TCHAR *Grade = Body == Figure::Aspen ? TEXT("Common") : TEXT("Epic");
        Set.Armor = Piece{TEXT("Chain Mail"), Grade};
        Set.Helmet = Piece{TEXT("Coif"), Grade};
        Traveler Fitted(Set);
        const Finish Edge = Bench::Binding(Set.Armor);
        MailEdge(TEXT("Coif"), Fitted.Headgear, Edge, 68, 2, false);
        MailEdge(TEXT("Shoulder"), Fitted.Shoulder, Edge, 68, 1, true);
        MailEdge(TEXT("Hip"), Fitted.Legs, Edge, 102, 1, false);
    }

    Mesh Vent(false);
    Harness::Ventail(Vent, [](double A, double T, double Lift) { return V(Lift, 25. * A, 20. * T); },
                     Finish(Grain::Steel, 0x95b5c9), Finish(Grain::WornSteel, 0x385572));
    Bands(TEXT("Pierced visor"), Vent, 0, 3 * 16 * 16 + 6 * 64 * 9, {Grain::Steel, Grain::WornSteel, Grain::Iron});
    for (const TCHAR *Name : {TEXT("Helm"), TEXT("Coif"), TEXT("Crown")})
    {
        Outfit Set;
        Set.Helmet = Piece{Name, TEXT("Legendary")};
        Traveler Fitted(Set);
        if (Set.Helmet.Is(TEXT("Crown")))
            Bands(TEXT("Crown and leaves"), Fitted.Headgear, 0, 128 * 14 + 2 * 18 * (3 * 16 + 11),
                  {Grain::Gold, Grain::Bronze, Grain::Steel});
        else if (Set.Helmet.Is(TEXT("Helm")))
            Bands(TEXT("Helm ribs and brow"), Fitted.Headgear, 80 * 21, 4 * 9 * 20 + 76 * 14,
                  {Grain::Iron, Grain::Gold, Grain::Linen});
        else
            Bands(TEXT("Coif ribs"), Fitted.Headgear, 80 * 21, 6 * 9 * 20, {Grain::Iron, Grain::Steel});
    }

    // Every facet sits in a recessed metal seat. Neither a dark stone nor
    // a change in its light should change the finish on the return.
    for (float Light : {0.f, .38f, 1.28f})
    {
        const Finish Gem(Grain::Crystal, Light > .5f ? 0x459cc9 : 0xb47cd7, .21f, 0, Light);
        Mesh Mount;
        Bench::Jewel(Mount, V::ZeroVector, 4., 6., Gem, Finish(Grain::Bronze, 0xad7037));
        auto *Part = NewObject<UProceduralMeshComponent>();
        Mount.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Jewel has a section"), Section))
            return false;
        int Facets = 0, Bad = 0;
        for (uint32 Index : Section->ProcIndexBuffer)
        {
            const auto &P = Section->ProcVertexBuffer[Index];
            const bool Crystal = P.Color.A == uint8(Grain::Crystal);
            Facets += Crystal;
            Bad += Crystal ? P.UV0.Y != 0 || P.UV1.X != Light
                           : P.Color.A != uint8(Grain::Bronze) || P.UV0.Y != Profile(Grain::Bronze).Metal || P.UV1.X != 0;
        }
        TestEqual(TEXT("Each of twelve sectors keeps its three facets"), Facets, 12 * 3 * 3);
        TestEqual(TEXT("Metal socket and crystal keep separate finishes and light"), Bad, 0);
    }
    return true;
}

// Walk the two sections in original triangle order. A split may duplicate
// vertices on the seam, but every drawn corner must still match the full mesh.
static bool MatchesWholeHand(Meadow::Handwear &Hand, UProceduralMeshComponent *Live, UProceduralMeshComponent *Reference)
{
    Hand.Still().Apply(Reference, nullptr);
    const auto *Whole = Reference->GetProcMeshSection(0);
    const FProcMeshSection *Sections[] = {Live->GetProcMeshSection(0), Live->GetProcMeshSection(1)};
    if (!Whole || Live->GetNumSections() != 2 || !Sections[0] || !Sections[1] ||
        Sections[0]->ProcIndexBuffer.IsEmpty() || Sections[1]->ProcIndexBuffer.IsEmpty() ||
        Whole->ProcIndexBuffer.Num() != Sections[0]->ProcIndexBuffer.Num() + Sections[1]->ProcIndexBuffer.Num())
        return false;
    const auto Corner = [](const FProcMeshSection &Mesh, int32 I) -> const FProcMeshVertex & {
        return Mesh.ProcVertexBuffer[Mesh.ProcIndexBuffer[I]];
    };
    int32 Next[2]{};
    for (int32 I = 0; I < Whole->ProcIndexBuffer.Num(); I += 3)
    {
        auto Matches = [&](int32 S) {
            if (Next[S] + 2 >= Sections[S]->ProcIndexBuffer.Num())
                return false;
            for (int32 D = 0; D < 3; ++D)
            {
                const auto &A = Corner(*Whole, I + D), &B = Corner(*Sections[S], Next[S] + D);
                if (A.Position != B.Position || A.Normal != B.Normal || A.Tangent.TangentX != B.Tangent.TangentX ||
                    A.Tangent.bFlipTangentY != B.Tangent.bFlipTangentY || A.Color != B.Color ||
                    A.UV0 != B.UV0 || A.UV1 != B.UV1 || A.UV2 != B.UV2 || A.UV3 != B.UV3)
                    return false;
            }
            Next[S] += 3;
            return true;
        };
        if (!Matches(0) && !Matches(1))
            return false;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestFabricTest, "Quest.Environment.Fabrics",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestFabricTest::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    // Two triangles from one patch cell have the same diagonal and
    // normals, even where a boundary has two copies of a vertex.
    auto Courses = [&](const TCHAR *Name, Mesh &Model, std::initializer_list<Grain> Required) {
        auto *Component = NewObject<UProceduralMeshComponent>();
        Model.Apply(Component, nullptr);
        const auto *Section = Component->GetProcMeshSection(0);
        if (!TestNotNull(Name, Section))
            return;
        const auto &Index = Section->ProcIndexBuffer;
        const auto At = [&](int I) -> const FProcMeshVertex & { return Section->ProcVertexBuffer[Index[I]]; };
        int Seen = 0, Wrong = 0;
        TSet<Grain> Materials;
        for (int I = 0; I + 5 < Index.Num(); I += 3)
        {
            if (At(I + 1).Position != At(I + 3).Position || At(I + 2).Position != At(I + 5).Position ||
                At(I + 1).Normal != At(I + 3).Normal || At(I + 2).Normal != At(I + 5).Normal)
                continue;
            ++Seen;
            const Grain Kind = Grain(At(I).Color.A);
            Materials.Add(Kind);
            const auto Response = Profile(Kind);
            for (int K = 0; K < 6; ++K)
            {
                const auto &P = At(I + K);
                Wrong += P.Color.A != uint8(Kind) || P.UV0.Y != Response.Metal || P.UV1.Y != -Response.RepeatCm;
            }
        }
        TestTrue(FString::Printf(TEXT("%s has paired cells"), Name), Seen > 100);
        TestEqual(FString::Printf(TEXT("%s mismatched binding corners"), Name), Wrong, 0);
        for (Grain Needed : Required)
            TestTrue(Name, Materials.Contains(Needed));
    };
    for (const TCHAR *Name : {TEXT("Leather Armor"), TEXT("Chain Mail"), TEXT("Scale Mail")})
    {
        Piece Armor{Name, TEXT("Epic")};
        const Grain Body = Armor.Is(TEXT("Leather Armor")) ? Grain::Leather : Grain::Steel;
        Mesh Jack(false);
        Harness::Jack(Jack, Armor, Finish(Body, 0x35757b), Bench::Binding(Armor));
        Courses(Name, Jack, {Body, Grain::Gold, Grain::Iron, Grain::WornSteel});
    }

    // The road crest shares a sculpt with the loose cinematic feather.
    // Exercise both decoders without changing the approved film colour.
    for (Figure Body : {Figure::Aspen, Figure::Rowan})
        for (int Rank = 1; Rank <= 10; ++Rank)
            for (bool Road : {false, true})
            {
                Outfit Gear;
                Gear.Body = Body;
                Gear.Ascension = Rank;
                Mesh Crest(false);
                Crest.FinishCuts = Road;
                Cinema::AscensionCrest(Crest, Gear);
                auto *Part = NewObject<UProceduralMeshComponent>();
                Crest.Apply(Part, nullptr);
                const auto *Section = Part->GetProcMeshSection(0);
                if (!TestNotNull(TEXT("Ascension crest"), Section))
                    return false;
                int32 Vanes = 0, Quills = 0, Other = 0;
                for (const auto &P : Section->ProcVertexBuffer)
                {
                    const Grain Kind = Grain(P.Color.A);
                    if (Kind == Grain::Feather && P.UV0.Y == 0.)
                        ++Vanes;
                    else if (Kind == Grain::Gold && P.UV0.Y > .5)
                        ++Quills;
                    else if (Kind != Grain::Painted)
                        ++Other;
                }
                TestEqual(TEXT("Crest finish outside the vane and spine"), Other, 0);
                if (Road)
                    TestTrue(TEXT("Feather vanes and gold quills cover the whole crest"),
                             Vanes && Quills && Vanes + Quills == Section->ProcVertexBuffer.Num());
                else
                    TestEqual(TEXT("Film keeps its original paint"), Vanes + Quills, 0);
            }

    auto *Live = NewObject<UProceduralMeshComponent>();
    auto *Reference = NewObject<UProceduralMeshComponent>();
    for (Figure Body : {Figure::Aspen, Figure::Rowan})
        for (bool Right : {false, true})
            for (const TCHAR *Grade : {TEXT(""), TEXT("Common"), TEXT("Magic"), TEXT("Rare"), TEXT("Epic"), TEXT("Legendary")})
            {
                Outfit Gear;
                Gear.Body = Body;
                if (*Grade)
                    Gear.Gloves = Piece{TEXT("Gauntlets"), Grade};
                Handwear Hand(Gear, Right);
                Hand.Show(Live, nullptr);
                Hand.Pose(2.4, 1., {});
                Hand.Update(Live);
                if (!TestTrue(TEXT("Gripping the shaft preserves the whole glove"), MatchesWholeHand(Hand, Live, Reference)))
                    return false;
                if (!*Grade)
                {
                    int32 Plain = 0, Polished = 0;
                    for (const auto &P : Reference->GetProcMeshSection(0)->ProcVertexBuffer)
                    {
                        Plain += P.Color.A != uint8(Grain::Skin) || P.UV1.Y != -Profile(Grain::Skin).RepeatCm ||
                                 P.UV0.Y != 0.f;
                        Polished += P.UV0.X < .5f;
                    }
                    TestEqual(TEXT("Fingertips keep the same skin grain"), Plain, 0);
                    TestTrue(TEXT("Nails keep their own polish"), Polished > 0);
                }
                if (*Grade)
                {
                    // Fifteen blued plates and the bright thumb plate use the
                    // glove's binding. The thumb needs a split only for gold.
                    const auto &Whole = *Reference->GetProcMeshSection(0);
                    const auto &Vertices = Whole.ProcVertexBuffer;
                    const auto &Indices = Whole.ProcIndexBuffer;
                    const Finish Rim = Bench::Binding(Gear.Gloves);
                    TMap<V, V> Edges;
                    int Mixed = 0, Wrong = 0, Joined = 0;
                    for (int I = 0; I < Indices.Num(); I += 3)
                    {
                        const uint8 Layer = Vertices[Indices[I]].Color.A;
                        Mixed += Layer != Vertices[Indices[I + 1]].Color.A || Layer != Vertices[Indices[I + 2]].Color.A;
                    }
                    for (const auto &P : Vertices)
                        if (P.Color.A == uint8(Rim.Kind) && P.UV0.X == Rim.Roughness && P.UV0.Y == Rim.Metal &&
                            P.UV1.Y == -Profile(Rim.Kind).RepeatCm)
                            Edges.Add(P.Position, P.Normal);
                    for (const auto &P : Vertices)
                    {
                        const Grain Kind = Grain(P.Color.A);
                        if (Kind != Grain::Steel && Kind != Grain::WornSteel)
                            continue;
                        const auto Metal = Profile(Kind);
                        Wrong += P.UV0.Y != Metal.Metal || P.UV0.X != Metal.Roughness || P.UV1.Y != -Metal.RepeatCm;
                        if (Kind != Rim.Kind)
                            if (const V *Normal = Edges.Find(P.Position))
                                Joined += *Normal == P.Normal;
                    }
                    TestEqual(TEXT("No gauntlet triangle blends material layers"), Mixed, 0);
                    TestEqual(TEXT("Steel keeps its own metal, polish and repeat"), Wrong, 0);
                    const TCHAR *Side = Right ? TEXT("right") : TEXT("left");
                    TestEqual(FString::Printf(TEXT("%s %s gauntlet rims stay joined"), Grade, Side), Joined,
                              (Rim.Kind == Grain::Steel ? 15 : 16) * 21);
                }
                Hand.Bend({12., 40., 7.});
                Hand.Update(Live);
                TestTrue(TEXT("Turning the wrist alone preserves the whole glove"), MatchesWholeHand(Hand, Live, Reference));
                Hand.Pose(0., 0., {});
                Hand.Update(Live);
                TestTrue(TEXT("Releasing the grip updates both sides of the seam"), MatchesWholeHand(Hand, Live, Reference));
            }
    const Finish Red(0xa3322c, .6f, .4f, .23f);
    const Finish Panel = Red.Woven(Grain::Canvas, .82f, .75f);
    const SurfaceProfile Bolt = Profile(Grain::Canvas);
    TestTrue(TEXT("Wear keeps dye and glow"), Red.Color == Panel.Color && Red.Glow == Panel.Glow);
    TestTrue(TEXT("Canvas stays a dielectric"), Panel.Metal == 0.f && Panel.Roughness < Bolt.Roughness);
    TestTrue(TEXT("Book edges, wings and generic paint have no nap"),
             Profile(Grain::Linen).Nap == 0 && Profile(Grain::Velvet).Nap == 0 && Profile(Grain::Painted).Nap == 0);
    auto *Part = NewObject<UProceduralMeshComponent>();
    // Rebuild a sheet under two gusts. Keep the cut and wind weights at every point.
    for (double Gust : {-7., 13.})
    {
        Mesh Sail(false);
        Sail.Cloth([Gust](double U, double T) { return V(Gust * T, 7 * U, 15 - T * 6); }, 2, 2, Panel);
        Sail.Breeze(0, 0, 15, 3.);
        Sail.Pattern(0, [](int I, V) { return V(0., 7 * (I % 3), 15 - (I / 3) * 6); });
        Sail.Apply(Part, nullptr);
        auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Sail emitted a section"), Section) ||
            !TestEqual(TEXT("One vertex per pattern point"), Section->ProcVertexBuffer.Num(), 9))
            return false;
        int I = 0;
        for (const auto &P : Section->ProcVertexBuffer)
        {
            TestEqual(TEXT("Canvas layer"), P.Color.A, uint8(Grain::Canvas));
            TestTrue(TEXT("Repeat follows cut"), FMath::IsNearlyEqual(float(P.UV1.Y), -.82f * Bolt.RepeatCm));
            TestTrue(TEXT("Pressure preserved"), FMath::IsNearlyEqual(float(P.UV0.X), Bolt.Roughness - .075f));
            TestTrue(TEXT("Pattern remains flat"), P.UV2.X == 0 && P.UV2.Y == 7 * (I % 3) && P.UV3.X == 15 - (I / 3) * 6);
            TestTrue(TEXT("Billow and wind preserved"), P.Position.X == Gust * (I / 3) && P.UV3.Y <= -1.);
            ++I;
        }
    }
    Mesh Wrap(false);
    Wrap.Patch(25, 3, [&](int I, int J) -> Mesh::PatchSample {
        const double A = 2. * UE_DOUBLE_PI * I / 24.;
        const V N(cos(A), sin(A), 0.);
        return {N * 8 + V(0., 0., J * 4.), N, Red.Woven(Grain::WashedLinen)};
    });
    Wrap.WrapGrain(0, 25, 3);
    Wrap.Apply(Part, nullptr);
    const auto *Roll = Part->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Wrap emitted a section"), Roll))
        return false;
    for (int J = 0; J < 3; ++J)
    {
        const auto &A = Roll->ProcVertexBuffer[25 * J], &B = Roll->ProcVertexBuffer[25 * J + 24];
        TestTrue(TEXT("No jump across the join"), A.UV2.Equals(B.UV2) &&
                 FMath::IsNearlyEqual(B.UV3.X - A.UV3.X, 4. * Profile(Grain::WashedLinen).RepeatCm));
        TestEqual(TEXT("Wrap width in centimetres"), A.UV2.Y, 4. * J);
    }
    // A boot fold can be narrowed at fitting time. Only recut the roll,
    // even when there are metal pieces either side of the band.
    Mesh Cuff(false);
    auto Clasp = [&](int I, int J) -> Mesh::PatchSample {
        return {V(7., I, J), V(1., 0., 0.), Red.As(Grain::Steel)};
    };
    Cuff.Patch(2, 2, Clasp);
    const int32 Band = Cuff.FirstVertex();
    Cuff.Append(Wrap);
    Cuff.Patch(2, 2, Clasp);
    Cuff.Reshape([](V P) { return V(P.X * .5, P.Y * .5, P.Z); });
    Cuff.FitWeave();
    Cuff.Apply(Part, nullptr);
    const auto *Fitting = Part->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Fitted wrap has a section"), Fitting) ||
        !TestTrue(TEXT("Fitted wrap retains both clasps"), Fitting->ProcVertexBuffer.Num() == Band * 2 + 25 * 3))
        return false;
    const auto &Narrow = Fitting->ProcVertexBuffer;
    TestTrue(TEXT("A fitted roll has two repeats and keeps the same pitch"),
             FMath::IsNearlyEqual(Narrow[Band + 24].UV3.X, 2. * Profile(Grain::WashedLinen).RepeatCm));
    TestTrue(TEXT("Remeasuring the cuff leaves the steel unchanged"),
             Narrow[Band - 1].UV2.Equals(FVector2D(7., 1.)) && Narrow.Last().UV2.Equals(FVector2D(7., 1.)));
    // Splitting the corner of a brass border must not leave a metallic bit
    // on the canvas or interpolate between array layers.
    Mesh Edge(false);
    Edge.Patch(3, 3, [&](int I, int J) -> Mesh::PatchSample {
        return {V(0, I, J), V(-1, 0, 0), I == 0 ? Red.As(Grain::Bronze) : Panel};
    });
    Edge.Apply(Part, nullptr);
    const auto *Strip = Part->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Border emitted a section"), Strip))
        return false;
    for (int I = 0; I < Strip->ProcIndexBuffer.Num(); I += 3)
    {
        const uint8 Layer = Strip->ProcVertexBuffer[Strip->ProcIndexBuffer[I]].Color.A;
        for (int K = I; K < I + 3; ++K)
        {
            const auto &P = Strip->ProcVertexBuffer[Strip->ProcIndexBuffer[K]];
            TestEqual(TEXT("One layer per face"), P.Color.A, Layer);
            if (Layer == uint8(Grain::Canvas))
                TestTrue(TEXT("No metal on cloth"), P.UV0.Y == 0.);
            else
                TestTrue(TEXT("No bare threads on brass"), P.UV0.Y == Profile(Grain::Bronze).Metal);
        }
    }
    // The same split occurs on metal sockets set into masonry. Neither
    // side has textile nap, and the trim has a custom polish.
    Mesh Socket(false);
    const Finish Stone(Grain::Stone, 0x453854), Trim(Grain::Bronze, 0xc7a156, .25f, .98f);
    Socket.Patch(2, 2, [&](int I, int J) -> Mesh::PatchSample {
        return {V(0, I, J), V(-1, 0, 0), I ? Trim : Stone};
    });
    Socket.Apply(Part, nullptr);
    const auto *Joint = Part->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Socket emitted a section"), Joint))
        return false;
    TestEqual(TEXT("Two split corners"), Joint->ProcVertexBuffer.Num(), 6);
    for (const auto &P : Joint->ProcVertexBuffer)
    {
        const Finish &Expected = P.Color.A == uint8(Grain::Bronze) ? Trim : Stone;
        TestTrue(TEXT("Metal and stone retain their own response"),
                 P.UV0.Equals(FVector2D(Expected.Roughness, Expected.Metal)));
    }
    // Match the dye and polish both sides locally. Each split corner
    // should take its own panel's roughness, including that adjustment.
    const Finish Smooth(Grain::Leather, 0x7f4028, .42f), Binding(Grain::Rawhide, 0x7f4028, .66f);
    Mesh Seam(false);
    Seam.Patch(2, 2, [&](int I, int J) -> Mesh::PatchSample {
        return {V(0, I, J), V(-1, 0, 0), I ? Smooth : Binding};
    });
    Seam.Apply(Part, nullptr);
    const auto *Join = Part->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Leather seam emitted a section"), Join))
        return false;
    int SmoothPoints = 0;
    for (const auto &P : Join->ProcVertexBuffer)
    {
        const Finish &Expected = P.Color.A == uint8(Grain::Leather) ? Smooth : Binding;
        SmoothPoints += Expected.Kind == Grain::Leather;
        FColor Dye = Expected.Color.ToFColor(false);
        Dye.A = uint8(Expected.Kind);
        TestTrue(TEXT("Matching dyes retain local polish and repeat"),
                 P.Color == Dye && P.UV0.X == Expected.Roughness && P.UV0.Y == 0. &&
                 P.UV1.Y == -Profile(Expected.Kind).RepeatCm);
    }
    TestEqual(TEXT("One triangle of smooth leather"), SmoothPoints, 3);
    TestEqual(TEXT("One triangle of rawhide"), Join->ProcVertexBuffer.Num() - SmoothPoints, 3);

    // Inspect the complete boots, including the hidden underside and
    // the shared edge between the tread and the first row of plating.
    for (const TCHAR *Name : {TEXT("Boots"), TEXT("Greaves"), TEXT("Shoes"), TEXT("Sabatons"), TEXT("Sleipnir")})
    {
        Outfit Kit;
        Kit.Boots = {Name, FCString::Strcmp(Name, TEXT("Sleipnir")) == 0 ? TEXT("God") : TEXT("Epic")};
        Traveler Shod(Kit);
        for (Mesh *Boot : {&Shod.LeadBoot, &Shod.RearBoot})
            Courses(Name, *Boot, {Grain::Rawhide});
        for (Mesh *Calf : {&Shod.LeadShin, &Shod.RearShin})
            Courses(Name, *Calf, {Grain::Rawhide});
        for (Mesh *Boot : {&Shod.LeadBoot, &Shod.RearBoot})
        {
            Boot->Apply(Part, nullptr);
            const auto *Section = Part->GetProcMeshSection(0);
            if (!TestNotNull(Name, Section))
                return false;
            int Wrong = 0;
            for (const auto &P : Section->ProcVertexBuffer)
            {
                Wrong += P.Color.A == uint8(Grain::Linen);
                const Grain Kind = Grain(P.Color.A);
                if (Kind == Grain::Leather || Kind == Grain::Rawhide)
                    Wrong += P.UV0.X != Profile(Kind).Roughness || P.UV0.Y != 0 || P.UV1.Y != -Profile(Kind).RepeatCm;
            }
            // BootLast starts with the bottom edge of the tread.
            TestTrue(FString::Printf(TEXT("%s has nonmetal hide underfoot"), Name),
                     !Section->ProcVertexBuffer.IsEmpty() && Section->ProcVertexBuffer[0].Color.A == uint8(Grain::Rawhide) && Wrong == 0);
        }
    }

    {
        const Finish Leather(Grain::Leather, 0x7f4028), Bronze(Grain::Bronze, 0xad7037);
        const Finish Steel(Grain::Steel, 0x95b5c9), Iron(Grain::Iron, 0x1b2543);
        const Piece Plate{TEXT("Plate Mail"), TEXT("Epic")};
        const Finish Inset = Bench::Binding(Plate);
        Mesh Waisted, Strong, Wrist, Saddle, Lames;
        Harness::Belt(Waisted, false, Leather, Bronze);
        Harness::Belt(Strong, true, Iron, Inset);
        Harness::Cuff(Wrist, V(0, 42, 0), Piece{TEXT("Gauntlets"), TEXT("Epic")}, Steel, Inset);
        Harness::Stay(Saddle, [](double A, double T) { return V(-12 * sin(A), 12 * cos(A), T * 31); },
                      true, Leather, Bronze);
        Harness::Pauldron(Lames, Plate, Steel, Inset);
        Courses(TEXT("Belt"), Waisted, {Grain::Rawhide, Grain::Leather, Grain::Bronze});
        Courses(TEXT("Clasp"), Strong, {Grain::Rawhide, Grain::Gold, Grain::Iron});
        Courses(TEXT("Cuff"), Wrist, {Grain::Rawhide, Grain::Iron, Grain::Gold});
        Courses(TEXT("Stay"), Saddle, {Grain::Rawhide, Grain::Leather, Grain::Bronze});
        Courses(TEXT("Pauldron"), Lames, {Grain::Rawhide, Grain::Gold, Grain::WornSteel, Grain::MilledWool});
    }

    // The cloth solver indexes the main panel followed by one or two tails.
    // Even the gold-coloured embroidery has to stay on those same vertices.
    // The two front corners added by the fitted coat must keep their own
    // facings. The older coat has a single tab and a woven welt.
    for (Figure Body : {Figure::Rowan, Figure::Aspen})
    {
        Outfit Gear;
        Gear.Body = Body;
        Traveler Hero(Gear);
        Hero.Legs.Apply(Part, nullptr);
        const auto *Legs = Part->GetProcMeshSection(0);
        constexpr int Width = Tunic::Width, Height = Tunic::Height;
        if (!TestNotNull(TEXT("Coat has a section"), Legs) ||
            !TestTrue(TEXT("Coat still has a complete panel"), Legs->ProcVertexBuffer.Num() >= Width * Height))
            return false;
        const auto &Points = Legs->ProcVertexBuffer;
        bool Even = true;
        for (int J = 0; J < Height; ++J)
        {
            const auto &P = Points[J * Width + Width / 2];
            Even &= P.Color.A == uint8(Grain::MilledWool) && P.UV1.Y == -Profile(Grain::MilledWool).RepeatCm;
        }
        TestTrue(TEXT("The wool keeps one scale from belt to hem"), Even);
        const double Middle = Points[(Height / 2) * Width + Width / 2].UV0.X;
        TestTrue(TEXT("Belt and hem wear leaves the middle soft"),
                 Points[Width / 2].UV0.X < Middle && Points[(Height - 1) * Width + Width / 2].UV0.X < Middle);
        const auto Has = [&](Grain Kind) {
            return Points.ContainsByPredicate([Kind](const auto &P) { return P.Color.A == uint8(Kind); });
        };
        if (Body == Figure::Aspen)
        {
            constexpr int Row = (Height - 5) * Width;
            TestTrue(TEXT("Both riding edges turn back into velvet"),
                     Hero.Skirt.IsValid() && Points[Row].Color.A == uint8(Grain::CutVelvet) &&
                     Points[Row + Width - 1].Color.A == uint8(Grain::CutVelvet));
            TestTrue(TEXT("The thread and rawhide stay distinct"), Has(Grain::Cord) && Has(Grain::Rawhide));
        }
        else
            TestTrue(TEXT("The loose coat has bound trim"), !Hero.Skirt && Has(Grain::Braid) && Has(Grain::CutVelvet));
        bool Fitted = true;
        for (const auto &P : Points)
            if (P.Color.A == uint8(Grain::MilledWool) || P.Color.A == uint8(Grain::CutVelvet))
                Fitted &= P.UV2.Equals(FVector2D(P.Position)) && P.UV3.X == P.Position.Z;
        TestTrue(TEXT("Coat and lining use centimetres at the fitted waist"), Fitted);

        Hero.Shoulder.Apply(Part, nullptr);
        const auto *Shoulder = Part->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Sleeve has a section"), Shoulder))
            return false;
        int Wool = 0;
        Fitted = true;
        for (const auto &P : Shoulder->ProcVertexBuffer)
            if (P.Color.A == uint8(Grain::MilledWool))
            {
                ++Wool;
                Fitted &= P.UV2.Equals(FVector2D(P.Position)) && P.UV3.X == P.Position.Z;
            }
        TestTrue(TEXT("Fitted sleeve and shirt share the wool scale"), Wool > 0 && Fitted);

        // The carved talisman borrows the glove wrap's dye. Adding it
        // must not introduce another patch of cloth on the chest.
        auto FlaxPoints = [&](Mesh &Chest) {
            Chest.Apply(Part, nullptr);
            const auto *Section = Part->GetProcMeshSection(0);
            int Total = 0;
            if (Section)
                for (const auto &P : Section->ProcVertexBuffer)
                    Total += P.Color.A == uint8(Grain::WashedLinen);
            return Total;
        };
        const int Bare = FlaxPoints(Hero.Chest);
        Gear.Amulet = {TEXT("Talisman"), TEXT("Rare")};
        Traveler Adorned(Gear);
        TestTrue(TEXT("The carving never borrows the weave"), Bare > 0 && Bare == FlaxPoints(Adorned.Chest));

        // Both heroes wear the single red tab under leather armor. The first
        // two grids are the skirt and its six-row welt. Inspect the next
        // 22 x 18 quads after fitting, without assuming a vertex layout.
        Gear.Amulet = {};
        Gear.Armor = {TEXT("Leather Armor"), TEXT("Common")};
        Traveler Armored(Gear);
        Armored.Legs.Apply(Part, nullptr);
        const auto *Skirt = Part->GetProcMeshSection(0);
        constexpr int Start = 6 * (Width - 1) * (Height - 1 + 6), End = Start + 6 * 22 * 18;
        if (!TestTrue(TEXT("Armored tab is present"), Skirt && Skirt->ProcIndexBuffer.Num() >= End))
            return false;
        const auto Corner = [&](int I) -> const FProcMeshVertex & {
            return Skirt->ProcVertexBuffer[Skirt->ProcIndexBuffer[I]];
        };
        int SplitCoat = 0;
        for (int I = 0; I < Start; I += 6)
            SplitCoat += Corner(I).Color.A != Corner(I + 3).Color.A;
        TestEqual(TEXT("No diagonal finish changes on the outer facing, hem or welt"), SplitCoat, 0);
        TMap<V, V> Velvet, Steel;
        int Split = 0, TrimFaces = 0, Wrong = 0, Joined = 0;
        for (int I = Start; I < End; I += 6)
        {
            Split += Corner(I).Color.A != Corner(I + 3).Color.A;
            for (int K = 0; K < 6; ++K)
            {
                const auto &P = Corner(I + K);
                const bool Metal = P.Color.A == uint8(Grain::Steel);
                TrimFaces += Metal && K % 3 == 0;
                Wrong += P.Color.A != Corner(I + K / 3 * 3).Color.A ||
                         (Metal ? P.Color.B <= P.Color.R || P.UV0.Y != Profile(Grain::Steel).Metal
                                : P.Color.A != uint8(Grain::CutVelvet) || P.Color.R <= P.Color.B || P.UV0.Y != 0.);
                (Metal ? Steel : Velvet).Add(P.Position, P.Normal);
            }
        }
        for (const auto &[Position, Normal] : Steel)
            if (const V *Other = Velvet.Find(Position); Other && Other->Equals(Normal))
                ++Joined;
        AddInfo(FString::Printf(TEXT("%s leather facing: %d split cells, %d steel triangles, %d joins"),
                               Body == Figure::Aspen ? TEXT("Aspen") : TEXT("Rowan"), Split, TrimFaces, Joined));
        TestEqual(TEXT("No diagonals across the binding"), Split, 0);
        TestEqual(TEXT("One complete cell of steel on three sides"), TrimFaces, 2 * (22 + 2 * 17));
        TestEqual(TEXT("Dye and metal stay with their own finish"), Wrong, 0);
        TestEqual(TEXT("Velvet keeps its whole grid"), Velvet.Num(), 21 * 18);
        TestEqual(TEXT("Position and normal agree along the three seams"), Joined, 21 + 2 * 17);
    }
    for (const Piece &Armor : {Piece{}, Piece{TEXT("Leather Armor"), TEXT("Common")}, Piece{TEXT("Asprika"), TEXT("Epic")}})
    {
        const CapePattern Cut(Armor);
        Mesh Cape(false);
        FlatMantle(Cape, Armor);
        Cape.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Cape has a section"), Section))
            return false;
        const auto &Cloth = Section->ProcVertexBuffer;
        constexpr int PanelSize = CapePattern::Columns * CapePattern::Rows;
        const int Total = PanelSize + Cut.Silks * CapePattern::SilkColumns * CapePattern::SilkRows;
        if (!TestEqual(TEXT("One vertex per pattern point"), Cloth.Num(), Total))
            return false;
        bool Correct = true;
        for (int I = 0; I < Total; ++I)
        {
            const auto &P = Cloth[I];
            const Grain Kind = I < PanelSize ? Grain::MilledWool : Grain::WashedLinen;
            const float Cm = Profile(Kind).RepeatCm * (I < PanelSize ? 1.12f : 1.f);
            Correct &= P.Color.A == uint8(Kind) && P.UV0.Y == 0 && FMath::IsNearlyEqual(float(P.UV1.Y), -Cm)
                       && P.UV2.Equals(FVector2D(P.Position)) && P.UV3.X == P.Position.Z;
        }
        TestTrue(TEXT("Wool panel and linen tails follow the original flat cut"), Correct);
        TestTrue(TEXT("Hem is pressed more than the middle"), Cloth[PanelSize - 1].UV0.X < Cloth[PanelSize / 2].UV0.X);
        for (Figure Body : {Figure::Rowan, Figure::Aspen})
        {
            Outfit Gear;
            Gear.Body = Body;
            Gear.Armor = Armor;
            Traveler Hero(Gear);
            Hero.Chest.Apply(Live, nullptr);
            Hero.Legs.Apply(Reference, nullptr);
            Cloak Drape;
            const Tunic::Allowance Lining(Hero.Skirt.Get(), Live, Reference);
            Drape.Tailor(Gear, Part, Live, Reference);
            TestEqual(TEXT("Only the cape and its scarf ends are simulated"),
                      int32(Drape.Threads().Panels.size()), 1 + Cut.Silks);
        }
    }
    for (bool Armored : {false, true})
    {
        Mesh Collar(false);
        const Finish Linen = Red.Woven(Grain::WashedLinen);
        Harness::Scarf(Collar, Linen, Linen.Shade(.5f), Armored);
        Collar.Apply(Part, nullptr);
        const auto *Section = Part->GetProcMeshSection(0);
        if (!TestNotNull(TEXT("Scarf has a section"), Section))
            return false;
        bool Bound = false, Pressed = false;
        for (const auto &P : Section->ProcVertexBuffer)
        {
            Bound |= P.Color.A == uint8(Grain::Braid);
            Pressed |= P.Color.A == uint8(Grain::WashedLinen) && P.UV0.X < Linen.Roughness - .02f;
        }
        TestTrue(TEXT("Scarf has a braided edge and a smoother fold at the pin"), Bound && Pressed);
        constexpr int LastRoll = 97 * 49 - 1;
        const auto &WrapPoints = Section->ProcVertexBuffer;
        if (!TestTrue(TEXT("Scarf still has a complete roll"), WrapPoints.IsValidIndex(LastRoll)))
            return false;
        const double Repeat = Profile(Grain::WashedLinen).RepeatCm;
        const auto AtJoin = [Repeat](double Length) {
            const double Tiles = Length / Repeat;
            return Tiles >= 1. && FMath::IsNearlyEqual(Tiles, double(FMath::RoundToInt(Tiles)), 1.e-6);
        };
        TestTrue(TEXT("The weave meets at the back of the neck and beneath the fold"),
                 AtJoin(WrapPoints[LastRoll].UV3.X) && AtJoin(WrapPoints[LastRoll].UV2.Y));
    }
    Mesh Padding(false);
    Harness::Pauldron(Padding, Piece{TEXT("Plate Armor"), TEXT("Rare")}, Red.As(Grain::Steel), Red.As(Grain::Gold));
    Padding.Apply(Part, nullptr);
    const auto *Pad = Part->GetProcMeshSection(0);
    if (!TestNotNull(TEXT("Pauldron emitted a section"), Pad))
        return false;
    bool Loose = false, Compressed = false, HasSteel = false;
    for (const auto &P : Pad->ProcVertexBuffer)
    {
        if (P.Color.A == uint8(Grain::MilledWool))
        {
            const float Rough = Profile(Grain::MilledWool).Roughness;
            Loose |= FMath::IsNearlyEqual(float(P.UV0.X), Rough);
            Compressed |= P.UV0.X < Rough - .05f && P.UV0.Y == 0.;
        }
        HasSteel |= P.Color.A == uint8(Grain::Steel) && P.UV0.Y > .9;
    }
    TestTrue(TEXT("Only the wool beneath the metal rim compresses"), Loose && Compressed && HasSteel);
    return true;
}
#endif
