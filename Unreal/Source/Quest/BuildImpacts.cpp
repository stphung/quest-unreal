#if WITH_EDITOR
#include "QuestLandscapeBrush.h"
#include "Misc/FileHelper.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraScript.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraScriptSource.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeAssignment.h"
#include "NiagaraNodeOutput.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"
#include "ViewModels/Stack/NiagaraParameterHandle.h"
#include "NiagaraMeshRendererProperties.h"
#include "NiagaraNodeCustomHlsl.h"
#include "NiagaraNodeInput.h"
#include "NiagaraDataInterfaceArrayFloat.h"
#include "NiagaraDataInterfaceArrayInt.h"
#include "Materials/Material.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshAttributes.h"
#include "MeshDescriptionBuilder.h"
#include "UObject/SavePackage.h"

namespace Impacts
{
namespace G = FNiagaraStackGraphUtilities;
using Ty = FNiagaraTypeDefinition;
using Call = UNiagaraNodeFunctionCall;
constexpr EObjectFlags Flags = RF_Public | RF_Standalone;
UPackage *Package(FString Name)
{
    return CreatePackage(*(TEXT("/Game/Impacts/") + Name));
}
bool Save(UObject *A)
{
    UPackage *P = A->GetOutermost();
    FString Path = FPackageName::LongPackageNameToFilename(P->GetName(), FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = Flags;
    return UPackage::SavePackage(P, A, *Path, Args);
}

enum class Burst { Impact, Embers, Cinder, Plumes, Prism, Wind, Lightning, Origin, Strands, Spray, Earth, Pollen, Drift, Crystals, Flock, Shore, Vents, DeepAir, DeepEvents, DeepBreak, DeepRise, DeepGateway, Whitecaps, GaleRain, Board };

UStaticMesh *PaintedMesh(FString Name, Meadow::Mesh &Shape, UMaterial *Paint)
{
    auto *Proc = NewObject<UProceduralMeshComponent>();
    Shape.Apply(Proc, Paint);
    auto *S = Proc->GetProcMeshSection(0);
    auto *M = NewObject<UStaticMesh>(Package(Name), *Name, Flags);
    M->GetStaticMaterials().Add(FStaticMaterial(Paint, TEXT("Dye")));
    FMeshDescription Desc;
    FStaticMeshAttributes(Desc).Register();
    FMeshDescriptionBuilder B;
    B.SetMeshDescription(&Desc);
    B.SetNumUVLayers(4);
    auto Group = B.AppendPolygonGroup(TEXT("Dye"));
    for (int I = 0; I < S->ProcIndexBuffer.Num(); I += 3)
    {
        FVertexInstanceID Id[3];
        for (int J = 0; J < 3; J++)
        {
            const auto &V = S->ProcVertexBuffer[S->ProcIndexBuffer[I + J]];
            Id[J] = B.AppendInstance(B.AppendVertex(V.Position));
            B.SetInstanceTangentSpace(Id[J], V.Normal, V.Tangent.TangentX, 1);
            B.SetInstanceColor(Id[J], FVector4f(FLinearColor::FromSRGBColor(V.Color)));
            B.SetInstanceUV(Id[J], V.UV0, 0);
            B.SetInstanceUV(Id[J], V.UV1, 1);
            B.SetInstanceUV(Id[J], V.UV2, 2);
            B.SetInstanceUV(Id[J], V.UV3, 3);
        }
        B.AppendTriangle(Id[0], Id[1], Id[2], Group);
    }
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bBuildSimpleCollision = false;
    Params.bFastBuild = false;
    Params.bCommitMeshDescription = true;
    M->AddSourceModel();
    auto &Settings = M->GetSourceModel(0).BuildSettings;
    Settings.bGenerateLightmapUVs = false;
    Settings.bRecomputeNormals = false;
    Settings.bRecomputeTangents = false;
    Settings.bUseFullPrecisionUVs = true;
    M->BuildFromMeshDescriptions({&Desc}, Params);
    return Save(M) ? M : nullptr;
}

UStaticMesh *PaintedMesh(FString Name, Meadow::Finish Dye, UMaterial *Paint, Burst Kind, int Index)
{
    Meadow::Mesh Shape(Kind == Burst::Spray);
    if (Kind == Burst::GaleRain)
        Shape.Tri(FVector::ZeroVector, .95 * FVector::RightVector, -FVector::UpVector, Dye, -FVector::ForwardVector);
    else if (Kind == Burst::Vents || Kind == Burst::Whitecaps)
        Shape.Puff(FVector::ZeroVector, FVector::RightVector, FVector::UpVector, FLinearColor::White, 1.f, 1.f);
    else if (Kind == Burst::Flock)
    {
        using namespace Meadow;
        if (Index == 0)
            for (int Side : {-1, 1})
            {
                Shape.Tri(V::ZeroVector, V(0., 15 * Side, 10.), V(0., 24 * Side, 8.), Dye, Country::Front);
                Shape.Tri(V::ZeroVector, V(0., 8 * Side, 3.), V(0., 15 * Side, 10.), Dye, Country::Front);
            }
        else if (Index <= 2)
        {
            const double Side = Index == 1 ? -1. : 1.;
            Shape.Oval(V::ZeroVector, V(.33, 1., .33), Dye, 10, true);
            Shape.Tri(V(0., Side * .61, 0.), V(0., Side * 1.68, .51), V(0., Side * 1.51, -.51), Dye, Country::Front);
        }
        else
            Country::ArchivePage(Shape, Index - 3);
    }
    else if (Kind == Burst::Crystals)
    {
        using namespace Meadow;
        const auto Cut = CrystalCut(Index);
        const auto &Pair = Country::Mineral(Cut);
        const bool Mirror = Cut == CrystalCut::Mirror, Root = Cut >= CrystalCut::Root;
        const double Radius = Mirror ? 12. : !Root ? 6. : Cut == CrystalCut::LargeRoot ? 21. : 15.;
        const double Length = Mirror ? 40. : Root ? 60. : 30.;
        Country::Scene::Crystal(Shape, V::ZeroVector, Country::Up * Length, Radius, Dye, Pair.Shine, Mirror);
    }
    else if (Kind == Burst::Earth)
    {
        // One broken lump. Its corners are uneven, so it shows how it tumbles.
        const FVector Corner[] = {{1, 0, -.5}, {-.6, .8, -.4}, {-.5, -.9, -.3}, {0, 0, .8}};
        for (const auto &F : {FIntVector(0, 1, 2), FIntVector(0, 1, 3), FIntVector(1, 2, 3), FIntVector(2, 0, 3)})
            Shape.Tri(Corner[F.X], Corner[F.Y], Corner[F.Z], Dye, Corner[F.X] + Corner[F.Y] + Corner[F.Z]);
    }
    else if (Kind == Burst::Drift && Index == 3)
    {
        Shape.Oval(FVector::ZeroVector, FVector::OneVector, Dye, 8, true);
        Shape.Oval(FVector(-.6, .4, .45), FVector(.41), Meadow::Finish(0x5cead6, 1, 0, 2.6), 6, true);
    }
    else if (Kind == Burst::Drift && Index == 5)
        Shape.Quad(-FVector::UpVector, -FVector::RightVector, FVector::UpVector, FVector::RightVector, Dye,
                   -FVector::ForwardVector);
    else if (Kind == Burst::Drift && Index == 6)
        Shape.Tri(-FVector::RightVector * 4., FVector::UpVector * 6., FVector::RightVector * 3., Dye,
                  -FVector::ForwardVector);
    else if (Kind == Burst::Drift && (Index == 7 || Index == 8))
        Shape.Block(FVector::ZeroVector, FVector::OneVector, Dye);
    else if (Kind == Burst::Pollen || Kind == Burst::Drift || Kind == Burst::Shore)
        Shape.Quad(-FVector::RightVector, FVector::UpVector, FVector::RightVector, -FVector::UpVector, Dye,
                   -FVector::ForwardVector);
    else if (Kind == Burst::Spray && Index >= 9)
        Shape.Tri(FVector::ZeroVector, FVector::RightVector, FVector::UpVector, Dye);
    else if (Kind == Burst::Spray)
        Shape.Oval(FVector::ZeroVector, FVector::OneVector, Dye, Index < 7 ? 6 : 7);
    else if (Kind == Burst::Cinder)
        Shape.Oval(FVector::ZeroVector, FVector::OneVector, Dye, 7);
    else if (Kind == Burst::Prism && Index < 2)
        Shape.Stem(FVector::ZeroVector, FVector::ForwardVector, 1.8, 1.8, Dye, 5);
    else if (Kind == Burst::Origin)
        Shape.Stem(FVector::ZeroVector, FVector::ForwardVector, 2.4, 2.4, Dye, 6);
    else if (Kind == Burst::Strands)
    {
        // Three tapered outer paints, then the shared beam and finer thread cores.
        const double Radius = Index == 3 ? 3.4 : 1.;
        Shape.Stem(FVector::ZeroVector, FVector::ForwardVector, Index < 3 ? 1.5 : Radius,
                   Index < 3 ? 1.4 : Radius, Dye, 6);
    }
    else if (Kind == Burst::Lightning)
    {
        // The two bolts dim with the cast. Each fork keeps its painted taper.
        constexpr double Radii[][2] = {{2.6, 2.3}, {2.6, 2.3}, {1.3, 1.}, {1., .01}};
        Shape.Stem(FVector::ZeroVector, FVector::ForwardVector, Radii[Index][0], Radii[Index][1], Dye, 5);
    }
    else if (Kind == Burst::Wind)
    {
        // Each pair shares a taper, one paint for the front and one for the
        // wakes. Scale about the midpoint to keep the radius within .05 cm.
        constexpr double Midpoints[] = {17., 7., 2.5};
        const double Slope = .5 / Midpoints[Index / 2];
        Shape.Stem(FVector::ZeroVector, FVector::ForwardVector, 1. + Slope, 1. - Slope, Dye, 6);
    }
    else if (Kind == Burst::Prism)
    {
        // The two halves meet at the particle origin, on the guard at contact.
        const double Radius = Index == 2 ? 9. : 14.;
        Shape.Stem(FVector(-21, 0, 0), FVector::ZeroVector, 0, Radius, Meadow::Finish(0xce64ff, .76, 0, .76), 5);
        Shape.Stem(FVector::ZeroVector, FVector(19, 0, 0), Radius, 0, Dye, 5);
    }
    else if (Kind == Burst::Embers)
        Shape.Oval(FVector::ZeroVector, FVector(1, 1, 1.64), Dye, 6);
    else
    {
        Shape.Stem(FVector::ZeroVector, FVector(10, 0, 0), .08, 1, Dye, 4);
        Shape.Stem(FVector(10, 0, 0), FVector(13.1, 0, 0), 1, .01, Dye, 4);
    }
    return PaintedMesh(Name, Shape, Paint);
}

UEdGraphPin &Input(Call *Node, FString InputName, Ty Type)
{
    auto Key = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(FName(*(TEXT("Module.") + InputName)),
                                                                           FName(*Node->GetFunctionName()));
    return G::GetOrCreateStackFunctionInputOverridePin(*Node, Key, Type, {}, {});
}
FNiagaraVariable SceneArray(Burst Kind)
{
    if (Kind == Burst::Board)
        return FNiagaraVariable(Ty(UNiagaraDataInterfaceArrayFloat4::StaticClass()), TEXT("User.CanvasMarks"));
    if (Kind == Burst::DeepEvents || Kind == Burst::DeepRise || Kind == Burst::DeepGateway)
        return FNiagaraVariable(Ty(UNiagaraDataInterfaceArrayFloat4::StaticClass()), TEXT("User.DeepSources"));
    if (Kind == Burst::Vents)
        return FNiagaraVariable(Ty(UNiagaraDataInterfaceArrayFloat4::StaticClass()), TEXT("User.Vents"));
    if (Kind == Burst::Shore)
        return FNiagaraVariable(Ty(UNiagaraDataInterfaceArrayFloat4::StaticClass()), TEXT("User.Cascades"));
    if (Kind == Burst::Crystals)
        return FNiagaraVariable(Ty(UNiagaraDataInterfaceArrayFloat4::StaticClass()), TEXT("User.CrystalSources"));
    return FNiagaraVariable(Ty(UNiagaraDataInterfaceArrayInt32::StaticClass()), TEXT("User.ReachSlots"));
}

// The stack editor's single-expression helper isn't exported. Author a
// multi-output Niagara function so all bindings share one evaluation.
bool Flight(UNiagaraNodeOutput &Output, const FString &Code, UNiagaraNodeInput *Samples, Burst Kind)
{
    TArray<FNiagaraVariable> Attributes = {{Ty::GetPositionDef(), TEXT("Particles.Position")},
                                           {Ty::GetVec3Def(), TEXT("Particles.Scale")},
                                           {Ty::GetQuatDef(), TEXT("Particles.MeshOrientation")},
                                           {Ty::GetIntDef(), TEXT("Particles.MeshIndex")}};
    // Dust uses a dynamic material parameter for opacity and land color.
    // Flurries bind the mesh renderer's particle color to dye and glow.
    if (Kind == Burst::Earth)
        Attributes.Emplace(Ty::GetVec4Def(), TEXT("Particles.DynamicMaterialParameter"));
    else if (Kind == Burst::DeepEvents || Kind == Burst::DeepRise || Kind == Burst::DeepGateway || Kind == Burst::DeepBreak)
        Attributes.Emplace(Ty::GetColorDef(), TEXT("Particles.Color"));
    else if (Kind == Burst::Drift || Kind == Burst::Shore || Kind == Burst::Vents || Kind == Burst::DeepAir ||
             Kind == Burst::Whitecaps || Kind == Burst::GaleRain)
    {
        Attributes.Emplace(Ty::GetColorDef(), TEXT("Particles.Color"));
        Attributes.Emplace(Ty::GetVec4Def(), TEXT("Particles.DynamicMaterialParameter"));
    }
    TArray<FString> Blank;
    Blank.SetNum(Attributes.Num());
    auto *Set = G::AddParameterModuleToStack(Attributes, Output, INDEX_NONE, Blank);
    TArray<UEdGraphPin *> Pins;
    for (const auto &Attribute : Attributes)
        Pins.Add(&Input(Set, Attribute.GetName().ToString(), Attribute.GetType()));

    FGraphNodeCreator<UNiagaraNodeCustomHlsl> Creator(*Output.GetGraph());
    auto *Node = Creator.CreateNode();
    Node->Signature.Inputs.Emplace(Ty::GetParameterMapDef(), TEXT("Map"));
    if (Samples)
        Node->Signature.Inputs.Emplace(Samples->Input.GetType(), TEXT("Samples"));
    const bool LiveArray = Kind == Burst::Board || Kind == Burst::Drift || Kind == Burst::Crystals || Kind == Burst::Shore ||
                           Kind == Burst::Vents || Kind == Burst::DeepEvents || Kind == Burst::DeepRise || Kind == Burst::DeepGateway;
    if (LiveArray)
        Node->Signature.Inputs.Emplace(SceneArray(Kind).GetType(), TEXT("Candidates"));
    if (Kind == Burst::Vents)
        Node->Signature.Inputs.Emplace(SceneArray(Kind).GetType(), TEXT("Marks"));
    const FName Names[] = {TEXT("Tail"), TEXT("Stretch"), TEXT("Rotation"), TEXT("Dye"), TEXT("Tone"), TEXT("Lean")};
    for (int I = 0; I < Pins.Num(); ++I)
        Node->Signature.Outputs.Emplace(Attributes[I].GetType(), Names[I]);
    auto *Source = FindFProperty<FStrProperty>(Node->GetClass(), TEXT("CustomHlsl"));
    if (!Source)
        return false;
    Source->SetPropertyValue_InContainer(Node, Code);
    Creator.Finalize();
    if (Samples)
        Node->FindPinChecked(TEXT("Samples"), EGPD_Input)->MakeLinkTo(Samples->FindPinChecked(TEXT("Input"), EGPD_Output));
    auto BindArray = [&](const TCHAR *PinName, const FNiagaraVariable &Slots)
    {
        // A standalone array input would read its baked default. Ask the
        // stack for a parameter map read and feed it to the function itself.
        auto &Binding = Input(Set, PinName, Slots.GetType());
        G::SetLinkedParameterValueForFunctionInput(Binding, Slots, {Slots});
        auto *Read = Binding.LinkedTo[0];
        Node->FindPinChecked(PinName, EGPD_Input)->MakeLinkTo(Read);
        Binding.GetOwningNode()->RemovePin(&Binding);
    };
    if (LiveArray)
        BindArray(TEXT("Candidates"), SceneArray(Kind));
    if (Kind == Burst::Vents)
        BindArray(TEXT("Marks"), FNiagaraVariable(SceneArray(Kind).GetType(), TEXT("User.VentMarks")));
    auto *Map = Node->FindPin(TEXT("Map"), EGPD_Input);
    if (!Map)
        return false;
    for (auto *Pin : Pins[0]->GetOwningNode()->Pins)
        if (Pin->Direction == EGPD_Input && Pin->PinType == Map->PinType && Pin->LinkedTo.Num() == 1)
            Map->MakeLinkTo(Pin->LinkedTo[0]);
    for (int I = 0; I < Pins.Num(); ++I)
        Node->FindPinChecked(Names[I], EGPD_Output)->MakeLinkTo(Pins[I]);
    return Map->LinkedTo.Num() == 1;
}

// Both pairs of cards borrow the game's fire, which stands still when the
// player asks for less motion. Only the projectile shares slots with sparks.
UNiagaraMeshRendererProperties *FireCards(UObject *Owner, FNiagaraUserRedirectionParameterStore &Params, Burst Kind)
{
    auto *Fire = LoadObject<UMaterial>(nullptr, TEXT("/Game/M_Flame.M_Flame"));
    if (!Fire)
        return nullptr;
    auto *Renderer = NewObject<UNiagaraMeshRendererProperties>(Owner);
    Renderer->Meshes.Reset();
    if (Kind == Burst::Cinder)
        Renderer->Meshes.AddDefaulted();
    for (int K = 0; K < 2; ++K)
    {
        Meadow::Mesh Card(false);
        if (Kind == Burst::Plumes)
        {
            // Put width and rise on the diagonals. Niagara can then shear
            // the flame with ordinary mesh scale as the shoulder turns.
            const double Half = FVector(27, 0, 51).Size() * .5;
            Card.Puff(FVector::ZeroVector, FVector(0, 19, -19), FVector(0, Half, Half), FLinearColor::White,
                      .83f, K ? 3.7f : -3.7f);
        }
        else
            Card.Puff(FVector::ZeroVector, FVector::RightVector, FVector::UpVector, FLinearColor::White,
                      K ? .72f : .96f, K + .94f);
        const FString Name = Kind == Burst::Plumes ? TEXT("SM_Plume") + FString::FromInt(K)
                                                   : TEXT("SM_Cinder") + FString::FromInt(K + 1);
        auto *M = PaintedMesh(Name, Card, Fire);
        if (!M)
            return nullptr;
        Renderer->Meshes.AddDefaulted_GetRef().Mesh = M;
    }
    const FNiagaraVariable Lent(Ty::GetUMaterialDef(), TEXT("User.CinderFire"));
    Params.AddParameter(Lent);
    Renderer->bOverrideMaterials = true;
    auto &Use = Renderer->OverrideMaterials.AddDefaulted_GetRef();
    Use.ExplicitMat = Fire;
    Use.UserParamBinding.Parameter = Lent;
    return Renderer;
}

// Dust takes the game's smoke, lit by the land it rises from.
UNiagaraMeshRendererProperties *DustCard(UObject *Owner, FNiagaraUserRedirectionParameterStore &Params)
{
    auto *Smoke = LoadObject<UMaterial>(nullptr, TEXT("/Game/M_Smoke.M_Smoke"));
    if (!Smoke)
        return nullptr;
    Meadow::Mesh Card(false);
    Card.Puff(FVector::ZeroVector, FVector::RightVector, FVector::UpVector, FLinearColor::White, 1.f, 3.7f);
    auto *M = PaintedMesh(TEXT("SM_Dust"), Card, Smoke);
    if (!M)
        return nullptr;
    auto *Renderer = NewObject<UNiagaraMeshRendererProperties>(Owner);
    Renderer->Meshes.Reset();
    Renderer->Meshes.AddDefaulted(2); // The clods.
    Renderer->Meshes.AddDefaulted_GetRef().Mesh = M;
    const FNiagaraVariable Lent(Ty::GetUMaterialDef(), TEXT("User.EarthSmoke"));
    Params.AddParameter(Lent);
    Renderer->bOverrideMaterials = true;
    auto &Use = Renderer->OverrideMaterials.AddDefaulted_GetRef();
    Use.ExplicitMat = Smoke;
    Use.UserParamBinding.Parameter = Lent;
    return Renderer;
}

void BuildBurst(Burst Kind, const FString &Name, const TCHAR *Source, int Count,
                const TCHAR *Prefix, TConstArrayView<Meadow::Finish> Colors, TConstArrayView<FVector4> Draws = {})
{
    FString Code;
    if (!FFileHelper::LoadFileToString(Code, *(FPaths::ProjectDir() / Source)))
        return;
    // Inline shared Niagara code at build time. Cooked systems need no source files.
    for (const TCHAR *File : {TEXT("draw_four.ush"), TEXT("drift_wind.ush"), TEXT("board_sine.ush")})
    {
        const FString Include = FString::Printf(TEXT("#include \"%s\""), File);
        if (!Code.Contains(Include))
            continue;
        FString Shared;
        if (!FFileHelper::LoadFileToString(Shared, *(FPaths::ProjectDir() / TEXT("Tools") / File)))
            return;
        Code.ReplaceInline(*Include, *Shared);
    }
    const bool WindDriven = Kind == Burst::Drift || Kind == Burst::Crystals || Kind == Burst::Flock;
    if (WindDriven)
    {
        // The original FVector constructor draws X or Z first depending on
        // the compiler. Match the scenery generator on this build platform.
        FRandomStream Probe(113);
        const FVector Axes(Probe.FRand(), Probe.FRand(), Probe.FRand());
        Probe.Reset();
        Code.ReplaceInline(TEXT("DRIFT_AXES"), Axes.X == Probe.FRand() ? TEXT("xyz") : TEXT("zyx"));
        Probe.Reset();
        const FVector Pair(0., Probe.FRand(), Probe.FRand());
        Probe.Reset();
        Code.ReplaceInline(TEXT("DRIFT_PAIR"), Pair.Y == Probe.FRand() ? TEXT("xy") : TEXT("yx"));
        Probe.Reset();
        auto TipFirst = [](FVector Tip, double Radius) { return Tip.Z; };
        const double Tip = TipFirst(FVector::UpVector * Probe.FRand(), Probe.FRand());
        Probe.Reset();
        Code.ReplaceInline(TEXT("ROOT_PAIR"), Tip == Probe.FRand() ? TEXT("xy") : TEXT("yx"));
    }
    const bool Segments = Kind == Burst::Prism || Kind == Burst::Wind || Kind == Burst::Lightning ||
                          Kind == Burst::Origin || Kind == Burst::Strands;
    if (Segments)
    {
        FString Orientation;
        if (!FFileHelper::LoadFileToString(Orientation, *(FPaths::ProjectDir() / TEXT("Tools/trail_axis.ush"))))
            return;
        Code += TEXT("\n") + Orientation;
    }
    auto *Template =
        LoadObject<UNiagaraEmitter>(nullptr, TEXT("/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal"));
    if (!Template)
        return;
    auto *Sys = NewObject<UNiagaraSystem>(Package(Name), *Name, Flags);
    UNiagaraSystemFactoryNew::InitializeSystem(Sys, true);
    FNiagaraEditorUtilities::AddEmitterToSystem(*Sys, *Template, Template->GetExposedVersion().VersionGuid);
    if (Sys->GetEmitterHandles().Num() != 1)
        return;
    auto &Handle = Sys->GetEmitterHandles()[0];
    auto *Data = Handle.GetEmitterData();
    auto E = Handle.GetInstance();
    Data->bLocalSpace = true;
    Data->bDeterminism = true;
    Data->SimTarget = ENiagaraSimTarget::CPUSim;
    auto Old = Data->GetRenderers();
    for (auto *V : Old)
        E.Emitter->RemoveRenderer(V, E.Version);
    if (!Colors.IsEmpty())
    {
        auto *Paint = LoadObject<UMaterial>(nullptr, TEXT("/Game/M_Meadow.M_Meadow"));
        if (!Paint)
            return;
        auto *Renderer = NewObject<UNiagaraMeshRendererProperties>(E.Emitter);
        // Reprojection thickens the rails between moving endpoints and
        // brightens subpixel drift highlights compared with the scenery.
        if (Segments || WindDriven || Kind == Burst::Shore || Kind == Burst::Vents ||
            Kind == Burst::Whitecaps || Kind == Burst::GaleRain)
            Renderer->MotionVectorSetting = ENiagaraRendererMotionVectorSetting::Disable;
        Renderer->Meshes.Reset();
        for (int K = 0; K < Colors.Num(); ++K)
        {
            const FString MeshName = Prefix + FString::FromInt(K);
            const bool Tinted = Kind == Burst::Shore || Kind == Burst::GaleRain ||
                                (Kind == Burst::Drift && K >= int32(Meadow::DriftLayer::Flurry));
            auto *Surface = Tinted ? LoadObject<UMaterial>(nullptr, TEXT("/Game/M_Flurry.M_Flurry")) : Paint;
            if (Kind == Burst::Vents)
                Surface = LoadObject<UMaterial>(nullptr, K ? TEXT("/Game/M_Haze.M_Haze") : TEXT("/Game/M_Smoke.M_Smoke"));
            if (Kind == Burst::Whitecaps)
                Surface = LoadObject<UMaterial>(nullptr, TEXT("/Game/M_Whitecaps.M_Whitecaps"));
            if (!Surface)
                return;
            auto *M = PaintedMesh(MeshName, Colors[K], Surface, Kind, K);
            if (!M)
                return;
            Renderer->Meshes.AddDefaulted_GetRef().Mesh = M;
        }
        E.Emitter->AddRenderer(Renderer, E.Version);
    }
    auto *Graph = CastChecked<UNiagaraScriptSource>(Data->GraphSource)->NodeGraph.Get();
    auto *Spawn = LoadObject<UNiagaraScript>(
        nullptr, TEXT("/Niagara/Modules/Emitter/SpawnBurst_Instantaneous.SpawnBurst_Instantaneous"));
    if (!Spawn)
        return;
    auto *Module =
        G::AddScriptModuleToStack(Spawn, *Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::EmitterUpdateScript));
    auto &SpawnCount = Input(Module, TEXT("Spawn Count"), Ty::GetIntDef());
    SpawnCount.DefaultValue = FString::FromInt(Count);
    auto &Params = Sys->GetExposedParameters();
    UNiagaraNodeInput *Samples = nullptr;
    if (Kind == Burst::Board)
    {
        // No world renderer. The CPU graph writes the current frame directly
        // to the board's draw buffer so Canvas can preserve painter order.
        Params.AddParameter(SceneArray(Kind));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.BoardCue")));
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.BoardAge")));
    }
    else if (Kind == Burst::DeepAir || Kind == Burst::DeepEvents || Kind == Burst::DeepBreak || Kind == Burst::DeepRise || Kind == Burst::DeepGateway)
    {
        const bool HasSmoke = Kind == Burst::DeepAir;
        if (Kind == Burst::DeepBreak)
        {
            for (const TCHAR *InputName : {TEXT("User.BreakMouth"), TEXT("User.BreakHeart"), TEXT("User.BreakAsh")})
                Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), InputName));
            for (const TCHAR *InputName : {TEXT("User.BreakTint"), TEXT("User.AshTint"), TEXT("User.DustTint")})
                Params.AddParameter(FNiagaraVariable(Ty::GetColorDef(), InputName));
        }
        else if (!HasSmoke)
        {
            const FNiagaraVariable CountParam(Ty::GetIntDef(), TEXT("User.EventCount"));
            Params.AddParameter(CountParam);
            G::SetLinkedParameterValueForFunctionInput(SpawnCount, CountParam, {CountParam});
            Params.AddParameter(SceneArray(Kind));
            if (Kind == Burst::DeepGateway)
            {
                for (const TCHAR *InputName : {TEXT("User.GateTime"), TEXT("User.GateAngles")})
                    Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), InputName));
                Params.AddParameter(FNiagaraVariable(Ty::GetVec2Def(), TEXT("User.GateSky")));
            }
            else if (Kind == Burst::DeepRise)
                Params.AddParameter(FNiagaraVariable(Ty::GetVec2Def(), TEXT("User.RootArc")));
            else
                Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.LandingCount")));
        }
        else
        {
            for (const TCHAR *InputName : {TEXT("User.AirTime"), TEXT("User.AirDust"), TEXT("User.AirTint"),
                                           TEXT("User.AirSeal"), TEXT("User.AirFire")})
                Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), InputName));
            Params.AddParameter(FNiagaraVariable(Ty::GetQuatDef(), TEXT("User.AirFacing")));
        }
        // Reuse the Haven cards. Only smoke borrows the camp's material
        // clock, so its slot-zero override needs a separate renderer.
        auto *Glow = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Impacts/SM_Vent1.SM_Vent1"));
        auto *Puff = HasSmoke ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Impacts/SM_Vent0.SM_Vent0")) : nullptr;
        if (!Glow || (HasSmoke && !Puff))
            return;
        for (int Index = 0; Index < (HasSmoke ? 2 : 1); ++Index)
        {
            auto *Renderer = NewObject<UNiagaraMeshRendererProperties>(E.Emitter);
            Renderer->MotionVectorSetting = ENiagaraRendererMotionVectorSetting::Disable;
            Renderer->Meshes.SetNum(Index + 1);
            Renderer->Meshes[Index].Mesh = Index ? Puff : Glow;
            if (Index)
            {
                const FNiagaraVariable Lent(Ty::GetUMaterialDef(), TEXT("User.AirSmoke"));
                Params.AddParameter(Lent);
                Renderer->bOverrideMaterials = true;
                auto &Use = Renderer->OverrideMaterials.AddDefaulted_GetRef();
                Use.ExplicitMat = Puff->GetMaterial(0);
                Use.UserParamBinding.Parameter = Lent;
            }
            E.Emitter->AddRenderer(Renderer, E.Version);
        }
    }
    else if (Kind == Burst::Vents)
    {
        const FNiagaraVariable CountParam(Ty::GetIntDef(), TEXT("User.VentCount"));
        Params.AddParameter(CountParam);
        G::SetLinkedParameterValueForFunctionInput(SpawnCount, CountParam, {CountParam});
        Params.AddParameter(SceneArray(Kind));
        Params.AddParameter(FNiagaraVariable(SceneArray(Kind).GetType(), TEXT("User.VentMarks")));
        Params.AddParameter(FNiagaraVariable(Ty::GetQuatDef(), TEXT("User.VentFacing")));
    }
    else if (Kind == Burst::Shore)
    {
        const FNiagaraVariable CountParam(Ty::GetIntDef(), TEXT("User.ShoreCount"));
        Params.AddParameter(CountParam);
        G::SetLinkedParameterValueForFunctionInput(SpawnCount, CountParam, {CountParam});
        Params.AddParameter(SceneArray(Kind));
        Params.AddParameter(FNiagaraVariable(Ty::GetVec2Def(), TEXT("User.ShoreTime")));
        for (const TCHAR *Tint : {TEXT("User.Firefly"), TEXT("User.Falling"), TEXT("User.Foam")})
            Params.AddParameter(FNiagaraVariable(Ty::GetColorDef(), Tint));
    }
    else if (Kind == Burst::Flock)
    {
        const FNiagaraVariable CountParam(Ty::GetIntDef(), TEXT("User.FlockCount"));
        Params.AddParameter(CountParam);
        G::SetLinkedParameterValueForFunctionInput(SpawnCount, CountParam, {CountParam});
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.FlockKind")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.FirstSeed")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.SecondSeed")));
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.BreezeSeconds")));
    }
    else if (Kind == Burst::Crystals)
    {
        const FNiagaraVariable CountParam(Ty::GetIntDef(), TEXT("User.CrystalCount"));
        Params.AddParameter(CountParam);
        G::SetLinkedParameterValueForFunctionInput(SpawnCount, CountParam, {CountParam});
        Params.AddParameter(SceneArray(Kind));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.CrystalCut")));
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.BreezeSeconds")));
    }
    else if (Kind == Burst::Drift)
    {
        const FNiagaraVariable Slots(Ty::GetIntDef(), TEXT("User.DriftCount"));
        Params.AddParameter(Slots);
        G::SetLinkedParameterValueForFunctionInput(SpawnCount, Slots, {Slots});
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.DriftLayer")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.DriftSeed")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.FlurrySplit")));
        Params.AddParameter(FNiagaraVariable(Ty::GetColorDef(), TEXT("User.FlurryFirst")));
        Params.AddParameter(FNiagaraVariable(Ty::GetColorDef(), TEXT("User.FlurrySecond")));
        Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), TEXT("User.Shuttle")));
        Params.AddParameter(FNiagaraVariable(Ty::GetColorDef(), TEXT("User.ShardColor")));
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.BreezeSeconds")));
        Params.AddParameter(SceneArray(Kind));
    }
    else if (Kind == Burst::Pollen || Kind == Burst::Whitecaps || Kind == Burst::GaleRain)
    {
        if (Kind == Burst::Pollen)
            Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.BreezeSeconds")));
        else
            Params.AddParameter(FNiagaraVariable(Ty::GetVec2Def(), TEXT("User.GaleTime")));
        if (Kind == Burst::Whitecaps)
        {
            Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), TEXT("User.GaleBody")));
            Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), TEXT("User.GalePhase")));
            Params.AddParameter(FNiagaraVariable(Ty::GetVec2Def(), TEXT("User.GaleSea")));
            Params.AddParameter(FNiagaraVariable(Ty::GetQuatDef(), TEXT("User.GaleFacing")));
            Params.AddParameter(FNiagaraVariable(Ty::GetColorDef(), TEXT("User.GaleLight")));
        }
        FGraphNodeCreator<UNiagaraNodeInput> Creator(*Graph);
        Samples = Creator.CreateNode();
        Samples->Usage = ENiagaraInputNodeUsage::Parameter;
        Samples->Input = FNiagaraVariable(Ty(UNiagaraDataInterfaceArrayFloat4::StaticClass()), Kind == Burst::Pollen ? TEXT("PollenDraws") : TEXT("GaleDraws"));
        Creator.Finalize();
        auto *Array = CastChecked<UNiagaraDataInterfaceArrayFloat4>(Samples->GetDataInterface());
        Array->FloatData.Append(Draws.GetData(), Draws.Num());
        for (const auto &Draw : Draws)
            Array->InternalFloatData.Add(FVector4f(Draw));
    }
    else if (Kind == Burst::Spray)
    {
        for (const TCHAR *InputName : {TEXT("User.Reel"), TEXT("User.Haul"), TEXT("User.Pail")})
            Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), InputName));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.Glint")));
    }
    else if (Kind == Burst::Plumes)
    {
        Params.AddParameter(FNiagaraVariable(Ty::GetVec3Def(), TEXT("User.PlumeNear")));
        Params.AddParameter(FNiagaraVariable(Ty::GetVec3Def(), TEXT("User.PlumeFar")));
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.PlumeSize")));
    }
    else if (Kind == Burst::Cinder || Segments)
    {
        Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), TEXT("User.SpellCue")));
        Params.AddParameter(FNiagaraVariable(Ty::GetVec3Def(), TEXT("User.SpellSpan")));
        if (Kind == Burst::Strands)
            Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), TEXT("User.StrandShape")));
    }
    else if (Kind == Burst::Earth)
    {
        for (const TCHAR *InputName : {TEXT("User.EarthCue"), TEXT("User.EarthDye")})
            Params.AddParameter(FNiagaraVariable(Ty::GetVec4Def(), InputName));
        for (const TCHAR *InputName : {TEXT("User.EarthAge"), TEXT("User.EarthBody")})
            Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), InputName));
        Params.AddParameter(FNiagaraVariable(Ty::GetVec3Def(), TEXT("User.EarthEye")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.EarthSeed")));
        auto *Dust = DustCard(E.Emitter, Params);
        if (!Dust)
            return;
        E.Emitter->AddRenderer(Dust, E.Version);
    }
    else if (Kind == Burst::Embers)
    {
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.EmberAge")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.EmberSeed")));
    }
    else
    {
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.ImpactAge")));
        Params.AddParameter(FNiagaraVariable(Ty::GetFloatDef(), TEXT("User.ImpactAngle")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.ImpactPaint")));
        Params.AddParameter(FNiagaraVariable(Ty::GetIntDef(), TEXT("User.ImpactSeed")));
    }
    if (Kind == Burst::Cinder || Kind == Burst::Plumes)
    {
        auto *Flames = FireCards(E.Emitter, Params, Kind);
        if (!Flames)
            return;
        E.Emitter->AddRenderer(Flames, E.Version);
    }
    for (auto Usage : {ENiagaraScriptUsage::ParticleSpawnScript, ENiagaraScriptUsage::ParticleUpdateScript})
        if (!Flight(*Graph->FindEquivalentOutputNode(Usage), Code, Samples, Kind))
            return;
    Sys->RequestCompile(true);
    Sys->WaitForCompilationComplete();
    if (!Sys->IsValid() || !Save(Sys))
        UE_LOG(LogTemp, Error, TEXT("Unable to build %s"), *Name);
}

// Preserve the two independent streams in draw order. Both graphs
// read the baked marks on spawn and update, including on replay seeks.
void BuildGale()
{
    TArray<FVector4> Marks;
    FRandomStream Foam(467);
    for (int I = 0; I < 460; ++I)
    {
        const double Phase = Foam.FRand(), Rate = Foam.FRandRange(.62, 1.1), Along = Foam.FRandRange(-300, 290);
        const double Height = Foam.FRandRange(.1, 1.2), Late = Foam.FRand();
        const double Carry = Foam.FRandRange(-110, 110), Side = Foam.FRandRange(-120, 60), Out = Foam.FRandRange(-90, 40);
        Marks.Emplace(Phase, Rate, Along, Height);
        Marks.Emplace(Late, Carry, Side, Out);
    }
    const Meadow::Finish Mist[] = {{0xffffff, 1., 0., 1.}};
    BuildBurst(Burst::Whitecaps, TEXT("NS_Whitecaps"), TEXT("Tools/whitecaps.ush"), 460, TEXT("SM_Whitecaps"), Mist, Marks);

    Marks.Reset();
    FRandomStream Rain(442);
    for (int I = 0; I < 304; ++I)
    {
        const double X = Rain.FRandRange(-747, 427), Rate = Rain.FRandRange(.81, 1.11), Phase = Rain.FRand();
        const double Y = Rain.FRandRange(-1301, 852), Length = Rain.FRandRange(11, 40);
        const auto Tint = Meadow::Finish(I % 7 ? 0x315770 : 0x7a94ac).Color.ToFColor(false).ReinterpretAsLinear();
        Marks.Emplace(X, Rate, Phase, Y);
        Marks.Emplace(Length, Tint.R, Tint.G, Tint.B);
    }
    const Meadow::Finish Streak[] = {{0xffffff, .8, .11, .155}};
    BuildBurst(Burst::GaleRain, TEXT("NS_GaleRain"), TEXT("Tools/gale_rain.ush"), 304, TEXT("SM_GaleRain"), Streak, Marks);
}

void Build()
{
    if (!IsRunningCommandlet())
        return;
    const Meadow::Finish Chips[] = {{0xfff4cc, .74, 0, 7.2}, {0xff9d33, .65, 0, 3.9},  {0xffc13a, .65, 0, 3.9},
                                     {0xff6c29, .65, 0, 3.9}, {0xe97423, .78, 0, 1.49}, {0xd13420, .78, 0, 1.49}};
    const Meadow::Finish Embers[] = {{0xffea72, .93, 0, 3.4}, {0xff9817, .93, 0, 3.4}};
    const Meadow::Finish Cinder[] = {{0xffe163, .89, 0, 4.21}};
    const Meadow::Finish Violet(0xce64ff, .87, 0, 2.48), Pink(0xffbbff, .89, 0, 4.21);
    const Meadow::Finish Prism[] = {Violet, Pink, Violet, Pink};
    const Meadow::Finish Front(0xceffff, .89, 0, 4.21), Wake(0x4af0af, .87, 0, 2.48);
    const Meadow::Finish Wind[] = {Front, Wake, Front, Wake, Front, Wake};
    const Meadow::Finish Blue(0x507bff, .87, 0, 2.48);
    const Meadow::Finish Lightning[] = {Blue, Front, Blue, Front};
    const Meadow::Finish Strands[] = {{0x32cdd6, .87, 0, 2.48}, {0xf4902e, .87, 0, 2.48}, {0x7f28ff, .87, 0, 2.48},
                                      Front, {0xffe2ab, .89, 0, 4.21}};
    const Meadow::Finish Origin[] = {{0xff782c, .77, 0, 2.21}, {0x60d9ff, .77, 0, 2.21}, {0xc494ff, .77, 0, 2.21},
                                     {0xff8591, .77, 0, 2.21}, {0x6bffcb, .77, 0, 2.21}, {0xffdb56, .77, 0, 2.21}};
    // A lump of soil, and a spark where the ground burns.
    // Niagara scales the same two-unit lump for cold soil and hot embers.
    // Sample the grain in the lump's rest space so it tumbles with the mesh.
    Meadow::Finish Clods[] = {{Meadow::Grain::Soil, 0x4a3524, .94, 0, .02},
                              {Meadow::Grain::Soil, 0xff7a24, .8, 0, 5.}};
    for (auto &Clod : Clods)
        Clod.RepeatScale = .1f;
    // Lake foam, five rarity glints, tail, pail foam and moonlight, then the three sheet paints.
    const Meadow::Finish Spray[] = {
        {0xd0fff1, .58, 0, .98}, {0xf9ffe5, .69, 0, 1.06}, {0x85efad, .69, 0, 1.06}, {0x55bfff, .69, 0, 1.06},
        {0xda80ff, .69, 0, 1.06}, {0xffad39, .69, 0, 1.06}, {0xb2fbff, .55, 0, .94}, {0xb9ffff, .47, 0, .97},
        {0xb2fbff, .55, 0, .94}, {0x64cee1, .54, 0, .54}, {0x30a8ba, .46, 0, .42}, {0xb9ffff, .47, 0, .97}};
    BuildGale();
    const Meadow::Finish Shore[] = {{0xffffff, .86}, {0xffffff, .79}};
    BuildBurst(Burst::Shore, TEXT("NS_Shore"), TEXT("Tools/shore.ush"), 0, TEXT("SM_Shore"), Shore);
    const Meadow::Finish Vents[] = {{0xffffff, 1., 0., 1.}, {0xffffff, 1., 0., 1.}};
    BuildBurst(Burst::Vents, TEXT("NS_Vents"), TEXT("Tools/vents.ush"), 0, TEXT("SM_Vent"), Vents);
    BuildBurst(Burst::DeepBreak, TEXT("NS_DeepBreak"), TEXT("Tools/deep_break.ush"), 40 + 90 + 34, nullptr, {});
    BuildBurst(Burst::DeepRise, TEXT("NS_DeepRise"), TEXT("Tools/deep_rise.ush"), 0, nullptr, {});
    BuildBurst(Burst::DeepGateway, TEXT("NS_DeepGateway"), TEXT("Tools/deep_gateway.ush"), 0, nullptr, {});
    BuildBurst(Burst::DeepEvents, TEXT("NS_DeepEvents"), TEXT("Tools/deep_events.ush"), 0, nullptr, {});
    BuildBurst(Burst::DeepAir, TEXT("NS_DeepAir"), TEXT("Tools/deep_air.ush"), 64 + 16 + 11 + 5, nullptr, {});
    BuildBurst(Burst::Spray, TEXT("NS_Spray"), TEXT("Tools/spray.ush"), 37 + 2 * 31, TEXT("SM_Spray"), Spray);
    BuildBurst(Burst::Board, TEXT("NS_ForgeMotes"), TEXT("Tools/forge_motes.ush"), 77, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_ForgeStars"), TEXT("Tools/forge_stars.ush"), 52, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_LanternStars"), TEXT("Tools/lantern_stars.ush"), 9, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_TrialMotes"), TEXT("Tools/trial_motes.ush"), 95, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_VictoryStars"), TEXT("Tools/victory_stars.ush"), 29, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_ReceiptStars"), TEXT("Tools/receipt_stars.ush"), 8, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_FusionTrail"), TEXT("Tools/fusion_trail.ush"), 1, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_FusionSpawn"), TEXT("Tools/fusion_spawn.ush"), 4, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_FusionMerge"), TEXT("Tools/fusion_merge.ush"), 12, nullptr, {});
    BuildBurst(Burst::Board, TEXT("NS_ForgeSparks"), TEXT("Tools/forge_sparks.ush"), 76, nullptr, {});
    BuildBurst(Burst::Impact, TEXT("NS_Impact"), TEXT("Tools/impact.ush"), 22, TEXT("SM_Chip"), Chips);
    BuildBurst(Burst::Embers, TEXT("NS_Embers"), TEXT("Tools/embers.ush"), 74, TEXT("SM_Ember"), Embers);
    BuildBurst(Burst::Cinder, TEXT("NS_Cinder"), TEXT("Tools/cinder.ush"), 5 + 2, TEXT("SM_Cinder"), Cinder);
    BuildBurst(Burst::Plumes, TEXT("NS_Plumes"), TEXT("Tools/plumes.ush"), 2, nullptr, {});
    BuildBurst(Burst::Prism, TEXT("NS_Prism"), TEXT("Tools/prism.ush"), 3 * (13 + 1), TEXT("SM_Prism"), Prism);
    BuildBurst(Burst::Wind, TEXT("NS_Wind"), TEXT("Tools/wind.ush"), 3 * 2 * 23, TEXT("SM_Wind"), Wind);
    BuildBurst(Burst::Lightning, TEXT("NS_Lightning"), TEXT("Tools/lightning.ush"), 2 * (12 + 3 * 2),
               TEXT("SM_Lightning"), Lightning);
    BuildBurst(Burst::Origin, TEXT("NS_Origin"), TEXT("Tools/origin.ush"), 6 * 19, TEXT("SM_Origin"), Origin);
    BuildBurst(Burst::Strands, TEXT("NS_Strands"), TEXT("Tools/strands.ush"), 3 * 20, TEXT("SM_Strands"), Strands);
    BuildBurst(Burst::Earth, TEXT("NS_Earth"), TEXT("Tools/earth.ush"), 26 + 14, TEXT("SM_Clod"), Clods);

    // Bake the meadow's independent random stream once. Rejected points
    // never drew a radius. Keep that sequence and the original argument order.
    FRandomStream Stream(113);
    TArray<FVector4> Draws;
    for (int I = 0; I < 91; ++I)
    {
        const FVector P(Stream.FRand(), Stream.FRand(), Stream.FRand());
        if (FMath::Abs(P.Y * 1480. - 740.) < 210. && 31. + P.Z * 340. < 251.)
            continue;
        Draws.Emplace(P, Stream.FRand());
    }
    const Meadow::Finish Gold[] = {{0xffcc77, 1, 0, 2.36}};
    BuildBurst(Burst::Pollen, TEXT("NS_Pollen"), TEXT("Tools/pollen.ush"), Draws.Num(), TEXT("SM_Pollen"), Gold, Draws);
    Meadow::Finish Drift[] = {{0x71fae6, 1, 0, 2.1}, {0xf1e267, 1, 0, 2.1},
                                    {0xffb757, 1, 0, 1.7}, {0x19638b, .24, 0, .31}, {0xffffff, 1, 0, 1},
                                    {0xffffff, .73, .05, 1}, {0xffffff, .73, .05, 1},
                                    {0xffffff, .82, 0, 1}, {0xffffff, .89, 0, 1}};
    // Niagara stretches a unit block and supplies the dye and emission.
    // Keep the grain in the same local space as the signed end offsets.
    Drift[7] = Drift[7].As(Meadow::Grain::Stone);
    Drift[8] = Drift[8].As(Meadow::Grain::Crystal);
    Drift[7].RepeatScale = Drift[8].RepeatScale = .1f;
    BuildBurst(Burst::Drift, TEXT("NS_Drift"), TEXT("Tools/drift.ush"), 0, TEXT("SM_Drift"), Drift);
    TArray<Meadow::Finish> Flock = {0x314459, Meadow::Country::ShoalDye, Meadow::Country::ShoalDye};
    for (int Curl = 0; Curl < 5; ++Curl)
        Flock.Add(0xffffff); // ArchivePage paints its own paper, ink and seal.
    BuildBurst(Burst::Flock, TEXT("NS_Flock"), TEXT("Tools/flock.ush"), 0, TEXT("SM_Flock"), Flock);
    TArray<Meadow::Finish> Crystals;
    for (int I = 0; I <= int(Meadow::CrystalCut::LargeRoot); ++I)
    {
        const auto Cut = Meadow::CrystalCut(I);
        const auto &Pair = Meadow::Country::Mineral(Cut);
        const auto Dye = Cut < Meadow::CrystalCut::Mirror ? Meadow::Country::Mix(Pair.Body, Pair.Shine, .16) : Pair.Body;
        Crystals.Add(Cut == Meadow::CrystalCut::Mirror ? Dye : Dye.As(Meadow::Grain::Crystal));
    }
    BuildBurst(Burst::Crystals, TEXT("NS_Crystals"), TEXT("Tools/crystals.ush"), 0, TEXT("SM_Crystal"), Crystals);
}
static FAutoConsoleCommand Author(TEXT("Quest.BuildImpacts"), TEXT("Generate painted combat and fishing particles"),
                                  FConsoleCommandDelegate::CreateStatic(&Build));
} // namespace Impacts
#endif
