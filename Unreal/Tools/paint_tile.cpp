// Regenerate the periodic paint and height channels from the repository root:
//   c++ -std=c++17 -O2 Unreal/Tools/paint_tile.cpp -o /tmp/QuestPaint
//   /tmp/QuestPaint Unreal/Art/Surfaces/Fieldwork.tga
// No image inputs. All coordinates are periodic, including the subpixel cracks.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace
{
constexpr int N = 1024;
constexpr double Cycle = 6.283185307179586;
using std::sin;
using std::cos;
using std::abs;
using Map = std::array<float, N * N>;
Map stroke, wash, bristle, cuts;
std::uint32_t seed = 491715u;

double random01()
{
    seed = seed * 1664525u + 1013904223u;
    return double(seed >> 8) / 16777216.;
}

int indexAt(int x, int y)
{
    return (x & (N - 1)) + N * (y & (N - 1));
}

double smooth(double v)
{
    v = std::clamp(v, 0., 1.);
    return v * v * (3. - 2. * v);
}

// A wash goes down first. Shorter, more directional bristle marks stay
// coherent within each patch of paint. Adjacent swipes share a palette.
void layWash(int grid, double strength)
{
    static Map knot;
    for (int j = 0; j < grid; ++j)
        for (int i = 0; i < grid; ++i)
            knot[j * grid + i] = float(2 * random01() - 1.);
    const auto value = [grid](int x, int y) { return knot[(y % grid) * grid + x % grid]; };
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            const int a = grid * x / N, b = grid * y / N;
            const double u = smooth(double(grid * x) / N - a), v = smooth(double(grid * y) / N - b);
            auto area = [&](int row) { return value(a,row)*(1.-u)+value(a+1,row)*u; };
            wash[indexAt(x, y)] += strength * (area(b) * (1. - v) + area(b + 1) * v);
        }
}

void swipe(double size, double pressure, bool incision)
{
    const int x = int(random01() * N), y = int(random01() * N);
    const double flow = wash[indexAt(x,y)];
    const double theta = -.46 + .53 * sin(Cycle * (x - 2 * y) / N) + .35 * flow +
                         (incision ? 2.81 : .57) * (random01() - .5);
    const double dx = cos(theta), dy = sin(theta);
    const double half = size * (.5 + .64 * random01());
    const double width = incision ? .45 + 1.1 * random01() : half * (.097 + .276 * random01());
    const double arch = width * (random01() - .53);
    const double pigment = pressure * (1.8 * random01() - .9 + .36 * flow);
    const double phase = Cycle * random01();
    const int rx = int(half * abs(dx) + width * 1.6 + 2.);
    const int ry = int(half * abs(dy) + width * 1.6 + 2.);
    for (int j = -ry; j <= ry; ++j)
        for (int i = -rx; i <= rx; ++i)
        {
            const double s = (i * dx + j * dy) / half;
            if (abs(s) > 1.) continue;
            const double t = (j * dx - i * dy + arch * s * s) / width;
            if (abs(t) > 1.05) continue;
            const int v = indexAt(x+i, y+j);
            const double rake = sin(width * t * 1.08 + phase + .97 * s);
            const double taper = smooth((1. - abs(s)) * 5.);
            const double span = 1.1 - .28*s - .31*s*s + .09*rake;
            const double alpha = taper * smooth(4. * (span - abs(t)));
            if (incision)
            {
                // One chipped lip catches light, the opposite side is recessed.
                cuts[v] += pressure * taper * (smooth((.15 - abs(t + .52)) * 6.) -
                                               smooth(3.1 * (.7 - abs(t - .18))));
            }
            else
            {
                const double bristles = rake * .69 + .31 * sin(t * width * 2.21 - phase);
                const double load = alpha * (.82 + .18 * bristles);
                stroke[v] = float(stroke[v] * (1. - load * .78) + pigment * load);
                bristle[v] += alpha * (.48 * bristles + .32 * t);
            }
        }
}

unsigned char channel(double a)
{
    return static_cast<unsigned char>(std::round(std::clamp(a, 0., 1.) * 255.));
}
} // namespace

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    layWash(5,.61);
    layWash(12,.39);
    layWash(23,.22);
    layWash(56,.14);
    layWash(127,.08);
    for (int i = 0; i < 820; ++i) swipe(83., .81, false);
    for (int i = 0; i < 3250; ++i) swipe(32., .92, false);
    for (int i = 0; i < 6710; ++i) swipe(14., .79, false);
    for (int i = 0; i < 415; ++i) swipe(27., .71, true);
    for (int i = 0; i < 7600; ++i) swipe(4.5, .68, true);
    auto file = std::fopen(argv[1], "wb");
    if (!file) return 1;
    // Uncompressed top-origin BGRA data, imported as linear masks.
    const unsigned char header[18] = {0,0,2, 0,0,0,0,0, 0,0,0,0, N%256,N/256,N%256,N/256,32,40};
    if (std::fwrite(header, 1, 18, file) != 18) return 1;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            const int v = indexAt(x,y);
            const double thread = .43*sin(Cycle*(89*x+23*y)/N)*sin(Cycle*(112*y-16*x)/N) +
                                  .24*sin(Cycle*(178*x+46*y)/N);
            const double tooth = random01() - .5;
            const double height = .47*stroke[v] + .33*wash[v] + .16*bristle[v];
            const unsigned char data[4] = {
                channel(.5 + .48*thread + .24*bristle[v] + .09*tooth),
                channel(.5 + .49*wash[v] + .34*stroke[v] + .12*bristle[v]),
                channel(.5 + .69*height + .24*cuts[v] + .038*tooth),
                channel(.5 + .49*cuts[v] + .07*wash[v] + .135*tooth)};
            if (std::fwrite(data, 1, 4, file) != 4) return 1;
        }
    return std::fclose(file) != 0;
}
