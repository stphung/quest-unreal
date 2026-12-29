#include "Debug.h"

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
};

struct FPatch
{
    int32 Faces = 0;
    double Area = 0.;
};

// Material parents that keep vertex alpha for dye or light.
bool IsPacked(const FString &Parent)
{
    static const TSet<FString> Parents = {TEXT("M_Company"), TEXT("M_Deep"), TEXT("M_DeepWorks")};
    return Parents.Contains(Parent);
}

bool IsSurface(const FString &Parent)
{
    static const TSet<FString> Parents = {TEXT("M_Meadow"), TEXT("M_Verge"), TEXT("M_Defeat"), TEXT("M_Vision")};
    return IsPacked(Parent) || Parents.Contains(Parent);
}

template <typename Buffers> FCorner Read(const Buffers &Data, uint32 I)
{
    const auto &Flat = Data.StaticMeshVertexBuffer;
    const auto UV = [&](uint32 Channel) {
        return Channel < Flat.GetNumTexCoords() ? FVector2D(Flat.GetVertexUV(I, Channel)) : FVector2D::ZeroVector;
    };
    const auto &Dyes = Data.ColorVertexBuffer;
    return {FVector(Data.PositionVertexBuffer.VertexPosition(I)), I < Dyes.GetNumVertices() ? Dyes.VertexColor(I) : FColor::White,
            UV(0), UV(1), UV(3).Y};
}

struct FTally
{
    TArray<FString> Lines = {TEXT("part\tmesh\tparent\tfinish\tdye\tlook\tfaces\tarea")};
    TMap<FString, FPatch> Found;
    FTransform Place;

    void Face(const FString &Parent, const FCorner &A, const FCorner &B, const FCorner &C)
    {
        const int32 Role = IsPacked(Parent) ? FMath::RoundToInt(A.Code) % 64 : int32(A.Dye.A);
        // A negative repeat is what marks a named finish.
        const FString Finish = A.Light.Y < 0. ? FString::FromInt(Role) : FString(TEXT("Painted"));
        const TCHAR *Look = A.Light.X > .3 ? TEXT("lit") : A.Finish.Y > .15 ? TEXT("metal") : TEXT("matt");
        // Show dyes the way a palette writes them. Four bits a channel join the shades of one.
        const FColor Dye = A.Dye.ReinterpretAsLinear().ToFColorSRGB();
        FPatch &Patch = Found.FindOrAdd(
            FString::Printf(TEXT("%s\t%s\t%x%x%x\t%s"), *Parent, *Finish, Dye.R >> 4, Dye.G >> 4, Dye.B >> 4, Look));
        ++Patch.Faces;
        const FVector Corner = Place.TransformPosition(A.At);
        Patch.Area += .5 * ((Place.TransformPosition(B.At) - Corner) ^ (Place.TransformPosition(C.At) - Corner)).Size();
    }

    template <typename Buffers, typename Order>
    void Section(const FString &Parent, const Buffers &Data, const Order &Indices, uint32 First, uint32 Faces)
    {
        if (IsSurface(Parent))
            for (uint32 I = First; I < First + Faces * 3; I += 3)
                Face(Parent, Read(Data, Indices[I]), Read(Data, Indices[I + 1]), Read(Data, Indices[I + 2]));
    }

    void Mesh(const UStaticMesh &Mesh, TFunctionRef<FString(int32)> Parent)
    {
        if (const auto *Data = Mesh.GetRenderData())
        {
            const auto &Level = Data->LODResources[0];
            const auto Order = Level.IndexBuffer.GetArrayView();
            for (const auto &S : Level.Sections)
                Section(Parent(S.MaterialIndex), Level.VertexBuffers, Order, S.FirstIndex, S.NumTriangles);
        }
    }

    void Mesh(const USkinnedAsset &Mesh, TFunctionRef<FString(int32)> Parent)
    {
        if (const auto *Data = Mesh.GetResourceForRendering())
        {
            const auto &Level = Data->LODRenderData[0];
            TArray<uint32> Order;
            Level.MultiSizeIndexContainer.GetIndexBuffer(Order);
            for (const auto &S : Level.RenderSections)
                Section(Parent(S.MaterialIndex), Level.StaticVertexBuffers, Order, S.BaseIndex, S.NumTriangles);
        }
    }

    void Close(const FString &Part, const FString &Asset)
    {
        for (const auto &[Key, Patch] : Found)
            Lines.Add(FString::Printf(TEXT("%s\t%s\t%s\t%d\t%.0f"), *Part, *Asset, *Key, Patch.Faces, Patch.Area));
        Found.Reset();
    }

