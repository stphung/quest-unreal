// Bake seamless, linear material maps. No image inputs. One pair of slices
// per named surface, in the order of Grain.h. All distances here are in
// fractions of a repeat except the height, which is in source texels.
#include "../Source/Quest/Grain.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace
{
using Meadow::Grain;
using namespace std;
constexpr int N = 512;
constexpr double Tau = 6.283185307179586;
int indexOf(int x, int y) { return (x & (N-1)) + N * (y & (N-1)); }
double sat(double t) { return clamp(t, 0., 1.); }
double ease(double t) { t = sat(t); return t*t*(3.-2.*t); }
double sq(double x) { return x*x; }
double center(double x) { return x-floor(x+.5); }

uint32_t seed;
double randomAt(int x, int y)
{
    uint32_t h = uint32_t(x)*0x9e3779b9u + uint32_t(y)*0xb5297a4du + seed;
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    return double(h ^ (h >> 16))/4294967296.;
}

int wrap(int i, int n) { return (i%n + n)%n; }
double noise(double u, double v, int w, int h = 0)
{
    if (!h) h = w;
    u *= w;
    v *= h;
    const int x = int(floor(u)), y = int(floor(v));
    const double a = ease(u-x), b = ease(v-y);
    auto row = [&](int j) {
        return randomAt(wrap(x,w),wrap(j,h))*(1.-a) + randomAt(wrap(x+1,w),wrap(j,h))*a;
    };
    return 2.*(row(y)*(1.-b)+row(y+1)*b)-1.;
}

// Distance to a seed and to the boundary between two cells. Wrap the
// identity of the seed, keeping the unwrapped positions for distance.
struct Cell { double radius, seam, value; };
Cell cells(double u, double v, int count, int rows = 0)
{
    u *= count;
    if (!rows) rows = count;
    v *= rows;
    double a = 8, b = 8, value = 0;
    for (int y = int(floor(v))-1; y <= int(floor(v))+1; ++y)
        for (int x = int(floor(u))-1; x <= int(floor(u))+1; ++x)
        {
            int i = wrap(x,count), j = wrap(y,rows);
            double d = sq(x+.1+.8*randomAt(i,j)-u) + sq(y+.1+.8*randomAt(i+317,j)-v);
            if (d < a)
            {
                b = a;
                a = d;
                value = 2*randomAt(i,j+791)-1.;
            }
            else b = min(b,d);
        }
    return {sqrt(a), sqrt(b)-sqrt(a), value};
}

struct Sample
{
    double height, dye, rough, cavity, oxide = 0, warmth = 0;
};
array<Sample, N*N> paint;
array<double, N*N> lines;

// A tapered stroke follows the polishing wheel or the lay of the coat.
// Deposit into wrapped neighbours, including around all four corners.
void strokes(int count, double length, double width, double angle, double spread, double bow)
{
    for (int i=0; i<count; ++i)
    {
        double x = N*randomAt(i,1), y = N*randomAt(i,2);
        double theta = angle+spread*(randomAt(i,3)-.5);
        double c = cos(theta), s = sin(theta), bend = bow*(randomAt(i,4)-.5);
        double l = length*(.2+.8*randomAt(i,5)), w = width*(.3+.7*randomAt(i,6));
        double ink = .23+.77*randomAt(i,7);
        for (double t=-l; t<l; t+=.6)
        {
            double fade = 1.-sq(t/l), curve = bend*fade;
            double a = x+c*t-s*curve, b = y+s*t+c*curve;
            for (int j=int(floor(b-w)); j<=b+w+1; ++j)
                for (int k=int(floor(a-w)); k<=a+w+1; ++k)
                {
                    double &mark = lines[indexOf(k,j)];
                    mark = max(mark, ink*fade*sat(1.-(sq(k-a)+sq(j-b))/(.5+w*w*fade)));
                }
        }
    }
}

Sample finish(Grain kind, double u, double v, double line)
{
    double cloud = noise(u,v,5), drift = noise(u,v,13), fine = noise(u,v,104);
    double dust = noise(u,v,244), brush = .54*cloud+.31*drift+.15*fine;
    switch (kind)
    {
    case Grain::Steel:
    {
        double grind = noise(u+.001*drift,v,216,5);
        double scuff = line*sat(.56+.48*cloud+.22*drift);
        return {.21*cloud+.019*grind-.12*scuff, .24*brush+.045*grind+.05*scuff,
                .087*brush+.032*grind+.17*scuff, .08*scuff, .04*scuff, -.43*brush};
    }
    case Grain::Gold:
    {
        auto hammer = cells(u+.003*drift,v,22);
        double dimple = ease(1.-hammer.radius*1.6);
        double buff = noise(u,v+.009*sin(Tau*u),7,185);
        return {-.31*dimple+.06*drift+.006*buff-.11*line, .04*buff+.12*line+.08*brush,
                .06*dimple+.014*buff+.12*line+.03*drift, .08*line, 0., .25*brush};
    }
    case Grain::Leather:
    {
        double pebble = noise(u+.004*fine,v+.006*drift,98,142);
        double roll = noise(u,v+.045*cloud+.009*drift,6,26);
        double crease = ease((-roll-.28)*1.7)*sat(.42+.36*cloud+.21*fine);
        double rub = ease((brush+.15)*1.3);
        double tooth = .22*pebble+.13*dust;
        return {tooth-.67*crease+.12*roll-.09*line, .13*drift+tooth-.36*crease-.19*rub+.13*line,
                .09*crease+.09*pebble-.17*rub, .35*crease+.1*sat(-pebble), 0., .38*brush};
    }
    case Grain::Linen:
    {
        double x = 48*u+.11*noise(u,v,45,6), y = 48*v+.13*noise(u,v,6,45);
        double warp = cos(Tau*x), weft = cos(Tau*y);
        double over = .5+.5*cos(Tau*.5*x)*cos(Tau*.5*y);
        double yarn = over*warp+(1.-over)*weft;
        double nap = sin(Tau*(x*3+y))*over+sin(Tau*(y*3-x))*(1.-over);
        return {.62*yarn+.08*nap+.05*dust, .31*yarn+.14*brush+.1*nap+.16*dust,
                .06*dust-.06*yarn, .34*sat(-yarn)};
    }
    case Grain::Wood:
    {
        double knot = exp(-sq(center(u-.39)*9)-sq(center(v-.61)*5));
        double saw = u+.029*noise(u,v,7,3)+.014*noise(u,v,13,4)+.069*knot;
        double rings = cos(Tau*(saw*51+.48*noise(saw,v,28,4)+.23*drift));
        double late = pow(.5+.5*rings,5.);
        double fibre = noise(saw,v,193,7), split = ease((-fibre-.61)*4);
        return {-.36*late+.16*fibre-.49*split, .23*brush+.18*fibre+.12-.37*late-.24*split-.27*knot,
                .11*fibre+.15*split, .17*late+.55*split, 0., .47*fibre};
    }
    case Grain::Stone:
    {
        double grit = noise(u,v,51)+.63*fine+.37*dust;
        auto flake = cells(u+.017*drift+.006*fine,v+.023*cloud+.004*fine,14);
        double cut = ease(1.-flake.seam*8.)*sat(-drift+.12);
        double pit = ease((-grit-.61)*1.16)+.37*cut;
        double chisel = sin(Tau*(u*65+v*11)+drift*3.)*sat(cloud);
        return {1.8*brush+.38*grit+.23*chisel-.94*pit,
                .42*brush+.18*grit-.24*pit+.13*chisel+.11*flake.value,
                .13*grit+.12*pit, .45*pit+.14*sat(-brush), 0., .65*drift};
    }
    case Grain::Fur:
    {
        double tufts = noise(u+.023*cloud,v,37,8);
        double strand = noise(u+.008*drift,v,175,15);
        return {.53*tufts+.67*line+.11*strand, .38*tufts+.69*line+.29*strand-.19,
                .07*strand-.09*line, .29*sat(-tufts-line)};
    }
    case Grain::Mail:
    {
        // Angled oval wire interlocks with the row above it.
        double wire = -1., light = 0;
        for (int j=0; j<2; ++j)
        {
            double y = center(v*7-j*.5)*2.;
            double x = center(u*10-j*.5)/.41+(j?-.21:.21)*y;
            double ring = 1.-sq((sqrt(x*x+sq(y/.76))-.83)*5.);
            if (ring>0.)
            {
                double top = sqrt(ring)+.3*y;
                if (top>wire) { wire = top; light = .28*y; }
            }
        }
        double hole = wire<0.;
        return {2.1*max(-.19,wire), -.89*hole+light+.16*drift, .32*hole+.07*fine, .94*hole, hole};
    }
    case Grain::Skin:
    {
        double pore = ease(1.-cells(u+.006*drift,v,100).radius*3.8);
        return {.04*fine+.02*dust-.14*pore, .09*brush-.18*pore+.035*dust,
                .07*brush+.1*pore,.17*pore,0.,.33*cloud};
    }
    case Grain::WornSteel:
    {
        double scale = ease((-brush-.13)*3.7);
        double rust = scale*sat(.7+.43*fine+.26*dust);
        double polish = noise(u,v,200,8);
        return {.18*drift+.037*polish-.43*line-.22*rust,
                .18*brush+.08*polish+.56*line-.47*rust, .25*rust+.037*polish-.15*line,
                .36*rust+.15*line, .87*rust, rust};
    }
    case Grain::Iron:
    {
        auto hammer = cells(u,v,31);
        double strike = ease(hammer.radius*1.4);
        double scale = sat(.27-.71*brush+.36*dust);
        return {.77*strike+.18*fine+.08*dust-.12*scale, .28*strike-.37*scale+.24*brush,
                .19*scale-.11*strike+.09*fine, .44*scale, .67*scale, -.24*scale};
    }
    case Grain::Bronze:
    {
        double spin = noise(u,v+.008*drift,4,188);
        double green = ease((-brush-.33-.23*dust)*4.);
        return {.12*cloud+.036*spin+.18*green-.25*line,
                .08*spin+.16*brush-.4*green+.29*line, .27*green+.04*spin-.13*line,
                .18*green+.06*line,.85*green,-green};
    }
    case Grain::Rawhide:
    {
        auto grain = cells(u+.015*drift+.003*dust,v+.021*cloud,30);
        double folds = ease(1.-grain.seam*3.4);
        double bristle = noise(u+.014*cloud,v,221,64);
        return {-.66*folds+.17*bristle+.08*fine, .24*grain.value-.36*folds+.2*bristle+.14*cloud,
                .11*folds+.09*bristle, .36*folds+.13*sat(-bristle)};
    }
    case Grain::Wool:
    {
        double loop = cos(Tau*(u*33+.23*sin(Tau*v*28)+.1*drift));
        double row = sin(Tau*v*28+.32*fine);
        double pill = ease((fine+dust*.6-.5)*2.);
        return {.26*loop+.28*row+.23*pill+.17*line,
                .21*loop+.12*row+.27*pill+.3*line+.17*brush-.12, .11*dust-.04*loop,
                .24*sat(-loop-row)};
    }
    case Grain::Velvet:
    {
        double stroke = noise(u+.015*cloud,v,27,7);
        double pile = noise(u+.005*drift,v,210,123);
        double wale = cos(Tau*(u*88+.19*drift));
        return {.053*wale+.046*pile+.085*stroke, .16*wale+.28*stroke+.17*pile+.08*drift,
                .135*stroke+.05*pile,.16*sat(-wale-pile),0.,.39*stroke};
    }
    case Grain::Bark:
    {
        // Follow the rising fibres. Long flutes fork into shorter open
        // fissures, with a narrow warm lip on the weathered side.
        double bend = u+.031*noise(u,v,6,2)+.012*noise(u,v,14,3)+.003*noise(u,v,27,9);
        double fold = noise(bend,v,19,3);
        double ribbon = noise(bend+.006*fold,v,47,6);
        double fibre = noise(bend,v,121,12);
        double cut = ease((-ribbon-.24+.17*drift-.19*fold)*2.6);
        double lip = ease((noise(bend+.009,v,47,6)*-.9-.23)*2.4)*(1.-cut);
        double nick = ease((-fibre-.52)*3.1)*ease(.5+.71*drift);
        return {.61*fold+.30*ribbon-.46*cut+.13*lip-.19*nick+.052*fibre,
                .19*fold+.11*ribbon-.24*cut+.13*lip-.11*nick+.055*fibre+.044*brush,
                .044*fold+.065*cut-.035*lip, .30*cut+.13*nick+.065*sat(-fold),
                0., .25*lip+.23*fold-.22*cut};
    }
    case Grain::Brick:
    {
        double x = u*4+.018*fine, y = v*10+.026*noise(u,v,90);
        int j = int(floor(y));
        x += (j&1)*.5;
        double edge = min(.5-abs(center(y-.5)),2.5*(.5-abs(center(x-.5))));
        double mortar = ease(1.-edge*12.);
        double firing = randomAt(wrap(int(floor(x)),4),wrap(j,10))-.5;
        return {.18*fine+.12*dust+.33*drift-1.35*mortar,
                .53*firing+.29*brush+.12*dust-.46*mortar, .09*dust+.12*mortar,
                .55*mortar+.11*sat(-dust),0.,firing+.14*cloud};
    }
    case Grain::Rock:
    {
        auto bed = cells(u+.029*drift+.011*fine,v+.056*cloud+.018*drift,9);
        double fault = ease(1.-bed.seam*6.);
        double layer = noise(u,v+.044*cloud+.027*drift,13,66);
        double chip = ease((-fine-.35*dust-.45)*2.8);
        return {1.63*bed.value+.63*layer+2.5*brush-.95*fault-.46*chip,
                .28*bed.value+.29*layer+.44*brush-.41*fault-.21*chip,
                .12*layer+.13*fault+.06*chip, .55*fault+.24*chip+.21*sat(-layer),0.,.6*brush};
    }
    case Grain::Ice:
    {
        auto floe = cells(u+.011*drift,v+.006*fine,6);
        double white = ease(1.-floe.seam*31.);
        double frost = ease((brush+.12*dust-.26)*3.);
        return {.11*drift+.06*fine-.21*white+.1*frost, .72*white+.34*frost+.16*cloud,
                .32*frost+.17*white+.035*fine,.16*white+.07*frost,0.,-.38*cloud};
    }
    case Grain::Crystal:
    {
        auto facet = cells(u,v,7);
        double vein = ease(1.-facet.seam*22.)*sat(.26+drift);
        double planes = cos(Tau*(u*13-v*7+.36*cloud));
        return {.34*facet.value+.06*planes-.14*vein,.26*facet.value+.16*planes+.59*vein,
                .06*facet.value+.12*vein+.04*dust,.13*vein+.08*sat(-planes),0.,-.58*facet.value};
    }
    case Grain::Bone:
    {
        double veins = noise(u+.009*drift,v,126,8);
        double marrow = ease((-fine-.51-dust*.39)*3.)*sat(.3-cloud);
        return {.09*veins+.1*drift-.39*marrow, .14*brush+.13*veins-.41*marrow,
                .08*veins+.22*marrow, .62*marrow,0.,.25*cloud};
    }
    case Grain::Horn:
    {
        double bands = v+.034*noise(u,v,4)+.007*noise(u,v,10);
        double ring = pow(.5+.5*cos(Tau*bands*19.),3.);
        double fibres = noise(u+.006*drift,v,126,6);
        return {.62*ring+.061*fibres, .2*fibres+.15*brush-.34*ring,
                .07*fibres+.13*ring, .21*ring+.07*sat(-fibres),0.,.27*ring};
    }
    case Grain::Rune:
    {
        double cut = ease(1.-cells(u+.006*drift,v,10).seam*7.);
        double sparks = ease((dust+fine*.6-.8)*3.);
        return {.12*drift-.31*cut, .34*brush+.63*cut+.32*sparks, .13*fine-.19*cut,
                .26*cut,0.,-.51*cut};
    }
    case Grain::Soil:
    {
        auto clod = cells(u+.008*drift,v+.005*fine,40);
        double grit = sat((.45-clod.radius)*3.)*sat(clod.value+.21);
        double earth = .45*brush+.36*fine+.19*dust;
        return {.64*earth+1.49*grit+.21*dust, .7*earth+.58*grit+.13*dust,
                .095*dust-.19*grit, .38*sat(-earth)+.16*sat(-fine),0.,.64*brush};
    }
    case Grain::Grass:
    {
        // Long bent blades interspersed with shorter, fresh growth.
        double bed = noise(u+.024*cloud,v,137,22);
        double tips = line*(.81+.25*drift);
        return {.36*brush+.26*bed+.85*tips, .31*brush+.26*bed+.66*tips-.21,
                .07*bed-.13*tips, .24*sat(-bed-.6*tips),0.,.63*brush};
    }
    case Grain::Leaf:
    {
        double stem = center(u+.014*cloud);
        double lobe = abs(stem);
        double veins = abs(center(v*12.-lobe*6.+.31*drift));
        double midrib = ease(1.-lobe*37.);
        double side = ease(1.-veins*9.)*sat(1.5-2.9*lobe);
        double wax = noise(u+.007*drift,v,82,65);
        return {.44*midrib+.31*side+.11*wax+.19*cloud, .26*midrib+.23*side+.13*wax+.17*brush,
                .08*wax+.07*side-.16*midrib, .1*sat(-wax)+.07*side,0.,.31*cloud};
    }
    case Grain::Needles:
    {
        double needles = noise(u+.008*cloud,v,176,14);
        double fan = cos(Tau*(u*51+v*8+.37*drift));
        return {.19*fan+.23*needles+.62*line, .17*fan+.23*needles+.39*line+.31*brush-.11,
                .1*needles-.14*line,.26*sat(-needles-.5*fan),0.,.35*drift};
    }
    case Grain::Snow:
    {
        double ripple = noise(u, v+.033*cloud+.006*drift, 6, 29);
        double powder = .61*dust+.39*fine;
        double grain = sat((-powder-.42)*3.);
        return {.52*ripple+.17*powder-.16*grain, .11*brush+.08*ripple+.08*powder,
                .11*powder+.06*ripple, .13*grain+.06*sat(-ripple),0.,-.23*ripple};
    }
    case Grain::Water:
    {
        // The shoreline meshes already supply the advancing wave fronts.
        double wave = noise(u,v+.05*cloud,14,43);
        double wind = noise(u+.08*drift,v,42,16);
        double ripple = noise(u,v+.012*wind,27,94);
        double crest = ease((wave-.39)*1.9);
        return {.82*wave+.36*wind+.13*ripple, .11*wave+.09*wind+.18*crest,
                .045*ripple+.1*crest, .06*sat(-wind-wave),0.,-.27*wave};
    }
    case Grain::Scales:
    {
        // Staggered, overlapping arcs rather than a cell border.
        double x = 13*u+.071*cloud, y = 18*v+.093*drift;
        double d = 4.;
        for (int row=int(floor(y))-1; row<=int(floor(y)); ++row)
        {
            double offset = center(x+.5*(row&1));
            double arc = y-row-1.22+.91*sq(offset*2.);
            if (arc<0.) { d=-arc; break; }
        }
        double rim = ease(1.-d*7.);
        double pearl = cos(Tau*d)*sat(1.-d);
        return {.55*pearl-.47*rim+.07*fine, .17*pearl-.37*rim+.15*brush+.1*fine,
                .17*rim-.085*pearl+.035*dust, .54*rim+.09*sat(-pearl),0.,-.49*pearl};
    }
    case Grain::Chitin:
    {
        // Keep the waxy highlight on raised ribs. A broader scuffed
        // surface between them still breaks up the light at road distance.
        auto pores = cells(u+.006*drift,v,57);
        double puncture = ease(1.-pores.radius*3.6);
        double ridge = noise(u+.011*cloud,v,117,9);
        double rib = noise(u+.024*cloud,v,14,4);
        double scuff = ease(.54-.42*rib+.21*drift);
        return {.09*ridge-.27*puncture+.13*drift+.33*rib, .13*ridge+.09*fine-.32*puncture+.17*cloud+.12*rib,
                .20*scuff-.015-.043*ridge+.16*puncture,.29*puncture+.08*sat(-ridge),0.,-.56*brush};
    }
    case Grain::Feather:
    {
        double plume = center(u*4.+.09*cloud);
        double quill = ease(1.-abs(plume)*21.);
        double split = ease((abs(plume)-.37)*8.);
        double barb = noise(u,v-.15*abs(plume)+.009*drift,11,176);
        return {.28*barb+.51*quill-.43*split+.07*dust,
                .22*barb+.37*quill-.31*split+.23*brush, .1*barb-.13*quill,
                .24*split+.17*sat(-barb),0.,.38*brush};
    }
    case Grain::WashedLinen:
    case Grain::Canvas:
    {
        // Over one, under one. Even counts carry the crossing through the
        // tile boundary. A few thicker lengths of flax survive the first mip.
        bool heavy = kind == Grain::Canvas;
        double x = (heavy ? 76 : 112)*u + .105*noise(u,v,45,8);
        double y = (heavy ? 66 : 86)*v + .102*noise(u,v,7,58);
        double over = .5 + .5*cos(Tau*.5*x)*cos(Tau*.5*y);
        double yarn = over*cos(Tau*x) + (1.-over)*cos(Tau*y);
        double flax = .7*noise(u+.001*drift,v,218,8)+.3*noise(u,v,7,159);
        double slub = flax + .6*sat(2.*flax-1.);
        double tooth = heavy ? .22 : .126;
        return {tooth*yarn+.055*slub+.023*dust,
                tooth*yarn+.14*slub+.105*brush+.055*dust-.025, .046*drift-.036*yarn-.024*flax,
                tooth*sat(-yarn-.27*slub), 0., .17*cloud+.08*flax};
    }
    case Grain::MilledWool:
    {
        // About 1.6 mm between yarn groups. The four-step twill recedes
        // beneath a short nap, broken by milling, with no dark loop outlines.
        double fleck = noise(u,v,187,139);
        double loft = noise(u,v,56,64);
        double rib = cos(Tau*30.*(u-v)+.8*drift+.34*loft);
        double hair = .5*noise(u+v,v,223,46)+.3*dust+.2*line;
        return {.073*hair+.067*fleck+.058*rib+.063*line,
                -.109+.14*brush+.085*loft+.112*hair+.079*fleck+.051*rib+.12*line,
                .061*fleck-.043*line+.038*drift,.14*sat(-loft-.4*hair),0.,.16*loft+.13*drift};
    }
    case Grain::CutVelvet:
    {
        // Combed patches and short cut fibres. No longitudinal corduroy ribs.
        double lay = noise(u+.009*drift,v,26,7);
        double pile = noise(u+.004*cloud,v,227,86);
        return {.058*pile+.034*dust+.045*line, -.145+.132*lay+.12*brush+.084*pile+.07*line,
                .074*lay-.038*line+.032*fine,.11*sat(-lay-pile),0.,.25*lay+.085*cloud};
    }
    case Grain::Satin:
    {
        // Narrow glints follow long warp floats. Offset each fifth pick.
        double x = 125*u+.042*drift, y = 90*v+.071*cloud;
        double pick = ease((cos(Tau*(x+2.*y)/5.)-.61)*2.7);
        double strand = (1.-pick)*cos(Tau*x)+pick*cos(Tau*y);
        double silk = noise(u+.0015*cloud,v,201,9);
        return {.062*strand+.027*silk, -.043+.073*strand+.094*silk+.107*brush,
                .043*silk-.022*strand,.075*sat(-strand),0.,.12*cloud+.09*silk};
    }
    case Grain::Cord:
    case Grain::Braid:
    {
        // A helical lay for rope. Opposed strands meet along the centre of
        // each braid, so a narrow bound edge can read without new geometry.
        bool flat = kind == Grain::Braid;
        double turn = flat ? 2.6*abs(center(10*u)) : 16*u;
        double cable = cos(Tau*(turn+24*v+.052*drift));
        double strand = noise(u,v+.125*turn,38,211);
        double valley = ease((-cable-.32)*1.48);
        return {.38*cable-.27*valley+.077*strand, .18*cable-.17*valley+.127*strand+.11*brush,
                .051*strand+.055*valley-.043*cable, .33*valley+.051*sat(-strand),0.,.16*brush};
    }
    default: abort();
    }
}

using Pixel = array<uint8_t,4>;
array<Pixel,N*N> slope, masks;
uint8_t byteAt(double f) { return uint8_t(round(sat(f)*255.)); }

bool bake(FILE *file, Grain kind)
{
    seed = 1701 + unsigned(kind)*227;
    lines.fill(0.);
    if (kind==Grain::Steel) { strokes(31,39,.83,1.42,.71,2.); strokes(12,17,.7,.23,2.3,3.); }
    if (kind==Grain::Gold) strokes(177,24,.8,.34,2.,7.);
    if (kind==Grain::Leather) strokes(73,26,1.3,1.3,3.,6.);
    if (kind==Grain::WornSteel) { strokes(361,54,1.3,1.3,.52,3.); strokes(223,21,1.,.35,2.5,5.); }
    if (kind==Grain::Bronze) strokes(256,19,1.,0.,1.,5.);
    if (kind==Grain::Wool) strokes(6200,6,1.,0.,Tau,4.);
    if (kind==Grain::MilledWool) strokes(8400,5,1.1,.70,2.1,1.6);
    if (kind==Grain::CutVelvet) strokes(9600,4,.9,1.53,.79,.8);
    if (kind==Grain::Grass) { strokes(2970,27,1.7,1.31,.91,5.); strokes(1650,12,1.2,1.72,2.,4.); }
    if (kind==Grain::Needles) { strokes(1900,28,1.2,.9,.63,3.); strokes(1900,22,1.3,2.04,.67,3.); }
    if (kind==Grain::Fur) strokes(6400,26,1.8,1.55,.58,5.);
    for (int y=0; y<N; ++y)
        for (int x=0; x<N; ++x)
        {
            int i = indexOf(x,y);
            paint[i] = finish(kind,double(x)/N,double(y)/N,lines[i]);
        }
    for (int y=0; y<N; ++y)
        for (int x=0; x<N; ++x)
        {
            int i = indexOf(x,y);
            auto h = [](int a, int b) { return paint[indexOf(a,b)].height; };
            double dx = h(x+1,y)-h(x-1,y), dy = h(x,y+1)-h(x,y-1);
            const auto &p = paint[i];
            const double nap = Meadow::Profile(kind).Nap;
            slope[i] = {byteAt(.5+.5*p.warmth),byteAt(.5+.5*dy),
                        byteAt(nap ? nap*(1.+.48*p.warmth) : .5+.5*p.warmth),byteAt(.5+.5*dx)};
            masks[i] = {byteAt(.5+.5*p.dye),byteAt(.5+p.rough),byteAt(1.-p.oxide),byteAt(1.-p.cavity)};
        }
    return fwrite(slope.data(),sizeof(Pixel),N*N,file)==N*N &&
           fwrite(masks.data(),sizeof(Pixel),N*N,file)==N*N;
}
}

int main(int argc, char **argv)
{
    if (argc!=2) return 2;
    FILE *file = fopen(argv[1],"wb");
    if (!file) return 1;
    // DX10 DDS, RGBA8_UNORM texture array, base mip only. Unreal builds
    // the filtered mip chain from the gradients, never from wrapped heights.
    uint32_t header[37] = {0x20534444,124,0x100f,N,N,4*N,0,1};
    header[19]=32; header[20]=4; header[21]=0x30315844; header[27]=0x1008;
    header[32]=28; header[33]=3; header[35]=2*unsigned(Grain::Count);
    bool ok = fwrite(header,1,sizeof(header),file)==sizeof(header);
    for (unsigned i=0; i<unsigned(Grain::Count) && ok; ++i)
        ok = bake(file,Grain(i));
    return fclose(file) || !ok;
}
