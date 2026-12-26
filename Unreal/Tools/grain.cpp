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
Cell cells(double u, double v, int count)
{
    u *= count;
    v *= count;
    double a = 8, b = 8, value = 0;
    for (int y = int(floor(v))-1; y <= int(floor(v))+1; ++y)
        for (int x = int(floor(u))-1; x <= int(floor(u))+1; ++x)
        {
            int i = wrap(x,count), j = wrap(y,count);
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
        double scuff = line*(.74+.26*cloud);
        return {.13*cloud+.012*grind-.21*scuff, .08*brush+.035*grind+.27*scuff,
                .057*brush+.028*grind+.26*scuff, .12*scuff, .15*scuff, -.18*brush};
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
        auto hide = cells(u+.012*drift+.002*fine, v+.018*cloud+.002*dust, 49);
        double groove = ease(1.-hide.seam*5.);
        double crease = ease(1.-cells(u+.021*drift,v+.007*fine,8).seam*12.);
        double pit = .35*groove+.55*crease+.11*line;
        return {-.45*hide.radius-.58*pit+.034*dust, .22*brush+.09*hide.value-.69*pit+.13*line,
                .21*pit+.07*fine-.14*line, .61*pit, 0., .45*brush};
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
        double rings = cos(Tau*(saw*26+.15*noise(saw,v,28,4)));
        double late = pow(.5+.5*rings,5.);
        double fibre = noise(saw,v,193,7), split = ease((-fibre-.61)*4);
        return {-.36*late+.16*fibre-.49*split, .23*brush+.18*fibre+.12-.49*late-.28*split-.27*knot,
                .11*fibre+.15*split, .17*late+.55*split, 0., .47*fibre};
    }
    case Grain::Stone:
    {
        double grit = noise(u,v,51)+.63*fine+.37*dust;
        auto flake = cells(u+.017*drift+.006*fine,v+.023*cloud+.004*fine,14);
        double cut = ease(1.-flake.seam*8.)*sat(-drift+.12);
        double pit = ease((-grit-.64)*2.)+.52*cut;
        double chisel = sin(Tau*(u*65+v*11)+drift*3.)*sat(cloud);
        return {1.8*brush+.38*grit+.23*chisel-.94*pit,
                .45*brush+.22*grit-.36*pit+.13*chisel+.11*flake.value,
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
    if (kind==Grain::Steel) { strokes(191,63,1.,1.42,.28,2.); strokes(65,28,.96,.23,1.7,3.); }
    if (kind==Grain::Gold) strokes(177,24,.8,.34,2.,7.);
    if (kind==Grain::Leather) strokes(73,26,1.3,1.3,3.,6.);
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
            slope[i] = {byteAt(.5+.5*p.warmth),byteAt(.5+.5*dy),byteAt(.5+.5*p.warmth),byteAt(.5+.5*dx)};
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
