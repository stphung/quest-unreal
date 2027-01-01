#include "Debug.h"
#include "FinishSurvey.h"

#if QUEST_DEBUG_MENU
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Meadow.h"
#include "Misc/FileHelper.h"
#include "ProceduralMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"
#include "VisibleSections.h"

// Which finish every face carries, read back from the final meshes. A palette
// in the source says what a surface was meant to be. An override, an import or
// a blend can still leave it as plain paint. Tools/playtest.py names the roles.
namespace
{
struct FCorner
{
    FVector At;
    FColor Dye;
    FVector2D Finish, Light;
    double Code;

    bool Metallic() const { return Finish.Y > .15; }
    bool Lit() const { return Light.X > .3; }
};

struct FPatch
{
    int32 Faces = 0;
    double Area = 0.;
};

// Material parents that keep vertex alpha for dye or light.
bool IsPacked(const FString &Parent)
{
    static const TSet<FString> Parents = {TEXT("M_Company"), TEXT("M_Deep"), TEXT("M_DeepWorks"), TEXT("M_Hide")};
    return Parents.Contains(Parent);
}

bool IsSurface(const FString &Parent)
{
    static const TSet<FString> Parents = {TEXT("M_Meadow"), TEXT("M_Verge"), TEXT("M_Defeat"), TEXT("M_Vision"),
                                           TEXT("M_Squall"), TEXT("M_Flurry")};
    return IsPacked(Parent) || Parents.Contains(Parent);
}

FCorner Read(const FStaticMeshVertexBuffers &Data, uint32 I)
{
    const auto &Flat = Data.StaticMeshVertexBuffer;
    const auto UV = [&](uint32 Channel) {
        return Channel < Flat.GetNumTexCoords() ? FVector2D(Flat.GetVertexUV(I, Channel)) : FVector2D::ZeroVector;
    };
    const auto &Dyes = Data.ColorVertexBuffer;
    const FColor Dye = I < Dyes.GetNumVertices() && Dyes.GetVertexData() ? Dyes.VertexColor(I) : FColor::White;
    return {FVector(Data.PositionVertexBuffer.VertexPosition(I)), Dye,
            UV(0), UV(1), Flat.GetNumTexCoords() > 3 ? UV(3).Y : -1.};
}

// UV1.y separates paint from a named finish, including Steel (index zero).
// Check the whole packed selector before discarding the axis bits.
constexpr int32 MixedRoles = -3, InvalidRole = -2, PlainPaint = -1;
int32 Selector(const FCorner &P, bool Packed, bool Webbed)
{
    if (!FMath::IsFinite(P.Light.Y))
        return InvalidRole;
    if (P.Light.Y >= 0.)
        return PlainPaint;
    double Code = Packed ? P.Code : double(P.Dye.A);
    // The hide keeps web thickness in the fraction, below one half. See varnish.py.
    if (Webbed && Code >= 0. && FMath::Frac(Code) < .5)
        Code = FMath::FloorToDouble(Code);
    if (!(Code >= 0. && Code < (Packed ? 192. : 64.)) || Code != FMath::FloorToDouble(Code))
        return InvalidRole;
    return int32(Code) % 64 < int32(Meadow::Grain::Count) ? int32(Code) : InvalidRole;
}

int32 FaceRole(const FCorner &A, const FCorner &B, const FCorner &C, bool Packed, bool Webbed)
{
    const int32 X = Selector(A, Packed, Webbed), Y = Selector(B, Packed, Webbed), Z = Selector(C, Packed, Webbed);
    if (X == InvalidRole || Y == InvalidRole || Z == InvalidRole)
        return InvalidRole;
    return X == Y && X == Z ? X : MixedRoles;
}

// Keep the historical first-corner look for comparisons, but separate cuts
// and distinguish a metal inlay crossing a face from a solid metal panel.
struct FPatchKey
{
    FString Label;
    int32 Axis = -1, Metal = -1, Lit = -1;

    bool operator==(const FPatchKey &) const = default;
    friend uint32 GetTypeHash(const FPatchKey &Key)
    {
        return HashCombineFast(GetTypeHash(Key.Label), GetTypeHash(FIntVector(Key.Axis, Key.Metal, Key.Lit)));
    }
};

FPatchKey DescribeFace(const FCorner &A, const FCorner &B, const FCorner &C, bool Packed, bool Webbed)
{
    const int32 Role = FaceRole(A, B, C, Packed, Webbed);
    FString Finish;
    if (Role == InvalidRole)
        Finish = TEXT("Invalid");
    else if (Role == MixedRoles)
        Finish = TEXT("Mixed");
    else
        Finish = Role == PlainPaint ? FString(TEXT("Painted")) : FString::FromInt(Role % 64);
    const TCHAR *Look = A.Lit() ? TEXT("lit") : A.Metallic() ? TEXT("metal") : TEXT("matt");
    const FColor Dye = A.Dye.ReinterpretAsLinear().ToFColorSRGB();
    return {FString::Printf(TEXT("%s\t%x%x%x\t%s"), *Finish, Dye.R >> 4, Dye.G >> 4, Dye.B >> 4, Look),
            Packed && Role >= 0 ? Role / 64 : -1,
            A.Metallic() + B.Metallic() + C.Metallic(), A.Lit() + B.Lit() + C.Lit()};
}

struct FSurveySections
{
    TArray<FString> &Lines;
    FString Part, Asset;
    UMeshComponent *Component;
    FString LibraryDecoder;
    TSet<int32> Used;

