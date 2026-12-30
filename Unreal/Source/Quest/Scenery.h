#pragma once

#include "Cinema.h"
#include "Highland.h"

// Things that stand on the set of more than one scene. Add what a second scene
// could use. QuestTerrainArt.h has the rocks, boughs, leaves and clouds of the
// zones, and HavenKit.h has the parts of the Haven's buildings.
namespace Cinema
{
// A standing stone with a flat face to carve on. It narrows upward and its
// top is broken off at a slant.
struct Megalith
{
    V Foot, Out, Over;
    double Tall, Wide, Deep, Tilt;
    V At(double A, double T) const
    {
        const double C = cos(A), S = sin(A);
        const double Square = FMath::Pow(FMath::Pow(FMath::Abs(C), 3.6) + FMath::Pow(FMath::Abs(S), 3.6), -1. / 3.6);
        const double Seed = Foot.X * .013 + Foot.Y * .021;
        const double Worn = 1. + .035 * sin(3. * A + 5. * T + Seed) + .028 * sin(7. * A - 9. * T + 2. * Seed);
        const double Girth = (1. - .24 * T - .1 * FMath::SmoothStep(.8, 1., T)) * Worn * Square;
        const double Rise = Tall * T * (1. + .1 * FMath::SmoothStep(.6, 1., T) * sin(A + Seed));
        return Foot + Over * (Wide * Girth * S + Tilt * Rise) + Out * (Deep * Girth * C) + V::UpVector * (Rise - 14.);
    }
    V Face(double High) const
    {
        const double T = High / Tall;
        return Foot + Over * (Tilt * High) + Out * (Deep * (1. - .24 * T) * 1.05 + 2.) + V::UpVector * (High - 14.);
    }
};
Megalith Stand(Mesh &M, V Foot, double Heading, double Tall, double Wide, double Tilt, Finish Stone);
// An old mark cut in stone, as a line of light. Letter 0 is the mark for home.
// Start is where it lies on the way of a trail, so that marks light up in turn.
void Carve(Mesh &M, int Letter, V Middle, V Across, V High, double Width, double Start, Finish Ink);

// The same mark, only cut in the stone and not alight.
void Etch(Mesh &M, int Letter, V Middle, V Across, V High, double Width, Finish Groove);

// Low plants that sway in the wind. Put them on the set as Living.
void Tuft(Mesh &M, V P, double H, Finish Dye, int Seed);
void Fern(Mesh &M, V P, double R, Finish Dye, int Seed);
// A tall old tree. Its crown is far above the picture, so the shape is in the
// trunk, the roots and the boughs that hang into view.
void Elder(Mesh &M, V P, double R, double Tall, Finish Leaves, FRandomStream &Pick, bool Fine);
// A pine in the shape of those on the Haven map. Mist fades it with distance.
// Fewer points are enough far away.
void Pine(Mesh &M, V O, double S, int Seed, double Mist, int Points = 22);
// Far mountains with snow, around the +X side of the set. Spurs run down from
// every peak and split on the way. The light is painted on, because the sun of
// the set cannot reach this far. Sun points toward it.
void Range(Mesh &M, double Radius, double Rise, double Jag, Finish Low, Finish High, V Sun, int Seed);
// Far mountains and the sky over them, both painted with the light of one hour.
// See Highland.h. Start with the farthest range. Seen collects what water can
// mirror. Power dims all of it alike.
void Mountains(Mesh &M, const Highland::Range &Shape, const Highland::Hour &Light, double Power = 1., Highland::View *Seen = nullptr);
// Most of its points lie around Yaw, where the picture looks. Body as below.
void Firmament(Mesh &M, const Highland::Hour &Light, double Yaw, double Power = 1., float Body = .3f, int Columns = 900, int Rows = 200);
// Colours as Highland counts them, and back as paint that shines by itself. A
// thinner body takes less light from the set, and shows steps when it is dim.
Highland::Tone Daylight(uint32 Dye, float Power = 1.f);
Finish Shining(const Highland::Tone &Light, float Body = 1.f);
// The sword that is forged for the last fight of the tenth zone.
Meadow::Piece Stormbreaker();
// A stroke of lightning with its branches, seen from Eye. Put it on the set as
// a Trail and drive its power.
void Fork(Mesh &M, V From, V To, V Eye, double Thick, int Seed);
} // namespace Cinema
