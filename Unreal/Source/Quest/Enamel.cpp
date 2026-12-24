#include "Enamel.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

namespace QuestEnamel
{
using namespace Trials;

FSlateFontInfo Typeface(UFont *Fallback, const FString &Text, float Size, bool Bold, bool Heading)
{
    // Keep the existing UI typeface for the controls, numbers and player
    // names outside the title face's Latin repertoire. Resolve once so all
    // sizes share the same font cache in play and in the offscreen editor.
    if (Bold && Heading && !Text.IsEmpty() && FChar::IsAlpha(Text[0]))
    {
        // Canvas dereferences UFont to select the cache and blend mode
        // even when a complete Slate font is supplied for measurement.
        static const auto Display = []() -> TStrongObjectPtr<UFont> {
            const FString File = FPaths::ProjectContentDir() / TEXT("Slate/Fonts/Spectral/Spectral-Bold.ttf");
            if (!FPaths::FileExists(File))
                return {};
            TStrongObjectPtr<UFont> Font(NewObject<UFont>(GetTransientPackage()));
            Font->FontCacheType = EFontCacheType::Runtime;
            Font->GetMutableInternalCompositeFont() =
                FCompositeFont(TEXT("Bold"), File, EFontHinting::AutoLight, EFontLoadingPolicy::LazyLoad);
            return Font;
        }();
        if (Display.IsValid())
        {
            for (const TCHAR Ch : Text)
            {
                const bool Punctuation = Ch == 0x2013 || Ch == 0x2014 || Ch == 0x2018 || Ch == 0x2019 ||
                                         Ch == 0x201c || Ch == 0x201d || Ch == 0x2026;
                if (Ch == '[' || Ch == ']' || (Ch > 0xff && !Punctuation))
                    return FSlateFontInfo(Fallback, Size, TEXT("Bold"));
            }
            return FSlateFontInfo(Display.Get(), Size, TEXT("Bold"));
        }
    }
    return FSlateFontInfo(Fallback, Size, Bold ? TEXT("Bold") : TEXT("Regular"));
}

namespace
{
const C Copper = Dye(0x965635), Bronze = Dye(0x6e442e), High = Dye(0xffdf92), Edge = Dye(0xd8964e),
        Patina = Dye(0x372433), Glass = Dye(0x1e4356), Garnet = Dye(0x982e36), Iron = Dye(0x273747);

// The four sides of a bevel catch different values from the same
// upper-left key. The brightest stroke stays on the narrow top plane.
void Plane(Board &B, P A0, P A1, P B1, P B0, C Top, C Bottom)
{
    B.Tri(A0, A1, B1, Top, Top, Bottom);
    B.Tri(A0, B1, B0, Top, Bottom, Bottom);
}
void Beam(Board &B, P Start, P End, double Width, C From, C To)
{
    const P Axis = (End - Start).GetSafeNormal();
    const P R(-Axis.Y * Width * .5, Axis.X * Width * .5);
    Plane(B, Start - R, Start + R, End + R, End - R, From, To);
}
void Spear(Board &B, P Root, P End, double Width, C Metal)
{
    const P Axis = (End - Root).GetSafeNormal();
    const P R(-Axis.Y * Width * .5, Axis.X * Width * .5);
    const P Ridge = FMath::Lerp(Root, End, .26);
    B.Tri(Root, Ridge + R, End, Bronze, Metal, Mix(Metal, High, .65));
    B.Tri(Root, End, Ridge - R, Patina, Metal, Mix(Metal, Bronze, .73));
}
void Band(Board &B, P Center, double Radius, double Width, C Metal, int Count = 48)
{
    P Prev(Radius, 0);
    for (int I = 1; I <= Count; ++I)
    {
        const P Current = Ray(Tau * I / Count) * Radius;
        const P Normal = (Current + Prev).GetSafeNormal();
        const double Key = Normal | P(-.41, -.91);
        const double Bounce = FMath::Square(FMath::Square(FMath::Max(.0, -Key)));
        const C Color = Mix(Bronze, Metal, .16 + .59 * FMath::Max(.0, Key) + .47 * Bounce);
        const double F = 1. - Width / Radius;
        Plane(B, Center + Prev, Center + Current, Center + Current * F, Center + Prev * F,
              Mix(Color, Ivory, .31 * FMath::Max(.0, Key)), Mix(Color, Patina, .38));
        Prev = Current;
    }
}
void Pin(Board &B, P Q, double R, C Hue)
{
    B.Gem(Q, R + 1.65, R + 1.65, Coal);
    B.Gem(Q, R, R, Brass);
    B.Gem(Q, R * .72, R * .72, Hue);
}
} // namespace

void Field(Board &B)
{
    // Continuous gradients leave the middle of the road untouched.
    // Blending two white triangles per band avoids stepping on bright
    // backgrounds and replaces the per-strip tiles formerly drawn here.
    const C Sky = Dye(0x091421), Deep = Dye(0x091322);
    for (int I = 0; I < 8; ++I)
    {
        auto Shade = [](double T) { return .81 * FMath::Square(1. - T / 8.); };
        B.Fade(0, I * 27., 1600, 27., A(Sky, Shade(I)), A(Sky, Shade(I + 1)));
        B.Fade(0, 612 + I * 21., 1600, 21., A(Deep, Smooth(I / 8.)), A(Deep, Smooth((I + 1) / 8.)));
    }
    // A local penumbra keeps small zone names and the guardian clock
    // readable against snow or bright sky without darkening the vista.
    B.Light({196, 72}, 509, 129, A(Coal, .34));
    B.Light({1385, 69}, 425, 125, A(Coal, .4));
    B.Fade(0, 780, 1600, 120, Deep, Dye(0x060c17));
    B.Light({86, 864}, 667, 182, A(Dye(0x1c4e62), .29));
    B.Light({1540, 858}, 597, 164, A(Dye(0x663044), .13));
    B.Fade(0, 842, 1600, 58, Dye(0x060b15, .86), Dye(0x111c2b, .64));
    for (int Side : {-1, 1})
    {
        const P Mid(800, 840), End(800 + Side * 745., 840);
        const P Span(Side, 0.);
        B.Stroke(End, Mid, Coal, 3.2);
        Beam(B, End, Mid, 1.2, A(Copper, .38), A(High, .84));
        Spear(B, Mid + Span * 11., Mid + Span * 69., 4.2, Edge);
        Spear(B, End, End - Span * 24., 4., Brass);
    }
    Pin(B, {800, 840}, 7., Sea);
    B.Flush();
}

void Dawn(Board &B, P Q)
{
    B.Light(Q + P(0, 3), 63, 55, A(Coal, .78));
    for (double S : {-1., 1.})
    {
        for (int I = 0; I < 3; ++I)
        {
            const P Root = Q + P(26 * S, 7 - I * 7), End = Q + P(S * (41 + I * 4), -I * 10.);
            Spear(B, Root, End, 9, I == 2 ? Edge : Copper);
        }
    }
    B.Disc(Q + P(0, 2), 39, Coal, 56);
    Band(B, Q, 37, 4.6, High);
    B.Disc(Q, 32, Dye(0x0d243a), 56);
    B.Light(Q + P(0, 5), 35, 27, A(Dye(0xff751d), .58));
    const P Horizon = Q + P(0, 6);
    for (int I = -4; I <= 4; ++I)
    {
        const P Axis = Ray(-Tau * .25 + I * .356);
        Spear(B, Horizon + Axis * 16, Horizon + Axis * (I == 0 ? 35 : (I % 2 ? 26 : 30)),
              I % 2 ? 3.8 : 6.4, I % 2 ? Edge : Sun);
    }
    B.Disc(Horizon, 14.8, Copper, 40);
    B.Disc(Horizon, 13.2, Dye(0xffb73f), 40);
    B.Light(Horizon + P(0, -6), 11, 8, Ivory);
    const P Right(30, 0);
    // The indigo lower half is the river below the rising sun.
    for (int I = 0; I < 18; ++I)
    {
        const auto Rim = [&](int N) { return Q + Ray(.2 + N * (Tau * .5 - .4) / 18.) * 31.; };
        B.Tri(Horizon, Rim(I), Rim(I + 1), Glass, Night, Night);
    }
    Beam(B, Horizon - Right, Horizon + Right, 2.4, High, Edge);
    for (int I = 0; I < 3; ++I)
    {
        const P Center = Horizon + P(0, 5. + I * 4.5);
        const P D(20 - 5 * I, 0);
        Beam(B, Center - D, Center + D, 1.65, Glass, I ? Sea : High);
    }
    Pin(B, Q + P(0, 34), 6., Sea);
    Pin(B, Q - P(0, 34), 5., Sun);
    B.Flush();
}

void Rank(Board &B, P Q)
{
    B.Light(Q + P(0, 3), 70, 63, A(Sea, .085));
    for (double S : {-1., 1.})
    {
        auto T = [&](double X, double Y) { return Q + P(S * X, Y); };
        for (int I = 2; I >= 0; --I)
        {
            const P Root = T(18, -1 + I * 14), Tip = T(60 - I * 3, -23 + I * 13);
            const P Ridge = T(53 - I * 3, -12 + I * 13);
            B.Tri(Root, Tip, Ridge, Copper, I == 0 ? Ivory : High, Edge);
            B.Tri(Root, Ridge, Ridge + P(-S * 4, 6), Iron, Bronze, Patina);
            B.Stroke(Root, Tip, Bronze, 1.);
        }
    }
    B.Gem(Q + P(0, 3), 49, 51, Dye(0x040713));
    B.Gem(Q, 48, 50, Bronze);
    B.Gem(Q, 46, 48, Edge);
    B.Gem(Q, 41, 43, Night);
    B.Gem(Q, 38, 40, Dye(0x183541));
    B.Gem(Q, 36, 38, Night);
    B.Light(Q + P(0, -7), 31, 29, A(Sea, .118));
    for (double S : {-1., 1.})
    {
        Beam(B, Q + P(0, -47), Q + P(46 * S, 0), 1.6, High, Edge);
        Beam(B, Q + P(0, 48), Q + P(46 * S, 0), 1.45, Bronze, High);
        Pin(B, Q + P(44 * S, 0), 4.8, Edge);
    }
    Pin(B, Q + P(0, -44), 6.7, Sea);
    Pin(B, Q + P(0, 43), 5.4, Edge);
    B.Flush();
}

void Progress(Board &B, int Goal, int Defeated, bool Boss)
{
    // Preserve every kill pip, including when the target count changes.
    if (Goal < 1)
        return;
    const double Step = 367. / FMath::Max(1, Goal - 1);
    const double R = FMath::Min(10., Step * .4);
    const P Start(1166, 111);
    const C Fill = Boss ? Dye(0xfa6842) : Sun;
    if (Goal > 1)
    {
        const P End = Start + P(367., 0.);
        B.Stroke(Start, End, A(Coal, .72), 4);
        B.Stroke(Start, End, A(Brass, .78), 1.4);
    }
    for (int I = 0; I < Goal; ++I)
    {
        const P Q = Start + P(I * Step, 0);
        const bool On = I < Defeated;
        if (On)
            B.Light(Q, R * 1.9, R * 1.9, A(Fill, .29), 10);
        B.Gem(Q, R + 2, R + 2, Coal);
        B.Gem(Q, R, R, On ? High : Edge);
        B.Gem(Q, .81 * R, .81 * R, Night);
        if (On)
        {
            B.Gem(Q, .62 * R, .62 * R, Fill);
            B.Gem(Q - P(1, 1), .25 * R, .25 * R, Ivory);
        }
    }
    B.Flush();
}


void Meter(Board &B, double X, double Y, double W, double H, double Part, C Hue, bool Caps)
{
    if (W <= 0 || H <= 0)
        return;
    const double Rim = Caps ? 3. : 2., Fill = W * FMath::Clamp(Part, 0., 1.);
    B.Box(X - Rim - 1., Y - Rim, W + 2 * Rim + 2., H + 2 * Rim + 2., A(Coal, .87));
    B.Fade(X - Rim, Y - Rim, W + 2 * Rim, H + 2 * Rim, Caps ? Edge : Copper, Bronze);
    B.Box(X - 1.4, Y - 1.4, W + 2.8, H + 2.8, Coal);
    B.Fade(X, Y, W, H, Dye(0x0d1825), Dye(0x293346));
    if (Fill > 0.)
    {
        // Confine both reflections to the actual fill. No cap or end
        // flare should make a spent bar look like a little life remains.
        B.Fade(X, Y, Fill, .5 * H, Mix(Hue, Ivory, .31), Mix(Hue, Night, .16));
        B.Fade(X, Y + H * .5, Fill, H * .5, Mix(Hue, Night, .45), Mix(Hue, Night, .19));
        B.Box(X, Y, Fill, FMath::Min(1.25, H * .21), A(Ivory, .6 * Hue.A));
        if (Fill > H && Part < 1.)
        {
            const P Tip(X + Fill, Y + H * .5);
            Beam(B, Tip - P(H * .9, 0), Tip, H, A(Hue, 0), A(Ivory, Hue.A * .44));
            B.Box(X + Fill - 1.3, Y, 1.3, H, A(Ivory, Hue.A * .86));
        }
    }
    if (Caps)
    {
        for (double S : {-1., 1.})
        {
            const P End(S < 0 ? X : X + W, Y + .5 * H);
            const P R(0, H * .5 + 3.);
            for (P Arm : {R, -R})
                Spear(B, End + Arm + P(2 * S, 0), End + Arm - P(32 * S, 0), 4.4, Edge);
            const P Pinpoint = End + P(S * 5.5, 0);
            B.Gem(Pinpoint, 6., H * .5 + 6., Coal);
            B.Gem(Pinpoint, 5., H * .5 + 4., Edge);
            B.Gem(Pinpoint, 3., H * .5, Patina);
            B.Gem(Pinpoint, 2., 3., High);
        }
    }
}

void LabelWings(Board &B)
{
    for (double S : {-1., 1.})
    {
        const P Q(800. + 99 * S, 767);
        Beam(B, Q, Q + P(85. * S, 0), 1.45, High, A(Brass, 0));
        Spear(B, Q + P(10 * S, 0), Q + P(49 * S, 0), 5.5, Brass);
        Pin(B, Q, 5., Edge);
    }
    B.Flush();
}

void Card(Board &B, double X, double Y, double W, double H, C Accent)
{
    B.Box(X - 2, Y, W + 4, H + 4, A(Coal, .66));
    B.Fade(X, Y, W, H, Dye(0x122433, .8), Dye(0x0a1323, .93));
    B.Light({X + W * .5, Y + 16}, W * .46, 16, A(Accent, .085));
    for (double S : {-1., 1.})
    {
        const P Top(S < 0 ? X : X + W, Y), Bot = Top + P(0, H);
        Beam(B, Top, Bot, 2., Edge, Copper);
        for (P Q : {Top, Bot})
        {
            const P Dx(-S, 0), Dy(0, Q.Y == Y ? 1 : -1);
            Beam(B, Q, Q + Dx * W * .5, 1.7, High, Copper);
            B.Tri(Q, Q + Dx * 24., Q + Dy * 24., High, Brass, Bronze);
            B.Tri(Q, Q + Dx * 20., Q + Dy * 20., Garnet, Patina, Coal);
            Spear(B, Q, Q + Dx * 56., 4.4, Edge);
            Spear(B, Q, Q + Dy * 34., 4.4, Brass);
            Pin(B, Q + (Dx + Dy) * 3., 6.4, Accent);
        }
    }
}

// The character folio and roster share a leather binding and a faint
// astrolabe pressed into the far edge of the paper. The spokes stop at
// the binding, leaving the in-world portrait unobstructed.
void Page(Board &B, double Binding, double Header, double Footer)
{
    const double W = 1600. - Binding;
    Beam(B, {Binding - 151, 450}, {Binding, 450}, 900, A(Night, 0), A(Night, .9));
    B.Fade(Binding, 0, W, 900, Dye(0x142838, .985), Dye(0x0b1221, .985));
    B.Light({Binding + 38, 167}, 637, 607, A(Dye(0x267696), .18));
    const P O(1598, 440);
    B.Light(O, W * .64, 480, A(Dye(0x9b3e43), .11));
    for (double R : {122., 184., 193., 334., 350., 358., 402.})
        B.Arc(O, R, Tau * .25, Tau * .75, A(Brass, .072), R == 350. ? 3. : 1.7, 56);
    for (int I = 0; I < 48; ++I)
    {
        const P V = Ray(Tau * (.25 + (I + .5) / 96.)), N(-V.Y, V.X);
        const bool Major = I % 6 == 0;
        B.Stroke(O + V * 335., O + V * (Major ? 359. : 343.), A(Sun, .074), Major ? 2. : 1.);
        if (I % 3 == 0)
        {
            const P Q = O + V * 188;
            const C Ink = A(Brass, .071);
            B.Tri(O + V * (Major ? 393 : 315), Q - N * 16, Q, Ink);
            B.Tri(O + V * 90., Q + N * 16, Q, Ink);
            B.Stroke(O + V * 34., O + V * 401., A(Brass, .036), 1.5);
        }
    }
    B.Fade(Binding, 0, W, Header, A(Night, .84), A(Night, .12));
    B.Fade(Binding, Footer, W, 900 - Footer, A(Night, .52), A(Coal, .77));

    const P Top(Binding, 0), Bot(Binding, 900);
    B.Box(Binding - 8, 0, 17, 900, Coal);
    B.Fade(Binding - 6, 0, 13, 900, Patina, Dye(0x161b28));
    for (double S : {-1., 1.})
    {
        const P U(S, 0);
        Beam(B, Top + U * 5, Bot + U * 5, 1.8, High, Copper);
        Beam(B, Top + U * 3, Bot + U * 3, 1.3, Bronze, Patina);
    }
    const P Middle(Binding, (Header + Footer) * .5);
    for (double S : {-1., 1.})
    {
        const P V(0, S), Q(Binding, S < 0 ? Header : Footer);
        Beam(B, Middle, Q, 2.2, Bronze, High);
        for (double Dir : {-1., 1.})
        {
            Spear(B, Q + V * (15 * Dir), Q + V * (66 * Dir), 11, Brass);
            B.Gem(Q + V * (19 * Dir), 5, 8, Bronze);
        }
        B.Gem(Q, 16, 25, Coal);
        B.Gem(Q, 14, 22, Edge);
        B.Gem(Q, 11, 18, Patina);
        B.Gem(Q, 8, 14, S < 0 ? Sea : Garnet);
        B.Gem(Q - P(2, 4), 2.8, 4.1, Ivory);
    }
}

void Wordmark(Board &B)
{
    // The horizontal sword sits beside the wordmark, below the roster prompt.
    // Set the title on a burnished lower edge, clear of the key prompts.
    const FString Title = TEXT("Q U E S T");
    B.Text(Title, 66, 787, 67, Bronze, false, true, 385, 105);
    B.Text(Title, 66, 784, 67, Ivory, false, true, 385, 105);
    const P Grip(505, 784);
    B.Light(Grip, 163, 91, A(Brass, .092));
    B.Stroke(Grip - P(61, 0), Grip, Coal, 13);
    Beam(B, Grip - P(61, 0), Grip, 8., Copper, Patina);
    for (int I = 0; I < 5; ++I)
        B.Stroke(Grip - P(46 - I * 8, 4), Grip - P(42 - I * 8, -4), Brass, 2);
    Pin(B, Grip - P(63, 0), 10, Garnet);
    const P Tip(709, 784), Forte(543, 784);
    B.Tri(Grip, Forte - P(0, 14), Tip, Bronze, High, Brass);
    B.Tri(Grip, Forte + P(0, 14), Tip, Patina, Bronze, High);
    for (double S : {-1., 1.})
    {
        B.Tri(Grip, Forte + P(0, S * 14), Grip + P(0, S * 9), Edge, S < 0 ? High : Bronze, Bronze);
        Spear(B, Grip + P(4, S * 4), Grip + P(16, S * 35), 13, Edge);
    }
    Pin(B, Grip, 14, Sea);
    B.Flush();
}

void Ribbon(Board &B, double X, double Y, double W, double H, C Hue, bool Selected)
{
    B.Box(X - 1, Y - 1, W + 2, H + 4, A(Coal, .64));
    B.Fade(X, Y, W, H, Dye(Selected ? 0x3a495a : 0x25394a), Dye(Selected ? 0x1b2636 : 0x0d1828));
    Beam(B, {X, Y + H * .5}, {X + W, Y + H * .5}, H,
         A(Hue, Selected ? .105 : .02), A(Hue, 0));
    B.Box(X + 2., Y, W - 4., 1.8, A(Hue, Selected ? .75 : .22));
    B.Box(X + 2., Y + H - 1.5, W - 4., 1.5, A(Hue, Selected ? .5 : .11));
    if (Selected)
        B.Focus({X + W * .5, Y + H * .5}, W + 2, H + 2, Hue);
}

void Socket(Board &B, P Q, C Hue, bool Active)
{
    const C Metal = Active ? Hue : Dye(0x66778a);
    B.Light(Q, 49, 43, A(Metal, Active ? .21 : .055));
    B.Gem(Q + P(0, 2), 40, 41, Coal);
    B.Gem(Q, 38, 39, Mix(Brass, Metal, .64));
    B.Gem(Q, 34, 35, Patina);
    B.Disc(Q, 31, Coal, 48);
    Band(B, Q, 30, 2., Metal, 48);
    B.Disc(Q, 27, Mix(Night, Metal, .039), 48);
    B.Light(Q - P(0, 12), 20, 12, A(Metal, .12), 12);
    for (double S : {-1., 1.})
        B.Gem(Q + P(34 * S, 0), 3.1, 5., Metal);
}

void Tab(Board &B, double Center, double Width)
{
    const P Q(Center, 81);
    B.Fade(Center - Width * .49, 0, Width * .98, 80, A(Garnet, .38), A(Patina, .95));
    B.Light(Q - P(0, 6), Width * .5, 46, A(Edge, .16));
    for (double S : {-1., 1.})
    {
        const P End = Q + P(Width * .48 * S, 0);
        Beam(B, End, End - P(0, 81), 1.5, Edge, A(Copper, .3));
        Beam(B, End, Q, 2., Edge, High);
        Spear(B, Q, Q + P(37 * S, 0), 5., Edge);
    }
    Pin(B, Q, 7., Sun);
}

void Keycap(Board &B, double X, double Y, double W, bool Primary, bool Dim, double Scale)
{
    const C Top = Dim ? Dye(0x37495a) : Primary ? High : Edge;
    const C Bottom = Dim ? Night : Bronze;
    auto Bevel = [&](double Pad, C Hi, C Low) {
        Pad *= Scale;
        const double L = X - Pad, R = X + W + Pad, H = 17 * Scale + Pad, Cut = 4.5 * Scale + .5 * Pad;
        B.Fade(L + Cut, Y - H, R - L - 2 * Cut, H * 2., Hi, Low);
        for (double S : {-1., 1.})
        {
            const double End = S > 0 ? L : R, Seam = End + Cut * S;
            Plane(B, {End, Y - H + Cut}, {Seam, Y - H}, {Seam, Y + H}, {End, Y + H - Cut}, Hi, Low);
        }
    };
    Bevel(4, Coal, Coal);
    Bevel(2.7, Top, Bottom);
    Bevel(1, Coal, Night);
    Bevel(0, Dim ? Dye(0x233444) : Primary ? Dye(0x633038) : Dye(0x334a62), Dye(0x111622));
    B.Box(X + 5 * Scale, Y - 17 * Scale, W - 10 * Scale, 1.8 * Scale, A(Ivory, Dim ? .09 : .24));
    B.Box(X + 5 * Scale, Y + 15 * Scale, W - 10 * Scale, 1.4 * Scale, A(Top, .22));
}

// Only authored command strips come here. Player names, chat and other
// content that happens to contain brackets remain ordinary text.
// The keycaps replace the visual brackets, keeping the command order
// and every key supplied by the current Quest state.
void Prompts(Board &B, const FString &Controls, double X, double Y, double Size, C Ink, bool Center, double Max)
{
    struct FPrompt
    {
        FString Key, Label;
        double W, Text;
    };
    TArray<FPrompt, TInlineAllocator<8>> Parts;
    double Total = 0.;
    constexpr double AfterKey = 8., Between = 20.;
    int At = 0;
    while (At < Controls.Len() && Controls[At] == '[')
    {
        const int End = Controls.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At + 1);
        if (End <= At + 1)
            break;
        const int Next = Controls.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, End + 1);
        FPrompt &Part = Parts.AddDefaulted_GetRef();
        Part.Key = Controls.Mid(At + 1, End - At - 1);
        At = Next == INDEX_NONE ? Controls.Len() : Next;
        Part.Label = Controls.Mid(End + 1, At - End - 1).TrimStartAndEnd();
        Part.W = FMath::Max(21., B.TextWidth(Part.Key, Size, true) + 11.);
        Part.Text = Part.Label.IsEmpty() ? 0. : B.TextWidth(Part.Label, Size, true);
        Total += Part.W + (Part.Text > 0 ? AfterKey + Part.Text : 0.) + (Next == INDEX_NONE ? 0. : Between);
    }
    if (At != Controls.Len() || Parts.IsEmpty())
    {
        B.Text(Controls, X, Y, Size, Ink, Center, true, Max);
        return;
    }
    const double Fit = Max > 0. && Total > Max ? Max / Total : 1.;
    double Left = X - (Center ? Total * Fit * .5 : 0.);
    const bool Dim = Ink.A < .75f;
    for (const FPrompt &Part : Parts)
    {
        const bool Return = Part.Key == TEXT("Enter");
        Keycap(B, Left, Y, Part.W * Fit, Return, Dim, FMath::Clamp(Size * Fit / 27., .52, .85));
        B.Text(Part.Key, Left + Part.W * Fit * .5, Y, Size, Dim ? Ink : Return ? Sun : Ivory,
               true, true, (Part.W - 10.) * Fit);
        Left += Part.W * Fit;
        if (Part.Text > 0.)
        {
            B.Text(Part.Label, Left + AfterKey * Fit, Y, Size, Ink, false, true, Part.Text * Fit);
            Left += (Part.Text + AfterKey) * Fit;
        }
        Left += Between * Fit;
    }
}

