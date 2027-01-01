#include "MeadowMesh.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ClearanceStudy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameplayAssetTests.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuestClearanceTest, "Quest.Motion.Clearance",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
// Use a rigid triangle of the imported head. Move a neighbouring bone four
// centimetres along its normal, with a sheet one centimetre above the face.
// A stray half weight should drive just one corner through the sheet. Keep
// both the pose and the damaged weight buffer local to the test.
bool CheckWeight(USkeletalMeshComponent *Head, FAutomationTestBase &Test)
{
    using namespace ClearanceStudy;
    const auto *Asset = Head->GetSkinnedAsset();
    const auto *Data = Asset->GetResourceForRendering();
    const auto *Weights = Head->GetSkinWeightBuffer(0);
    if (!Data || Data->LODRenderData.IsEmpty() || !Weights || Weights->GetMaxBoneInfluences() < 2)
        return false;
    const auto &LOD = Data->LODRenderData[0];
    const auto *Index = LOD.MultiSizeIndexContainer.GetIndexBuffer();
    const int Skull = Head->GetBoneIndex(TEXT("head")), Neck = Head->GetBoneIndex(TEXT("neck_01"));
    if (!Index || Skull == INDEX_NONE || Neck == INDEX_NONE)
        return false;
    for (const auto &Section : LOD.RenderSections)
    {
        const int HeadSlot = Section.BoneMap.IndexOfByKey(Skull), NeckSlot = Section.BoneMap.IndexOfByKey(Neck);
        if (!Section.IsValid() || HeadSlot == INDEX_NONE || NeckSlot == INDEX_NONE)
            continue;
        const auto Rigid = [&](uint32 I) {
            return Weights->GetBoneIndex(I, 0) == uint32(HeadSlot) && Weights->GetBoneWeight(I, 0) == MAX_uint16;
        };
        for (uint32 I = Section.BaseIndex; I < Section.BaseIndex + 3 * Section.NumTriangles; I += 3)
        {
            const uint32 A = Index->Get(I), B = Index->Get(I + 1), C = Index->Get(I + 2);
            if (!Rigid(A) || !Rigid(B) || !Rigid(C))
                continue;
            const auto &Rest = LOD.StaticVertexBuffers.PositionVertexBuffer;
            const FVector P(Rest.VertexPosition(A)), Q(Rest.VertexPosition(B)), R(Rest.VertexPosition(C));
            FVector Normal = (Q - P) ^ (R - P);
            if (!Normal.Normalize(.0001))
                continue;
            const FVector Center = (P + Q + R) / 3.;
            const auto Above = [&](FVector V) { return Center + Normal + 3. * (V - Center); };
            Surface Sheet;
            Sheet.Add(Above(P), Above(Q), Above(R));

            TArray<FMatrix44f> Transforms;
            Transforms.Init(FMatrix44f::Identity, Asset->GetRefSkeleton().GetNum());
            Transforms[Neck].SetOrigin(FVector3f(4. * Normal));
            const auto Skin = [&](const FSkinWeightVertexBuffer &Buffer) {
                TArray<FVector3f> Points;
                USkinnedMeshComponent::ComputeSkinnedPositions(Head, Points, Transforms, LOD, Buffer);
                Surface Face;
                Face.Add(FVector(Points[A]), FVector(Points[B]), FVector(Points[C]));
                return Face;
            };
            TArray<FSkinWeightInfo> Copy;
            Weights->GetSkinWeights(Copy);
            Copy[A].InfluenceWeights[0] = 32767;
            Copy[A].InfluenceBones[1] = FBoneIndexType(NeckSlot);
            Copy[A].InfluenceWeights[1] = 32768;
            FSkinWeightVertexBuffer Changed(*Weights);
            Changed.SetNeedsCPUAccess(true);
            Changed.SetUse16BitBoneWeight(true);
            Changed = Copy;
            const Surface Clean = Skin(*Weights), Damaged = Skin(Changed);
            const Finding Hit = Compare(Clean, Damaged, Sheet, Sheet);
            Test.AddInfo(FString::Printf(TEXT("%s vertex %u, neck half weight, first %.4f, peak %.4f cm at %.4f"),
                                         *Asset->GetName(), A, Hit.First, Hit.Depth, Hit.Worst));
            return !Compare(Clean, Clean, Sheet, Sheet).Depth && Hit.First > .5 && Hit.First < 1. &&
                   Hit.Worst == 1. && FMath::IsNearlyEqual(Hit.Depth, 1., .001);
        }
    }
    return false;
}
} // namespace

bool FQuestClearanceTest::RunTest(const FString &Parameters)
{
    TestTrue(TEXT("Brief crossings on reversal, grazing corners and near misses"), ClearanceStudy::Trial());
    FTestWorldWrapper World;
    if (!QuestAssets::PrimeTestWorld(World, *this))
        return false;
    for (const TCHAR *Path : {TEXT("/Game/Aspen/Heads/SK_AspenMainHead.SK_AspenMainHead"),
                              TEXT("/Game/Rowan/Heads/SK_RowanHead.SK_RowanHead")})
    {
        auto *Asset = QuestAssets::Startup<USkeletalMesh>(World.GetTestWorld(), Path);
        if (!TestNotNull(Path, Asset))
            continue;
        auto *Head = NewObject<USkeletalMeshComponent>(World.GetTestWorld());
        Head->SetSkinnedAssetAndUpdate(Asset);
        TestTrue(Asset->GetName() + TEXT(" only the damaged weight crosses"), CheckWeight(Head, *this));
    }
    return true;
}
#endif
