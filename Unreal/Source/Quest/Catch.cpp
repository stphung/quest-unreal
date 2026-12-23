#include "MeadowMesh.h"

namespace Meadow
{
namespace Shoal
{
const V Up(0, 0, 1), Right(0, 1, 0), Near(-1, 0, 0);
const Finish Ink(0x111e35, .76), Pearl(0xffefc9, .61, 0, .98), Moon(0xb2fbff, .55, 0, .94);
enum class Form { Stream, Pan, Cat, Pike, Armor, Sail, Sword, Tuna, Mahi, Kraken, Serpent, Fry, Eel, Whale };
enum class Mark { Stripe, Bars, Flecks, Scutes, Sparks };

struct Species
{
    const TCHAR *Name;
    Form Shape;
    Mark Pattern;
    double Length, Depth;
    uint32 Back, Side, Fin;
};

// Painted lengths and profiles in scene space, independent of the reward roll.
const Species Fish[] = {
    {TEXT("Minnow"),        Form::Stream, Mark::Stripe, 34,  5, 0x315965, 0x9fe4d8, 0xeaa455},
    {TEXT("Carp"),          Form::Stream, Mark::Scutes, 49, 10, 0x6d3d23, 0xf7ad38, 0xda4225},
    {TEXT("Perch"),         Form::Pan,    Mark::Bars,   43,  9, 0x21464a, 0xc0cc57, 0xeb6033},
    {TEXT("Bluegill"),      Form::Pan,    Mark::Stripe, 39, 10, 0x163753, 0x41bad7, 0x185592},
    {TEXT("Sunfish"),       Form::Pan,    Mark::Flecks, 38, 11, 0xa83824, 0xffcb3d, 0xff672e},
    {TEXT("Trout"),         Form::Stream, Mark::Flecks, 51,  8, 0x294f5b, 0x8ed6c7, 0xd46c55},
    {TEXT("Bass"),          Form::Pan,    Mark::Stripe, 52, 11, 0x204a3a, 0xaaca59, 0x40795c},
    {TEXT("Catfish"),       Form::Cat,    Mark::Flecks, 55,  9, 0x253557, 0x9494b3, 0x50698d},
    {TEXT("Walleye"),       Form::Stream, Mark::Bars,   55,  9, 0x454022, 0xd3be57, 0xc18129},
    {TEXT("Crappie"),       Form::Pan,    Mark::Flecks, 43, 11, 0x284f63, 0xc8e8db, 0x427789},
    {TEXT("Salmon"),        Form::Stream, Mark::Stripe, 61, 11, 0x254a42, 0xef5948, 0x314e63},
    {TEXT("Pike"),          Form::Pike,   Mark::Flecks, 66,  8, 0x315335, 0x99c15c, 0xdb8036},
    {TEXT("Sturgeon"),      Form::Armor,  Mark::Scutes, 69, 11, 0x162d56, 0x4e92b3, 0x457999},
    {TEXT("Muskie"),        Form::Pike,   Mark::Bars,   65,  9, 0x3f4338, 0xc49a4a, 0xb7552b},
    {TEXT("Steelhead"),     Form::Stream, Mark::Stripe, 59, 10, 0x213f72, 0x78c4dc, 0xe85873},
    {TEXT("Marlin"),        Form::Sail,   Mark::Bars,   68, 10, 0x10234e, 0x268dc6, 0x2262ad},
    {TEXT("Swordfish"),     Form::Sword,  Mark::Stripe, 69, 10, 0x142b45, 0x5b9fd2, 0x243d73},
    {TEXT("Barracuda"),     Form::Pike,   Mark::Stripe, 72,  8, 0x274959, 0xa2e0ea, 0x3f7399},
    {TEXT("Tuna"),          Form::Tuna,   Mark::Bars,   61, 13, 0x15244d, 0x508fc8, 0xfbb633},
    {TEXT("Mahi-mahi"),     Form::Mahi,   Mark::Flecks, 66, 13, 0x08548a, 0x38c792, 0xeada32},
    {TEXT("Kraken Spawn"),  Form::Kraken, Mark::Sparks, 71, 13, 0x381746, 0xcd397d, 0xff9954},
    {TEXT("Sea Serpent"),   Form::Serpent, Mark::Scutes, 90,  8, 0x0c454e, 0x40c7a8, 0xffcd53},
    {TEXT("Leviathan Fry"), Form::Fry,    Mark::Sparks, 72, 15, 0x16224b, 0x3649a5, 0x3ae6ea},
    {TEXT("Abyssal Eel"),   Form::Eel,    Mark::Sparks, 89,  7, 0x25123f, 0x863ea1, 0x4ef4ca},
    {TEXT("Phantom Whale"), Form::Whale,  Mark::Sparks, 77, 15, 0x284573, 0x7cd2d9, 0xddf9ff},
};

Finish Blend(Finish A, Finish B, double T)
{
    A.Color = FMath::Lerp(A.Color, B.Color, float(T));
    A.Glow = FMath::Lerp(A.Glow, B.Glow, float(T));
    return A;
}

struct Bone
{
    V P, Ahead, Side, Top;
    double Radius, Height;
    V At(double Angle, double Offset = 0) const
    {
        return P + Side * ((Radius + Offset) * cos(Angle)) + Top * ((Height + Offset) * sin(Angle));
    }
};

struct Leap
{
    Mesh &M;
    const Species &Type;
    Finish Dark, Light, Trim, Flash;
    Bone Spine[25];
    double Beat;

