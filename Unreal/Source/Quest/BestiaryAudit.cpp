#include "Bestiary.h"
#include "BeastMotion.h"
#include "Descent.h"
#if !UE_BUILD_SHIPPING
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Physique.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "RowanMotion.h"
#include "Serialization/JsonSerializer.h"

namespace Bestiary
{
bool Audit(USkeletalMeshComponent *Rig)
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

    // Descent.cpp joins these two words and poses the model with the same
    // Animate. check_rigs.py fails when a figure on disk is missing here.
    TArray<FString> Company;
    for (const TCHAR *Class : {TEXT("Vanguard"), TEXT("Scout"), TEXT("Arcanist"), TEXT("Medic"), TEXT("Saboteur")})
        for (const TCHAR *Grade : {TEXT("Common"), TEXT("Uncommon"), TEXT("Rare"), TEXT("Elite")})
            for (const TCHAR *Face : Trials::Faces)
                Company.Add(FString::Printf(TEXT("Merc%s%s%s"), Class, Grade, Face));
    for (const FString &Name : Company)
        Forms.Add(Name, {*Name, 70, 124, 0});

    // Pose each resolved asset at both scales, checking the entire bone
    // hierarchy through approach, anticipation, contact, recoil and rest.
    FString Poses = TEXT("mesh\tbones\tscale\timpact_y\timpact_z\tbody_travel\tbody_rotation\tguard_z\n");
    FString Extent = TEXT("mesh\tscale\treach\tlowest\n");
    // FBX may fall back to the frame-zero pose on import. Capture the actual
    // hierarchy Unreal animates, before applying any pose or display scale.
    // check_bindings.py compares these joints to the original Blender files.
    FString Rest = TEXT("mesh\tbone\tparent\tx\ty\tz\n");
    auto Reference = [&](const USkeletalMesh *Mesh) {
        // The three travelers in sculpt.py have a separate section for their hands.
        const bool SeparateHands = Mesh->GetName() == TEXT("Rowan") || Mesh->GetName() == TEXT("Aspen") ||
                                   Mesh->GetName() == TEXT("Captain");
        const int32 Drawn = Mesh->GetResourceForRendering()->LODRenderData[0].RenderSections.Num();
        if (Drawn != (SeparateHands ? Meadow::BareHands + 1 : 1))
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
        if (Mesh->GetName() == TEXT("GrassAdder") || Mesh->GetName() == TEXT("EmberAdder"))
        {
            // A stale import can still hit the shaft through the middle
            // of the neck. Check each near-side pivot on its own coil.
            for (int32 Ring : {3, 4})
            {
                const int32 Coil = Ref.FindBoneIndex(*FString::Printf(TEXT("Coil%d"), Ring));
                const int32 Flank = Ref.FindBoneIndex(*FString::Printf(TEXT("Flank%d"), Ring));
                if (Coil == INDEX_NONE || Flank == INDEX_NONE || Ref.GetParentIndex(Flank) != Coil ||
                    Space[Flank].GetLocation().Y <= Space[Coil].GetLocation().Y)
                {
                    UE_LOG(LogTemp, Error, TEXT("Missing or misplaced Flank%d on %s"), Ring, *Mesh->GetName());
                    ++Errors;
                }
            }
        }
    };
    for (const TCHAR *Path : {TEXT("/Game/Figures/Rowan.Rowan"), TEXT("/Game/Figures/Aspen.Aspen"),
                              TEXT("/Game/Figures/Captain.Captain"), TEXT("/Game/Legends/StormLeviathan.StormLeviathan")})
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
                auto Pose = [&](double T, double Enter, double Strike, double Fall = -1.) {
                    const FVector Tip =
                        Animate(Rig, Pair.Value, {3. + T, T, Strike, Enter, 130., Phase, 158., Size, Fall});
                    auto *Graph = Cast<UBeastMotion>(Rig->GetAnimInstance());
                    if (!Graph || !Graph->MatchesGraph())
                    {
                        if (Valid)
                            UE_LOG(LogTemp, Error, TEXT("Stale or competing animation on %s at %.4f"), *Pair.Key, T);
                        Valid = false;
                    }
                    if (Rig->GetBoneIndex(TEXT("Channel")) == INDEX_NONE)
                        Valid &= Tip.Equals(Joint(Rig, TEXT("Impact")).GetLocation(), .01);
                    for (const FTransform &Local : Rig->GetBoneSpaceTransformsView())
                        Valid &= Local.IsValid() && Local.GetLocation().Size() < 1.e5;
                    Valid &=
                        !Tip.ContainsNaN() && Tip.Size() < 1500 && Rig->GetComponentTransform().IsValid();
                    return Tip;
                };
                Pose(.0, 0, 100.);
                const FTransform Body = Rig->GetBoneSpaceTransformsView()[BodyIndex];
                const FVector Contact = Pose(Rowan::Contact, 0, 100.);
                const FTransform Bound = Rig->GetBoneSpaceTransformsView()[BodyIndex];
                const double Travel = (Bound.GetLocation() - Body.GetLocation()).Size();
                const double Angle =
                    FMath::RadiansToDegrees(Body.GetRotation().AngularDistance(Bound.GetRotation()));
                Valid &= Travel > .01 || Angle > 1.;
                Valid &= Guard > 0. && FMath::IsFinite(Guard);
                // The same action can begin at any point of the idle cycle.
                // Exercise the full breathing range at the hero's contact plane.
                // The company of the Deep stands still and strikes at a guardian, everybody in their own time.
                const bool Hired = Company.Contains(Pair.Key);
                if (Hired)
                {
                    double Reach = 0, Low = 1.e3;
                    for (int I = 18; I < 60; ++I)
                    {
                        const FVector Tip = Pose(I / 60., 0, 100.);
                        Reach = FMath::Max3(Reach, 158. - Tip.Y, 158. - Joint(Rig, TEXT("HandFar")).GetLocation().Y);
                        Low = FMath::Min(Low, Tip.Z);
                    }
                    if (Reach < 50. * Size || Low < -5.)
                    {
                        UE_LOG(LogTemp, Error, TEXT("%s strikes %.0f cm in front at %.2f, and the tool goes down to %.1f"), *Pair.Key, Reach, Size, Low);
                        Valid = false;
                    }
                    Extent += FString::Printf(TEXT("%s\t%.2f\t%.1f\t%.1f\n"), *Pair.Key, Size, Reach, Low);
                }
                for (int I = 0; I < 16 && !Hired; ++I)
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
                                         Rig->GetBoneSpaceTransformsView().Num(), Size, Contact.Y, Contact.Z, Travel,
                                         Angle, Guard);
                // A skipped contact, an interrupted wind-up and an immediate
                // replacement must all produce the same frame as a fresh seek.
                const double After = Rowan::Contact + .033;
                Pose(Rowan::Contact, 0, 100.);
                const FVector Expected = Pose(After, 0, 100.);
                const FTransform Impact = Joint(Rig, TEXT("Impact"));
                Pose(Rowan::Contact - .049, 0, 100.);
                Valid &= Pose(After, 0, 100.).Equals(Expected, .01);
                Valid &= Joint(Rig, TEXT("Impact")).Equals(Impact, .001);
                const FVector Idle = Pose(100., 0, 100.);
                Pose(.21, 0, 100.);
                Pose(100., 0, .47);
                Pose(100., 0, .65, .27);
                Valid &= Pose(100., 0, 100.).Equals(Idle, .01);
                for (int I = 0; I < 96; ++I)
                {
                    const double T = I / 60.;
                    Pose(T < .43 ? 100. : T - .43, 1. - FMath::SmoothStep(0., .43, T),
                         T < 1.1 ? 100. : T - 1.1);
                }
            }
            // Those who come home hurt stoop, but not so far that the collar hides the face.
            if (Company.Contains(Pair.Key))
            {
                auto Gaze = [&](double Clock, Deed Hands, double Kneel = 0) {
                    Cue Still{Clock, 100, 100, 0, 158, 0, 0, 1};
                    Still.Hands = Hands;
                    Still.Kneel = Kneel;
                    Animate(Rig, Pair.Value, Still);
                    return Joint(Rig, TEXT("Head")).GetRotation();
                };
                for (double Clock = 0; Clock < 9; Clock += .3)
                {
                    // How far the top of the head tips over, whichever way the bone itself lies.
                    const FQuat Upright = Gaze(Clock, Deed::Strike), Tired = Gaze(Clock, Deed::Weary);
                    const double Bow = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Tired * Upright.Inverse()).RotateVector(FVector::UpVector).Z, -1., 1.)));
                    if (Bow > 30.)
                    {
                        UE_LOG(LogTemp, Error, TEXT("%s hangs the head by %.0f degrees"), *Pair.Key, Bow);
                        Valid = false;
                        break;
                    }
                }
                // Whoever is injured rests on one knee: that knee and the other foot touch the ground.
                Gaze(0, Deed::Strike);
                const double Sole = Joint(Rig, TEXT("LegNearFoot")).GetLocation().Z, Hip = Joint(Rig, TEXT("LegFar")).GetLocation().Z;
                Gaze(1, Deed::Weary, 1);
                const double Knee = Joint(Rig, TEXT("LegFarShin")).GetLocation().Z, Step = Joint(Rig, TEXT("LegNearFoot")).GetLocation().Z, Low = Joint(Rig, TEXT("LegFar")).GetLocation().Z;
                if (Knee < 3 || Knee > 16 || FMath::Abs(Step - Sole) > 2.5 || Hip - Low < 25)
                {
                    UE_LOG(LogTemp, Error, TEXT("%s does not kneel: knee at %.1f, foot moved by %.1f, hip sank by %.1f"), *Pair.Key, Knee, Step - Sole, Hip - Low);
                    Valid = false;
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
    FFileHelper::SaveStringToFile(Extent, *(Directory / TEXT("Company.tsv")),
                                  FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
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
