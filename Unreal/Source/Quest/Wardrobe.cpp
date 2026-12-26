#include "Wardrobe.h"
#include "Descent.h"
#include "Misc/Crc.h"
#include "Preferences.h"

namespace Wardrobe
{
namespace
{
constexpr int Dyes = 6;
struct FClass
{
    const TCHAR *Name;
    uint32 Cloth[Dyes];
    uint8 Shaded; // Which of the four faces have dark skin, as bits.
};
// No gold and no copper: those are the marks of an Elite and an Uncommon person.
const FClass Classes[] = {
    {TEXT("Vanguard"), {0xa52a2b, 0x2f4a78, 0x1f6068, 0xc9bda2, 0x6b6a35, 0x6a3350}, 0b1010},
    {TEXT("Scout"), {0xc9b58b, 0x7a3038, 0x54402f, 0x4f6a82, 0x7a6a9a, 0x45424c}, 0b0010},
    {TEXT("Arcanist"), {0x6d49ac, 0x7a2f5e, 0x2c3a7c, 0x1f6a70, 0xb3a6cf, 0x2e2a40}, 0b1010},
    {TEXT("Medic"), {0x4d7a5d, 0x4f74a3, 0x2a6a72, 0xb56a52, 0x7c5a8e, 0x4a4652}, 0b1001},
    {TEXT("Saboteur"), {0x7d4a2c, 0x5f6a38, 0x4f6675, 0x9a9080, 0x3a3540, 0x6e2a2a}, 0b1010},
};
const uint32 Fair[] = {0x241c24, 0x4a2c20, 0x74452a, 0x8a3820, 0xc4602a, 0xd8a850, 0xa3a6b8}, Dark[] = {0x241c24, 0x4a2c20, 0x74452a, 0xa3a6b8};
struct FChoice
{
    FString Role, Name;
    int Id = 0, Face = 0, Hair = 0, Cloth = 0;
    bool Here = false;
};
TArray<FChoice> Chosen;
FString Owner; // The company that they belong to.

// Two people may have the same name. Quest's numbers tell them apart, but whoever is hired gets a new one.
FChoice *Known(const FJsonObject &Who, bool Anew)
{
    const FString Role = Who.GetStringField(TEXT("archetype")), Name = Who.GetStringField(TEXT("name"));
    const int Id = Who.GetIntegerField(TEXT("id"));
    return Chosen.FindByPredicate([&](const FChoice &One) { return One.Role == Role && One.Name == Name && (Anew ? !One.Here : One.Id == Id); });
}
const FClass *Find(const FString &Role)
{
    for (const auto &One : Classes)
        if (Role == One.Name)
            return &One;
    return nullptr;
}
bool Darker(const FClass &Class, int Face)
{
    return Class.Shaded >> Face & 1;
}
int Hairs(const FClass &Class, int Face)
{
    return Darker(Class, Face) ? UE_ARRAY_COUNT(Dark) : UE_ARRAY_COUNT(Fair);
}
// The first free one after the place that the name asks for. If none is free, the one with the fewest wearers.
int Pick(uint32 Wish, int Count, TFunctionRef<int(int)> Wearers)
{
    int Best = int(Wish % Count);
    for (int I = 1, Least = Wearers(Best); I < Count && Least; ++I)
        if (const int Next = int((Wish + I) % Count), Many = Wearers(Next); Many < Least)
        {
            Best = Next;
            Least = Many;
        }
    return Best;
}
} // namespace

void Choose(const FJsonObject &World)
{
    // This computer keeps what everybody chose. Without that they would choose in another order after a start.
    if (const FString Company = Trials::Company(World) + TEXT(".dress"); Company != Owner)
    {
        Owner = Company;
        Chosen.Reset();
        for (const FString &Line : QuestPreferences::Remembered(Owner))
        {
            TArray<FString> Parts;
            if (Line.ParseIntoArray(Parts, TEXT("/"), false) != 6)
                continue;
            FChoice One{Parts[0], Parts[1], FCString::Atoi(*Parts[2]), FCString::Atoi(*Parts[3]), FCString::Atoi(*Parts[4]), FCString::Atoi(*Parts[5])};
            if (const auto *Class = Find(One.Role); Class && One.Face == Trials::Face(One.Name) && One.Hair >= 0 && One.Hair < Hairs(*Class, One.Face) && One.Cloth >= 0 && One.Cloth < Dyes)
                Chosen.Add(One);
        }
    }
    // Those who joined first choose first.
    TArray<const FJsonObject *> People, New;
    const auto &Mercs = World.GetArrayField(TEXT("mercs"));
    for (const int I : Trials::Standing(Mercs))
        People.Add(Mercs[I]->AsObject().Get());
    for (const TCHAR *Others : {TEXT("missing"), TEXT("recruits")})
        for (const auto &Value : World.GetArrayField(Others))
            People.Add(Value->AsObject().Get());
    for (auto &One : Chosen)
        One.Here = false;
    for (const auto *Who : People)
        if (auto *Old = Known(*Who, false))
            Old->Here = true;
        else
            New.Add(Who);
    if (New.IsEmpty())
        return;
    // Whoever was on offer a moment ago and has another number now has been hired.
    New.RemoveAll([](const FJsonObject *Who) {
        auto *Old = Known(*Who, true);
        if (Old)
        {
            Old->Id = Who->GetIntegerField(TEXT("id"));
            Old->Here = true;
        }
        return Old != nullptr;
    });
    Chosen.RemoveAll([](const FChoice &One) { return !One.Here; });
    for (const auto *Who : New)
    {
        FChoice One{Who->GetStringField(TEXT("archetype")), Who->GetStringField(TEXT("name")), Who->GetIntegerField(TEXT("id"))};
        One.Face = Trials::Face(One.Name);
        One.Here = true;
        const auto *Class = Find(One.Role);
        if (!Class)
            continue;
        const uint32 Wish = FCrc::StrCrc32(*(One.Role + TEXT("/") + One.Name));
        auto Count = [&One](TFunctionRef<bool(const FChoice &)> Same) {
            int Sum = 0;
            for (const auto &Other : Chosen)
                Sum += Other.Role == One.Role && Same(Other);
            return Sum;
        };
        One.Cloth = Pick(Wish, Dyes, [&](int I) { return Count([&](const FChoice &Other) { return Other.Cloth == I; }); });
        One.Hair = Pick(Wish >> 8, Hairs(*Class, One.Face), [&](int I) { return Count([&](const FChoice &Other) { return Other.Face == One.Face && Other.Hair == I; }); });
        Chosen.Add(One);
    }
    TArray<FString> Lines;
    for (const auto &One : Chosen)
        Lines.Add(FString::Printf(TEXT("%s/%s/%d/%d/%d/%d"), *One.Role, *One.Name, One.Id, One.Face, One.Hair, One.Cloth));
    QuestPreferences::Rewrite(Owner, Lines);
}

// Better cloth takes the dye better, as it does with the color of the class.
uint32 Steeped(uint32 Dye, const FString &Grade)
{
    const float Rich = Grade == TEXT("Common") ? .66f : Grade == TEXT("Uncommon") ? .88f : Grade == TEXT("Elite") ? 1.12f : 1.f;
    const FLinearColor Color = FLinearColor::FromSRGBColor(FColor(Dye >> 16, Dye >> 8, Dye, 255));
    const float Gray = Color.GetLuminance();
    const FColor Out = FMath::Lerp(FLinearColor(Gray, Gray, Gray), Color, Rich).GetClamped().ToFColorSRGB();
    return Out.R << 16 | Out.G << 8 | Out.B;
}

FOwn Of(const FJsonObject &Who)
{
    const FString Grade = Who.GetStringField(TEXT("quality"));
    const auto *One = Known(Who, false);
    const auto *Class = Find(Who.GetStringField(TEXT("archetype")));
    if (!One || !Class)
        return Class ? FOwn{Fair[0], Steeped(Class->Cloth[0], Grade)} : FOwn();
    return {Darker(*Class, One->Face) ? Dark[One->Hair] : Fair[One->Hair], Steeped(Class->Cloth[One->Cloth], Grade)};
}
} // namespace Wardrobe