    Leap(Mesh &Scene, const Species &S, V Center, double Pitch, double Phase)
        : M(Scene), Type(S), Dark(S.Back, .68, .02, .32), Light(S.Side, .57, .06, .68),
          Trim(S.Fin, .67, .01, .72), Flash(S.Fin, .73, 0, 1.37), Beat(Phase)
    {
        // Integrate the backbone at constant link length. A traveling wave
        // reaches the caudal fin last, with a bank around the spine in air.
        const bool Long = S.Shape == Form::Eel || S.Shape == Form::Serpent;
        const bool Blunt = S.Shape == Form::Whale || S.Shape == Form::Mahi || S.Shape == Form::Cat;
        const bool Mantle = S.Shape == Form::Kraken;
        V P = V::ZeroVector;
        for (int I = 0; I <= 24; ++I)
        {
            const double T = I / 24., Swing = Beat - T * (Long ? 10.1 : 6.9);
            const double Tilt = Pitch + sin(Swing) * (Long ? .29 + .93 * T : .064 + .68 * T * T);
            const double Turn = .08 + cos(Swing) * (.11 + .47 * T * T);
            const V Dorsal = Up * cos(Tilt) + Right * sin(Tilt);
            const V Head = (Up * sin(Tilt) - Right * cos(Tilt)) * cos(Turn) + Near * sin(Turn);
            const V Flank = Head ^ Dorsal;
            const double Roll = .28 * sin(Beat * .62 - T * 1.9);
            const double Grow = FMath::SmoothStep(0., Blunt ? .19 : Long ? .12 : .32, T);
            const double Thin = FMath::SmoothStep(Long ? .16 : .34, Mantle ? .55 : .79, T);
            const double Nose = Blunt ? .42 : S.Shape == Form::Pike ? .14 : .23;
            const double Bulk = FMath::Lerp(Nose, 1., Grow) * (1 - Thin * (Mantle ? .38 : Long ? .81 : .86));
            const double H = S.Depth * Bulk;
            Spine[I] = {P, Head, Flank * cos(Roll) - Dorsal * sin(Roll), Dorsal * cos(Roll) + Flank * sin(Roll),
                        H * (Blunt ? .84 : .69), H};
            P -= Head * (S.Length / 24.);
        }
        const V Shift = Center - Spine[Mantle ? 7 : 9].P;
        for (Bone &B : Spine)
            B.P += Shift;
    }