    // Keep each section separate even when its material matches its neighbour.
    // The asset's saved material and the decoder inferred for the library can differ.
    template <typename Source>
    void Section(int32 LOD, int32 Index, int32 Slot, const UMaterialInterface *Saved, int32 Faces, Source ReadCorner,
                 const TCHAR *Status = nullptr, bool HasFinishUVs = true)
    {
        Used.Add(Slot);
        const auto *Skin = Component && Slot >= 0 ? Component->GetMaterial(Slot) : Saved;
        const FString Parent = GetNameSafe(Skin ? Skin->GetMaterial() : nullptr);
        const bool Override = Component && Component->OverrideMaterials.IsValidIndex(Slot) && Component->OverrideMaterials[Slot];
        const TCHAR *Binding = !Component ? TEXT("asset") : Override ? TEXT("override") : TEXT("component");
        const FString Decoder = !LibraryDecoder.IsEmpty() ? LibraryDecoder : IsSurface(Parent) ? Parent : FString();
        if (Faces && !HasFinishUVs && !Decoder.IsEmpty())
            Status = TEXT("Unavailable");
        // M_Sea stores thinness in vertex alpha, not a finish ID.
        const FPatchKey Fallback{!Skin ? TEXT("Missing\t-\t-") :
                                 Parent.Equals(TEXT("M_Sea")) ? TEXT("Water\t-\t-") : TEXT("Other\t-\t-")};
        const bool Packed = IsPacked(Decoder);
        const bool Webbed = Decoder.Equals(TEXT("M_Hide"));
        const FTransform Place = Component ? Component->GetComponentTransform() : FTransform::Identity;
        TMap<FPatchKey, FPatch> Found;
        if (Status || !Faces)
            Found.Add(FPatchKey{FString::Printf(TEXT("%s\t-\t-"), Status ? Status : TEXT("Empty"))}, {Faces, 0.});
        for (int32 I = 0; !Status && I < Faces; ++I)
        {
            const FCorner A = ReadCorner(3 * I), B = ReadCorner(3 * I + 1), C = ReadCorner(3 * I + 2);
            FPatch &Patch = Found.FindOrAdd(Decoder.IsEmpty() ? Fallback : DescribeFace(A, B, C, Packed, Webbed));
            ++Patch.Faces;
            Patch.Area += .5 * (Place.TransformVector(B.At - A.At) ^ Place.TransformVector(C.At - A.At)).Size();
        }
        for (const auto &[Key, Patch] : Found)
        {
            const TCHAR Axis = Key.Axis < 0 ? TEXT('-') : TEXT("zyx")[Key.Axis];
            const FString Counts = Key.Metal < 0 ? TEXT("-\t-") : FString::Printf(TEXT("%d\t%d"), Key.Metal, Key.Lit);
            Lines.Add(FString::Printf(TEXT("%s\t%s\t%s\t%s\t%d\t%.0f\t%d\t%d\t%d\t%s\t%s\t%s\t%c\t%s"),
                *Part, *Asset, *Parent, *Key.Label, Patch.Faces, Patch.Area, LOD, Index, Slot, Binding, *GetNameSafe(Skin),
                Decoder.IsEmpty() ? TEXT("-") : *Decoder, Axis, *Counts));
        }
    }

    template <typename Order>
    void Imported(int32 LOD, int32 Index, int32 Slot, const UMaterialInterface *Saved,
                  const FStaticMeshVertexBuffers &Data, const Order &Indices, uint32 First, uint32 Faces, bool Disabled = false)
    {
        // The render proxy tests the remapped material slot for this LOD.
        // Keep the saved library complete, including disabled sections.
        if (auto *Body = Cast<USkinnedMeshComponent>(Component);
            Body && (Disabled || !Body->IsMaterialSectionShown(Slot, LOD)))
        {
            Used.Add(Slot);
            return;
        }
        const auto &Flat = Data.StaticMeshVertexBuffer;
        const bool Readable = First + 3ull * Faces <= uint64(Indices.Num()) && Data.PositionVertexBuffer.GetVertexData();
        const bool HasFinishUVs = Flat.GetTexCoordData() && Flat.GetNumTexCoords() >= 2;
        Section(LOD, Index, Slot, Saved, Faces, [&](int32 I) {
            const uint32 Vertex = Indices[First + I];
            if (HasFinishUVs)
                return Read(Data, Vertex);
            FCorner P{};
            P.At = FVector(Data.PositionVertexBuffer.VertexPosition(Vertex));
            return P;
        }, !Faces || Readable ? nullptr : TEXT("Unavailable"), HasFinishUVs);
    }

