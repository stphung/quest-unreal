#include "Cinema.h"

#if WITH_EDITOR
#include "SceneCast.h"
#include "Stagecraft.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Editor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "LevelSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "MovieScene.h"
#include "MovieSceneMetaData.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneCameraCutSection.h"
#include "Sections/MovieSceneFadeSection.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Tracks/MovieSceneColorTrack.h"
#include "Tracks/MovieSceneDoubleTrack.h"
#include "Tracks/MovieSceneFadeTrack.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "Tracks/MovieSceneVectorTrack.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

// Quest.ImportScene Haven turns the camera, hero and light that a scene gives in
// Play into its Level Sequence. Do this once. Afterwards the sequence is the
// source and is edited in Sequencer, and importing again would undo that work.
namespace Cinema
{
// The picture while nobody is there lies before zero, for this long.
constexpr double Away = 120., Linger = 30.;

namespace
{
constexpr int Hertz = 120;
using FCurve = TArray<double>;
using FStretch = TPair<int, int>;

struct FImport
{
    UMovieScene *Scene = nullptr;
    int Ticks = 0, First = 0, Keys = 0;
    TArray<FStretch> Shots;

    template <class TChannel> void Constant(TChannel &Curve, int At, double Value)
    {
        Curve.AddConstantKey(FFrameNumber((At + First) * Ticks), Value);
        ++Keys;
    }
    // Each key is as far from the last one as the curve between them allows, so that
    // a person has few to move. The last one holds until the cut.
    template <class TChannel> void Draw(TChannel &Curve, const FCurve &Y, const FStretch &Shot, double Loose)
    {
        const int From = Shot.Key, To = Shot.Value;
        double Low = Y[From], High = Y[From];
        for (int I = From; I <= To; ++I)
            Low = FMath::Min(Low, Y[I]), High = FMath::Max(High, Y[I]);
        if (High - Low < 1e-6)
        {
            const auto Values = Curve.GetValues();
            if (Values.IsEmpty() || FMath::Abs(Values.Last().Value - Y[From]) > 1e-6)
                Constant(Curve, From, Y[From]);
            return;
        }
        auto Slope = [&](int I) {
            const int A = FMath::Max(From, I - 1), B = FMath::Min(To, I + 1);
            return B > A ? (Y[B] - Y[A]) / (B - A) : 0.;
        };
        auto Fits = [&](int A, int B) {
            // Try the middle first, where a poor curve strays the most.
            for (int Step = FMath::Max(1, (B - A) / 8); Step; Step /= 2)
                for (int I = A + Step; I < B; I += Step)
                    if (FMath::Abs(FMath::CubicInterp(Y[A], Slope(A) * (B - A), Y[B], Slope(B) * (B - A), double(I - A) / (B - A)) - Y[I]) > Loose)
                        return false;
            return true;
        };
        TArray<int> At{From};
        while (At.Last() < To)
        {
            const int A = At.Last(), Stride = FMath::Max(1, (To - A) / 1200);
            int B = To;
            while (B - Stride > A && !Fits(A, B))
                B -= Stride;
            At.Add(Fits(A, B) ? B : A + 1);
        }
        for (const int I : At)
        {
            FMovieSceneTangentData Lean;
            Lean.ArriveTangent = Lean.LeaveTangent = float(Slope(I) / Ticks);
            Curve.AddCubicKey(FFrameNumber((I + First) * Ticks), Y[I], RCTM_User, Lean);
        }
        Curve.GetData().GetValues().Last().InterpMode = RCIM_Constant;
        Keys += At.Num();
    }
    template <class TTrack> TTrack *Track(const FGuid &Whose, FName Name, const FString &Path)
    {
        auto *Made = Scene->AddTrack<TTrack>(Whose);
        Made->SetPropertyNameAndPath(Name, Path);
        return Made;
    }
    UMovieSceneSection *Section(UMovieSceneTrack &Track, EMovieSceneBlendType Blend = EMovieSceneBlendType::Absolute)
    {
        auto *Part = Track.CreateNewSection();
        Part->SetRange(TRange<FFrameNumber>::All());
        Part->SetBlendType(Blend);
        Part->SetCompletionMode(EMovieSceneCompletionMode::RestoreState);
        Track.AddSection(*Part);
        return Part;
    }
    template <class TChannel> void Fill(UMovieSceneSection &Part, int Channel, const FCurve &Y, double Loose)
    {
        for (const auto &Shot : Shots)
            Draw(*Part.GetChannelProxy().GetChannels<TChannel>()[Channel], Y, Shot, Loose);
    }
};
bool Still(const FCurve &Y)
{
    return !Y.ContainsByPredicate([&](double Value) { return FMath::Abs(Value - Y[0]) > 1e-9; });
}
void Unwind(FCurve &Y)
{
    for (int I = 1; I < Y.Num(); ++I)
        Y[I] = Y[I - 1] + FRotator::NormalizeAxis(Y[I] - Y[I - 1]);
}
} // namespace

bool ImportScene(const FString &Name)
{
    const auto *Bill = Find(Name);
    if (!Bill)
        return false;
    auto Film = Bill->Make();
    if (!Film->Sequence())
        return false;
    if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FString(Film->Sequence()))))
    {
        UE_LOG(LogTemp, Error, TEXT("Quest scene %s already has a sequence. Edit that, or delete it first to start again from the code"), *Name);
        return false;
    }
    Film->Cast({});
    Film->Draft();
    // A camera may aim at something that moves on the set, such as a creature.
    UWorld *World = GEditor->GetEditorWorldContext().World();
    auto *Studio = World->SpawnActor<AActor>();
    auto *Root = NewObject<USceneComponent>(Studio);
    Studio->SetRootComponent(Root);
    Root->RegisterComponent();
    TArray<TObjectPtr<UMeshComponent>> Parts;
    TArray<TObjectPtr<UPointLightComponent>> Lamps;
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Coats;
    auto Set = Stock(*Studio, District, {Parts, Lamps, Coats});
    Film->Raise(Set);
    ON_SCOPE_EXIT
    {
        Studio->Destroy();
    };
    const int First = -FMath::RoundToInt(Away * Hertz), Last = FMath::RoundToInt((Film->Length() + Linger) * Hertz);
    TArray<Shot> All;
    for (int I = First; I <= Last; ++I)
    {
        const double T = double(I) / Hertz;
        Film->Play(I < 0 ? -FMath::Max(.001, T + Away) : T, All.Emplace_GetRef());
    }
    auto Read = [&](TFunctionRef<double(const Shot &)> Of) {
        FCurve Y;
        Y.Reserve(All.Num());
        for (const auto &One : All)
            Y.Add(Of(One));
        return Y;
    };

    const FString Path = FPackageName::ObjectPathToPackageName(FString(Film->Sequence()));
    UPackage *Package = CreatePackage(*Path);
    Package->FullyLoad();
    if (auto *Old = StaticFindObject(ULevelSequence::StaticClass(), Package, *FPackageName::GetShortName(Path)))
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
    auto *Sequence = NewObject<ULevelSequence>(Package, *FPackageName::GetShortName(Path), RF_Public | RF_Standalone);
    Sequence->Initialize();
    // Unreal puts the name of the computer account here. This file is public.
    Sequence->FindOrAddMetaData<UMovieSceneMetaData>()->SetAuthor(TEXT("Quest"));
    FImport To;
    To.Scene = Sequence->GetMovieScene();
    To.First = First;
    To.Scene->SetDisplayRate(FFrameRate(30, 1));
    To.Ticks = FMath::RoundToInt(To.Scene->GetTickResolution().AsDecimal() / Hertz);
    To.Scene->SetPlaybackRange(FFrameNumber(First * To.Ticks), (Last - First) * To.Ticks + 1);
    To.Scene->SetWorkingRange(-2., Film->Length() + 4.);
    To.Scene->SetViewRange(-1., Film->Length() + 2.);
    // The picture for a player who is away has its own camera, whatever its number.
    for (int I = 0, From = 0; I < All.Num(); ++I)
        if (I + 1 == All.Num() || I + 1 == -First || All[I + 1].Cut != All[I].Cut)
            To.Shots.Add({From, I}), From = I + 1;
    for (const auto &[Mark, At] : Film->Times())
    {
        FMovieSceneMarkedFrame Made(FFrameNumber(int32(FMath::RoundToInt(At * Hertz * To.Ticks))));
        Made.Label = Mark;
        To.Scene->AddMarkedFrame(Made);
    }

    auto Cast = [&](AActor *Actor, const TCHAR *Label, FName Tag) {
        Actor->SetActorLabel(Label);
        const FGuid Id = static_cast<UMovieSceneSequence *>(Sequence)->CreateSpawnable(Actor);
        To.Scene->SetObjectDisplayName(Id, FText::FromString(Label));
        if (!Tag.IsNone())
            To.Scene->TagBinding(Tag, UE::MovieScene::FFixedObjectBindingID(Id, MovieSceneSequenceID::Root));
        return Id;
    };
    // A number that never changes is set once on the actor and gets no track.
    auto Dials = [&](auto *Actor, const auto &Table, auto Side, const TCHAR *Label, FName Tag, TFunctionRef<void(const FGuid &)> More) {
        for (const auto &Dial : Table)
            Actor->*Dial.On = Side(All.Last()).*Dial.Of;
        const FGuid Id = Cast(Actor, Label, Tag);
        for (const auto &Dial : Table)
        {
            const auto Y = Read([&](const Shot &One) { return Side(One).*Dial.Of; });
            if (!Still(Y))
                To.Fill<FMovieSceneDoubleChannel>(*To.Section(*To.Track<UMovieSceneDoubleTrack>(Id, Dial.Name, Dial.Name)), 0, Y, Dial.Loose);
        }
        More(Id);
        Actor->Destroy();
    };
    auto Place = [&](UMovieSceneSection &Part, int From, double Loose, TFunctionRef<V(const Shot &)> Of) {
        for (int K = 0; K < 3; ++K)
            To.Fill<FMovieSceneDoubleChannel>(Part, From + K, Read([&](const Shot &One) { return Of(One)[K]; }), Loose);
    };
    auto Perform = [&](Actor Shot::*Who, const TCHAR *Label) {
        Dials(World->SpawnActor<AQuestSceneHero>(), HeroDials(), [Who](const Shot &One) -> const Actor & { return One.*Who; }, Label, Label,
              [&](const FGuid &Id) {
                  auto &Way = *To.Section(*To.Scene->AddTrack<UMovieScene3DTransformTrack>(Id));
                  Place(Way, 0, .1, [Who](const Shot &One) { return (One.*Who).Feet; });
                  To.Fill<FMovieSceneDoubleChannel>(Way, 5, Read([Who](const Shot &One) { return (One.*Who).Heading; }), .05);
                  auto *Palm = To.Track<UMovieSceneDoubleVectorTrack>(Id, TEXT("Palm"), TEXT("Palm"));
                  Palm->SetNumChannelsUsed(3);
                  Place(*To.Section(*Palm), 0, .05, [Who](const Shot &One) { return (One.*Who).Palm; });
                  const TPair<const TCHAR *, V Actor::*> Shifts[] = {{TEXT("Sway"), &Actor::Sway}, {TEXT("Lead"), &Actor::Lead}, {TEXT("Rear"), &Actor::Rear}};
                  for (const auto &[Field, Of] : Shifts)
                  {
                      if (!All.ContainsByPredicate([Who, Of](const Shot &One) { return !((One.*Who).*Of).IsZero(); }))
                          continue;
                      auto *Shift = To.Track<UMovieSceneDoubleVectorTrack>(Id, Field, Field);
                      Shift->SetNumChannelsUsed(3);
                      Place(*To.Section(*Shift), 0, .05, [Who, Of](const Shot &One) { return (One.*Who).*Of; });
                  }
              });
    };
    Perform(&Shot::Hero, TEXT("Hero"));
    if (All.ContainsByPredicate([](const Shot &One) { return !One.Guest.Feet.IsZero(); }))
        Perform(&Shot::Guest, TEXT("Guest"));
    auto *Light = World->SpawnActor<AQuestSceneLight>();
    for (const auto &Tint : TintDials())
        Light->*Tint.On = All.Last().Light.*Tint.Of;
    Dials(Light, LightDials(), [](const Shot &One) -> const Mood & { return One.Light; }, TEXT("Light"), TEXT("Light"), [&](const FGuid &Id) {
        for (const auto &Tint : TintDials())
        {
            FCurve Y[4];
            bool Moves = false;
            for (int K = 0; K < 4; ++K)
                Y[K] = Read([&](const Shot &One) { return double((One.Light.*Tint.Of).Component(K)); }), Moves |= !Still(Y[K]);
            if (!Moves)
                continue;
            auto *Part = To.Section(*To.Track<UMovieSceneColorTrack>(Id, Tint.Name, Tint.Name));
            for (int K = 0; K < 4; ++K)
                To.Fill<FMovieSceneFloatChannel>(*Part, K, Y[K], Tint.Loose);
        }
    });

    // One camera for each shot, with the lens that the game's own pictures have.
    constexpr double Wide = 85.;
    auto *Cutting = CastChecked<UMovieSceneCameraCutTrack>(To.Scene->AddCameraCutTrack(UMovieSceneCameraCutTrack::StaticClass()));
    for (int S = 0; S < To.Shots.Num(); ++S)
    {
        const auto Shot = To.Shots[S];
        const auto &Open = All[Shot.Key];
        auto *Camera = World->SpawnActor<ACineCameraActor>();
        auto *Lens = Camera->GetCineCameraComponent();
        Lens->Filmback.SensorWidth = Wide;
        Lens->Filmback.SensorHeight = Wide * 9. / 16.;
        Lens->LensSettings.MinFocalLength = 4.;
        Lens->LensSettings.MaxFocalLength = 1000.;
        Lens->LensSettings.MinFStop = 1.2f;
        Lens->LensSettings.MaxFStop = 22.f;
        Lens->LensSettings.MinimumFocusDistance = 1.f;
        Lens->LensSettings.DiaphragmBladeCount = 5;
        Lens->FocusSettings.FocusMethod = ECameraFocusMethod::Manual;
        auto Length = [](const Cinema::Shot &One) { return Wide * .5 / FMath::Tan(FMath::DegreesToRadians(One.Camera.View * .5)); };
        auto Focus = [](const Cinema::Shot &One) { return One.Camera.Focus > 0. ? One.Camera.Focus : (One.Camera.Target - One.Camera.Eye).Size(); };
        Lens->SetCurrentFocalLength(Length(Open));
        Lens->SetCurrentAperture(Open.Camera.Stop);
        Lens->FocusSettings.ManualFocusDistance = Focus(Open);
        const FString Label = S ? FString::Printf(TEXT("Camera %d"), S) : FString(TEXT("Camera while away"));
        const FGuid Id = Cast(Camera, *Label, NAME_None);
        const FGuid Glass = To.Scene->AddPossessable(TEXT("Lens"), Lens->GetClass());
        To.Scene->FindPossessable(Glass)->SetParent(Id, To.Scene);
        Sequence->BindPossessableObject(Glass, *Lens, Camera);
        // Only its own shot counts for a camera.
        TGuardValue<TArray<FStretch>> Own(To.Shots, {Shot});
        const TTuple<const TCHAR *, const TCHAR *, double, TFunction<double(const Cinema::Shot &)>> Glasses[] = {
            {TEXT("CurrentFocalLength"), TEXT("CurrentFocalLength"), .02, Length},
            {TEXT("CurrentAperture"), TEXT("CurrentAperture"), .01, [](const Cinema::Shot &One) { return One.Camera.Stop; }},
            {TEXT("ManualFocusDistance"), TEXT("FocusSettings.ManualFocusDistance"), 1., Focus}};
        for (const auto &[Field, Where, Loose, Of] : Glasses)
        {
            FCurve Y = Read(Of);
            if (!Still(FCurve(Y.GetData() + Shot.Key, Shot.Value - Shot.Key + 1)))
                To.Fill<FMovieSceneFloatChannel>(*To.Section(*To.Track<UMovieSceneFloatTrack>(Glass, Field, Where)), 0, Y, Loose);
        }
        auto Turned = [&](bool Jolted, int Axis) {
            FCurve Y = Read([&](const Cinema::Shot &One) {
                const auto &Of = One.Camera;
                FRotator Turn = (Of.Target - Of.Eye - (Jolted ? Of.Jolt : V::ZeroVector)).Rotation();
                Turn.Roll = Of.Roll;
                return Axis == 0 ? Turn.Roll : Axis == 1 ? Turn.Pitch : Turn.Yaw;
            });
            Unwind(Y);
            return Y;
        };
        auto *Track = To.Scene->AddTrack<UMovieScene3DTransformTrack>(Id);
        auto &Move = *To.Section(*Track);
        Place(Move, 0, .1, [](const Cinema::Shot &One) { return One.Camera.Eye; });
        for (int K = 0; K < 3; ++K)
            To.Fill<FMovieSceneDoubleChannel>(Move, 3 + K, Turned(false, K), .01);
        // The sway of the hand and the shock lie on top, so that the move below
        // stays simple to change.
        auto &Sway = *To.Section(*Track, EMovieSceneBlendType::Additive);
        Sway.SetRowIndex(1);
        CastChecked<UMovieScene3DTransformSection>(&Sway)->SetMask(EMovieSceneTransformChannel::Translation | EMovieSceneTransformChannel::Rotation);
        Place(Sway, 0, .05, [](const Cinema::Shot &One) { return One.Camera.Jolt; });
        for (int K = 0; K < 3; ++K)
        {
            FCurve Y = Turned(true, K);
            const FCurve Base = Turned(false, K);
            for (int I = 0; I < Y.Num(); ++I)
                Y[I] = FRotator::NormalizeAxis(Y[I] - Base[I]);
            To.Fill<FMovieSceneDoubleChannel>(Sway, 3 + K, Y, .005);
        }
        auto *Cut = CastChecked<UMovieSceneCameraCutSection>(Cutting->CreateNewSection());
        Cut->SetRange(TRange<FFrameNumber>(FFrameNumber((Shot.Key + First) * To.Ticks), FFrameNumber((Shot.Value + 1 + First) * To.Ticks)));
        Cut->SetCompletionMode(EMovieSceneCompletionMode::RestoreState);
        Cut->SetCameraBindingID(UE::MovieScene::FRelativeObjectBindingID(Id));
        Cutting->AddSection(*Cut);
        Camera->Destroy();
    }
    auto &Fade = *To.Section(*To.Scene->AddTrack<UMovieSceneFadeTrack>());
    CastChecked<UMovieSceneFadeSection>(&Fade)->FadeColor = FLinearColor(.0012f, .002f, .004f);
    To.Fill<FMovieSceneFloatChannel>(Fade, 0, Read([](const Shot &One) { return One.Dark; }), .004);

    const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs How;
    How.TopLevelFlags = RF_Public | RF_Standalone;
    const bool Saved = UPackage::SavePackage(Package, Sequence, *File, How);
    UE_LOG(LogTemp, Display, TEXT("Quest scene %s imported: %d shots, %d keys, %lld KB, saved %d"), *Name, To.Shots.Num(), To.Keys,
           IFileManager::Get().FileSize(*File) / 1024, int(Saved));
    return Saved;
}

static FAutoConsoleCommand ImportOrder(TEXT("Quest.ImportScene"), TEXT("Turn the camera, hero and light of a scene in code into its Level Sequence"),
                                       FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString> &Names) {
                                           for (const FString &Name : Names)
                                               if (!ImportScene(Name))
                                                   UE_LOG(LogTemp, Error, TEXT("Quest scene %s was not imported"), *Name);
                                       }));
} // namespace Cinema
#endif
