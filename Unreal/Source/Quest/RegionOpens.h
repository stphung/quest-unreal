#pragma once

#include "Depths.h"

// A region opens because hired hands have gone deep enough to wake a Power
// Core. Five regions open this way, with a common set below ground.
// A film can use the whole descent or just the moment the core wakes. A
// region brings its colours, its core and its own land. RedFault.cpp is the
// first, and CINEMATICS.md says how to add the next one.
namespace Cinema
{
struct Region
{
    const TCHAR *Title;
    const TCHAR *Below, *Wakes, *Above; // What is said at the wall, over the core and on the land.
    FLinearColor Light;                 // Of the core, on everything around it.
    FLinearColor Heat;                  // Colour of the fire in the core. With no alpha it has that of real heat.
    Finish Pale, Dark, Seal;            // Rock around the core, and the stone of the wall.
    double Key;                         // The lowest note of its music.
};

class RegionOpens : public Film
{
  public:
    // When each shot begins, and what happens in it.
    static constexpr double Warm = 1.1, Break = 4.7, Gaze = 7.3, Ignite = 9.5, Face = 12.2, Climb = 14.5, Land = 17.5, Split = 18.7, Along = 20.5, Wide = 23.3, Rest = 27.6;

    void Cast(const Role &Who) override final { Fit = Measure(Who.Now.Body); }
    void Draft() override final;
    void Raise(Set &Stage) override final;
    void Play(double T, Shot &Out) override final;
    double Length() const override { return Rest; }
    double TitleAt() const override { return Wide + 1.4; }
    const TCHAR *Title() const override final { return About().Title; }
    TConstArrayView<Caption> Captions() const override final { return Lines; }

  protected:
    Measure Fit{Meadow::Outfit().Body}; // Of the hero.
    virtual const Region &About() const = 0;
    // Map film time to the shots below ground. Land or later plays the
    // surface, on the original clock. A closer view can use the core as origin.
    virtual double UndergroundAt(double T) const { return T; }
    virtual void CoreView(double T, V Core, Shot &Out) const {}
    virtual void Compose(TArray<Caption> &Text);
    // The core itself, about a meter to each side of the middle. Its light is
    // magma that is hot all through, or glass around it.
    virtual void Heart(Mesh &Stone, Mesh &Light) = 0;
    // The land above, around the middle of the set. The hero stands on 0, 0 and
    // faces +X, where the land will open. Play it from Land on. The hero may
    // look, lean and walk. Shot.Cut has to stay above 10.
    virtual void DraftLand() = 0;
    virtual void RaiseLand(Set &Stage) = 0;
    virtual void PlayLand(double T, Shot &Out, bool Away) = 0;

    // What both halves use: sparks that rise, dust that rolls, and blows that
    // shake the camera. Sight is the way that the camera looks.
    struct Air
    {
        Mesh Light{false}, Dust{false};
        V Eye, Sight, Wide, Tall;
        explicit Air(const Lens &Camera);
        void Mote(V P, double Size, FLinearColor Tint, double Glow);
        void Puff(V P, double Size, FLinearColor Tint, double Body, double Key, double Turn);
    };
    static constexpr FLinearColor Daylight2{1.f, .62f, .56f}; // What shows at the top of the shaft.
    static void Shake(Lens &Camera, double T, double Power);
    UProceduralMeshComponent *Motes = nullptr, *Billows = nullptr;

  private:
    // The deep lies far away from the land, outside of its sky.
    static const V Down;
    Mesh Hall{false}, Iron{false}, Portal{false}, Abyss{false}, Rungs{false}, Opening{false}, Pool{false}, Socket{false}, Cage{false}, Gem{false}, Fire{false}, LampIron{false}, LampGlass{false};
    TArray<Mesh> Shaft;
    // Only one of the two places is there at a time.
    TArray<UProceduralMeshComponent *> Underground, Outdoors, Beyond; // Beyond is behind the sealed wall.
    int Shown = -1;
    struct Chunk
    {
        Mesh Shape{false};
        V Home, Push, Spin;
        double Late;
        UProceduralMeshComponent *Part = nullptr;
        UMaterialInstanceDynamic *Skin = nullptr;
    };
    TArray<TUniquePtr<Chunk>> Wall;
    TArray<Caption> Lines;
    TArray<UMaterialInstanceDynamic *> Rocks;
    UMaterialInstanceDynamic *PoolSkin = nullptr, *FireSkin = nullptr;
    UProceduralMeshComponent *Setting = nullptr, *Jewel = nullptr, *Lamps[3][2] = {}, *Flames = nullptr;
    UMaterialInstanceDynamic *FlameSkin = nullptr;
    UPointLightComponent *CoreLamp = nullptr, *PoolLamp = nullptr, *SealLamp = nullptr, *LanternLamp[3] = {}, *Racing = nullptr;
    Player Crew[3];

    void BuildHall();
    void BuildSeal();
    void BuildAbyss();
    void BuildCore();
    void PlayDeep(double T, Shot &Out);
    double Woken(double T) const;
};
void RegionScore(TArray<int16> &Out, double Seconds, double Key);
} // namespace Cinema
