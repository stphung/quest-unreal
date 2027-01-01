#include "Score.h"
#include "Async/ParallelFor.h"
#if WITH_EDITOR
#include "Misc/App.h"
#include "RHIGlobals.h"
#endif

namespace Cinema
{
namespace
{
constexpr double Tau = UE_DOUBLE_PI * 2.;
double Hold(double T, double From, double Until, double Attack, double Release)
{
    const double In = FMath::Clamp((T - From) / Attack, 0., 1.), Away = FMath::Clamp((Until + Release - T) / Release, 0., 1.);
    return FMath::Square(sin(In * UE_DOUBLE_PI * .5)) * Away * Away;
}
} // namespace

thread_local Score::Bus *Score::Desk = nullptr;

Score::Score(double Seconds) : Length(int(Seconds * Rate))
{
    Clear(Main, 0, Length);
}
void Score::Clear(Bus &B, int Start, int Count)
{
    B.Start = Start;
    for (auto *Side : {B.Dry, B.Wet})
        for (int I : {0, 1})
            Side[I].SetNumZeroed(Count);
}

Score::Table Score::Wave(TFunctionRef<double(int)> Harmonic, int Count)
{
    Table T;
    T.SetNumZeroed(TableSize + 1);
    for (int N = 1; N <= Count; ++N)
    {
        const double Size = Harmonic(N);
        for (int I = 0; I <= TableSize; ++I)
            T[I] += float(Size * sin(Tau * N * I / TableSize + N * N * .7));
    }
    return T;
}

float Score::Read(const Table &T, double Phase)
{
    const double X = (Phase - FMath::FloorToDouble(Phase)) * TableSize;
    const int I = FMath::Min(int(X), TableSize - 1);
    return FMath::Lerp(T[I], T[I + 1], float(X - I));
}

void Score::Add(int I, double Value, double Pan, double Space)
{
    if (I < 0 || I >= Length)
        return;
    const double L = Value * FMath::Sqrt(.5 * (1. - Pan)), R = Value * FMath::Sqrt(.5 * (1. + Pan));
    Bus &B = Desk ? *Desk : Main;
    I -= B.Start;
    if (!B.Dry[0].IsValidIndex(I))
        return;
    B.Dry[0][I] += float(L);
    B.Dry[1][I] += float(R);
    B.Wet[0][I] += float(L * Space);
    B.Wet[1][I] += float(R * Space);
}

// Several players of one part, each a little out of tune and out of step.
void Score::Sustain(Table T, double Hz, const Voice &Asked, int Players, double Spread, double Vibrato, double Breath)
{
    Voice V = Asked;
    V.From = Due(Asked.From);
    V.Until = Due(Asked.Until);
    Parts.Add({V.From, V.Until + V.Release, [=, this, T = MoveTemp(T)] {
        FRandomStream Pick(int(Hz * 13. + V.From * 997.));
        for (int P = 0; P < Players; ++P)
        {
            const double Off = Players > 1 ? 2. * P / (Players - 1.) - 1. : 0.;
            const double Tune = Hz * FMath::Pow(2., (Off * Spread + Pick.FRandRange(-1.f, 1.f)) / 1200.);
            const double Late = Pick.FRandRange(0.f, .06f), Rate2 = Pick.FRandRange(4.6f, 5.7f), Start = Pick.FRand();
            const double Pan = FMath::Clamp(V.Pan + Off * .45, -1., 1.);
            double Phase = Start, Air = 0.;
            const int First = FMath::Max(0, int((V.From + Late) * Rate)), Last = FMath::Min(Length, int((V.Until + V.Release) * Rate));
            for (int I = First; I < Last; ++I)
            {
                const double Time = double(I) / Rate, Age = Time - V.From;
                const double Wobble = Vibrato * FMath::Min(1., Age / 1.1) * sin(Tau * (Rate2 * Time + Start));
                Phase += Tune * (1. + Wobble) / Rate;
                double S = Read(T, Phase);
                if (Breath > 0.)
                {
                    Air += .22 * (Pick.FRandRange(-1.f, 1.f) - Air);
                    S += Breath * Air;
                }
                const double Bow = 1. + .09 * sin(Tau * (.37 * Time + Start)) + .05 * sin(Tau * (1.13 * Time + 2. * Start));
                Add(I, S * Bow * V.Level / Players * Hold(Time, V.From + Late, V.Until, V.Attack, V.Release), Pan, V.Space);
            }
        }
    }});
}

void Score::Follow(TFunction<double(double)> Now, TFunction<double(double)> Story)
{
    Due = MoveTemp(Now);
    Told = MoveTemp(Story);
}
void Score::Strings(double Note, Voice V, double Bright)
{
    const double Hz = Pitch(Note);
    const Table T = Wave(
        [&](int N) {
            const double F = N * Hz;
            return FMath::Pow(double(N), -1.12) * exp(-F / (900. + 3600. * Bright)) * (1. + .5 * exp(-FMath::Square((F - 480.) / 260.)));
        },
        FMath::Clamp(int(9000. / Hz), 3, 48));
    Sustain(T, Hz, V, 6, 9., .0032, .02);
}
void Score::Choir(double Note, Voice V)
{
    const double Hz = Pitch(Note);
    const Table T = Wave(
        [&](int N) {
            const double F = N * Hz;
            auto Throat = [F](double At, double Wide) { return exp(-FMath::Square((F - At) / Wide)); };
            return (.12 + 1.1 * Throat(640., 190.) + .62 * Throat(1080., 220.) + .2 * Throat(2650., 400.)) / FMath::Pow(double(N), .55);
        },
        FMath::Clamp(int(4600. / Hz), 2, 40));
    Sustain(T, Hz, V, 6, 13., .0058, .05);
}
void Score::Flute(double Note, Voice V)
{
    static constexpr double Partial[] = {1., .34, .13, .05, .02};
    Sustain(Wave([](int N) { return Partial[N - 1]; }, 5), Pitch(Note), V, 1, 0., .0052, .12);
}
void Score::Horn(double Note, Voice V)
{
    const double Hz = Pitch(Note);
    Sustain(Wave([&](int N) { return exp(-N * Hz / 760.) * (N == 1 ? .8 : 1.); }, 14), Hz, V, 3, 5., .0016, .015);
}

void Score::Harp(double Note, double At, double Level, double Pan)
{
    At = Due(At);
    Parts.Add({At, At + 4.3, [=, this] {
        const double Hz = Pitch(Note);
        const int First = int(At * Rate), Count = int(FMath::Min(4.2, 900. / Hz + 1.2) * Rate);
        for (int I = 0; I < Count; ++I)
        {
            const double T = double(I) / Rate;
            double S = 0.;
            for (int N = 1; N <= 7; ++N)
                S += sin(Tau * Hz * N * (1. + .00012 * N * N) * T) * exp(-T * (1.1 + .5 * N) * FMath::Sqrt(Hz / 330.) * 1.3) * FMath::Pow(double(N), -1.25) * (N == 5 ? .3 : 1.);
            Add(First + I, S * Level * FMath::Min(1., T / .0025) * FMath::Min(1., (Count - I) / 2400.), Pan, .62);
        }
    }});
}
void Score::Bell(double Note, double At, double Level, double Pan, double Ring)
{
    At = Due(At);
    static constexpr double Ratio[] = {.5, 1., 2.003, 2.76, 4.07, 5.4}, Size[] = {.24, 1., .46, .3, .16, .08}, Fade[] = {.6, 1., 1.5, 2.1, 3.2, 4.6};
    Parts.Add({At, At + Ring * 2.2 + .1, [=, this] {
        const double Hz = Pitch(Note);
        const int First = int(At * Rate), Count = int(Ring * 2.2 * Rate);
        for (int I = 0; I < Count; ++I)
        {
            const double T = double(I) / Rate;
            double S = 0.;
            for (int N = 0; N < 6; ++N)
                if (Hz * Ratio[N] < 15000.)
                    S += Size[N] * sin(Tau * Hz * Ratio[N] * T) * exp(-T * Fade[N] * 2.1 / Ring) * (1. + .16 * sin(Tau * (.9 + .4 * N) * T));
            Add(First + I, S * Level * FMath::Min(1., T / .004) * FMath::Min(1., (Count - I) / 4800.), Pan, .85);
        }
    }});
}
void Score::Drum(double At, double Level, double Hz)
{
    At = Due(At);
    FRandomStream Pick(int(At * 1000.));
    double Thud = 0., Phase = 0.;
    const int First = int(At * Rate), Count = 3 * Rate;
    for (int I = 0; I < Count; ++I)
    {
        const double T = double(I) / Rate;
        Phase += Hz * (1. + 1.3 * exp(-T * 26.)) / Rate;
        Thud += .05 * (Pick.FRandRange(-1.f, 1.f) - Thud);
        Add(First + I, Level * (sin(Tau * Phase) * exp(-T * 2.3) + .5 * sin(Tau * Phase * 1.52) * exp(-T * 5.) + 2.2 * Thud * exp(-T * 24.)) * FMath::Min(1., T / .003), 0., .5);
    }
}

void Score::Wind(double From, double Until, double Low, double High, TFunctionRef<double(double)> Level, double Pan, double Space, int Seed)
{
    From = Due(From);
    Until = Due(Until);
    for (int Side : {-1, 1})
    {
        FRandomStream Pick(Seed * 71 + Side);
        double A = 0., B = 0., C = 0., D = 0.;
        const double Up = 1. - exp(-Tau * High / Rate), Down = 1. - exp(-Tau * Low / Rate);
        for (int I = FMath::Max(0, int(From * Rate)); I < FMath::Min(Length, int(Until * Rate)); ++I)
        {
            A += Up * (Pick.FRandRange(-1.f, 1.f) - A);
            B += Up * (A - B);
            C += Down * (B - C);
            D += Down * (C - D);
            const double T = double(I) / Rate;
            const double Edge = FMath::Min(1., FMath::Min((T - From) / .05, (Until - T) / .05));
            Add(I, (B - D) * Level(Told(T)) * Edge * 2.2, FMath::Clamp(Pan + Side * .72, -1., 1.), Space);
        }
    }
}
void Score::Bird(double At, double Level, double Pan, int Seed)
{
    At = Due(At);
    FRandomStream Pick(Seed);
    double Start = At;
    const double Home = Pick.FRandRange(2500.f, 4300.f);
    for (int Note = 0; Note < Pick.RandRange(3, 6); ++Note)
    {
        const double Span = Pick.FRandRange(.05f, .16f), From = Home * Pick.FRandRange(.86f, 1.2f), To = From * Pick.FRandRange(.72f, 1.35f);
        const double Trill = Pick.FRand() < .35 ? 34. : 0.;
        double Phase = 0.;
        for (int I = 0; I < int(Span * Rate); ++I)
        {
            const double U = I / (Span * Rate);
            Phase += (FMath::Lerp(From, To, U) * (1. + (Trill > 0. ? .05 * sin(Tau * Trill * U * Span) : 0.))) / Rate;
            Add(int(Start * Rate) + I, Level * FMath::Square(sin(UE_DOUBLE_PI * U)) * (sin(Tau * Phase) + .12 * sin(2. * Tau * Phase)), Pan, 1.1);
        }
        Start += Span + Pick.FRandRange(.03f, .13f);
    }
}
void Score::Step(double At, double Level, double Pan, bool Stone, int Seed)
{
    At = Due(At);
    FRandomStream Pick(Seed + 5);
    double Dull = 0., Crisp = 0., Grit = 0.;
    const int Count = int(.32 * Rate);
    for (int I = 0; I < Count; ++I)
    {
        const double T = double(I) / Rate, N = Pick.FRandRange(-1.f, 1.f);
        Dull += .028 * (N - Dull);
        Crisp += .42 * (N - Crisp);
        // Leaves break in small bursts under the boot.
        if (Pick.FRand() < (Stone ? .0004 : .0022))
            Grit = Pick.FRandRange(.3f, 1.f);
        Grit *= .994;
        const double Heel = exp(-T * 42.), Toe = exp(-FMath::Square((T - .105) / .034));
        Add(int(At * Rate) + I, Level * (4.2 * Dull * (Heel + .55 * Toe) + (N - Crisp) * (Stone ? .1 : .26) * Grit * (Heel * .6 + Toe) + (Stone ? .16 * (N - Crisp) * exp(-T * 160.) : 0.)), Pan, .16);
    }
}
void Score::Crackle(double From, double Until, double Level, int Seed)
{
    From = Due(From);
    Until = Due(Until);
    FRandomStream Pick(Seed);
    double Snap = 0., Body = 0., Pan = 0.;
    for (int I = FMath::Max(0, int(From * Rate)); I < FMath::Min(Length, int(Until * Rate)); ++I)
    {
        const double T = double(I) / Rate, N = Pick.FRandRange(-1.f, 1.f);
        const double Edge = FMath::Min(1., FMath::Min((T - From) / .4, (Until - T) / 2.4));
        if (Pick.FRand() < 13. / Rate)
        {
            Snap = FMath::Pow(Pick.FRand(), 2.4f) * 1.2;
            Pan = Pick.FRandRange(-.5f, .5f);
        }
        Snap *= .9972;
        Body += .0065 * (N - Body);
        Add(I, Edge * Level * (N * Snap * .5 + Body * 5.5 * (1. + .3 * sin(T * 7.))), Pan, .14);
    }
}

void Score::Growl(double From, double Until, double Start, double End, double Level, int Seed)
{
    From = Due(From);
    Until = Due(Until);
    FRandomStream Pick(Seed * 17 + 3);
    double Phase[3] = {}, Air = 0., Rough = 0., A = 0., B = 0., C = 0., D = 0.;
    const double Span = Until - From;
    for (int I = FMath::Max(0, int(From * Rate)); I < FMath::Min(Length, int((Until + .5) * Rate)); ++I)
    {
        const double T = double(I) / Rate - From, U = FMath::Clamp(T / Span, 0., 1.), N = Pick.FRandRange(-1.f, 1.f);
        const double Hold = FMath::Min(1., T / (.16 * Span)) * (1. - FMath::SmoothStep(.62 * Span, Span + .45, T));
        // It rises, breaks and falls again.
        const double Hz = FMath::Lerp(Start, End, U) * (1. + .34 * sin(UE_DOUBLE_PI * FMath::Pow(U, .7))) * (1. + .012 * sin(Tau * 5.3 * T));
        Rough += .0021 * (N - Rough);
        Air += .3 * (N - Air);
        double Throat = 0.;
        for (int K = 0; K < 3; ++K)
        {
            Phase[K] += Hz * (K == 0 ? .5 : K == 1 ? 1. : 1.507) * (1. + 1.6 * Rough) / Rate;
            const double Saw = 2. * (Phase[K] - FMath::Floor(Phase[K])) - 1.;
            Throat += Saw * (K == 0 ? .8 : K == 1 ? .7 : .34);
        }
        // Cords that flap apart let the breath through in bursts.
        const double Flap = .5 + .5 * sin(Tau * Phase[0] * .5);
        const double Voice = FMath::Tanh((Throat * (.55 + .45 * Flap) + .55 * Air * Flap) * 1.7);
        // Two resonances that open with the jaw.
        const double Open = sin(UE_DOUBLE_PI * U), F1 = Tau * (190. + 260. * Open) / Rate, F2 = Tau * (620. + 700. * Open) / Rate;
        A += F1 * B;
        B += F1 * (Voice - A - .34 * B);
        C += F2 * D;
        D += F2 * (Voice - C - .3 * D);
        Add(I, Level * Hold * (.52 * A + .3 * D + .05 * Voice), .12 * sin(T * 1.7), .55);
    }
}

void Score::Cry(const Throat &V, int Seed)
{
    const double Start = Due(V.From);
    FRandomStream Pick(Seed);
    // The mouth opens and closes again, which moves the three tones of the throat.
    struct Tone
    {
        double Low, Band;
    } Tones[3] = {};
    double Phase = 0., Under = 0., Shiver = 0., Breath = 0., Broken = 0.;
    const double Lift = Pick.FRandRange(.22f, .4f), Fall = Pick.FRandRange(.34f, .5f), Beat = Pick.FRandRange(21.f, 33.f);
    const int Count = int(V.Length * Rate);
    for (int I = 0; I < Count; ++I)
    {
        const double U = double(I) / Count, T = double(I) / Rate, N = Pick.FRandRange(-1.f, 1.f);
        const double Open = FMath::SmoothStep(0., .22, U) * (1. - FMath::SmoothStep(.55, 1., U));
        Shiver += .0011 * (N - Shiver);
        const double Hz = V.Hz * (.72 + Lift * FMath::SmoothStep(0., .2, U) - Fall * FMath::SmoothStep(.4, 1., U)) * (1. + 1.9 * V.Rasp * Shiver) *
                          (1. + .02 * sin(Tau * 6.1 * T));
        Phase += Hz / Rate;
        Under += Hz * .5 / Rate;
        // The folds slam shut once in every wave, and at half the pace below it.
        auto Slam = [](double P) {
            const double F = P - FMath::FloorToDouble(P);
            return F < .62 ? FMath::Square(sin(UE_DOUBLE_PI * F / .62)) * (F < .31 ? 1. : .55) - .3 : -.3;
        };
        Broken += .0021 * (N - Broken);
        const double Flap = 1. - V.Rasp * (.5 + .5 * sin(Tau * Beat * T + 40. * Broken));
        Breath += .34 * (N - Breath);
        const double Source = (Slam(Phase) + V.Rasp * .9 * Slam(Under)) * Flap * (1. - .55 * V.Air) + Breath * V.Air * (.9 + .5 * Flap);
        const double Tract[3] = {FMath::Lerp(230., 620., Open) / V.Body, FMath::Lerp(760., 1180., Open) / V.Body, 2350. / V.Body};
        static constexpr double Ring[3] = {.16, .14, .2}, Loud[3] = {1., .62, .22};
        double Heard = 0.;
        for (int K = 0; K < 3; ++K)
        {
            const double F = 2. * sin(UE_DOUBLE_PI * FMath::Min(Tract[K], 7000.) / Rate);
            Tones[K].Low += F * Tones[K].Band;
            const double High = Source - Tones[K].Low - Ring[K] * Tones[K].Band;
            Tones[K].Band += F * High;
            Heard += Loud[K] * Tones[K].Band;
        }
        const double Shape = FMath::Pow(FMath::SmoothStep(0., .09, U), .7) * FMath::Pow(1. - FMath::SmoothStep(.5, 1., U), 1.3);
        Add(int(Start * Rate) + I, V.Level * Shape * FMath::Tanh(1.5 * Heard), V.Pan, .5);
    }
}

void Score::Air(double From, double Until, double Low, double High, TFunction<double(double)> Level, double Pan, double Space, int Seed)
{
    Parts.Add({Due(From), Due(Until), [=, this] { Wind(From, Until, Low, High, Level, Pan, Space, Seed); }});
}

// Eight long echoes that feed each other, darker each time round.
Score::Hall::Hall()
{
    static constexpr int Span[] = {1557, 2053, 2647, 3217, 3863, 4523, 5279, 6011};
    for (int K = 0; K < 8; ++K)
        Line[K].SetNumZeroed(Span[K]);
}
void Score::Hall::Ring(Bus &B, int From, int Until)
{
    for (int I = From; I < Until; ++I)
    {
        double Heard[8], Sum = 0.;
        for (int K = 0; K < 8; ++K)
        {
            Dull[K] += .42 * (Line[K][At[K]] - Dull[K]);
            Heard[K] = Dull[K];
            Sum += Heard[K];
        }
        for (int K = 0; K < 8; ++K)
        {
            Line[K][At[K]] = float((Heard[K] - Sum * .25) * .885 + B.Wet[K & 1][I] * .34);
            At[K] = (At[K] + 1) % Line[K].Num();
        }
        for (int S : {0, 1})
        {
            double Room = 0.;
            for (int K = 0; K < 8; ++K)
                Room += Heard[K] * (((K >> 1) + S * K) & 1 ? -1. : 1.);
            double Value = B.Dry[S][I] + Room * .72;
            Slow[S] += .0046 * (Value - Slow[S]);
            Value -= Slow[S] * .8;
            B.Dry[S][I] = float(Value);
            Peak = FMath::Max(Peak, FMath::Abs(Value));
        }
    }
}
void Score::Press(TArray<int16> &Out, int First, int Last, double Gain) const
{
    Out.SetNumUninitialized((Last - First) * 2);
    const double From = Due(Quiet.Get<0>()), Until = Due(Quiet.Get<1>());
    for (int I = First; I < Last; ++I)
    {
        const double T = I / double(Rate), Held = FMath::SmoothStep(From, From + .09, T) * (1. - FMath::SmoothStep(Until - .03, Until, T));
        const double Tail = FMath::Min(1., (Length - I) / (Rate * .9)) * (Until > From ? FMath::Lerp(1., Quiet.Get<2>(), Held) : 1.);
        for (int S : {0, 1})
            Out[(I - First) * 2 + S] = int16(FMath::Clamp(FMath::Tanh(Main.Dry[S][I] * Gain) * .93 * Tail, -1., 1.) * 32000.);
    }
}

void Score::Finish(TArray<int16> &Out, double Drive)
{
#if WITH_EDITOR
    // Silent Sequencer previews consume the set and cues but have no playback
    // or export destination. The game still mixes every scene, even offscreen.
    if (GIsEditor && GUsingNullRHI && !IsRunningCommandlet() && !FApp::CanEverRenderAudio())
    {
        Parts.Reset();
        Out.Reset();
        return;
    }
#endif
    TArray<Bus> Mixes;
    Mixes.SetNum(Hands);
    ParallelFor(Hands, [&](int Hand) {
        Clear(Mixes[Hand], 0, Length);
        TGuardValue<Bus *> Own(Desk, &Mixes[Hand]);
        for (int I = Hand; I < Parts.Num(); I += Hands)
            Parts[I].Play();
    }, EParallelForFlags::Unbalanced);
    Parts.Reset();
    for (const Bus &B : Mixes)
        Pour(B);
    Hall Room;
    Room.Ring(Main, 0, Length);
    Press(Out, 0, Length, Drive / Room.Peak);
}
void Score::Pour(const Bus &B)
{
    for (int S : {0, 1})
        for (int I = 0; I < B.Dry[S].Num(); ++I)
        {
            Main.Dry[S][B.Start + I] += B.Dry[S][I];
            Main.Wet[S][B.Start + I] += B.Wet[S][I];
        }
}

double Score::Stream(double Gain, double Seconds, TFunctionRef<bool(TArray<int16> &&)> Take)
{
    Parts.StableSort([](const Part &A, const Part &B) { return A.From < B.From; });
    Hall Room;
    int Played = 0;
    for (int From = 0; From < Length;)
    {
        const int Until = FMath::Min(Length, From + int(Seconds * Rate));
        // Notes that begin in this piece may ring on into the later ones. Eight at a
        // time, and each only on as much tape as it needs.
        for (; Played < Parts.Num() && Parts[Played].From * Rate - 1. < Until;)
        {
            int Now = 0;
            while (Now < Hands && Played + Now < Parts.Num() && Parts[Played + Now].From * Rate - 1. < Until)
                ++Now;
            Bus Mixes[Hands];
            ParallelFor(Now, [&](int Hand) {
                const Part &Mine = Parts[Played + Hand];
                const int First = FMath::Clamp(int(Mine.From * Rate) - 1, 0, Length), Last = FMath::Clamp(int(Mine.Until * Rate) + 2, First, Length);
                Clear(Mixes[Hand], First, Last - First);
                TGuardValue<Bus *> Own(Desk, &Mixes[Hand]);
                Mine.Play();
            }, From > 0 ? EParallelForFlags::Unbalanced | EParallelForFlags::BackgroundPriority : EParallelForFlags::Unbalanced);
            for (int Hand = 0; Hand < Now; ++Hand)
                Pour(Mixes[Hand]);
            Played += Now;
        }
        Room.Ring(Main, From, Until);
        TArray<int16> Out;
        Press(Out, From, Until, Gain);
        if (!Take(MoveTemp(Out)))
            break;
        From = Until;
    }
    Parts.Reset();
    return 1.5 / Room.Peak;
}
} // namespace Cinema