    void Unused(int32 Count, TFunctionRef<const UMaterialInterface *(int32)> Saved)
    {
        const auto NoCorner = [](int32) { return FCorner{}; };
        if (Used.IsEmpty())
            Section(-1, -1, -1, nullptr, 0, NoCorner, TEXT("Unavailable"));
        for (int32 Slot = 0; Slot < Count; ++Slot)
            if (!Used.Contains(Slot))
                Section(-1, -1, Slot, Saved(Slot), 0, NoCorner, TEXT("Unused"));
    }

    void Mesh(const UStaticMesh &Mesh)
    {
        if (const auto *Data = Mesh.GetRenderData())
            for (int32 LOD = 0; LOD < Data->LODResources.Num(); ++LOD)
            {
                const auto &Level = Data->LODResources[LOD];
                const auto Order = Level.IndexBuffer.GetArrayView();
                for (int32 Index = 0; Index < Level.Sections.Num(); ++Index)
                {
                    const auto &S = Level.Sections[Index];
                    Imported(LOD, Index, S.MaterialIndex, Mesh.GetMaterial(S.MaterialIndex), Level.VertexBuffers,
                             Order, S.FirstIndex, S.NumTriangles);
                }
            }
        Unused(Mesh.GetStaticMaterials().Num(), [&](int32 Slot) { return Mesh.GetMaterial(Slot); });
    }

    void Mesh(const USkinnedAsset &Mesh)
    {
        const auto Saved = [&](int32 Slot) -> const UMaterialInterface * {
            return Mesh.IsValidMaterialIndex(Slot) ? Mesh.GetMaterials()[Slot].MaterialInterface.Get() : nullptr;
        };
        if (const auto *Data = Mesh.GetResourceForRendering())
            for (int32 LOD = 0; LOD < Data->LODRenderData.Num(); ++LOD)
            {
                const auto &Level = Data->LODRenderData[LOD];
                TArray<uint32> Order;
                if (Level.MultiSizeIndexContainer.IsIndexBufferValid())
                    Level.MultiSizeIndexContainer.GetIndexBuffer(Order);
                for (int32 Index = 0; Index < Level.RenderSections.Num(); ++Index)
                {
                    const auto &S = Level.RenderSections[Index];
                    const int32 Slot = Meadow::VisibleSections::Slot(Mesh, LOD, Index, S.MaterialIndex);
                    Imported(LOD, Index, Slot, Saved(Slot), Level.StaticVertexBuffers, Order, S.BaseIndex, S.NumTriangles, S.bDisabled);
                }
            }
        Unused(Mesh.GetNumMaterials(), Saved);
    }
};

struct FTally
{
    TArray<FString> Lines = {TEXT("part\tmesh\tparent\tfinish\tdye\tlook\tfaces\tarea\tlod\tsection\tslot\tbinding\tmaterial\tdecoder")
                             TEXT("\taxis\tmetal_corners\tlit_corners")};

