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
} // namespace Cinema
