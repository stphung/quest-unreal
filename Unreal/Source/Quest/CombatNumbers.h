#pragma once
#include <cmath>

namespace QuestCombat
{
enum class EKind { Strike, Critical, Blocked, Hurt, Return, Heal, Award };

struct Number
{
    double At;
    EKind Kind;
    double Amount;
    int Stack = 0;

    bool OverEnemy() const
    {
        return Kind == EKind::Strike || Kind == EKind::Critical || Kind == EKind::Blocked || Kind == EKind::Return;
    }

    double Lifetime() const { return Kind == EKind::Award ? 1.1 : .69; }

    struct Point { double X, Y; };
    Point Position(double P, double Traveller = 0.) const
    {
        if (Kind == EKind::Award)
            return {944 - 54 * P, 233 - 58 * P};
        if (!OverEnemy())
            return {517 + Traveller - 92 * P, (Kind == EKind::Heal ? 312 : 249) - 95 * P};
        return {1010 + 92 * P + 264 * (Stack % 2), 308 - 95 * P + 56 * (Stack / 2)};
    }

    // Enemy labels fly at the same velocity. Their separation at contact
    // holds through the entire fade. Reserve room for the initial size pulse
    // and keep the chosen position even after earlier hits disappear.
    template <class Range>
    void Place(const Range &Numbers)
    {
        if (!OverEnemy())
            return;
        for (;; ++Stack)
        {
            const auto Here = Position(0);
            bool Free = true;
            for (const auto &Other : Numbers)
            {
                const double Age = At - Other.At;
                if (!Other.OverEnemy() || std::abs(Age) >= Lifetime())
                    continue;
                const auto There = Other.Position(Age / Lifetime());
                if (std::abs(Here.X - There.X) < 210 && std::abs(Here.Y - There.Y) < 50)
                {
                    Free = false;
                    break;
                }
            }
            if (Free)
                return;
        }
    }
};
} // namespace QuestCombat