    void Part(UMeshComponent &Part, const FString &Name)
    {
        if (auto *Made = Cast<UProceduralMeshComponent>(&Part))
        {
            FSurveySections Report{Lines, Name, TEXT("runtime"), Made, {}, {}};
            for (int32 S = 0; S < Made->GetNumSections(); ++S)
            {
                const auto *Section = Made->GetProcMeshSection(S);
                if (!Section || !Section->bSectionVisible)
                    continue;
                Report.Section(0, S, S, nullptr, Section->ProcIndexBuffer.Num() / 3, [&](int32 I) {
                    const auto &P = Section->ProcVertexBuffer[Section->ProcIndexBuffer[I]];
                    return FCorner{P.Position, P.Color, P.UV0, P.UV1, P.UV3.Y};
                });
            }
        }
        else if (auto *Still = Cast<UStaticMeshComponent>(&Part); Still && Still->GetStaticMesh())
        {
            const UStaticMesh *Mesh = Still->GetStaticMesh();
            FSurveySections{Lines, Name, Mesh->GetName(), Still, {}, {}}.Mesh(*Mesh);
        }
        else if (auto *Body = Cast<USkinnedMeshComponent>(&Part); Body && Body->GetSkinnedAsset())
        {
            const auto *Mesh = Body->GetSkinnedAsset();
            FSurveySections{Lines, Name, Mesh->GetName(), Body, {}, {}}.Mesh(*Mesh);
        }
    }
};

// Some film rigs (the Captain on Metal) have a recent draw but no screen
// timestamp. A shadow can do that too. Keep these out of the camera survey.
const TCHAR *RecentDraw(double Now, double ScreenTime, double RenderTime, bool Bindings)
{
    if (Now - ScreenTime <= .25)
        return TEXT("screen");
    return Bindings && Now - RenderTime <= .25 ? TEXT("unconfirmed") : nullptr;
}

void Screen(const AMeadowHUD &HUD, FTally &Tally, bool Bindings)
{
    if (Bindings)
        Tally.Lines[0] += TEXT("\tdraw");
    // Parts are made without names. Borrow those of the members that hold them.
    TMap<const UObject *, FString> Names;
    for (TFieldIterator<FProperty> It(HUD.GetClass()); It; ++It)
    {
        if (const auto *One = CastField<FObjectPropertyBase>(*It))
            Names.Add(One->GetObjectPropertyValue_InContainer(&HUD), It->GetName());
        else if (const auto *Many = CastField<FArrayProperty>(*It))
            if (const auto *Inner = CastField<FObjectPropertyBase>(Many->Inner))
            {
                FScriptArrayHelper List(Many, Many->ContainerPtrToValuePtr<void>(&HUD));
                for (int32 I = 0; I < List.Num(); ++I)
                    Names.Add(Inner->GetObjectPropertyValue(List.GetRawPtr(I)), FString::Printf(TEXT("%s[%d]"), *It->GetName(), I));
            }
    }
    const double Now = HUD.GetWorld()->GetTimeSeconds();
    for (TActorIterator<AActor> Actor(HUD.GetWorld()); Actor; ++Actor)
    {
        TInlineComponentArray<UMeshComponent *> Parts(*Actor);
        for (auto *Part : Parts)
        {
            if (!Part->IsVisible() || Part->bHiddenInGame)
                continue;
            const TCHAR *Draw = RecentDraw(Now, Part->GetLastRenderTimeOnScreen(), Part->GetLastRenderTime(), Bindings);
            if (!Draw)
                continue;
            const int32 Start = Tally.Lines.Num();
            const FString *Known = Names.Find(Part);
            Tally.Part(*Part, Known ? *Known : Part->GetName());
            if (Bindings)
                for (int32 I = Start; I < Tally.Lines.Num(); ++I)
                    Tally.Lines[I].AppendChar('\t').Append(Draw);
        }
    }
}

FString FigureDecoder(const FString &Name)
{
    if (Name.Equals(TEXT("StormLeviathan")))
        return TEXT("M_Hide");
    if (Name.Equals(TEXT("UndyingStorm")))
        return TEXT("M_Squall");
    return Name.StartsWith(TEXT("Merc")) ? TEXT("M_Company") : TEXT("M_Meadow");
}

// Every imported model, whether or not a playtest ever meets it.
void Library(FTally &Tally)
{
    const auto &Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    TArray<FAssetData> Models;
    FARFilter Filter;
    Filter.PackagePaths.Add(TEXT("/Game"));
    Filter.bRecursivePaths = true;
    Filter.ClassPaths = {UStaticMesh::StaticClass()->GetClassPathName(), USkeletalMesh::StaticClass()->GetClassPathName()};
    Registry.GetAssets(Filter, Models);
    const FName Figures(TEXT("/Game/Figures")), Legends(TEXT("/Game/Legends"));
    const FName Deep(TEXT("/Game/Deep")), LightCard(TEXT("/Game/Deep/DeepCard"));
    for (const auto &Model : Models)
    {
        const FString Name = Model.AssetName.ToString();
        // Only these exporters replace the saved slot in play. Modular
        // heads, mannequins, light cards and effects have their own parents.
        FString Coat;
        if (Model.PackagePath == Figures || Model.PackagePath == Legends)
            Coat = FigureDecoder(Name);
        else if (Model.PackagePath == Deep && Model.PackageName != LightCard)
            Coat = TEXT("M_Deep");
        FSurveySections Report{Tally.Lines, Model.PackagePath.ToString().RightChop(6), Name, nullptr, Coat, {}};
        const auto *Asset = Model.GetAsset();
        if (const auto *Still = Cast<UStaticMesh>(Asset))
            Report.Mesh(*Still);
        else if (const auto *Body = Cast<USkinnedAsset>(Asset))
            Report.Mesh(*Body);
    }
}

// Check each rendered triangle before grouping it by finish. A single bad
// corner can otherwise disappear among thousands of correctly shaded faces.
FString CheckLevel(const FStaticMeshVertexBuffers &Buffers, TConstArrayView<uint32> Order, int32 LOD,
                   bool Packed, bool Webbed, bool AllowPaint)
{
    const auto &Flat = Buffers.StaticMeshVertexBuffer;
    const uint32 Count = Flat.GetNumVertices();
    if (!Count || !Flat.GetTexCoordData() || Flat.GetNumTexCoords() < 4)
        return FString::Printf(TEXT("needs UV0 through UV3 for finishes at LOD %d"), LOD);
    if (!Buffers.ColorVertexBuffer.GetVertexData() || Buffers.ColorVertexBuffer.GetNumVertices() != Count)
        return FString::Printf(TEXT("needs vertex colors at LOD %d"), LOD);
    if (Order.IsEmpty() || Order.Num() % 3 || Buffers.PositionVertexBuffer.GetNumVertices() != Count ||
        !Buffers.PositionVertexBuffer.GetVertexData())
        return FString::Printf(TEXT("has unreadable triangles at LOD %d"), LOD);
    bool HasFinish = false;
    for (int32 I = 0; I < Order.Num(); I += 3)
    {
        const uint32 A = Order[I], B = Order[I + 1], C = Order[I + 2];
        if (A >= Count || B >= Count || C >= Count)
            return FString::Printf(TEXT("has a bad vertex index at LOD %d triangle %d"), LOD, I / 3);
        const int32 Role = FaceRole(Read(Buffers, A), Read(Buffers, B), Read(Buffers, C), Packed, Webbed);
        HasFinish |= Role >= 0;
        if (Role < 0 && !(AllowPaint && Role == PlainPaint))
        {
            const TCHAR *Reason = Role == PlainPaint ? TEXT("unexpected paint") :
                                  Role == MixedRoles ? TEXT("mixed finishes") : TEXT("an invalid finish");
            return FString::Printf(TEXT("has %s at LOD %d triangle %d"), Reason, LOD, I / 3);
        }
    }
    if (!HasFinish)
        return FString::Printf(TEXT("has only plain paint at LOD %d"), LOD);
    return {};
}
} // namespace