    void Skin(int Last)
    {
        M.Patch(17, Last + 1, [&](int I, int J) {
            const Bone &B = Spine[J];
            const double A = I * UE_DOUBLE_PI / 8., Z = sin(A);
            const V N = (B.Side * (cos(A) * B.Height) + B.Top * (Z * B.Radius)).GetSafeNormal();
            // Broad reflected bands survive the night water and the short
            // exposure of the toss better than tiny reflective scales.
            Finish Paint = Blend(Light, Dark, FMath::SmoothStep(.12, .79, Z));
            Paint = Blend(Paint, Pearl, FMath::SmoothStep(.02, .69, -Z));
            Paint = Blend(Paint, Moon, FMath::SmoothStep(.76, 1., Z) * .84);
            return Mesh::PatchSample{B.At(A), N, Paint.Shade(J < 6 ? .91 : 1.)};
        });
        for (int K : {0, Last})
        {
            const Bone &B = Spine[K];
            for (int I = 0; I < 16; ++I)
                M.Tri(B.At(I * UE_DOUBLE_PI / 8.), B.At((I + 1) * UE_DOUBLE_PI / 8.), B.P, Dark,
                      K ? -B.Ahead : B.Ahead);
        }
        // Contrasting lateral lines, bony plates or descending parr marks.
        for (int J = 7; J < Last - 1; ++J)
        {
            const Bone &A = Spine[J], &B = Spine[J + 1];
            const double W = Type.Length / 24.;
            const V Q = A.At(.13, .41);
            switch (Type.Pattern)
            {
            case Mark::Stripe:
                M.Quad(A.At(.27, .32), A.At(-.15, .32), B.At(-.15, .32), B.At(.27, .32),
                       Blend(Trim, Dark, .29), A.Side);
                break;
            case Mark::Bars:
                if (J % 2)
                {
                    const V Bend = FMath::Lerp(Q, B.At(.11, .4), .4);
                    M.Quad(A.At(.97, 1.2), B.At(.97, 1.2), B.At(.13, .81), Bend, Dark, A.Side);
                    M.Tri(Bend, B.At(.13, .81), B.At(-.42, .76), Dark, A.Side);
                }
                break;
            case Mark::Scutes:
                if (J % 2)
                {
                    const V Ridge = Q + A.Top * (W * .91);
                    M.Tri(Q + A.Ahead * W, Q - A.Ahead * W, Ridge, Pearl, A.Side);
                    M.Tri(Q + A.Ahead * W, Q - A.Ahead * W, Q - A.Top * W, Trim, A.Side);
                }
                break;
            case Mark::Flecks:
            case Mark::Sparks:
                if (J % 2)
                    M.Oval(A.At(J % 4 == 1 ? .43 : .17, .27), V(.52, .39 * W, .41 * W),
                           Type.Pattern == Mark::Flecks ? Dark : Flash, 6);
                break;
            }
        }
    }

    void DrawFace()
    {
        const bool Squid = Type.Shape == Form::Kraken;
        const Bone &B = Spine[Squid ? 9 : 4];
        const V Eye = B.At(.25, .73);
        const double Rad = FMath::Clamp(Type.Depth * .18, 1.73, 2.71);
        M.Stem(Eye - B.Side, Eye + B.Side * .3, Rad * 1.47, Rad * 1.35, Ink, 12);
        M.Stem(Eye + B.Side * .3, Eye + B.Side * .61, Rad, Rad, Pearl, 12);
        M.Stem(Eye + B.Side * .61, Eye + B.Side * .8, Rad * .67, Rad * .61, Ink, 10);
        if (Squid)
            return;
        const Bone &Jaw = Spine[0], &Gill = Spine[6];
        M.Stem(Jaw.At(-.21, .4), Spine[3].At(-.5, .64), .58, .36, Ink, 5);
        M.Stem(Gill.At(.48, .7), Gill.At(-.61, .76), .9, .46, Dark, 6);
        const Form Shape = Type.Shape;
        if (Shape == Form::Sword || Shape == Form::Sail || Shape == Form::Pike || Shape == Form::Armor)
        {
            const double Reach = Shape == Form::Sword ? 25 : Shape == Form::Sail ? 17 : 7;
            M.Stem(Jaw.P, Jaw.P + Jaw.Ahead * Reach, 2.4, Reach > 8 ? 0 : 1.2, Light, 8);
        }
        if (Shape == Form::Cat || Shape == Form::Serpent)
            for (int I : {-1, 1})
            {
                const V Root = Jaw.P + Jaw.Side * (I * 2);
                const V Bend = Root + Jaw.Side * (I * 11) + Jaw.Ahead * 6 - Jaw.Top * 6;
                const V Tip = Root - Jaw.Ahead * 14 - Jaw.Top * (10 + 4 * sin(Beat)) + Jaw.Side * (I * 9);
                M.Stem(Root, Bend, 1.1, .83, Pearl, 6);
                M.Stem(Bend, Tip, .83, .18, Pearl, 6);
            }
        if (Shape == Form::Fry || Shape == Form::Serpent)
            for (int I : {-1, 1})
            {
                const V Root = Gill.At(1.57 + .67 * I);
                M.Stem(Root, Root + Gill.Top * 8 - Gill.Ahead * 11 + Gill.Side * (5 * I), 2.5, 0, Pearl, 8);
            }
    }

