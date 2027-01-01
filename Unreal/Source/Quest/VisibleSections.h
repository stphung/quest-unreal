#pragma once

#include "Misc/Build.h"

#if !UE_BUILD_SHIPPING
#include "Components/SkinnedMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ProceduralMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace Meadow::VisibleSections
{
// FSkeletalMeshSceneProxy resolves overrides by section index, then applies
// the component's mask to the resulting material slot.
inline int32 Slot(const USkinnedAsset &Mesh, int32 Level, int32 Index, int32 Fallback)
{
    const auto *Info = Mesh.GetLODInfo(Level);
    if (Info && Info->LODMaterialMap.IsValidIndex(Index) && Mesh.IsValidMaterialIndex(Info->LODMaterialMap[Index]))
        return Info->LODMaterialMap[Index];
    return Fallback;
}

inline bool Shown(USkinnedMeshComponent &Part, const USkinnedAsset &Mesh, int32 Level, int32 Index,
                  const FSkelMeshRenderSection &Section)
{
    return Section.IsValid() && Part.IsMaterialSectionShown(Slot(Mesh, Level, Index, Section.MaterialIndex), Level);
}

inline int32 Count(USkinnedMeshComponent *Part)
{
    if (!Part || !Part->IsVisible() || Part->bHiddenInGame)
        return 0;
    const auto *Asset = Part->GetSkinnedAsset();
    const auto *Data = Asset ? Asset->GetResourceForRendering() : nullptr;
    const int32 Level = Part->GetPredictedLODLevel();
    if (!Data || !Data->LODRenderData.IsValidIndex(Level))
        return 0;
    const auto &Sections = Data->LODRenderData[Level].RenderSections;
    int32 Total = 0;
    for (int32 Index = 0; Index < Sections.Num(); ++Index)
        if (Shown(*Part, *Asset, Level, Index, Sections[Index]))
            ++Total;
    return Total;
}

inline int32 Count(UProceduralMeshComponent *Part)
{
    if (!Part || !Part->IsVisible() || Part->bHiddenInGame)
        return 0;
    int32 Total = 0;
    for (int32 Index = 0; Index < Part->GetNumSections(); ++Index)
    {
        const auto *Section = Part->GetProcMeshSection(Index);
        if (Section && Section->bSectionVisible && Section->ProcIndexBuffer.Num() >= 3)
            ++Total;
    }
    return Total;
}
} // namespace Meadow::VisibleSections
#endif
