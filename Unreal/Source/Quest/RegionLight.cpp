#include "Meadow.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"

namespace
{
// A complementary rim separates each silhouette from the horizon. The
// upward diffuse channel carries the local ground colour into the boots,
// undersides of wings and cloth without a second specular highlight.
struct LightStudy
{
    uint32 Day, Edge, Ground, Air;
    float Sun, Rim, Bounce;
    float Flame = 0;
};
LightStudy ColorKey(FIntVector Locale, const FString &Name)
{
    if (Locale.Z == 2)
        return {0xfcb579, 0x86ceff, 0xf87330, 0x7197dc, 2.42f, 4.1f, 1.35f, .65f};
    if (Locale.Z == 1)
    {
        if (Name == TEXT("Crystal Lake"))
            return {0xe1f3ff, 0x83dbff, 0x5ec2fc, 0xa9eaff, 5.7f, 4.15f, 1.55f};
        if (Name == TEXT("Misty Pond"))
            return {0xffe8ad, 0xc7efba, 0x62997e, 0x99d1b4, 4.58f, 3.3f, 1.46f};
        if (Name == TEXT("Rushing Creek"))
            return {0xffedbd, 0x99dfef, 0x69bec5, 0x87d6e4, 5.89f, 4.4f, 1.68f};
        if (Name == TEXT("Coral Shallows") || Name == TEXT("Storm Reef"))
            return {0xffdd9c, 0x8afffc, 0x46d9cb, 0x88dcec, 6.37f, 4.2f, 1.88f};
        if (Name == TEXT("Abyssal Rift"))
            return {0xd4baff, 0x952dff, 0x6974ff, 0x613fa8, 3.5f, 5.3f, 2.7f};
        if (Name == TEXT("Moonlit Bay"))
            return {0xb7d9ff, 0x80bdff, 0x5186c0, 0x6074b1, 3.27f, 5.4f, 2.3f};
        if (Name == TEXT("Serpent Cove"))
            return {0xffd998, 0x52fce5, 0x34af87, 0x72a9c7, 4.7f, 4.6f, 1.96f};
        return {0xffeadc, 0x80f8f2, 0x71bcdc, 0x97def3, 5.34f, 4.2f, 1.55f};
    }
    switch (Locale.X)
    {
    case 1:
        if (Locale.Y == 3)
            return {0x8beaf6, 0x37fff0, 0x357bc2, 0x6271b3, 3.63f, 5.48f, 1.57f};
        if (Locale.Y == 2)
            return {0xffd498, 0xffbe73, 0xaec475, 0xbacadb, 5.9f, 3.8f, .91f};
        break;
    case 2:
        return {0xceffcb, 0x8be0b9, 0x6f9d6e, 0x789bb8, 4.32f, 4.65f, .97f};
    case 3:
        return {0xffe5c7, 0xb7deff, 0x9681ab, 0x94adce, 6.24f, 4.2f, 1.12f};
    case 4:
    case 21:
    case 23:
        return {0xffdeb0, 0xb190ff, 0x9b63c2, 0x9182bf, 4.92f, 4.86f, 1.42f};
    case 5:
    case 12:
    case 13:
    case 14:
        return {0xffa468, 0xff722c, 0xff5015, 0xc57679, 5.41f, 6.52f, 3.9f, 1};
    case 6:
        return {0xe0f4ff, 0x92daff, 0x86caff, 0xb6d8fc, 6.04f, 4.8f, 2.75f};
    case 7:
    case 15:
    case 16:
        return {0xe1c2ff, 0x7ccaff, 0xb444ff, 0x9872cf, 4.87f, 5.56f, 2.02f};
    case 8:
        return {0x93f4ff, 0x4bfff6, 0x218abe, 0x5488c1, 4.28f, 4.96f, 1.9f};
    case 9:
    case 17:
        return {0xffda96, 0xffedb5, 0xca94b3, 0x95bcec, 6.8f, 4.15f, 1.1f};
    case 10:
        return {0xffdfaa, 0x71bcff, 0x577aec, 0x777fc6, 5.19f, 5.73f, 1.77f};
    case 11:
    case 18:
    case 19:
    case 20:
        return {0xffbb95, 0xff825c, 0xc65354, 0x946d96, 4.37f, 4.6f, 1.53f, .3f};
    case 22:
        return {0xffefcb, 0xffdc9c, 0xb0c9e9, 0x9fbbcc, 5.48f, 4.09f, 1.85f};
    case 24:
    case 25:
    case 26:
    case 28:
        return {0xc4c1fd, 0x9b90ff, 0x4e60e8, 0x6656a0, 4.65f, 5.24f, 2.12f};
    case 27:
        return {0xa6e1a0, 0x56fcc9, 0x509873, 0x6898ae, 4.91f, 4.27f, 1.1f};
    case 29:
        return {0xdee1eb, 0xa6dcff, 0x717994, 0x727a9f, 4.92f, 4.33f, 1.6f};
    case 30:
        return {0xffa4a2, 0xff4b67, 0xfc2c62, 0xa5477e, 5.12f, 5.9f, 2.48f, .49f};
    case 31:
    case 32:
    case 33:
    case 34:
        return {0xffcd9e, 0xff983d, 0xc4757d, 0xb06d86, 5.64f, 4.55f, 1.37f};
    case 35:
    case 36:
    case 37:
    case 38:
        return {0xdbeeff, 0x70d4ff, 0x539de5, 0x80bae6, 5.12f, 5.28f, 1.66f};
    case 39:
    case 40:
    case 41:
    case 42:
        return {0xe1b5ec, 0xd865ff, 0x9b45d3, 0x875390, 4.32f, 5.11f, 1.84f};
    case 43:
    case 44:
    case 45:
    case 46:
        return {0xead9ff, 0x81ceff, 0x897ef7, 0x9a9ad9, 5.27f, 4.88f, 1.44f};
    case 47:
    case 48:
    case 49:
    case 50:
        return {0xffe3b4, 0xffcf76, 0x72c9d1, 0x82c0e3, 6.22f, 5.3f, 1.63f};
    }
    return {0xffedce, 0xffcd99, 0xb5b46b, 0x92c3ee, 6.62f, 3.4f, .72f};
}
} // namespace