    void DrawFins()
    {
        const Form Shape = Type.Shape;
        const bool Whale = Shape == Form::Whale, Armor = Shape == Form::Armor;
        const bool Ridge = Shape == Form::Fry || Shape == Form::Serpent;
        const bool Sail = Shape == Form::Sail || Shape == Form::Mahi;
        const int Start = Shape == Form::Pike ? 12 : Sail ? 4 : 7;
        const int Last = Whale ? 10 : Shape == Form::Pan ? 14 : Sail || Ridge || Shape == Form::Eel ? 19 : 15;
        V Before = Spine[Start].At(1.57);
        for (int I = Start; I < Last; ++I)
        {
            const Bone &A = Spine[I], &B = Spine[I + 1];
            const double T = double(I + 1 - Start) / (Last - Start);
            double H = Shape == Form::Sail ? 15 : Ridge ? 9 : Shape == Form::Eel ? 4 : Type.Depth * .72;
            if (Shape == Form::Pan || Ridge || Armor)
                H *= I % 2 ? 1.21 : .32;
            const V Base = A.At(1.57), Next = B.At(1.57);
            const V Tip = Next + (B.Top - B.Ahead * .64) * (H * (1 - T * T));
            M.Quad(Base, Next, Tip, Before, Trim.Shade(I % 2 ? 1. : .75), A.Side);
            if (I % 2)
                M.Stem(Next, Tip, .78, .39, Ridge ? Flash : Light, 5);
            M.Stem(Before, Tip, .73, .69, I % 2 ? Flash : Moon, 6);
            Before = Tip;
        }

        for (int I : {-1, 1})
        {
            const Bone &Pec = Spine[7];
            const V Base = Pec.At(I < 0 ? 3.49 : -.34), Fold = Pec.Top * (Whale ? 14 : 6);
            const V Tip = Base - Pec.Ahead * (Type.Length * .23) - Fold + Pec.Side * (I * (5 + 3 * sin(Beat)));
            M.Tri(Base, Tip, Base - Fold, Trim, Pec.Side * I);
            M.Stem(Base, Tip, .92, .51, Moon, 6);
            M.Tri(Base, Tip, Base - Pec.Ahead * 8 + Pec.Side * (I * 2), Dark, Pec.Side * I);
            if (Shape == Form::Tuna)
                for (int J : {15, 16, 17})
                {
                    const V Root = Spine[J].At(1.57 * I);
                    M.Tri(Root, Root - Pec.Ahead * 3, Root - Pec.Ahead * 4 + Pec.Top * (I * 3), Trim, Near);
                }
        }

        // The fork belongs to the final vertebrae and flexes slightly
        // behind the shoulders. Whales turn the fluke into the side plane.
        const Bone &Root = Spine[18], &End = Spine[24];
        // Orient each lobe to the whole moving fork. The last joint can
        // curl back toward the root, collapsing a lobe to a bright line.
        const V Span = End.P - Root.P;
        const V Normal = (Span ^ Spine[21].Side).GetSafeNormal();
        const V Bank = Whale ? (End.Side + End.Top * .53).GetSafeNormal() : End.Top;
        const V Axis = FMath::Lerp(Bank, Normal, Whale ? .34 : .74).GetSafeNormal();
        const V Notch = Root.P + Span * .51;
        for (int I : {-1, 1})
        {
            double Spread = Type.Length * (Shape == Form::Eel ? .041 : Whale ? .26 : .19);
            if (Armor)
                Spread *= I > 0 ? 1.35 : .52;
            const V Tip = End.P + Axis * (Spread * I);
            const V Rib = Root.P + Span * .89 + Axis * (Spread * I * .46);
            const V Base = Root.P + Axis * (I * Root.Height);
            M.Quad(Base, Tip, Rib, Notch, Trim, Near);
            M.Tri(Base, Notch, Root.P, Light, Near);
            M.Stem(Base, Tip, 1.21, .69, I > 0 ? Moon : Flash, 6);
            M.Stem(Tip, Rib, .97, .66, Flash, 6);
            M.Stem(Root.P, Rib, .97, .58, Blend(Trim, Pearl, .6), 6);
        }
    }

