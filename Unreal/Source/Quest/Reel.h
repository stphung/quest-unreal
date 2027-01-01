#pragma once

#include "Cinema.h"
#include "UObject/StrongObjectPtr.h"

class AQuestSceneHero;
class AQuestSceneLight;
class ALevelSequenceActor;
class UCameraComponent;
class ULevelSequence;
class ULevelSequencePlayer;
class UMovieScene;
struct FMovieSceneObjectBindingID;

// Plays the Level Sequence of a scene. The sequence has the time, the cameras and
// their cuts, the fade, the light and the hero's performance. This reads what it
// shows into a Cinema::Shot for the hero, the lights and the effects.
namespace Cinema
{
class Reel
{
  public:
    // Reads the marks and the hero's way. Nothing when there is no such sequence.
    static TSharedPtr<Reel> Open(const TCHAR *Path);
    static TSharedPtr<Reel> FromSequence(ULevelSequence *Found);
    ~Reel();
    // Puts the cameras and marks into the world and shows this moment.
    bool Start(UWorld *World, const FTransform &Origin, double From);
    // For a camera that belongs to somebody else. Only takes the sequence's own as a mark.
    bool Lead(UWorld *World, const FTransform &Origin);
    // Where that one is at this moment, seen from the origin.
    bool Look(double T, Cinema::Lens &Out);
    void Roll();
    void Hold(double T);
    bool Rolling() const;
    double Now() const;
#if QUEST_DEBUG_MENU
    FString BoundHero() const;
#endif
    double Opening() const { return First; }
    double End() const { return Last; }
    void See(Shot &Out) const;
    // The same for actors that somebody else moves, such as Sequencer in the editor.
    void See(Shot &Out, double T, const AQuestSceneHero &Hero, const AQuestSceneHero *Guest, const AQuestSceneLight &Light, const UCameraComponent *Eye, const V &Middle) const;
    // Takes the shake of the hand and any shock out of the picture.
    void Steady(Shot &Out) const;
    UCameraComponent *Lens() const;
    // Gives the camera, the fade and everything else back.
    void Stop();

    // The camera that the cut shows at this time.
    static const FMovieSceneObjectBindingID *Camera(const UMovieScene &Scene, double T);

    TMap<FName, double> Marks;
    Trek Way;

  private:
    bool Seat(UWorld *World, const FTransform &Origin, double From, bool Cuts);
    int Angle(double T) const;
    TStrongObjectPtr<ULevelSequence> Sequence;
    TWeakObjectPtr<ALevelSequenceActor> Host;
    TWeakObjectPtr<ULevelSequencePlayer> Player;
    TWeakObjectPtr<AQuestSceneHero> Hero, Guest;
    TWeakObjectPtr<AQuestSceneLight> Light;
    TArray<double> Cuts;
    double First = 0., Last = 0.;
};

// A sequence that only has the time and the camera of something that plays in
// ordinary view, such as a hall of the Deep or the road.
class Guide
{
  public:
    explicit Guide(Script Lines) : Written(Lines), Read(MoveTemp(Lines)) {}
    // Gets the sequence ready, with its zero at this place. Without it, or when it
    // lacks a mark, everything keeps the times that it was written with.
    bool Open(UWorld *World, const TCHAR *Path, const V &Origin);
    // The time that it was written with, at this second, and the other way around.
    double Story(double Second) const { return Read.Story(Second); }
    double Now(double Then) const { return Read.Now(Then); }
    // The camera at this second. False when there is no sequence for it.
    bool See(double Second, Lens &Out) const { return Shown && Shown->Look(Second, Out); }

  private:
    Script Written, Read;
    TSharedPtr<Reel> Shown;
};
} // namespace Cinema
