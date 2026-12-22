#include "Bestiary.h"
#if !UE_BUILD_SHIPPING
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
    TMap<FString, Form> Forms;
    FString Choices = TEXT("zone\tenemy\tcategory\tboss\tmesh\n");
    for (const auto &Entry : Book->GetArrayField(TEXT("zones")))
    {
        const auto &Row = Entry->AsArray();
        const int Zone = int(Row[0]->AsNumber());
        TSet<FString> Seen;
        for (const auto &Record : Row[1]->AsArray())
        {
            const auto &Fields = Record->AsArray();
            const FString Name = Fields[0]->AsString(), Family = Fields[1]->AsString();
            const bool Boss = Fields[2]->AsBool();
            ++Count;
            const Form Shape = Identify(Name,Family,Boss,Zone);
            FString Kind = Name;
            int32 Space;
            if (Name.FindLastChar(' ',Space) && (!Boss || Name.StartsWith(TEXT("Boss "))))
                Kind = Name.Mid(Space+1);
            const FString Key = FString::Printf(TEXT("%02d\t%s\t%s\t%d\t%s"),Zone,*Kind,*Family,Boss,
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
    FFileHelper::SaveStringToFile(Choices, *(Directory / TEXT("Mapping.tsv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

    // Pose each resolved asset at both scales, checking the entire bone
    // hierarchy through approach, anticipation, contact, recoil and rest.
    FString Poses = TEXT("mesh\tbones\tscale\timpact_y\timpact_z\tbody_travel\tbody_rotation\tguard_z\n");
    for (const auto &Pair : Forms)
    {
        const FString Path = FString::Printf(TEXT("/Game/Figures/%s.%s"),*Pair.Key,*Pair.Key);
        auto *Mesh = LoadObject<USkeletalMesh>(nullptr,*Path);
        if (!Mesh)
        {
            UE_LOG(LogTemp,Error,TEXT("Missing enemy asset %s"),*Path);
            ++Errors;
            continue;
        }
        Rig->SetSkinnedAssetAndUpdate(Mesh);
        bool Valid = Rig->GetBoneIndex(TEXT("Forward")) != INDEX_NONE &&
                     Rig->GetBoneIndex(TEXT("Impact")) != INDEX_NONE &&
                     Rig->GetBoneIndex(TEXT("Body")) != INDEX_NONE;
        if (Valid)
        {
            for (double Size : {1.,1.13})
            {
                const double Guard = GuardHeight(Rig,Pair.Value,Size);
                const int BodyIndex = Rig->GetBoneIndex(TEXT("Body"));
                auto Pose = [&](double T, double Enter, double Strike) {
                    const FVector Tip = Animate(Rig,Pair.Value,{3.+T,T,Strike,Enter,130.,.1,158.,Size});
                    for(const FTransform &Local : Rig->BoneSpaceTransforms)
                        Valid &= Local.IsValid() && Local.GetLocation().Size() < 1.e5;
                    Valid &= !Tip.ContainsNaN() && Tip.Size() < 1500 && Rig->GetComponentTransform().IsValid();
                    return Tip;
                };
                Pose(.0,0,100.);
                const FTransform Body = Rig->BoneSpaceTransforms[BodyIndex];
                const FVector Contact = Pose(Rowan::Contact,0,100.);
                const FTransform Bound = Rig->BoneSpaceTransforms[BodyIndex];
                const double Travel = (Bound.GetLocation()-Body.GetLocation()).Size();
                const double Angle = FMath::RadiansToDegrees(Body.GetRotation().AngularDistance(Bound.GetRotation()));
                Valid &= Travel > .01 || Angle > 1.;
                Poses += FString::Printf(TEXT("%s\t%d\t%.2f\t%.1f\t%.1f\t%.2f\t%.2f\t%.1f\n"),
                        *Pair.Key,Rig->BoneSpaceTransforms.Num(),Size,Contact.Y,Contact.Z,Travel,Angle,Guard);
                for(int I=0; I<96; ++I)
                {
                    const double T = I/60.;
                    Pose(T<.43 ? 100. : T-.43, 1.-FMath::SmoothStep(0.,.43,T),T<1.1 ? 100. : T-1.1);
                }
            }
        }
        if (!Valid)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("Invalid or static body in %s"),*Path);
        }
    }
    FFileHelper::SaveStringToFile(Poses, *(Directory / TEXT("Bones.tsv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("Quest rig audit: %d records, %d meshes, %d unmapped names (%d forms), %d invalid assets"),
           Count,Forms.Num(),Missing,Unbound.Num(),Errors);
    return Count>0 && Missing==0 && Errors==0;
}
}
#endif