FString UFinishSurvey::CheckFragment(const UStaticMesh *Mesh)
{
    const auto *Data = Mesh ? Mesh->GetRenderData() : nullptr;
    if (!Data || Data->LODResources.IsEmpty())
        return TEXT("has no render data");
    for (int32 LOD = 0; LOD < Data->LODResources.Num(); ++LOD)
    {
        const auto &Level = Data->LODResources[LOD];
        TArray<uint32> Order;
        if (Level.IndexBuffer.GetIndexDataSize() > 0)
            Level.IndexBuffer.GetCopy(Order);
        const FString Problem = CheckLevel(Level.VertexBuffers, Order, LOD, false, false, false);
        if (!Problem.IsEmpty())
            return Problem;
    }
    return {};
}

FString UFinishSurvey::CheckFigure(const USkeletalMesh *Mesh, bool AllowPaint)
{
    const auto *Data = Mesh ? Mesh->GetResourceForRendering() : nullptr;
    if (!Data || Data->LODRenderData.IsEmpty())
        return TEXT("has no render data");
    const FString Decoder = FigureDecoder(Mesh->GetName());
    const bool Packed = IsPacked(Decoder), Webbed = Decoder.Equals(TEXT("M_Hide"));
    for (int32 LOD = 0; LOD < Data->LODRenderData.Num(); ++LOD)
    {
        const auto &Level = Data->LODRenderData[LOD];
        TArray<uint32> Order;
        if (Level.MultiSizeIndexContainer.IsIndexBufferValid())
            Level.MultiSizeIndexContainer.GetIndexBuffer(Order);
        const FString Problem = CheckLevel(Level.StaticVertexBuffers, Order, LOD, Packed, Webbed, AllowPaint);
        if (!Problem.IsEmpty())
            return Problem;
    }
    return {};
}