void Stamp(Board &B, P Q, double R, C Hue, bool Active)
{
    if (R <= .01)
        return;
    const bool Large = R > 42;
    const int Steps = Large ? 56 : 32;
    B.Disc(Q + P(0, R * .032), R * 1.077, Coal, Steps);
    Band(B, Q, R * 1.027, R * .089, Active ? High : Edge, Steps);
    B.Disc(Q, R * .937, Mix(Hue, Night, .932), Steps);
    B.Light(Q - P(R * .1, R * .42), R * .85, R * .69, A(Hue, .23));
    if (Large)
    {
        B.Ring(Q, R * .852, A(Brass, .52), 1.2, Steps);
        for (int I = 0; I < 32; ++I)
        {
            const P N = Ray(Tau * I / 32.) * R;
            if (I % 8 == 0)
                B.Gem(Q + N * .977, R * .049, R * .052, Active ? Sun : Brass);
            else
                B.Stroke(Q + N * .865, Q + N * .937, A(Brass, .56), I % 4 ? 1.1 : 2.2);
        }
    }
}

void TrialRails(Board &B)
{
    B.Fade(0, 0, 1600, 123, A(Night, .66), A(Night, .12));
    B.Fade(0, 789, 1600, 111, A(Night, .14), A(Coal, .79));
    B.Fade(0, 0, 1600, 5, Edge, Bronze);
    B.Fade(0, 895, 1600, 5, Bronze, Edge);
    for (double Y : {123., 788.})
    {
        B.Line(0, Y, 1600, Y, Coal, 4.);
        for (double S : {-1., 1.})
        {
            const P U(S, 0), Q(800 + S * 733, Y);
            Beam(B, Q, {800, Y}, 1.6, High, Copper);
            Beam(B, Q, Q + U * 67., 1.6, Brass, Bronze);
            Spear(B, Q + U * 9., Q + U * 51., 6., Edge);
            Spear(B, Q - U * 9., Q - U * 88., 5., Brass);
            Pin(B, Q, 7., B.Accent);
        }
    }
    // Repeat the exact stamp from the invitation so players can identify
    // each trial by its silhouette on both screens.
    const P Q(42, 64);
    B.Light(Q, 68, 64, A(B.Accent, .14));
    for (double S : {-1., 1.})
        Spear(B, Q + P(0, S * 18), Q + P(0, S * 44), 13, High);
    B.TrialCrest(B.Kind, Q, 26, false);
}
} // namespace QuestEnamel

