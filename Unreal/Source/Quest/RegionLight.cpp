#include "Meadow.h"
#include "Preferences.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "HAL/IConsoleManager.h"
#include "RenderUtils.h"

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
    // The veil always starts beyond the fighters. Distant shapes in
    // smoke or mist recede earlier than silhouettes in clear night air.
    float Density = .162f, Opacity = .47f;
};
LightStudy ColorKey(FIntVector Locale, const FString &Name)
{
    if (Locale.Z == 2)
        return {0xfcb579, 0x86ceff, 0xf87330, 0x7197dc, 2.42f, 4.1f, 1.35f, .65f, .21f, .54f};
    if (Locale.Z == 1)
    {
        if (Name == TEXT("Crystal Lake"))
            return {0xe1f3ff, 0x83dbff, 0x5ec2fc, 0xa9eaff, 5.7f, 4.15f, 1.55f, 0, .144f, .42f};
        if (Name == TEXT("Misty Pond"))
            return {0xffe8ad, 0xc7efba, 0x62997e, 0xabcdb8, 4.58f, 3.3f, 1.46f, 0, .28f, .68f};
        if (Name == TEXT("Rushing Creek"))
            return {0xffedbd, 0x99dfef, 0x69bec5, 0x87d6e4, 5.89f, 4.4f, 1.68f};
        if (Name == TEXT("Coral Shallows") || Name == TEXT("Storm Reef"))
            return {0xffe2a7, 0x9ee5ed, 0x59cfbc, 0x8accdc, 6.37f, 4.2f, 1.66f, 0, .146f, .41f};
        if (Name == TEXT("Abyssal Rift"))
            return {0xd4baff, 0x952dff, 0x6974ff, 0x613fa8, 3.5f, 5.3f, 2.7f, 0, .133f, .38f};
        if (Name == TEXT("Moonlit Bay"))
            return {0xb7d9ff, 0x80bdff, 0x5186c0, 0x526899, 3.27f, 5.4f, 2.3f, 0, .124f, .35f};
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
        return {0xceffcb, 0x8be0b9, 0x6f9d6e, 0x719ab2, 4.32f, 4.65f, .97f, 0, .226f, .57f};
    case 3:
        return {0xffe5c7, 0xb7deff, 0x9681ab, 0x91aac8, 6.24f, 4.2f, 1.12f, 0, .184f, .53f};
    case 4:
    case 21:
    case 23:
        return {0xffdeb0, 0xb190ff, 0x9b63c2, 0x9182bf, 4.92f, 4.86f, 1.42f};
    case 5:
    case 12:
    case 13:
    case 14:
        return {0xffb177, 0xffc8a1, 0xf7602a, 0xb16b82, 5.23f, 5.87f, 3.36f, .87f, .218f, .56f};
    case 6:
        return {0xe0f4ff, 0x92daff, 0x86caff, 0xb6d8fc, 6.04f, 4.8f, 2.75f};
    case 7:
    case 15:
    case 16:
        return {0xe6cbff, 0x91e3ff, 0xab60f2, 0x8f79c1, 4.96f, 5.74f, 1.85f, 0, .203f, .54f};
    case 8:
        return {0x93f4ff, 0x4bfff6, 0x218abe, 0x5488c1, 4.28f, 4.96f, 1.9f, 0, .232f, .63f};
    case 9:
    case 17:
        return {0xffda96, 0xffedb5, 0xca94b3, 0x95bcec, 6.8f, 4.15f, 1.1f};
    case 10:
        return {0xffdfaa, 0x71bcff, 0x577aec, 0x777fc6, 5.19f, 5.73f, 1.77f};
    case 11:
    case 18:
    case 19:
        return {0xffbb95, 0xff9a73, 0xc65354, 0x946d96, 4.37f, 4.6f, 1.53f, .3f};
    case 20:
        return {0xffc298, 0xb7c4ff, 0xb35d83, 0x814e96, 4.55f, 5.37f, 1.66f, .18f, .185f, .46f};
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
        return {0xffb3a6, 0xffa5b8, 0xf83861, 0x924672, 5.12f, 5.49f, 2.25f, .42f, .151f, .43f};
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
        return {0xffe4bb, 0xffda94, 0x72bec5, 0x84b7d8, 6.22f, 5.04f, 1.63f, 0, .135f, .38f};
    }
    return {0xffedce, 0xffcd99, 0xb5b46b, 0x92c3ee, 6.62f, 3.4f, .72f};
}
} // namespace

Arrival::Soil Arrival::Ground(FIntVector Place, const FString &Name)
{
    const LightStudy Here = ColorKey(Place, Name);
    const FLinearColor Floor = Trials::Dye(Here.Ground), Air = Trials::Dye(Here.Air);
    // Trodden earth, with a breath of the color that the land throws back.
    const FLinearColor Earth = FMath::Lerp(FLinearColor(.36f, .27f, .19f), FMath::Lerp(Floor, Air, .5f), .42f);
    return {Earth * .62f, Trials::Dye(Here.Day), Trials::Dye(Here.Edge), Here.Flame, Place.X == 8 || Place.X == 24};
}

void AMeadowHUD::LightJourney(float Blend, float Door)
{
    const LightStudy A = ColorKey(FromScene, Departed), B = ColorKey(LastScene, Destination);
    auto LocalDye = [&](uint32 First, uint32 Last) {
        return FMath::Lerp(Trials::Dye(First), Trials::Dye(Last), Blend);
    };
    const float Flame = FMath::Lerp(A.Flame, B.Flame, Blend);
    const float Flicker = QuestPreferences::ReducedMotion() ? 0.f : Flame * (.076f * FMath::Sin(Clock * 6.4f) + .04f * FMath::Sin(Clock * 12.53f) +
                                   .031f * FMath::Cos(Clock * 3.61f));
    KeyLight->SetIntensity(FMath::Lerp(A.Sun, B.Sun, Blend) + Door * .77f);
    KeyLight->SetLightColor(LocalDye(A.Day, B.Day));
    const FLinearColor Rim = LocalDye(A.Edge, B.Edge), Floor = LocalDye(A.Ground, B.Ground),
                       SkyDye = LocalDye(A.Air, B.Air);
    AirVeil->SetFogInscatteringColor(SkyDye * .86f);
    AirVeil->SetFogDensity(FMath::Lerp(A.Density, B.Density, Blend));
    AirVeil->SetFogMaxOpacity(FMath::Lerp(A.Opacity, B.Opacity, Blend));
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
    BounceLights();
}

// Real bounce light: rays carry the colour of whatever they strike, seen or
// not, back into the shade. They replace two lights that used to imitate it.
// A machine or a setting without rays keeps the imitation.
void AMeadowHUD::BounceLights()
{
    static const auto *Wanted = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing"));
    static const auto *GI = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
    const bool Rays = GI && GI->GetInt() == EDynamicGlobalIlluminationMethod::Lumen &&
                      Wanted && Wanted->GetBool() && IsRayTracingEnabled();
    // The Haven map has a day of its own, whatever sky hangs over the road.
    // This runs after DeepScene hides the road lights, even underground.
    FillLight->SetVisibility(!AtDeep && (!Rays || (HomeLight && HomeLight->IsVisible())));
    BounceLight->SetVisibility(!AtDeep && !Rays);
    Sky->SetIntensity(Rays ? 1.45f : .70f);
    KeyLight->SetIndirectLightingIntensity(Rays ? 6.f : 1.f);
    TInlineComponentArray<UPointLightComponent *> Glows(Stage);
    for (auto *Glow : Glows)
        Glow->SetIndirectLightingIntensity(Rays ? 4.f : 1.f);
}