void FQuestDebug::Survey(const AMeadowHUD &HUD, const FString &File, const FString &Verb)
{
    FTally Tally;
    if (Verb == TEXT("library"))
        Library(Tally);
    else
        Screen(HUD, Tally, Verb == TEXT("bindings"));
    FFileHelper::SaveStringArrayToFile(Tally.Lines, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestSurveyTest, "Quest.Environment.Survey",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The names are shown by the terminal, so the rows below carry the numbers of Grain.h.
bool FQuestSurveyTest::RunTest(const FString &Parameters)
{
    using namespace Meadow;
    TestTrue(TEXT("A recent draw alone cannot prove visibility"), RecentDraw(40., -1000., 39.97, false) == nullptr);
    TestEqual(TEXT("The binding is available separately"), RecentDraw(40., -1000., 39.97, true), TEXT("unconfirmed"));
    TestEqual(TEXT("Screen time wins"), RecentDraw(40., 39.75, 39.97, true), TEXT("screen"));
    TestTrue(TEXT("Stale draws are omitted from both reports"), RecentDraw(40., 39., 39.7, true) == nullptr);
    TestTrue(TEXT("Reach uses vertex roles under the particle dye"),
             IsSurface(TEXT("M_Flurry")) && !IsPacked(TEXT("M_Flurry")));
    // The survey goes by the name of the parent, so this needs no built art.
    auto *Paint = NewObject<UMaterial>(GetTransientPackage(), TEXT("M_Meadow"));
    auto *Part = NewObject<UProceduralMeshComponent>();
    Meadow::Mesh Craft(false);
    const auto Card = [&](double X, Finish Coat) {
        Craft.Quad({X, 0, 0}, {X, 2, 0}, {X, 2, 3}, {X, 0, 3}, Coat, V(1, 0, 0));
    };
    // One dye, four ways to be painted or named.
    Card(0, Finish(0x4b6891, .54f, .46f));
    Card(1, Finish(0x4b6891, .54f, 0.f));
    Card(2, Finish(0x4b6891, .54f, 0.f, .8f));
    Card(3, Finish(0x4b6891, .54f, .46f).As(Grain::Steel));
    Craft.Apply(Part, Paint);
    Part->SetWorldScale3D(FVector(2.));
    FTally Tally;
    Tally.Part(*Part, TEXT("Cards"));
    const FString Head = TEXT("Cards\truntime\tM_Meadow\t");
    const auto Has = [&](const FString &Prefix) {
        return Tally.Lines.ContainsByPredicate([&](const FString &Row) { return Row.StartsWith(Prefix); });
    };
    for (const TCHAR *Look : {TEXT("metal"), TEXT("matt"), TEXT("lit")})
        TestTrue(FString::Printf(TEXT("Plain paint that looks %s"), Look),
                 Has(FString::Printf(TEXT("%sPainted\t469\t%s\t2\t24\t0\t0\t0\toverride\tM_Meadow\tM_Meadow"), *Head, Look)));
    TestTrue(TEXT("A named finish keeps its number"),
             Has(FString::Printf(TEXT("%s%d\t469\tmetal\t2\t24\t0\t0\t0\toverride\tM_Meadow\tM_Meadow"), *Head, int32(Grain::Steel))));
    if (!TestEqual(TEXT("One row for each finish and look"), Tally.Lines.Num(), 5))
        for (const FString &Line : Tally.Lines)
            AddInfo(Line);

    // A missing override and an unrelated material used to vanish from the report.
    FProcMeshSection Copy = *Part->GetProcMeshSection(0);
    Part->SetProcMeshSection(1, Copy);
    TestEqual(TEXT("Two populated gear sections"), VisibleSections::Count(Part), 2);
    Part->SetMeshSectionVisible(1, false);
    TestEqual(TEXT("A masked gear section is omitted"), VisibleSections::Count(Part), 1);
    Part->SetHiddenInGame(true);
    TestEqual(TEXT("The hidden component contributes no sections"), VisibleSections::Count(Part), 0);
    Part->SetHiddenInGame(false);
    Part->SetMeshSectionVisible(1, true);
    Part->SetMaterial(0, nullptr);
    Part->SetMaterial(1, NewObject<UMaterial>(GetTransientPackage(), TEXT("SurveyOther")));
    Tally.Part(*Part, TEXT("Overrides"));
    TestTrue(TEXT("Missing material keeps its eight faces and slot"),
             Has(TEXT("Overrides\truntime\tNone\tMissing\t-\t-\t8\t96\t0\t0\t0\t")));
    TestTrue(TEXT("Unknown parent is visible without guessing its finish"),
             Has(TEXT("Overrides\truntime\tSurveyOther\tOther\t-\t-\t8\t96\t0\t1\t1\t")));
    TestEqual(TEXT("Do not decode an unfamiliar material as paint"), Tally.Lines.Num(), 7);

    Part->SetMaterial(1, NewObject<UMaterial>(GetTransientPackage(), TEXT("M_Sea")));
    Tally.Part(*Part, TEXT("Pond"));
    TestTrue(TEXT("Water thinness must never decode as grain"),
             Has(TEXT("Pond\truntime\tM_Sea\tWater\t-\t-\t8\t96\t0\t1\t1\toverride\tM_Sea\t-\t-\t-\t-")));

    // Codes with a different warp axis still name the same finish. A single
    // disagreeing or invalid corner must not silently become Steel.
    for (auto &Vertex : Copy.ProcVertexBuffer)
    {
        Vertex.UV1.Y = -38.;
        Vertex.UV3.Y = 128.;
    }
    Copy.ProcVertexBuffer[Copy.ProcIndexBuffer[1]].UV3.Y = 64.;
    Copy.ProcVertexBuffer[Copy.ProcIndexBuffer[7]].UV3.Y = 192.;
    Part->SetProcMeshSection(0, Copy);
    Part->SetMaterial(0, NewObject<UMaterial>(GetTransientPackage(), TEXT("M_Company")));
    Tally.Part(*Part, TEXT("Packed"));
    TestTrue(TEXT("A change of axis across a face is visible"), Has(TEXT("Packed\truntime\tM_Company\tMixed\t")));
    TestTrue(TEXT("An invalid axis cannot wrap to Steel"), Has(TEXT("Packed\truntime\tM_Company\tInvalid\t")));
    TestTrue(TEXT("The last valid axis can carry Steel"), Has(TEXT("Packed\truntime\tM_Company\t0\t")));
    // Identical first corners must not hide a turned cut or a painted
    // triangle with metal and glow only on the other two corners.
    FCorner Sample{{0, 0, 0}, FColor::White, {0., 0.}, {0., -18.}, double(Grain::Canvas)};
    FSurveySections Cuts{Tally.Lines, TEXT("Cuts"), TEXT("Example"), nullptr, TEXT("M_Company"), {}};
    Cuts.Section(0, 0, 0, Paint, 5, [&](int32 I) {
        FCorner P = Sample;
        if (I < 9)
            P.Code += 64 * (I / 3);
        else
        {
            P.Light.Y = 0.;
            P.Finish.Y = I >= 13 ? .7 : 0.;
            P.Light.X = I == 14 ? .5 : 0.;
        }
        return P;
    });
    const FString Cut = FString::Printf(TEXT("Cuts\tExample\tM_Meadow\t%d"), int32(Grain::Canvas));
    const FString Row = TEXT("\tfff\tmatt\t1\t0\t0\t0\t0\tasset\tM_Meadow\tM_Company\t");
    for (const TCHAR *Axis : {TEXT("z"), TEXT("y"), TEXT("x")})
        TestTrue(TEXT("Separate each packed axis"), Has(Cut + Row + Axis + TEXT("\t0\t0")));
    TestTrue(TEXT("Count metal and light independently across all corners"),
             Has(TEXT("Cuts\tExample\tM_Meadow\tPainted") + Row + TEXT("-\t2\t1")));
    for (auto &Vertex : Copy.ProcVertexBuffer)
        Vertex.UV3.Y = 128.3;
    Copy.ProcVertexBuffer[Copy.ProcIndexBuffer[7]].UV3.Y = 128.7;
    Part->SetProcMeshSection(0, Copy);
    Part->SetMaterial(0, NewObject<UMaterial>(GetTransientPackage(), TEXT("M_Hide")));
    Tally.Part(*Part, TEXT("Web"));
    TestTrue(TEXT("A thin web keeps the finish of the hide"), Has(TEXT("Web\truntime\tM_Hide\t0\t")));
    TestTrue(TEXT("A web cannot be thicker than half a code"), Has(TEXT("Web\truntime\tM_Hide\tInvalid\t")));

    // Exercise the asset path without loading art. Both LODs use section
    // zero but different slots. The third slot is not referenced by either.
    auto *Model = NewObject<UStaticMesh>();
    for (int32 Slot = 0; Slot < 3; ++Slot)
        Model->GetStaticMaterials().Add(FStaticMaterial(Paint));
    auto Data = MakeUnique<FStaticMeshRenderData>();
    Data->AllocateLODResources(2);
    for (int32 LOD = 0; LOD < 2; ++LOD)
    {
        auto &Level = Data->LODResources[LOD];
        auto &Section = Level.Sections.AddDefaulted_GetRef();
        Section.MaterialIndex = 1 - LOD;
        Section.NumTriangles = 1;
        Section.FirstIndex = 0;
        if (LOD == 0)
            continue; // Unreadable index data must still leave a row.
        Level.IndexBuffer.SetIndices({0, 1, 2}, EIndexBufferStride::AutoDetect);
        Level.VertexBuffers.PositionVertexBuffer.Init(TArray<FVector3f>{{0, 0, 0}, {2, 0, 0}, {0, 3, 0}});
        auto &Flat = Level.VertexBuffers.StaticMeshVertexBuffer;
        Flat.Init(3, 2);
        for (int32 I = 0; I < 3; ++I)
        {
            Flat.SetVertexUV(I, 0, FVector2f::ZeroVector);
            Flat.SetVertexUV(I, 1, FVector2f(0, -38));
        }
    }
    // The same vertex buffers back the import check and the live report.
    auto &Buffers = Data->LODResources[1].VertexBuffers;
    const TArray<uint32> Order = {0, 1, 2};
    // A helmet hides the hair slot without hiding the head. Exercise a
    // remapped slot (section 0, slot 1) and a second LOD with its own mask.
    auto *Face = NewObject<USkeletalMeshComponent>();
    Face->LODInfo.AddDefaulted(2);
    Face->LODInfo[0].HiddenMaterials = {false, true};
    auto *Skin = NewObject<USkeletalMesh>();
    Skin->GetMaterials().AddDefaulted(2);
    Skin->AddLODInfo().LODMaterialMap = {1, 9};
    Skin->AddLODInfo();
    FSkelMeshRenderSection Panel;
    Panel.NumTriangles = 1;
    TestFalse(TEXT("LOD 0 hides the remapped slot"), VisibleSections::Shown(*Face, *Skin, 0, 0, Panel));
    TestTrue(TEXT("An invalid remap falls back to the original slot"), VisibleSections::Shown(*Face, *Skin, 0, 1, Panel));
    TestTrue(TEXT("LOD 1 uses its own mapping and mask"), VisibleSections::Shown(*Face, *Skin, 1, 0, Panel));
    Panel.bDisabled = true;
    TestFalse(TEXT("Disabled gear sections stay excluded"), VisibleSections::Shown(*Face, *Skin, 1, 0, Panel));
    Panel.bDisabled = false;
    Panel.NumTriangles = 0;
    TestFalse(TEXT("An empty section needs no draw"), VisibleSections::Shown(*Face, *Skin, 1, 0, Panel));
    FSurveySections Portrait{Tally.Lines, TEXT("Portrait"), TEXT("Example"), Face, {}, {}};
    const int32 Before = Tally.Lines.Num();
    Portrait.Imported(0, 0, 1, Paint, Buffers, Order, 0, 1);
    Portrait.Imported(0, 1, 0, Paint, Buffers, Order, 0, 1, true);
    TestEqual(TEXT("A hidden slot and disabled section contribute no live rows"), Tally.Lines.Num(), Before);
    TestTrue(TEXT("A hidden slot remains referenced"), Portrait.Used.Contains(1));
    Portrait.Imported(0, 1, 0, Paint, Buffers, Order, 0, 1);
    Portrait.Imported(1, 0, 1, Paint, Buffers, Order, 0, 1);
    Face->ShowAllMaterialSections(0);
    Portrait.Imported(0, 0, 1, Paint, Buffers, Order, 0, 1);
    TestEqual(TEXT("Other slots, other LODs and restored slots stay visible"), Tally.Lines.Num(), Before + 3);
    FSurveySections{Tally.Lines, TEXT("Saved"), TEXT("Example"), nullptr, {}, {}}.Imported(
        0, 1, 0, Paint, Buffers, Order, 0, 1, true);
    TestTrue(TEXT("The library still includes disabled sections"), Has(TEXT("Saved\tExample\tM_Meadow\t")));

    // Portraits and the mannequin have ordinary material slots and only
    // one UV channel. Their sections still have measurable geometry.
    FStaticMeshVertexBuffers Simple;
    Simple.PositionVertexBuffer.Init(TArray<FVector3f>{{0, 0, 0}, {2, 0, 0}, {0, 3, 0}});
    Simple.StaticMeshVertexBuffer.Init(3, 1);
    auto *Ordinary = NewObject<UMaterial>(GetTransientPackage(), TEXT("SurveyPortrait"));
    FSurveySections Basic{Tally.Lines, TEXT("Basic"), TEXT("Example"), nullptr, {}, {}};
    Basic.Imported(0, 0, 0, Ordinary, Simple, Order, 0, 1);
    Basic.Imported(0, 1, 1, Paint, Simple, Order, 0, 1);
    TestTrue(TEXT("A portrait can be measured without UV1"),
             Has(TEXT("Basic\tExample\tSurveyPortrait\tOther\t-\t-\t1\t3\t0\t0\t0\tasset")));
    TestTrue(TEXT("A projected finish still requires UV1"),
             Has(TEXT("Basic\tExample\tM_Meadow\tUnavailable\t-\t-\t1\t0\t0\t1\t1\tasset")));

    TestTrue(TEXT("Missing rest coordinates"), CheckLevel(Buffers, Order, 1, false, false, false).Contains(TEXT("UV0 through UV3")));
    Model->SetRenderData(MoveTemp(Data));
    TestTrue(TEXT("Missing fragment geometry"), UFinishSurvey::CheckFragment(Model).Contains(TEXT("LOD 0")));
    FSurveySections{Tally.Lines, TEXT("Figures"), TEXT("Example"), nullptr, TEXT("M_Company"), {}}.Mesh(*Model);
    TestTrue(TEXT("Unavailable geometry keeps its LOD and slot"),
             Has(TEXT("Figures\tExample\tM_Meadow\tUnavailable\t-\t-\t1\t0\t0\t0\t1\tasset")));
    TestTrue(TEXT("Missing UV3 on LOD 1 flags an invalid packed role despite the saved Meadow material"),
             Has(TEXT("Figures\tExample\tM_Meadow\tInvalid\tfff\tmatt\t1\t3\t1\t0\t0\tasset\tM_Meadow\tM_Company")));
    TestTrue(TEXT("An unreferenced slot has no section or faces"),
             Has(TEXT("Figures\tExample\tM_Meadow\tUnused\t-\t-\t0\t0\t-1\t-1\t2\tasset")));

    FStaticMeshVertexBuffers Body;
    Body.PositionVertexBuffer.Init(TArray<FVector3f>{{0, 0, 0}, {2, 0, 0}, {0, 3, 0}});
    auto &Flat = Body.StaticMeshVertexBuffer;
    Flat.Init(3, 4);
    for (int32 I = 0; I < 3; ++I)
        for (int32 Channel = 0; Channel < 4; ++Channel)
            Flat.SetVertexUV(I, Channel, FVector2f(0, Channel == 1 ? -38 : 0));
    const auto Validate = [&](bool Legacy = false) { return CheckLevel(Body, Order, 1, false, false, Legacy); };
    TestTrue(TEXT("Missing vertex colors"), Validate().Contains(TEXT("vertex colors")));
    Body.ColorVertexBuffer.InitFromSingleColor(FColor(255, 255, 255, 0), 3);
    TestTrue(TEXT("Vertex alpha zero is Steel"), Validate().IsEmpty());
    Body.ColorVertexBuffer.VertexColor(1).A = uint8(Grain::Gold);
    TestTrue(TEXT("Legacy paint cannot excuse a mixed face"), Validate(true).Contains(TEXT("mixed finishes")));
    Body.ColorVertexBuffer.VertexColor(1).A = 255;
    TestTrue(TEXT("Bad finish includes the location"), Validate().Contains(TEXT("invalid finish at LOD 1 triangle 0")));
    for (int32 I = 0; I < 3; ++I)
        Flat.SetVertexUV(I, 1, FVector2f::ZeroVector);
    TestTrue(TEXT("Lost named finish"), Validate().Contains(TEXT("unexpected paint")));
    TestTrue(TEXT("Even a hero needs named finishes"), Validate(true).Contains(TEXT("only plain paint")));

    return true;
}
#endif
#endif