void AMeadowHUD::LightJourney(float Blend, float Door)
{
    const LightStudy A = ColorKey(FromScene, Departed), B = ColorKey(LastScene, Destination);
    auto LocalDye = [&](uint32 First, uint32 Last) {
        return FMath::Lerp(Trials::Dye(First), Trials::Dye(Last), Blend);
    };
    const float Flame = FMath::Lerp(A.Flame, B.Flame, Blend);
    const float Flicker = Flame * (.076f * FMath::Sin(Clock * 6.4f) + .04f * FMath::Sin(Clock * 12.53f) +
                                   .031f * FMath::Cos(Clock * 3.61f));
    KeyLight->SetIntensity(FMath::Lerp(A.Sun, B.Sun, Blend) + Door * .77f);
    KeyLight->SetLightColor(LocalDye(A.Day, B.Day));
    const FLinearColor Rim = LocalDye(A.Edge, B.Edge), Floor = LocalDye(A.Ground, B.Ground),
                       SkyDye = LocalDye(A.Air, B.Air);
    AirVeil->SetFogInscatteringColor(SkyDye * .86f);
    RimLight->SetLightColor(Rim);
    RimLight->SetIntensity(FMath::Lerp(A.Rim, B.Rim, Blend) * (1 + .44f * Flicker));
    BounceLight->SetLightColor(Floor);
    BounceLight->SetIntensity(FMath::Lerp(A.Bounce, B.Bounce, Blend) * (1 + Flicker));
    // The ambient cooler key keeps the face, eyes and grip readable. Do
    // not tint this as strongly as the rim or different dyes become alike.
    FaceLight->SetLightColor(FMath::Lerp(FLinearColor(.87f, .89f, 1), SkyDye, .23f));
    FillLight->SetLightColor(FMath::Lerp(FLinearColor(.46f, .64f, .95f), SkyDye, .44f));
    LaneLight->SetLightColor(FMath::Lerp(LocalDye(A.Day, B.Day), Floor, .34f));
    LaneLight->SetIntensity(3610 + 6190 * Flame * (1 + Flicker));
}