    void Tentacles()
    {
        for (int I = 0; I < 8; ++I)
        {
            const double A = I * UE_DOUBLE_PI / 4.;
            const Bone &Base = Spine[12];
            const V Out = Base.Side * cos(A) + Base.Top * sin(A);
            V P = Base.At(A);
            for (int J = 1; J <= 7; ++J)
            {
                const double T = J / 7., Curl = Beat + T * 5. + I * 1.39;
                const V Q = Base.P - Base.Ahead * (T * (31 + I % 3 * 4)) + Out * (6 + T * 9 + 7 * T * cos(Curl)) +
                            Base.Top * (T * 6 * sin(Curl));
                M.Stem(P, Q, 3.1 - 2.79 * (J - 1) / 7., 3.1 - 2.79 * T, J == 7 ? Trim : Light, 7);
                if (I % 2 == 0 && J % 2)
                    M.Oval(Q + Base.Side * 1.7, {1.4, 1.4, 1.4}, Flash, 6);
                P = Q;
            }
        }
    }
};

// Water leaves a broken white rim and a small crown of spray. Every bead
// follows its own short ballistic arc, then disappears below the surface.
void Splash(Mesh &M, V Float, double Time, Finish Glint)
{
    if (Time < 0 || Time >= .54)
        return;
    const double T = Time / .54, Radius = 11 + T * 58, Width = 4.1 * (1 - T);
    const Finish Foam(0xd0fff1, .58, 0, .98);
    for (int I = 0; I < 36; ++I)
    {
        if ((I + 1) % 6 == 0)
            continue;
        const double A = I * UE_DOUBLE_PI / 18.;
        V D(cos(A), sin(A), 0), E(cos(A + .175), sin(A + .175), 0);
        M.Quad(Float + D * Radius, Float + E * Radius, Float + E * (Radius + Width),
               Float + D * (Radius + Width), Foam, Up);
    }
    for (int I = 0; I < 13; ++I)
    {
        const double A = I * 2.4;
        const V D(cos(A), sin(A), 0);
        const double Age = Time / (.27 + .048 * (I % 5));
        if (Age >= 1.)
            continue;
        const V Drop = Float + D * (4 + Age * (36 + I * 2)) + Up * (4 * Age * (1 - Age) * (14 + I % 4 * 8));
        const double W = 2.3 - .76 * Age;
        M.Oval(Drop, {W, W, W * 1.37}, I % 4 ? Foam : Glint, 6);
        if (Age < .51)
        {
            const V Base = Float + D * (15 + Age * 25);
            M.Tri(Base + D * 5, Base - D * 4, FMath::Lerp(Base, Drop, 1 - Age / .51),
                  Finish(0x64cee1, .54, 0, .54), Near);
        }
    }
}
} // namespace Shoal

void LandFish(Mesh &M, const FString &Name, const FString &Rarity, double Age, int Index, int Count)
{
    // Only model named catches. Quest's final depletion summary also
    // contains "Caught", and the Storm Leviathan has its own sequence.
    const Shoal::Species *Kind = nullptr;
    for (const auto &S : Shoal::Fish)
        if (Name == S.Name)
        {
            Kind = &S;
            break;
        }
    if (!Kind || Age < 0 || Age >= .83)
        return;

    const bool Pair = Count > 1;
    const double Delay = Index > 0 ? .105 : 0.;
    const double T = (Age - Delay) / (.83 - Delay);
    if (T < 0)
        return;
    const uint32 Tint = Rarity == TEXT("Legendary") ? 0xffad39 : Rarity == TEXT("Epic") ? 0xda80ff
                        : Rarity == TEXT("Rare") ? 0x55bfff : Rarity == TEXT("Magic") ? 0x85efad : 0xf9ffe5;
    const double Lane = Pair ? (Index ? 1. : -1.) : 0.;
    const V Float(-45, 162 + Lane * 11, -25);
    Shoal::Splash(M, Float, Age - Delay - .027, Finish(Tint, .69, 0, 1.06));

    // Pitch follows the tangent of the toss. The second of a genuine pair
    // takes a lower arc. Both descend behind the far side of the pier before
    // the next cast, clear of the front timber, Rowan's legs and his hand.
    const double Apex = 195 - Lane * 31;
    // Favor the smaller species at the side camera's gameplay scale.
    Shoal::Species Model = *Kind;
    Model.Length += 16. + (Model.Length < 50. ? 3. : 0.);
    Model.Depth = Model.Depth * 1.2 + 1.8;

    auto Flight = [&](double U) {
        const double Rise = 4 * U * (1 - U);
        return V(-45 + 222 * FMath::SmoothStep(.19, .88, U),
                 FMath::Lerp(Float.Y, -42., U) + Lane * 17 * Rise,
                 FMath::Lerp(-63., -96., U) + Rise * Apex);
    };
    const V Center = Flight(T);
    const double Pitch = .82 * atan2(4 * (1 - 2 * T) * Apex - 33, 204.);
    if (Center.Z < -25 - Model.Length)
        return;
    Shoal::Leap Jump(M, Model, Center, Pitch, T * 17.2 + Index * 2.3);
    const bool Squid = Kind->Shape == Shoal::Form::Kraken;
    Jump.Skin(Squid ? 12 : 19);
    Jump.DrawFace();
    if (Squid)
        Jump.Tentacles();
    else
        Jump.DrawFins();

    // Droplets leave the tail as it whips clear. Their positions follow
    // the release point and gravity, rather than remaining glued to it.
    for (int I = 0; I < 6; ++I)
    {
        const double Release = .18 + .042 * I;
        const double Fall = (T - Release) / .32;
        if (Fall <= 0 || Fall >= 1)
            continue;
        const V Origin = Flight(Release);
        const V Off = V(0, .33, -.24) * Model.Length;
        const V Drop = Origin + Off + V(0, (I % 2 ? 7 : -25) * Fall, -94 * Fall * Fall);
        const double W = (I % 2 ? 2.6 : 1.9) * (1. - .72 * Fall);
        M.Oval(Drop, {W, W, W * 1.48}, Shoal::Moon, 6);
    }

    // One reflected glint across the gill as the side faces the light.
    const double Glance = 1. - FMath::SmoothStep(0., .108, FMath::Abs(T - .47));
    if (Glance > .01)
    {
        const V G = Jump.Spine[7].At(.36, 2.4);
        const V H = Shoal::Up * (Glance * 10.), W = Shoal::Right * (Glance * 8.);
        M.Quad(G + H, G + W * .25, G - H, G - W * .25, Finish(Tint, .63, 0, 2.08), Shoal::Near);
        M.Quad(G + W, G + H * .15, G - W, G - H * .15, Finish(0xfbffe8, .63, 0, 1.71), Shoal::Near);
    }
}
} // namespace Meadow
