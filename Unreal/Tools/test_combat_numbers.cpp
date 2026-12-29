#include "../Source/Quest/CombatNumbers.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace QuestCombat;

void Check(bool Pass, const char *Reason)
{
    if (!Pass)
    {
        std::fprintf(stderr, "%s\n", Reason);
        std::exit(1);
    }
}

int main()
{
    std::vector<Number> Marks;
    auto Add = [&](double At, EKind Kind) {
        Number Mark{At, Kind, 123};
        Mark.Place(Marks);
        Check(Mark.At == At && Mark.Kind == Kind && Mark.Amount == 123, "Changed the combat event");
        // Sample the shared lifetime from contact through the initial pulse and fade.
        for (const auto &Other : Marks)
        {
            if (!Mark.OverEnemy() || !Other.OverEnemy())
                continue;
            for (double T = At; T < Other.At + Other.Lifetime(); T += .01)
            {
                auto P = Mark.Position((T - At) / Mark.Lifetime());
                auto Q = Other.Position((T - Other.At) / Other.Lifetime());
                Check(std::abs(P.X - Q.X) >= 210 || std::abs(P.Y - Q.Y) >= 50, "Combat labels overlap");
                Check(P.X >= 105 && P.X <= 1495 && P.Y >= 150 && P.Y <= 650, "Label left the play area");
            }
        }
        Marks.push_back(Mark);
        return Mark;
    };

    // The hero can reflect boss damage one tick after BLOCKED, or on the same tick.
    const EKind Enemy[] = {EKind::Blocked, EKind::Return, EKind::Strike, EKind::Critical};
    for (double Gap : {.1, .0, .001, .2, .39, .5, .689, .69})
        for (auto A : Enemy)
            for (auto B : Enemy)
            {
                Marks.clear();
                Check(Add(0, A).OverEnemy(), "Missing enemy label");
                Add(Gap, B);
            }

    Marks.clear();
    Add(0, EKind::Critical);
    Add(0, EKind::Strike);
    Add(0, EKind::Return);
    Add(.1, EKind::Blocked);
    Add(.21, EKind::Return);
    Add(.42, EKind::Strike);

    Marks.clear();
    auto Hurt = Add(0, EKind::Hurt);
    auto Heal = Add(0, EKind::Heal);
    auto XP = Add(0, EKind::Award);
    auto First = Add(0, EKind::Strike);
    auto Next = Add(.69, EKind::Blocked);
    Check(Hurt.Position(0, 20).X == 537 && Hurt.Position(0).Y == 249 && Heal.Position(0).Y == 312,
          "Changed the hero's hurt or healing path");
    Check(XP.Position(1).Y > 280 && XP.Position(0).X + 145 < First.Position(0).X - 84 && XP.Lifetime() == 1.1, "XP overlaps a notice or a strike");
    Check(First.Position(0).X == 1010 && First.Position(0).Y == 308 && First.Lifetime() == .69,
          "Non-enemy numbers displaced a strike");
    Check(Next.Position(0).X == 1010 && Next.Position(0).Y == 308, "Expired hit still reserves space");
}
