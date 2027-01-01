#include "RowanMotion.h"
#include "Gait.h"

namespace Rowan
{
namespace
{
// Nonuniform Hermite keys. Keep extrema and settle poses stationary, but
// carry velocity between keys on the downswing, including through contact.
double Tangent(double A, double B)
{
    return A * B <= 0 ? 0 : 2 * A * B / (A + B);
}

template <int N> Key Sample(const Key (&Keys)[N], double T)
{
    if (T <= Keys[0].Time || T >= Keys[N - 1].Time)
        return Keys[0];
    int I = 0;
    while (T > Keys[I + 1].Time)
        ++I;
    const Key &A = Keys[I], &B = Keys[I + 1];
    const Key &Prev = Keys[FMath::Max(I - 1, 0)], &Next = Keys[FMath::Min(I + 2, N - 1)];
    const double Span = B.Time - A.Time, F = (T - A.Time) / Span;
    auto Value = [&](double P, double X, double Y, double Q) {
        const double Speed = (Y - X) / Span;
        const double Start = I ? Tangent((X - P) / (A.Time - Prev.Time), Speed) : 0;
        const double End = I + 2 < N ? Tangent(Speed, (Q - Y) / (Next.Time - B.Time)) : 0;
        return FMath::CubicInterp(X, Start * Span, Y, End * Span, F);
    };
    Key Out{};
    for (int Axis = 0; Axis < 3; ++Axis)
    {
        Out.Hilt[Axis] = Value(Prev.Hilt[Axis], A.Hilt[Axis], B.Hilt[Axis], Next.Hilt[Axis]);
        Out.Free[Axis] = Value(Prev.Free[Axis], A.Free[Axis], B.Free[Axis], Next.Free[Axis]);
    }
    for (auto Field : {&Key::Blade, &Key::Yaw, &Key::Lean, &Key::Twist, &Key::Shift, &Key::Sink})
        Out.*Field = Value(Prev.*Field, A.*Field, B.*Field, Next.*Field);
    return Out;
}
}

Guard Phrase::Finish() const
{
    if (!Played)
        return Guard::Ready;
    if (Blocked)
        return Guard::Close;
    switch (Move)
    {
    case Stroke::Cleave: return Guard::Low;
    case Stroke::Rise: return Guard::High;
    case Stroke::Cross: return Guard::Outside;
    case Stroke::Drive: return Guard::Close;
    }
    return Guard::Ready;
}

Phrase Sequence::Next(bool Blocked, bool TwoHands, bool Short, double GuardZ, double Tempo)
{
    // Each entry is a valid path from the previous guard. Take the first
    // unused option, changing the preferred entry between phrases. Apply
    // the outcome only after choosing, so the preparation reveals nothing.
    using enum Stroke;
    static constexpr Stroke Options[][4] = {
        {Cleave, Cross, Rise, Drive}, // ready
        {Rise, Drive, Cross, Cleave}, // blade down beside the thigh
        {Cross, Cleave, Drive, Rise}, // arm up, point high
        {Drive, Rise, Cleave, Cross}, // the near side is open
        {Cleave, Cross, Rise, Drive}  // parried or point withdrawn
    };
    if (Used == 15)
        Used = 0;
    const Guard Start = Last.Finish();
    const auto &Row = Options[static_cast<uint8>(Start)];
    const uint32 Cycle = Count / 4;
    const bool Quick = Short || Tempo > 1.25;
    const bool Lift = GuardZ > 114. && !TwoHands;
    const Stroke Lead = Lift ? Rise : Quick ? Drive : TwoHands ? Cleave : Cross;
    const uint32 Offset = (Cycle + Count % 2 * (Cycle % 2)) % 3;
    Stroke NextMove = Row[0];
    for (uint32 I = 0; I <= 4; ++I)
    {
        const Stroke Candidate = I == 0 ? Lead : Row[(Offset + I - 1) % 4];
        if (I == 0 && Count % 4 != 2 && !(Quick && Count % 4 == 1) && !Lift)
            continue;
        if ((Used & (1 << static_cast<uint8>(Candidate))) || (Last.Played && Candidate == Last.Move))
            continue;
        NextMove = Candidate;
        break;
    }
    Used |= 1 << static_cast<uint8>(NextMove);
    ++Count;
    Last = {NextMove, Start, Blocked, true};
    return Last;
}

namespace
{
template<bool MidCut> Key MainArc(double Time, const Weapon &Kit, bool Rising)
{
    const bool Great = Kit.Great, Heavy = Kit.Heavy, Spear = Kit.Spear, Short = Kit.Short, Axe = Kit.Axe;
    // The shorter blade rises from the scabbard side. Its descending path
    // loads high outside the cheek. On polearms, reverse the grip order.
    const bool Reply = (Short || Spear) ? !Rising : Rising;
    if (Reply)
    {
        if (Short)
        {
            // The low draw is followed by a compact descending cut. Guard
            // the jaw, bring the elbow over, and roll under the returning arm.
            static const Key Drop[] = {
                {0, {-31,54,135},65,1,1,17,0,0,{25,60,154}},
                {.113,{-53,37,167},42,18,-2,26,-6,-4,{28,62,160}},
                {.207,{-43,62,215},-23,30,-7,35,-13,-2,{24,58,159}},
                {.258,{-39,70,224},-58,18,-3,28,-7,1,{26,64,159}},
                {.314,{-36,90,200},18,10,2,10,1,-2,{31,45,143}},
                {Contact,{-21,96,125},107,-7,12,-23,12,-9,{34,-5,129}},
                {.459,{-26,69,101},134,-15,14,-26,11,-10,{40,-11,128}},
                {.555,{-40,47,99},132,-19,7,-13,6,-8,{37,7,123}},
                {.696,{-44,50,125},88,-7,-1,8,-2,-2,{28,42,155}},
                {.846,{-31,54,135},65,1,1,17,0,0,{25,60,154}},
            };
            return Sample(Drop, Time);
        }
        if (Spear)
        {
            // Chamber high under the rear elbow. Press the point down
            // through the guard and recover along the far shoulder.
            static const Key Press[] = {
                {0, {-33,43,133},61,-12,2,17,0,0,{}},
                {.112,{-46,14,161},59,-8,-1,3,-5,-4,{}},
                {.209,{-42,-3,190},69,2,-5,-21,-11,0,{}},
                {.281,{-34,12,184},84,-4,-2,-8,-6,3,{}},
                {Contact,{-25,52,137},95,-5,7,39,10,-7,{}},
                {.461,{-16,51,127},106,-12,9,43,11,-9,{}},
                {.586,{-27,28,117},105,-19,6,29,6,-8,{}},
                {.736,{-41,19,136},77,-17,2,8,-3,-3,{}},
                {.89,{-33,43,133},61,-12,2,17,0,0,{}},
            };
            return Sample(Press, Time);
        }
        // A low sweep driven by the hips. Load the rear heel, come up
        // through the guard, then unwind across the chest. Keep the heavy
        // head away from the ground and the guide hand on the pommel.
        static const Key Sweep[] = {
            {0,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
            {.103,{-47,30,123},86,23,-1,29,-7,-5,{21,67,164}},
            {.203,{-54,6,110},111,43,-6,35,-12,-11,{17,74,176}},
            {.266,{-53,21,109},118,39,-2,24,-7,-12,{20,65,165}},
            {.319,{-49,69,118},116,17,2,8,4,-9,{29,39,145}},
            {Contact,{-26,91,132},101,-8,2,-4,11,-7,{39,9,143}},
            {.466,{1,80,175},68,-21,6,-25,12,-2,{35,-11,120}},
            {.559,{7,64,198},32,-28,3,-31,8,3,{40,-13,129}},
            {.677,{-19,55,178},21,-17,-2,-8,-1,-3,{36,10,146}},
            {.827,{-36,51,141},45,5,0,14,-3,-4,{27,55,161}},
            {1.036,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
        };
        const double Phase = Contact + (Time - Contact) * (Heavy ? 1. : 1.2);
        Key K = Sample(Sweep, Phase);
        // Leave the visor clear as the rear quillon passes the brow.
        const double Clear = FMath::SmoothStep(.458, .593, Phase) *
                             (1. - FMath::SmoothStep(.706, .894, Phase));
        K.Hilt.Y += (Great ? 27. : Heavy ? 5. : 21.) * Clear;
        const double Bind = FMath::SmoothStep(.24, double(Contact), Time) *
                            (1. - FMath::SmoothStep(double(Contact), .49, Time));
        if (Great)
        {
            // Leave room for the lower fist on the long pommel. Both
            // hands pass in front of the belt as the knees compress.
            const double Room = FMath::SmoothStep(.0, .169, Time) *
                                (1. - FMath::SmoothStep(.237, .344, Time));
            K.Hilt.X = K.Hilt.X * .57 + 1;
            K.Hilt.Y += 53 * Room;
            K.Hilt.Z += 10 * Room;
            K.Blade -= 6 * (1 - FMath::SmoothStep(.0, .2, Time)) + 6 * FMath::SmoothStep(.75, 1., Time);
        }
        else if (Heavy)
        {
            K.Hilt += (Axe ? FVector(-2,-3,-1) : FVector(-8,0,-3)) * Bind;
            K.Blade += (Axe ? -6. : 4.) * Bind;
            K.Yaw -= Bind;
            if (Axe)
            {
                // Lift the single-edged bit up through the bind. Pitch
                // the haft down so the low hand stays within reach.
                K.Blade += 23. * Bind;
                K.Hilt.Z += 12. * FMath::SmoothStep(.13, .235, Time) * (1. - FMath::SmoothStep(.321, .357, Time));
                K.Lean += 7. * Bind;
            }
            if (!Axe)
            {
                // Open the elbow as the mace drops. Keep the flanges
                // forward of the planted boot and release into the same hit.
                const double Draw = FMath::SmoothStep(.024, .185, Time) *
                                    (1. - FMath::SmoothStep(.222, .365, Time));
                K.Hilt += FVector(12, 64, 45) * Draw;
                K.Yaw -= 16 * Draw;
                K.Blade -= 22. * Draw;
            }
        }
        return K;
    }
    // Load onto the rear foot, lift the hilt clear of the brow, turn the
    // ribcage into the cut, then let the tip pass the hands before settling.
    static const Key Cut[] = {
        {0, {-31, 54, 135}, 55, 1, 1, 17, 0, 0, {25, 60, 154}},
        {.095, {-34, 56, 156}, 36, 13, -3, 23, -5, -4, {22, 66, 159}},
        {.19, {-24, 77, 228}, -39, 21, -8, 28, -12, -4, {21, 57, 158}},
        {.243, {-18, 83, 236}, -61, 18, -6, 22, -7, -2, {26, 52, 151}},
        {.304, {-20, 94, 211}, 3, 9, 1, 7, 1, -2, {33, 38, 143}},
        {Contact, {-17, 91, 148}, MidCut ? 75.4 : 104., MidCut ? 0. : -6., 12, -19, 11, -10, {34, -5, 119}},
        {.458, {-25, 74, 123}, 127, -14, 10, -21, 13, -10, {36, -8, 121}},
        {.56, {-39, 63, 121}, 128, -21, 8, -18, 10, -8, {32, 2, 120}},
        {.742, {-45, 45, 124}, 95, -8, 3, 1, 4, -4, {24, 40, 136}},
        {.91, {-33, 55, 137}, 52, 3, 0, 18, -1, -1, {25, 61, 155}},
        {1.035, {-31, 54, 135}, 55, 1, 1, 17, 0, 0, {25, 60, 154}},
    };
    // A left lead and a low rear hand pull the lance back. The guide
    // slides down the shaft on extension and opens again in recovery.
    static const Key Thrust[] = {
        {0, {-33, 43, 133}, 61, -12, 2, 17, 0, 0, {}},
        {.13, {-39, 9, 132}, 78, -8, -2, -12, -7, -3, {}},
        {.218, {-37,-11,134}, 90, -6, -3, -19,-10, -6, {}},
        {.272, {-33, 2,132}, 94, -5, -1, -3,-6,-5, {}},
        {Contact, {-25,52,137},95,-5, 7,39,10,-7, {}},
        {.446, {-23,57,137},97,-6,8,41,12,-8, {}},
        {.57, {-32,34,129},93,-9,5,24,4,-6, {}},
        {.69, {-39,18,126},78,-12,3,8,0,-4, {}},
        {.89, {-33,43,133},61,-12,2,17,0,0, {}},
    };
    if (Spear)
        return Sample(Thrust, Time);
    // Cut from the outside of the hip. The free hand protects the chin
    // during the gathering step, then counterbalances the rising edge.
    static const Key Draw[] = {
        {0, {-31,54,135},65,1,1,17,0,0,{25,60,154}},
        {.12,{-46,31,114},91,21,-3,28,-6,-6,{22,65,164}},
        {.21,{-49,14,110},119,29,-4,32,-10,-9,{20,70,176}},
        {.28,{-47,37,112},111,22,2,14,-2,-11,{31,52,167}},
        {Contact,{-25,96,116},104,-9,3,-3,11,-9,{42,14,146}},
        {.423,{-12,99,129},92,-6,4,-13,14,-5,{39,-4,128}},
        {.51,{11,82,173},51,-23,9,-29,13,-2,{32,-14,123}},
        {.589,{14,70,178},41,-24,5,-22,9,-1,{31,-1,124}},
        {.72,{-14,51,146},52,-7,2,2,2,-3,{25,50,147}},
        {.846,{-31,54,135},65,1,1,17,0,0,{25,60,154}},
    };
    if (Short)
        return Sample(Draw, Time);

    // The axe drops in a close chopping arc. Let the edge stick briefly,
    // keeping the shoulders moving over the planted foot, then pull free.
    static const Key Hew[] = {
        {0, {-31,54,135},55,1,1,17,0,0,{25,60,154}},
        {.122,{-52,35,162},23,18,-6,29,-8,-7,{21,72,155}},
        {.23,{-48,54,211},-54,22,-8,23,-8,1,{21,71,163}},
        {.311,{-32,83,190},14,12,3,1,2,-1,{30,41,142}},
        {Contact,{-19,88,147},97,-6,9,-16,11,-7,{35,0,128}},
        {.467,{-18,85,146},98,-7,12,-22,14,-10,{35,-10,121}},
        {.583,{-37,59,120},119,-2,6,-10,7,-12,{30,14,119}},
        {.773,{-50,28,134},81,17,0,10,-3,-3,{22,51,142}},
        {1.02,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
    };
    if (Axe)
        return Sample(Hew, Time);
    // A flanged mace rolls behind the shoulder. Its mass passes the wrist
    // after impact and the counterbalancing arm follows it down.
    static const Key Crush[] = {
        {0, {-31,54,135},55,1,1,17,0,0,{25,60,154}},
        {.127,{-49,12,172},12,33,-4,32,-8,-5,{20,69,169}},
        {.218,{-52,23,205},-78,23,-7,34,-11,-1,{25,72,168}},
        {.292,{-38,64,219},-32,15,-3,21,-3,1,{24,53,158}},
        {.341,{-32,89,187},42,4,4,3,5,0,{32,25,154}},
        {Contact,{-25,91,145},107,-7,8,-12,11,-7,{32,2,136}},
        {.476,{-17,78,130},124,-26,12,-31,12,-10,{32,-14,124}},
        {.626,{-33,63,122},115,-28,8,-25,9,-9,{34,2,112}},
        {.795,{-46,36,119},88,9,2,6,-4,-3,{24,51,144}},
        {1.066,{-31,54,135},55,1,1,17,0,0,{25,60,154}},
    };
    if (Heavy && !Great)
        return Sample(Crush, Time);

    Key K = Sample(Cut, Contact + (Time - Contact) * (Great ? 1. : 1.2));
    if (Great)
    {
        const double Gather = FMath::SmoothStep(.0, .16, Time) * (1 - FMath::SmoothStep(.22, double(Contact), Time));
        K.Hilt.X = K.Hilt.X * .57 + 1 - 15 * Gather;
        K.Hilt.Y -= 5 * Gather;
        K.Yaw += 19 * Gather;
        K.Twist += 11 * Gather;
        K.Blade -= 20 * Gather + 6 * (1 - FMath::SmoothStep(.0, .2, Time)) + 6 * FMath::SmoothStep(.75, 1., Time);
    }
    return K;
}

// The crosscut winds *across* the body in depth. The tip trails the hilt
// far outside the near hip, then leaves on the opposite side. A separate
// two-hand pass gives the guide hand room to lead a long shaft.
Key Crosscut(double T, const Weapon &Kit)
{
    static const Key Scythe[] = {
        {0,   {-34,48,134}, 54,  2, 2, 19,  0,  0,{29,44,152}},
        {.088,{-55,31,144}, 64, 33,-2, 31, -7, -5,{21,66,161}},
        {.179,{-77, 4,147},106, 87,-5, 46,-13,-10,{15,75,165}},
        {.245,{-82,14,134},108, 99,-2, 38,-10,-10,{18,70,167}},
        {.305,{-74,63,135},102, 65, 1, 14, -2, -5,{34,31,148}},
        {Contact,{-16,93,141},100, -6, 3,-29, 11, -5,{47,-14,148}},
        {.463,{ 39,74,151}, 91,-71, 5,-44, 14, -3,{18,-32,128}},
        {.536,{ 55,47,159}, 78,-99, 4,-47,  9, -4,{ 5,-31,123}},
        {.662,{  2,67,121}, 84,-32, 6,-15,  4, -6,{33, -7,131}},
        {.787,{-48,43,119}, 82,  7, 4,  4, -5, -5,{37, 23,144}},
        {1.04,{-34,48,134}, 54,  2, 2, 19,  0,  0,{29,44,152}},
    };
    static const Key TwoHands[] = {
        {0,   {-23,47,131}, 53,-10, 1, 17,  0,  0,{}},
        {.11, {-34,44,145}, 78, 26,-3, 32, -6, -5,{}},
        {.20, {-49,39,163}, 92, 69,-5, 40,-12, -9,{}},
        {.261,{-50,53,166}, 98, 73,-3, 28, -8, -8,{}},
        {.32, {-29,81,157},101, 46, 3, 11,  0, -6,{}},
        {Contact,{-9,90,143},101, -6, 4,-24, 12, -5,{}},
        {.476,{ 22,73,141}, 94,-52, 4,-39, 14, -8,{}},
        {.56, { 33,60,137}, 89,-68, 2,-40,  9, -9,{}},
        {.693,{  6,75,121}, 80,-37, 3,-22,  3, -6,{}},
        {.858,{-20,57,132}, 54,  0, 2,  7, -1, -3,{}},
        {1.04,{-23,47,131}, 53,-10, 1, 17,  0,  0,{}},
    };
    Key K = Kit.TwoHands() ? Sample(TwoHands, T) : Sample(Scythe, T);
    const double Span = FMath::SmoothStep(.12, double(Contact), T) *
                        (1. - FMath::SmoothStep(double(Contact), .72, T));
    if (Kit.Spear)
    {
        // The rear hand describes a short arc around the belt. The guide
        // hand has to reach the shaft even on the far side of the body.
        K.Hilt.Y -= 38 * Span;
        K.Hilt.X -= 16 * Span;
        K.Yaw -= 8 * Span;
        K.Blade -= 7 * Span;
        K.Twist += 40 * Span;
    }
    else if (Kit.Short)
    {
        K.Hilt.Z -= 14 * Span;
        K.Blade += 4 * Span;
    }
    else if (Kit.Axe)
        K.Blade -= 7 * Span;
    return K;
}

// A point-first drive uses a short, loaded elbow and a much longer line
// through the rear heel. For axes and maces a punch of the same duration
// becomes a compact hooked blow with the head, never a thrust with a haft.
Key Direct(double T, const Weapon &Kit)
{
    static const Key Point[] = {
        {0,   {-35,48,136}, 52,  0,  3, 16,  0, 0,{31,42,148}},
        {.103,{-43,28,144}, 77,  9, -1, 25, -7,-3,{22,61,157}},
        {.193,{-49,-2,149}, 91,  2, -4, 33,-11,-8,{21,76,171}},
        {.253,{-46, 4,148}, 95, -3,  1, 27, -7,-9,{25,72,164}},
        {.302,{-41,32,146}, 99, -5,  6,  9, -1,-8,{35,46,157}},
        {Contact,{-20,78,140},106,-10,14,-21, 16,-10,{39,-21,126}},
        {.427,{-16,82,138},107,-10, 15,-26, 17,-10,{32,-28,117}},
        {.502,{-24,76,141},105, -9, 12,-21, 12, -8,{37,-14,125}},
        {.599,{-45,33,146}, 89, -4,  6,  9, -3, -9,{34, 38,147}},
        {.724,{-46,18,142}, 79,  3,  1, 20, -6, -4,{23, 61,161}},
        {1.03,{-35,48,136}, 52,  0,  3, 16,  0,  0,{31, 42,148}},
    };
    static const Key Hook[] = {
        {0,  {-31,54,135}, 55,  1, 1, 17,  0,  0,{25,60,154}},
        {.11,{-53,28,127}, 86, 21, 0, 31, -9, -6,{28,65,160}},
        {.21,{-65,14,169}, 32, 47,-8, 38,-13, -9,{22,72,171}},
        {.27,{-66,38,185},  6, 53,-2, 29, -6, -8,{24,65,159}},
        {.32,{-53,72,178}, 37, 28, 6, 11,  2, -7,{31,34,146}},
        {Contact,{-29,85,148},100,-11,11,-21,17,-10,{42,-9,129}},
        {.45,{-12,82,144},111,-27,13,-31,16,-10,{37,-19,126}},
        {.56,{-31,77,151}, 74, -6, 7,-12, 7,-11,{44,  8,132}},
        {.72,{-43,53,159}, 53, 11, 0,  7,-3, -8,{36, 29,136}},
        {1.03,{-31,54,135},55,  1, 1, 17, 0,  0,{25, 60,154}},
    };
    if (Kit.Blunt() || Kit.Axe)
    {
        Key K = Sample(Hook, T);
        if (Kit.Axe)
            K.Blade -= 6. * FMath::SmoothStep(.25, .37, T) * (1. - FMath::SmoothStep(.44, .68, T));
        return K;
    }
    Key K = Sample(Point, T);
    if (Kit.Spear)
    {
        K.Hilt.Y -= 35;
        K.Blade -= 8;
        K.Twist = 16. - K.Twist;
    }
    else if (!Kit.Short)
    {
        // Take measure from a deeper stance on the long blades. Sink
        // away from the point with both knees flexed, then lead with
        // the arm. The sternum follows it into the extension.
        const double Seat = FMath::SmoothStep(.04, .214, T) * (1. - FMath::SmoothStep(.42, .64, T));
        const double Fence = FMath::SmoothStep(.207, .37, T) * (1. - FMath::SmoothStep(.44, .65, T));
        K.Shift -= (Kit.Great ? 37. : 27.) * Seat;
        K.Lean -= (Kit.Great ? 8. : 6.) * Fence;
        K.Twist += (Kit.Great ? 11. : 9.) * Fence;
        K.Yaw -= (Kit.Great ? 2. : 5.) * Fence;
        K.Hilt.Z += (Kit.Great ? 8. : 4.) * Seat;
        if (Kit.Great)
        {
            K.Hilt.X *= .5;
            K.Hilt.Y += 38 * (1. - FMath::SmoothStep(.23, double(Contact), T)) + 28 * FMath::SmoothStep(.53,.70,T);
        }
    }
    return K;
}

Key Waiting(const Weapon &Kit, Guard Stance)
{
    Key K{0., {-38, 43, 128}, 46, 3, 1, 22, 0, 0, {30, 39, 156}};
    if (Kit.Axe)
    {
        K.Hilt = {-39, 33, 124};
        K.Blade = 27;
    }
    else if (Kit.Blunt())
        K.Blade = 34;
    else if (!Kit.TwoHands())
        K.Blade = 41;
    // Stand the pole and greatsword up on watch. The opposing weapon
    // can then be read against the sky between the fighters.
    if (Kit.Spear)
        K = {0., {-33, 37, 130}, 39, -12, 2, 17, 0, 0, {}};
    if (Kit.Great)
        K = {0., {-17, 47, 132}, 36, 1, 1, 17, 0, 0, {}};
    if (Stance == Guard::Ready)
        return K;

    switch (Stance)
    {
    case Guard::Low:
        K.Hilt += FVector(-3, -5, -15);
        K.Blade += Kit.TwoHands() ? 19 : 30;
        K.Yaw += 10;
        K.Twist -= 7;
        K.Lean += 3;
        K.Free += FVector(-3, 13, 4);
        K.Shift = 2;
        K.Sink = -4;
        break;
    case Guard::High:
        K.Hilt += FVector(5, 17, 26);
        K.Blade -= 22;
        K.Yaw -= 12;
        K.Twist -= 14;
        K.Lean -= 2;
        K.Free += FVector(3,-18,-24);
        K.Shift = -3;
        K.Sink = -1;
        break;
    case Guard::Outside:
        K.Hilt += FVector(-8, 3, -7);
        K.Blade += 7;
        K.Yaw += 18;
        K.Twist += 6;
        K.Free += FVector(4, 12,-12);
        K.Shift = -4;
        K.Sink = -3;
        break;
    case Guard::Close:
        K.Hilt += FVector(-3, Kit.TwoHands() ? 6 : -15, 8);
        K.Blade += 11;
        K.Yaw -= 7;
        K.Twist += 3;
        K.Free += FVector(-5, 18, 3);
        K.Shift = -5;
        K.Sink = -4;
        break;
    default:
        break;
    }
    return K;
}

Key Blend(const Key &A, const Key &B, double U)
{
    return {0, FMath::Lerp(A.Hilt, B.Hilt, U), FMath::Lerp(A.Blade, B.Blade, U),
            FMath::Lerp(A.Yaw, B.Yaw, U), FMath::Lerp(A.Lean, B.Lean, U),
            FMath::Lerp(A.Twist, B.Twist, U), FMath::Lerp(A.Shift, B.Shift, U),
            FMath::Lerp(A.Sink, B.Sink, U), FMath::Lerp(A.Free, B.Free, U)};
}
} // namespace

// Additive controls after body scaling. Free.Y/Z carry the two shoulder
// offsets, since the second hand is constrained to the winding throughout.
Key MidCross(double Phase)
{
    static const Key Deltas[] = {
        {0.17, {0.858,3.005,-21.136}, -44.424, -56.082, 0,0,0,0, {0,0,0}},
        {0.2, {-4.42,5.17,-36.744}, -43.872, -54.72, 0,0,0,0, {0,0,0}},
        {0.245, {-2.425,7.51,-50.225}, -47.05, -54.1, 0,0,0,0, {0,0,0}},
        {0.267, {-2.519,3.49,-40.023}, -55.715, -48.44, 0,0,0,0, {0,0,0}},
        {0.28, {-0.67,1.63,-38.48}, -57.08, -44.8, 0,0,0,0, {0,0,0}},
        {0.31, {4.845,0.87,-42.47}, -46.56, -31.6, 0,0,0,0, {0,0,0}},
        {0.322, {7.454,0.598,-43.272}, -44.559, -25, 0,0,0,0, {0,0,0}},
        {0.34, {13,1,-40}, -40, -21, 0,0,0,0, {0,0,0}},
        {0.38, {17.8,2,-47}, -23.1, 8.8, 0,0,0,0, {0,0,0}},
        {0.42, {5.075,-0.45,-50}, -26, 17, 0,0,0,0, {0,0.27,0.21}},
        {0.449, {-19.4,-4,-49.3}, -29.3, 27.7, 0,0,0,0, {0,4.2,1.48}},
        {0.48, {-22.629,-5.25,-34.95}, -48.25, 36.5, 0,0,0,0, {0,0.27,0.09}},
        {0.51, {-34.254,-0.636,-32.842}, -52.069, 38.525, 0,0,0,0, {0,3.13,2.36}},
        {0.56, {-34.1,8.85,-28.125}, -52, 40, 0,0,0,0, {0,4.63,3.71}},
        {0.6, {-23.746,4.304,-19.259}, -47.41, 31.447, 0,0,0,0, {0,3.04,2.54}},
        {0.625, {-16.1,4.032,-12.623}, -49, 15.3, 0,0,0,0, {0,2.65,3.27}},
        {0.705, {-13.05,9.8,-1.968}, -27.5, 3.3, 0,0,0,0, {0,0,0}},
        {0.8, {0,0,-0.825}, -10.375, 1.5, 0,0,0,0, {0,0,0}},
        {0.87, {0,0,0}, -3.25, 0, 0,0,0,0, {0,0,0}},
        {1.016, {0,0,0}, 0, 0, 0,0,0,0, {0,0,0}},
    };
    return Phase >= 1.016 ? Deltas[sizeof(Deltas) / sizeof(*Deltas) - 1] : Sample(Deltas, Phase);
}

Key Strike(double Time, const Weapon &Kit, const Phrase &Action, bool MidCut)
{
    // A blade caught on a shield checks and rebounds while the planted
    // body continues to absorb the load. The incoming swing is unchanged.
    const bool Checked = Action.Blocked && Time > Contact;
    const double Phase = Checked ? Contact - .044 * FMath::SmoothStep(double(Contact), .493, Time) : Time;
    const double Rate = Kit.Short ? 1.21 : Kit.Heavy ? 1. : 1.12;
    const double T = Contact + Rate * (Phase - Contact);
    Key K;
    switch (Action.Move)
    {
    case Stroke::Cross: K = Crosscut(T, Kit); break;
    case Stroke::Drive: K = Direct(T, Kit); break;
    default: K = MidCut ? MainArc<true>(Phase, Kit, false) : MainArc<false>(Phase, Kit, Action.Move == Stroke::Rise); break;
    }
    // Stretch each preparation away from the ribs. The arm on the far
    // side reaches forward before the cut, then pulls back past the belt.
    // A spear or long sword needs that hand on the haft throughout.
    auto Pulse = [Phase](double Start, double Full, double Hold, double End) {
        return FMath::SmoothStep(Start, Full, Phase) * (1. - FMath::SmoothStep(Hold, End, Phase));
    };
    const double Chamber = Pulse(.034, .176, .24, .372);
    const double Pass = Pulse(.287, .4, .492, .742);
    const bool Across = Action.Move == Stroke::Cross;
    const bool Lunge = Action.Move == Stroke::Drive;
    const bool Upstroke = Action.Move == Stroke::Rise;
    if (!Kit.TwoHands())
    {
        const bool Over = !Across && !Lunge && (!Upstroke || Kit.Axe);
        // The strike keys already pull the free palm back past the belt.
        // Keep lateral clearance without doubling that pull through the elbow.
        // Sweep already raises and lowers the free hand. Keep clearance through
        // the turn instead of doubling its fall as the chamber releases.
        if (Upstroke && !Kit.Short)
            K.Free.X += 26. * Pulse(.034, .176, .492, .742);
        else
            K.Free += FVector(24., 0., 23.) * Chamber + FVector(Across ? 31. : 26., 0., Across ? 33. : -1.) * Pass;
        K.Hilt += FVector(Across ? -17. : -19., Lunge || Across ? -21. : -8.,
                          Over ? 16. : Across ? 24. : Lunge ? 12. : -6.) * Chamber;
        K.Twist += (Across ? 10. : 7.) * Chamber;
        K.Lean -= (Over ? 4. : 2.) * Chamber;
        // Open the near arm after the bind. Continue along the cutting
        // tangent rather than drawing the weapon immediately into guard.
        const double Extend = Pulse(.38, .459, .536, .735);
        if (Across)
        {
            K.Hilt += FVector(21., 24., -13.) * Extend;
            K.Blade += 10 * Extend;
            K.Yaw -= 9 * Extend;
        }
        else if (Lunge)
            K.Hilt += FVector(-5., Kit.Blunt() || Kit.Axe ? 9. : 28., -2.) * Extend;
        else if (Upstroke)
        {
            K.Hilt += FVector(-7., 16., 17.) * Extend;
            K.Blade -= 14 * Extend;
        }
        else
        {
            K.Hilt += FVector(-11., 13., -6.) * Extend;
            K.Blade += (Kit.Heavy ? 4. : 9.) * Extend;
        }
    }
    else if (Kit.Great)
    {
        K.Hilt += FVector(-4., -2., Across ? 12. : -2.) * Chamber;
        K.Free = {32., 48., 152.};
    }
    // Broaden the silhouette of the loaded shoulder and keep the
    // counterweight arm open against the turning chest. The thrust
    // continues through the point of contact, then recoils to guard.
    const double RunOn = Pulse(.38, .501, .546, .70);
    if (!Kit.TwoHands())
    {
        if (Across)
            K.Hilt += FVector(14., 32., -8.) * RunOn;
        else if (Lunge && !Kit.Blunt() && !Kit.Axe)
            K.Hilt += FVector(0., 24., -4.) * RunOn;
        else if (!Lunge && !Upstroke)
            K.Hilt += FVector(9., 42., -1.) * RunOn;
        else if (!Lunge)
            K.Hilt += FVector(12., 7., 17.) * RunOn;
    }
    else if (Lunge)
    {
        K.Hilt += FVector(0., Kit.Great ? 37. : 18., 1.) * RunOn;
        if (Kit.Great)
            K.Yaw += 28. * Chamber;
    }
    if (Across)
    {
        // Lead from behind the hip and finish down past the far knee.
        // The crosscut stays edge-on at contact, with enough diagonal
        // after it for the blade to remain legible from the side.
        const double Rake = Pulse(.412, .49, .545, .699);
        K.Blade += (Kit.TwoHands() ? 20. : 28.) * Rake;
        K.Yaw += (Kit.TwoHands() ? 12. : 26.) * Rake;
        // A spear's guide hand is forward. Wind in the opposite direction
        // to keep the butt outside the supporting shoulder.
        K.Yaw += (Kit.Spear ? -22. : Kit.Great ? 22. : 36.) * Chamber;
        K.Hilt.Z += 12. * Chamber;
        if (Kit.TwoHands())
            K.Hilt.Y += 21 * RunOn;
    }
    // A common endpoint for each guard gives every legal pair a continuous
    // splice. Don't snap back to a generic ready pose between attacks.
    if (Time < .136)
        K = Blend(Waiting(Kit, Action.From), K, FMath::SmoothStep(0., .136, Time));
    const double Release = Checked ? .445 : Kit.Short ? .559 : .64;
    const double Settled = Kit.Short ? .83 : Kit.Heavy ? 1.016 : Kit.Spear ? .88 : .907;
    if (Time > Release)
        K = Blend(K, Waiting(Kit, Action.Finish()), FMath::SmoothStep(Release, Settled, Time));
    if (Kit.Spear)
        K.Free = {29, 43, 136};
    return K;
}

double Watch::Settle(Key &Pose, double Clock, bool Safe, double Swing, double Recoil, bool Long, bool Spear)
{
    if (Safe != Relaxing || Clock < At)
    {
        From = Rest;
        At = Clock;
        Relaxing = Safe;
    }
    const double Rise = FMath::SmoothStep(0., Safe ? .74 : .49, Clock - At);
    Rest = FMath::Lerp(From, Safe ? 1. : 0., Rise);
    // No modification to a live strike, including its impact frame.
    const double Ready = FMath::SmoothStep(.58, .91, Swing) * FMath::SmoothStep(.53, .78, Recoil);
    const double Relax = Rest * Ready;
    if (Relax > 0)
    {
        // The hips settle first, then the chest, and the hands last.
        using Gait::Part;
        const auto Air = [](double T) { return sin(T * 1.77); };
        const auto Sway = [](double T) { return sin(.71 * T + .62); };
        const double Breath = Gait::After(Air, Clock, Part::Hands), Ease = Gait::After(Sway, Clock, Part::Hands);
        const FVector Hang = Spear  ? FVector(-32, 29, 113)
                             : Long ? FVector(-28, 48, 124)
                                    : FVector(-46, 30, 110);
        Pose.Hilt = FMath::Lerp(Pose.Hilt, Hang + FVector(Ease, 2 * Breath + 3 * Ease, 1.5 * Breath), Relax);
        Pose.Free = FMath::Lerp(Pose.Free, FVector(39, 17 + 3 * Breath - 4 * Ease, 104 + 2 * Ease), Relax);
        Pose.Blade = FMath::Lerp(Pose.Blade, (Spear ? 95. : Long ? 99. : 112.) + 2 * Breath, Relax);
        Pose.Yaw = FMath::Lerp(Pose.Yaw, Spear ? -12. : -4., Relax);
        const double Ribs = Gait::After(Air, Clock, Part::Chest), Turn = Gait::After(Sway, Clock, Part::Chest);
        Pose.Lean = FMath::Lerp(Pose.Lean, 1.25 * Ribs - 1., Relax);
        Pose.Twist = FMath::Lerp(Pose.Twist, 12. - 2.5 * Ribs + 3 * Turn, Relax);
        Pose.Shift = FMath::Lerp(Pose.Shift, -3. + 3.8 * Sway(Clock), Relax);
        Pose.Sink = FMath::Lerp(Pose.Sink, -1.5 + Air(Clock) - 1.2 * Sway(Clock), Relax);
    }
    return Relax;
}

Weight Footwork(double T, const Weapon &Kit, const Phrase &Action)
{
    // Times are positions on the shared presentation clock. Hip rotation
    // leads the ribs, the reaching boot lands before the edge and the heel
    // can keep turning while the ball of the trailing foot bears weight.
    const bool Chop = Action.Move == Stroke::Cleave, Rising = Action.Move == Stroke::Rise;
    const bool Wheel = Action.Move == Stroke::Cross, Point = Action.Move == Stroke::Drive;
    const bool Shaft = Kit.Spear;
    const double Recover = Kit.Heavy ? .96 : Kit.Short ? .812 : .875;
    const double End = Action.Blocked ? Recover - .076 : Recover;
    auto S = [T](double A, double B) { return FMath::SmoothStep(A, B, T); };
    const double Load = S(0, Rising ? .191 : .159) * (1. - S(.19, .331));
    const double Set = Point ? .35 : Wheel ? .285 : Rising ? .32 : .307;
    const double Step = S(Point ? .156 : .099, Set);
    const double TakeBack = S(Kit.Heavy && !Action.Blocked ? .602 : .53, End - .016);
    const double Toe = sin(Step * UE_DOUBLE_PI), Back = sin(TakeBack * UE_DOUBLE_PI);
    const double Push = S(Wheel ? .157 : .185, Wheel ? .309 : .337) * (1. - S(.433, End - .108));
    const double Brace = S(.247, .376) * (1. - S(.429, .61));
    const double Turn = S(.315, .472) * (1. - S(.511, End - .036));
    const double Follow = Action.Blocked ? Turn * .18 : Turn;
    const double BraceHand = S(.246, .36) * (1. - S(.433, .608));
    const bool LongPoint = Point && !Kit.Blunt() && !Kit.Axe && !Shaft && !Kit.Short;
    const double StepLength = LongPoint ? (Kit.Great ? 12. : 21.) :
                              (Point ? 38. : Wheel ? 17. : Rising ? 23. : 32.) + (Kit.Heavy ? 2. : 0.);
    const double Direction = Shaft && !Wheel ? -1. : 1.;
    Weight W{};
    W.Coil = Load;
    W.Drive = Push;
    W.Step = StepLength * (Step - TakeBack);
    W.Raise = (Chop ? 15. : Wheel ? 7. : 11.) * Toe + (Kit.Heavy ? 10. : 7.) * Back;
    W.Roll = -14 * Toe + 11 * Back;
    W.Heel = (Rising ? 26. : Point ? 30. : Wheel ? 18. : 23.) * Push + 4 * Follow;
    W.Yaw = Direction * ((Wheel ? 32 : 22) * Load - (Wheel ? 33 : Point ? 26 : 21) * Push +
                         (Wheel ? -9 : 6) * Follow);
    W.Lean = -6 * Load + (Point ? 7 : 5) * Push + 2 * Follow;
    W.Bank = (Wheel ? 8 : 5) * Load + (Rising ? 6 : Wheel ? -8 : -4) * Push + 3 * Back;
    W.Cross = (Wheel ? -15 : -7) * Load + (Wheel ? 12 : Rising ? 2 : 6) * Push - 4 * Follow;
    W.Shift = -(Rising ? 16 : 13) * Load + (Wheel ? 5 : Point ? 13 : Rising ? 12 : 14) * Push +
              (Point ? -3 : 3) * Follow;
    W.Sink = -(Rising ? 13 : 8) * Load - 4 * Back;
    if (Chop)
        W.Sink += 3 * Toe - 12 * Brace - 5 * Turn;
    else if (Rising)
        W.Sink += -10 * S(.144, .259) * (1. - S(.287, .451)) - 3 * Push - 2 * Turn;
    else if (Wheel)
        W.Sink += -7 * Push - 5 * Turn;
    else
        W.Sink += -9 * Push - 6 * Brace + 2 * Turn;
    // These are independent shoulder, forearm and elbow channels. They
    // are applied ahead of the arm solve, never baked onto the weapon.
    if (LongPoint)
    {
        // Keep the lead heel down through the thrust. The back foot
        // bears the load for longer than in the short, driving stab.
        W.Sink -= 11. * Load;
        W.Heel *= .62;
    }
    W.Shoulder = (Chop ? 6 : Rising ? -4 : 1) * Load + (Rising ? 6 : -3) * BraceHand +
                 (Rising ? 7 : Chop ? -4 : 2) * Follow;
    W.Reach = -4 * Load + (LongPoint ? 1 : Point ? 9 : 6) * BraceHand + (Wheel ? 5 : 2) * Follow;
    W.RollArm = (Rising ? -34 : 19) * Load + (Rising ? 32 : Chop ? -23 : Wheel ? -36 : 8) * Push +
                (Wheel ? -19 : Rising ? 18 : -11) * Follow;
    W.Elbow = (Chop ? 1.85 : Wheel ? 2.25 : 1.3) * Load +
              (Wheel ? 1.57 : Point ? -.18 : .69) * Push + (Wheel ? .49 : .22) * Follow;
    // Keep the travel of the chest independent of the hand keys. The
    // sword meets the target before the upper body has spent its momentum.
    // Tilt around the world side axis so a full shoulder turn cannot turn
    // the forward drive into an almost invisible move toward the camera.
    auto Arc = [S](double Start, double Apex, double Hold, double Settle) {
        return S(Start, Apex) * (1. - S(Hold, Settle));
    };
    const bool Down = Chop;
    const bool Up = !Wheel && !Point && !Down;
    const bool Lance = Shaft && !Wheel;
    const double Wind = Arc(.012, .169, .217, .336);
    const double Throw = Arc(.192, .374, .437, .665);
    const double Carry = Arc(.345, .519, .588, End);
    const double Finish = Action.Blocked ? Carry * .13 : Carry;
    const double Shove = Action.Blocked ? .57 : 1.;
    const double Rock = Arc(.532, .664, .69, End);
    const double Check = Action.Blocked ? Arc(.38, .486, .532, .686) : 0.;
    const double Plant = Step - TakeBack;
    if (Point && !Kit.Blunt() && !Kit.Axe)
    {
        // The sword leads and the back leg straightens behind it. A
        // full-body drop with a long line from the trailing heel to the
        // point. Give a polearm's forward hand room on the other side.
        W.Hinge = -10 * Wind + (LongPoint ? 9. : 6.) * Throw + 25 * Finish - 8 * Check;
        W.Shift += (LongPoint ? 0 : -9) * Load + (LongPoint ? 24 : 18) * Finish;
        W.Step += (LongPoint ? 4. : 13.) * Plant;
        W.Sink -= 6 * Load + 7 * Throw + 8 * Finish;
        W.Ribs = Direction * (9 * Wind - 11 * Finish);
        W.Heel += 12 * Finish;
        W.Lean += 12 * Finish;
        W.Reach -= (Lance ? 0 : 6) * Throw;
    }
    else if (Wheel)
    {
        // Wind around the back hip. Uncoil the hips first, cut across
        // the guard and stay down on the far side of the front knee.
        W.Hinge = -8 * Wind + 12 * Throw + 27 * Finish - 10 * Check;
        W.Step += 26 * Plant;
        W.Shift += -12 * Load - 6 * Throw + 22 * Finish;
        W.Sink -= 11 * Load + 6 * Throw + 12 * Finish;
        W.Yaw += 9 * Load - 15 * Push - 7 * Finish;
        W.Ribs = 10 * Wind - 8 * Throw - 11 * Finish;
        W.Bank += 5 * Wind - 5 * Finish;
        W.Heel += 16 * Finish;
        W.Lean += 10 * Finish;
    }
    else if (Up && !Lance)
    {
        // Crouch into the outside of the back thigh and drive up from
        // there. The elbow crosses the chest as the knees straighten.
        const double Coil = Arc(.036, .19, .242, .394);
        W.Hinge = 21 * Coil + (Kit.Short ? 10. : 13.) * Throw - 7 * Finish - 9 * Check;
        W.Shift += -12 * Load - 4 * Throw + 12 * Finish;
        W.Step += 11 * Plant;
        W.Sink -= 18 * Coil + 3 * Throw - 6 * Finish + 7 * Rock;
        W.Bank += 5 * Coil - 6 * Finish;
        W.Yaw += 11 * Coil - 14 * Push;
        W.Ribs = 11 * Coil - 9 * Throw - 10 * Finish;
        W.Heel += 9 * Finish;
        W.Lean += 7 * Coil + 4 * Push;
    }
    else
    {
        // An overhand blow draws a long diagonal from a high, open
        // shoulder to the ground outside the boot. The trailing toe is
        // planted even when the ribs fold beyond the leading knee.
        W.Hinge = -12 * Wind + 5 * Throw + (Lance ? 17. : 26.) * Finish - 12 * Check;
        W.Shift += -9 * Load - 6 * Throw + 15 * Finish;
        W.Step += 13 * Plant;
        W.Sink += 7 * Wind - 4 * Throw - 13 * Finish;
        W.Bank += 4 * Wind - 4 * Finish;
        W.Heel += 9 * Finish;
        W.Yaw += Direction * (7 * Load - 9 * Push);
        W.Ribs = Direction * (10 * Wind - 8 * Throw - 16 * Finish);
        W.Lean += 10 * Finish;
    }
    W.Hinge += -4. * Rock * Shove;
    W.Head = (Down ? 4. : 1.) * Wind + 4 * Throw + 7 * Finish - 5 * Rock;
    W.Sweep = Finish;
    return W;
}

double Road(double T)
{
    // Short acceleration and braking ramps with a constant walking speed
    // in between. Integrating the speed keeps boot and scenery travel equal.
    constexpr double Ramp = .15;
    const double U = FMath::Min(T, 1 - T);
    const double D = (U < Ramp ? U * U / (2 * Ramp) : U - Ramp * .5) / (1 - Ramp);
    return T > .5 ? 1 - D : D;
}
}

namespace Rowan
{
float Crossing::Weight(float T) const
{
    const float P = Progress(T);
    return FMath::SmoothStep(0.f, .15f, P) * (1 - FMath::SmoothStep(.85f, 1.f, P));
}

float Crossing::Turn(float T) const
{
    if (!Pivot())
        return 0;
    return FMath::Clamp((T - (Start - PivotSpan)) / PivotSpan, 0.f, 1.f);
}

double Crossing::Angle(float T) const
{
    if (T >= Cut)
        return In * (1 - FMath::SmoothStep(.66f, 1.f, Progress(T)));
    if (Pivot())
        return Out * FMath::SmoothStep(0.f, 1.f, Turn(T));
    return Out * FMath::SmoothStep(.0f, .27f, Progress(T));
}

float Crossing::FootYaw(float T, bool Lead, double &Lift) const
{
    Lift = 0;
    if (!Pivot() || T >= Cut)
        return 0;
    // Pivot in two steps, using the first walking swing to finish the
    // rear foot's turn. Both ankles stay fixed while bearing weight. A
    // shorter first arc leaves the other boot a clear place to land.
    const float P = Turn(T);
    const float First = FMath::Clamp(P / .47f, 0.f, 1.f);
    const float Second = FMath::Clamp((P - .49f) / .51f, 0.f, 1.f);
    const float Away = FMath::SmoothStep(.0f, .33f, float(Road(Progress(T)) * Strides));
    const float Step = Lead ? FMath::SmoothStep(0.f, 1.f, Second)
                            : .60f * FMath::SmoothStep(0.f, 1.f, First) + .4f * Away;
    Lift = FMath::Sin((Lead ? Second : First) * UE_DOUBLE_PI) * (Lead ? 17. : 14.);
    return Out * (Step - FMath::SmoothStep(0.f, 1.f, P));
}

void Crossing::Fit(double Seconds, double Leg)
{
    // The time on the way, less what goes into setting off and stopping.
    const double Walking = FMath::Max(.1, Seconds * (Stop - Start) * .87);
    const double Pace = Far / Walking;
    // People lengthen a stride about as much as they quicken it. WALKING.md.
    const double Natural = Leg * 1.28 * FMath::Pow(Pace / (1.06 * Leg), .42);
    Strides = FMath::Max(1, FMath::RoundToInt(Far / Natural));
    Far = FMath::Min(Far, float(Strides * Natural * 1.1));
}

FVector Crossing::Where(double Strode, bool Arriving, double &Yaw) const
{
    // The road is as steady as the steps, so only the turn needs the time.
    const double Along = FMath::Clamp(Strode / Strides, 0., 1.);
    double Low = 0, High = 1;
    for (int I = 0; I < 16; ++I)
    {
        const double Mid = .5 * (Low + High);
        (Road(Mid) < Along ? Low : High) = Mid;
    }
    const float T = Start + (Stop - Start) * High;
    Yaw = Arriving ? Angle(FMath::Max(T, Cut)) : Pivot() ? Out : Out * FMath::SmoothStep(.0f, .27f, Progress(T));
    return FRotator(0, Arriving ? In : Out, 0).RotateVector({0, Far * (Strode / Strides - (Arriving ? 1. : 0.)), 0});
}

FVector Crossing::Offset(float T) const
{
    const bool Arriving = T >= Cut;
    const double Distance = Far * (Road(Progress(T)) - (Arriving ? 1. : 0.));
    return FRotator(0, Arriving ? In : Out, 0).RotateVector({0, Distance, 0});
}
}
