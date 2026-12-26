#include "Bestiary.h"
#if !UE_BUILD_SHIPPING
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Physique.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "RowanMotion.h"
#include "Serialization/JsonSerializer.h"

namespace Bestiary
{
bool Audit(UPoseableMeshComponent *Rig)
{
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("ArtReview");
    FString Input;
    TSharedPtr<FJsonObject> Book;
    if (!FFileHelper::LoadFileToString(Input, *(Directory / TEXT("Roster.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Input), Book))
    {
        UE_LOG(LogTemp, Error, TEXT("Missing encounter catalogue. Run the Rust gallery first."));
        return false;
    }

    int Count = 0, Missing = 0, Errors = 0;
    TSet<FString> Unbound;
    TSet<int32> Regions;
    TMap<FString, Form> Forms;
    FString Choices = TEXT("zone\tenemy\tcategory\tboss\tmesh\n");
    for (const auto &Entry : Book->GetArrayField(TEXT("zones")))
    {
        const auto &Row = Entry->AsArray();
        const int Zone = int(Row[0]->AsNumber());
        if (Zone < 1 || Zone > 50 || Regions.Contains(Zone) || Row[1]->AsArray().IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("Incomplete or duplicate zone %d in encounter catalogue"), Zone);
            ++Errors;
        }
        Regions.Add(Zone);
        TSet<FString> Seen;
        for (const auto &Record : Row[1]->AsArray())
        {
            const auto &Fields = Record->AsArray();
            const FString Name = Fields[0]->AsString(), Family = Fields[1]->AsString();
            const bool Boss = Fields[2]->AsBool();
            ++Count;
            const Form Shape = Identify(Name, Family, Boss, Zone);
            FString Kind = Name;
            int32 Space;
            if (Name.FindLastChar(' ', Space) && (!Boss || Name.StartsWith(TEXT("Boss "))))
                Kind = Name.Mid(Space + 1);
            const FString Key = FString::Printf(TEXT("%02d\t%s\t%s\t%d\t%s"), Zone, *Kind, *Family, Boss,
                                                Shape.Mesh ? Shape.Mesh : TEXT("UNBOUND"));
            if (!Seen.Contains(Key))
            {
                Choices += Key + TEXT("\n");
                Seen.Add(Key);
            }
            if (Shape.Mesh)
                Forms.Add(Shape.Mesh, Shape);
            else
            {
                ++Missing;
                Unbound.Add(Kind);
            }
        }
    }
    FFileHelper::SaveStringToFile(Choices, *(Directory / TEXT("Mapping.tsv")),
                                  FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

    // Pose each resolved asset at both scales, checking the entire bone
    // hierarchy through approach, anticipation, contact, recoil and rest.
    FString Poses = TEXT("mesh\tbones\tscale\timpact_y\timpact_z\tbody_travel\tbody_rotation\tguard_z\n");
    // FBX may fall back to the frame-zero pose on import. Capture the actual
    // hierarchy Unreal animates, before applying any pose or display scale.
    // check_bindings.py compares these joints to the original Blender files.
    FString Rest = TEXT("mesh\tbone\tparent\tx\ty\tz\n");
    auto Reference = [&](const USkeletalMesh *Mesh) {
        // Dress hides the bare hands of a hero under gloves. They are the only part that is drawn on its own.
        const bool Hero = Mesh->GetName() == TEXT("Rowan") || Mesh->GetName() == TEXT("Aspen");
        const int32 Drawn = Mesh->GetResourceForRendering()->LODRenderData[0].RenderSections.Num();
        if (Drawn != (Hero ? Meadow::BareHands + 1 : 1))
        {
            UE_LOG(LogTemp, Error, TEXT("%s is drawn in %d sections"), *Mesh->GetName(), Drawn);
            ++Errors;
        }
        const FReferenceSkeleton &Ref = Mesh->GetRefSkeleton();
        TArray<FTransform> Space = Ref.GetRefBonePose();
        for (int32 I = 0; I < Space.Num(); ++I)
        {
            const int32 Parent = Ref.GetParentIndex(I);
            if (Parent != INDEX_NONE)
                Space[I] = Space[I] * Space[Parent];
            if (!Space[I].IsValid())
            {
                UE_LOG(LogTemp, Error, TEXT("Invalid reference transform in %s"), *Mesh->GetName());
                ++Errors;
                return;
            }
            const FString Name = Parent == INDEX_NONE ? FString() : Ref.GetBoneName(Parent).ToString();
            const FVector Point = Space[I].GetLocation();
            Rest += FString::Printf(TEXT("%s\t%s\t%s\t%.7f\t%.7f\t%.7f\n"), *Mesh->GetName(),
                                    *Ref.GetBoneName(I).ToString(), *Name, Point.X, Point.Y, Point.Z);
        }
    };
    for (const TCHAR *Path : {TEXT("/Game/Figures/Rowan.Rowan"), TEXT("/Game/Figures/Aspen.Aspen"),
                              TEXT("/Game/Legends/StormLeviathan.StormLeviathan")})
    {
        if (const auto *Mesh = LoadObject<USkeletalMesh>(nullptr, Path))
            Reference(Mesh);
        else
        {
            UE_LOG(LogTemp, Error, TEXT("Missing linked rig %s"), Path);
            ++Errors;
        }
    }
    for (const auto &Pair : Forms)
    {
        const FString Path = FString::Printf(TEXT("/Game/Figures/%s.%s"), *Pair.Key, *Pair.Key);
        auto *Mesh = LoadObject<USkeletalMesh>(nullptr, *Path);
        if (!Mesh)
        {
            UE_LOG(LogTemp, Error, TEXT("Missing enemy asset %s"), *Path);
            ++Errors;
            continue;
        }
        Reference(Mesh);
        Rig->SetSkinnedAssetAndUpdate(Mesh);
        bool Valid = Rig->GetBoneIndex(TEXT("Forward")) != INDEX_NONE &&
                     Rig->GetBoneIndex(TEXT("Impact")) != INDEX_NONE &&
                     Rig->GetBoneIndex(TEXT("Body")) != INDEX_NONE;
        if (Valid)
        {
            for (double Size : {1., 1.13})
            {
                const double Guard = GuardHeight(Rig, Pair.Value, Size);
                const int BodyIndex = Rig->GetBoneIndex(TEXT("Body"));
                double Phase = .1;
                auto Pose = [&](double T, double Enter, double Strike) {
                    const FVector Tip =
                        Animate(Rig, Pair.Value, {3. + T, T, Strike, Enter, 130., Phase, 158., Size});
                    for (const FTransform &Local : Rig->BoneSpaceTransforms)
                        Valid &= Local.IsValid() && Local.GetLocation().Size() < 1.e5;
                    Valid &=
                        !Tip.ContainsNaN() && Tip.Size() < 1500 && Rig->GetComponentTransform().IsValid();
                    return Tip;
                };
                Pose(.0, 0, 100.);
                const FTransform Body = Rig->BoneSpaceTransforms[BodyIndex];
                const FVector Contact = Pose(Rowan::Contact, 0, 100.);
                const FTransform Bound = Rig->BoneSpaceTransforms[BodyIndex];
                const double Travel = (Bound.GetLocation() - Body.GetLocation()).Size();
                const double Angle =
                    FMath::RadiansToDegrees(Body.GetRotation().AngularDistance(Bound.GetRotation()));
                Valid &= Travel > .01 || Angle > 1.;
                Valid &= Guard > 0. && FMath::IsFinite(Guard);
                // The same action can begin at any point of the idle cycle.
                // Exercise the full breathing range at the hero's contact plane.
                for (int I = 0; I < 16; ++I)
                {
                    Phase = I * .25;
                    const FVector Tip = Pose(Rowan::Contact, 0, 100.);
                    if (FMath::Abs(Tip.Y + 82.) > 8. || Tip.Z < 51. || Tip.Z > 198.)
                    {
                        UE_LOG(LogTemp, Error, TEXT("Missed contact %s at %.2f x %.2f, y=%.1f z=%.1f"),
                               *Pair.Key, Size, Phase, Tip.Y, Tip.Z);
                        Valid = false;
                        break;
                    }
                }
                Poses += FString::Printf(TEXT("%s\t%d\t%.2f\t%.1f\t%.1f\t%.2f\t%.2f\t%.1f\n"), *Pair.Key,
                                         Rig->BoneSpaceTransforms.Num(), Size, Contact.Y, Contact.Z, Travel,
                                         Angle, Guard);
                for (int I = 0; I < 96; ++I)
                {
                    const double T = I / 60.;
                    Pose(T < .43 ? 100. : T - .43, 1. - FMath::SmoothStep(0., .43, T),
                         T < 1.1 ? 100. : T - 1.1);
                }
            }
        }
        if (!Valid)
        {
            ++Errors;
            UE_LOG(LogTemp, Error, TEXT("Invalid or static body in %s"), *Path);
        }
    }
    if (!FFileHelper::SaveStringToFile(Rest, *(Directory / TEXT("Reference.tsv")),
                                       FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTemp, Error, TEXT("Could not save the rig reference positions"));
        ++Errors;
    }
    FFileHelper::SaveStringToFile(Poses, *(Directory / TEXT("Bones.tsv")),
                                  FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp, Display,
           TEXT("Quest rig audit: %d records, %d meshes, %d unmapped names (%d forms), %d invalid assets"),
           Count, Forms.Num(), Missing, Unbound.Num(), Errors);
    if (Regions.Num() != 50)
        UE_LOG(LogTemp, Error, TEXT("Expected all 50 Act I zones but saw %d"), Regions.Num());
    return Regions.Num() == 50 && Count > 0 && Missing == 0 && Errors == 0;
}
} // namespace Bestiary
#endif