    void Part(UMeshComponent &Part, const FString &Name)
    {
        Place = Part.GetComponentTransform();
        const auto Parent = [&](int32 Slot) {
            const auto *Skin = Part.GetMaterial(Slot);
            return Skin && Skin->GetMaterial() ? Skin->GetMaterial()->GetName() : FString(TEXT("None"));
        };
        FString Asset = TEXT("runtime");
        if (auto *Made = Cast<UProceduralMeshComponent>(&Part))
        {
            for (int32 S = 0; S < Made->GetNumSections(); ++S)
            {
                const auto *Section = Made->GetProcMeshSection(S);
                const FString Coat = Parent(S);
                if (!Section || !Section->bSectionVisible || !IsSurface(Coat))
                    continue;
                const auto Corner = [&](uint32 I) -> FCorner {
                    const auto &P = Section->ProcVertexBuffer[Section->ProcIndexBuffer[I]];
                    return {P.Position, P.Color, P.UV0, P.UV1, P.UV3.Y};
                };
                for (int32 I = 0; I + 2 < Section->ProcIndexBuffer.Num(); I += 3)
                    Face(Coat, Corner(I), Corner(I + 1), Corner(I + 2));
            }
        }
        else if (auto *Still = Cast<UStaticMeshComponent>(&Part); Still && Still->GetStaticMesh())
        {
            Asset = Still->GetStaticMesh()->GetName();
            Mesh(*Still->GetStaticMesh(), Parent);
        }
        else if (auto *Body = Cast<USkinnedMeshComponent>(&Part); Body && Body->GetSkinnedAsset())
        {
            Asset = Body->GetSkinnedAsset()->GetName();
            Mesh(*Body->GetSkinnedAsset(), Parent);
        }
        Close(Name, Asset);
    }
};

// Everything the camera drew in the last moment. Parts behind a page stay
// visible to Unreal, so ask when each was last on the screen.
void Screen(const AMeadowHUD &HUD, FTally &Tally)
{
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
            if (!Part->IsVisible() || Part->bHiddenInGame || Now - Part->GetLastRenderTimeOnScreen() > .25)
                continue;
            const FString *Known = Names.Find(Part);
            Tally.Part(*Part, Known ? *Known : Part->GetName());
        }
    }
}

// Every imported model, whether or not a playtest ever meets it.
void Library(FTally &Tally)
{
    const auto &Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    TArray<FAssetData> Models;
    const FName Deep(TEXT("/Game/Deep"));
    for (const FName Folder : {FName(TEXT("/Game/Figures")), FName(TEXT("/Game/Legends")), Deep})
        Registry.GetAssetsByPath(Folder, Models);
    for (const auto &Model : Models)
    {
        const FString Name = Model.AssetName.ToString();
        // The game chooses the parent, so the import cannot say. See Descent.cpp and Halls.cpp.
        FString Coat = TEXT("M_Meadow");
        if (Model.PackagePath == Deep)
            Coat = TEXT("M_Deep");
        else if (Name.StartsWith(TEXT("Merc")))
            Coat = TEXT("M_Company");
        const auto Parent = [&](int32) { return Coat; };
        const auto *Asset = Model.GetAsset();
        if (const auto *Still = Cast<UStaticMesh>(Asset))
            Tally.Mesh(*Still, Parent);
        else if (const auto *Body = Cast<USkinnedAsset>(Asset))
            Tally.Mesh(*Body, Parent);
        Tally.Close(Model.PackagePath.ToString().RightChop(6), Name);
    }
}
} // namespace

void FQuestDebug::Survey(const AMeadowHUD &HUD, const FString &File, bool Whole)
{
    FTally Tally;
    if (Whole)
        Library(Tally);
    else
        Screen(HUD, Tally);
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
    for (const TCHAR *Look : {TEXT("metal"), TEXT("matt"), TEXT("lit")})
        TestTrue(FString::Printf(TEXT("Plain paint that looks %s"), Look),
                 Tally.Lines.Contains(FString::Printf(TEXT("%sPainted\t469\t%s\t2\t24"), *Head, Look)));
    TestTrue(TEXT("A named finish keeps its number"),
             Tally.Lines.Contains(FString::Printf(TEXT("%s%d\t469\tmetal\t2\t24"), *Head, int32(Grain::Steel))));
    if (!TestEqual(TEXT("One row for each finish and look"), Tally.Lines.Num(), 5))
        for (const FString &Line : Tally.Lines)
            AddInfo(Line);
    return true;
}
#endif
#endif