namespace Trials
{
void Board::Frame(double X, double Y, double W, double H, C Metal)
{
    using namespace QuestEnamel;
    // Bevels and the cast corner fittings stay in the original ten-pixel
    // border. This frame is shared by cards and playable grids.
    const C Dark = Mix(Bronze, Metal, .23);
    const C Lit = Mix(High, Metal, .32);
    auto Rail = [&](P Q, P Span, P Out) {
        const P End = Q + Span;
        const bool Bright = Out.X + Out.Y < 0;
        Stroke(Q + Out * 5., End + Out * 5., Coal, 10.);
        Plane(*this, Q + Out * 8., End + Out * 8., End + Out * 5., Q + Out * 5.,
              Bright ? Lit : Dark, Metal);
        Plane(*this, Q + Out * 5., End + Out * 5., End + Out * 2., Q + Out * 2.,
              Bright ? Dark : Metal, Bright ? Patina : Lit);
        Beam(*this, Q + Out * 5., End + Out * 5., 1.2, Dark, Patina);
    };
    Rail({X, Y}, {W, 0}, {0, -1});
    Rail({X, Y + H}, {W, 0}, {0, 1});
    Rail({X, Y}, {0, H}, {-1, 0});
    Rail({X + W, Y}, {0, H}, {1, 0});
    for (double I : {-1., 1.})
        for (double J : {-1., 1.})
        {
            const P Q(I > 0 ? X : X + W, J > 0 ? Y : Y + H);
            const P U(I, 0), V(0, J);
            const P A0 = Q - (U + V) * 8, A1 = A0 + U * 35., A2 = A0 + V * 35.;
            Tri(A0, A1, A2, Lit, Metal, Dark);
            Tri(Q, A1, A2, Patina, Metal, Dark);
            Stroke(A1, A2, Coal, 3.);
            Stroke(A1 - U * 3, A2 - V * 3, Lit, 1.6);
            for (P Axis : {U, V})
            {
                const P Start = A0 + Axis * 6.;
                Spear(*this, Start, Start + Axis * 51., 4.2, Lit);
                const P Rivet = Q + Axis * 30. - (U + V - Axis) * 5.;
                Disc(Rivet, 3.25, Coal, 8);
                Disc(Rivet - P(.6, .6), 2.15, Lit, 8);
            }
            Pin(*this, Q, 9., Metal == Brass ? Garnet : Metal);
            Gem(Q - P(1.5, 2.), 1.9, 2.1, Ivory);
        }
}

void Board::Gauge(double X, double Y, double W, double H, double Part, C Ink)
{
    using namespace QuestEnamel;
    Meter(*this, X, Y, W, H, Part, Ink);
}

void Board::Focus(P Center, double W, double H, C Ink)
{
    using namespace QuestEnamel;
    const double Span = FMath::Min(W, H);
    const C Lit = Mix(Ink, Ivory, .37);
    for (double I : {-1., 1.})
        for (double J : {-1., 1.})
        {
            const P Q = Center + P(I * W * .5, J * H * .5);
            const double Length = Span * .32;
            for (P T : {P(-I, 0), P(0, -J)})
            {
                Stroke(Q - T * 2, Q + T * Length, Coal, 7.);
                Beam(*this, Q - T * 1.4, Q + T * Length, 3.5, Lit, Ink);
            }
            if (Span >= 70.)
                Pin(*this, Q, 4.4, Ink);
        }
}

void Board::Medal(P Q, double R, C Ink)
{
    using namespace QuestEnamel;
    const int Steps = R > 42 ? 56 : 36;
    Light(Q, R * 1.55, R * 1.55, A(Ink, .19));
    for (int I = 0; I < 16; ++I)
    {
        const P V = Ray(I * Tau / 16.);
        const bool Pole = I % 4 == 0;
        Spear(*this, Q + V * (.83 * R), Q + V * ((Pole ? 1.23 : 1.07) * R),
              R * (Pole ? .32 : .23), Pole ? Sun : Brass);
    }
    Disc(Q, R, Coal, Steps);
    Band(*this, Q, R * .984, R * .094, High, Steps);
    Disc(Q, R * .84, Mix(Ink, Coal, .90), Steps);
    Light(Q - P(.1 * R, .45 * R), R * .65, R * .49, A(Ink, .31));
    Ring(Q, R * .8, A(Ink, .36), 1.3, Steps);
    if (R > 42)
        for (int I = 0; I < 4; ++I)
            Gem(Q + Ray(I * Tau * .25) * (R * .93), 3.25, 3.25, Ink);
}

void Board::Rule(double X, double Y, double W)
{
    using namespace QuestEnamel;
    const P Q(X + W * .5, Y);
    for (double S : {-1., 1.})
    {
        const P U(S, 0);
        Beam(*this, Q + U * 8., Q + U * (.5 * W), 1.4, A(High, .83), A(Brass, .47));
        if (W >= 280)
            Spear(*this, Q + U * 10., Q + U * 42., 3.7, Brass);
    }
    Pin(*this, Q, 5.5, Sun);
}
} // namespace Trials
