#include "Meadow.h"

#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialRenderProxy.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace
{
// The smoke launcher fixes the camera, HUD scale and viewport. The pose,
// opponent and lighting vary, so measure coverage in independent regions.
bool Visible(const FString &Path, bool Panel)
{
    FImage Image;
    if (!FImageUtils::LoadImage(*Path, Image) || Image.Format != ERawImageFormat::BGRA8 ||
        Image.SizeX != 1600 || Image.SizeY != 900)
        return false;
    const auto Pixels = Image.AsBGRA8();
    auto PercentAt = [&](FIntRect Area, auto Matches) {
        int32 Count = 0;
        for (int Y = Area.Min.Y; Y < Area.Max.Y; ++Y)
            for (int X = Area.Min.X; X < Area.Max.X; ++X)
                Count += Matches(Y * Image.SizeX + X);
        return 100. * Count / Area.Area();
    };
    auto Percent = [&](FIntRect Area, auto Matches) {
        return PercentAt(Area, [&](int32 I) { return Matches(Pixels[I]); });
    };
    auto Red = [](FColor C) { return C.R > C.G + 35 && C.R > C.B + 50; };
    if (Panel)
    {
        const double Combat = Percent({60, 240, 375, 295}, Red);
        const double Card = Percent({915, 180, 1540, 765}, [](FColor C) { return C.B > C.R + 12 && C.B < 80; });
        const double Medal = Percent({1010, 200, 1410, 460}, [](FColor C) { return C.R > 140 && C.R > C.B + 28; });
        UE_LOG(LogTemp, Display, TEXT("Quest Achievements coverage Combat %.2f card %.2f medal %.2f"), Combat, Card, Medal);
        return Combat > 45 && Card > 55 && Medal > 4;
    }
    const FIntRect Hero(480, 290, 700, 630);
    const double Armour = Percent(Hero, [](FColor C) {
        return C.R > 145 && C.G > 130 && C.B > 130 && FMath::Max3(C.R, C.G, C.B) - FMath::Min3(C.R, C.G, C.B) < 45;
    });
    const double Hair = Percent(Hero, Red);
    const double Grass = Percent({730, 390, 1060, 545}, [](FColor C) { return C.G > C.B + 27 && C.G > C.R - 15; });
    // The temporary texture is still green. On the clear hill left of the hero,
    // count alternating corners at the projected size of its checker pattern.
    const double Checks = PercentAt({447, 347, 541, 413}, [&](int32 I) {
        const int J = I + 9 * Image.SizeX;
        const int A = Pixels[I].G, B = Pixels[I + 15].G;
        const int C = Pixels[J].G, D = Pixels[J + 15].G;
        return FMath::Min(A, D) > FMath::Max(B, C) + 12 || FMath::Min(B, C) > FMath::Max(A, D) + 12;
    });
    UE_LOG(LogTemp, Display, TEXT("Quest field coverage armour %.2f hair %.2f grass %.2f checkerboard %.2f"), Armour, Hair, Grass, Checks);
    return Armour > 5 && Hair > .45 && Grass > 30 && Checks < 5;
}
}

// Hold the input script immediately before each capture. The world and
// rendering keep ticking, without repeating any of the F2/A/Escape events.
bool AMeadowHUD::AdvanceSmoke()
{
    ++SmokeTicks;
    const bool Panel = ReviewFrame == 96;
    if (!Panel && ReviewFrame != 44)
        return true;

    const double Now = FPlatformTime::Seconds();
    const bool First = SmokeDeadline == 0;
    if (First)
        SmokeDeadline = Now + 120;
    if (Now >= SmokeDeadline)
    {
        UE_LOG(LogTemp, Error, TEXT("Quest smoke timed out at step %d waiting for materials or screenshot %s"),
               ReviewFrame, *SmokePath);
        FPlatformMisc::RequestExit(false);
        return false;
    }
    if (!SmokePath.IsEmpty())
    {
        // GameViewportClient saves synchronously before resetting the request.
        if (FScreenshotRequest::IsScreenshotRequested())
            return false;
        if (!Visible(SmokePath, Panel))
        {
            UE_LOG(LogTemp, Error, TEXT("Quest missing or incorrect smoke image %s"), *SmokePath);
            FPlatformMisc::RequestExit(false);
            return false;
        }
        UE_LOG(LogTemp, Display, TEXT("Quest verified %s at tick %d"), *SmokePath, SmokeTicks);
        SmokePath.Reset();
        SmokeDeadline = 0;
        return true;
    }

    if (!SmokeFallback.IsValid())
    {
        const auto Level = GetWorld()->GetFeatureLevel();
        TArray<const FMaterialRenderProxy *> Proxies;
        TArray<FString> Names;
        // HeroRig is the hidden attachment rig. Probe the visible suit and face.
        UMeshComponent *Parts[] = {Mannequin, HeroHead, GroundPart, BeastRig};
        for (UMeshComponent *Part : Parts)
        {
            // An encounter can be streaming or between opponents.
            if (Part && Part == BeastRig.Get() && !BeastRig->GetSkinnedAsset())
                continue;
            const int Slots = !Part ? 0 : Part == GroundPart.Get() ? 1 : Part->GetNumMaterials();
            if (!Slots)
            {
                UE_LOG(LogTemp, Error, TEXT("Quest missing smoke mesh or slots: %s"), *GetNameSafe(Part));
                FPlatformMisc::RequestExit(false);
                return false;
            }
            for (int Slot = 0; Slot < Slots; ++Slot)
            {
                UMaterialInterface *Bound = Part->GetMaterial(Slot);
                UMaterial *Base = Bound ? Bound->GetMaterial() : nullptr;
                if (!Base || !Bound->GetRenderProxy() ||
                    (Part == Mannequin.Get() && Slot == 0 &&
                     !Bound->GetPathName().Equals(TEXT("/Game/Rowan/Heads/MI_Manny_Collar01.MI_Manny_Collar01"))) ||
                    (Part == HeroHead.Get() && (!HeroHead->GetSkinnedAsset()->GetMaterials().IsValidIndex(Slot) ||
                     Bound != HeroHead->GetSkinnedAsset()->GetMaterials()[Slot].MaterialInterface)) ||
                    (Part == GroundPart.Get() && Bound != LandscapeSurface.Get()) ||
                    Base == UMaterial::GetDefaultMaterial(MD_Surface))
                {
                    UE_LOG(LogTemp, Error, TEXT("Quest invalid smoke binding %s slot %d: %s parent %s"),
                           *Part->GetName(), Slot, *GetPathNameSafe(Bound), *GetPathNameSafe(Base));
                    FPlatformMisc::RequestExit(false);
                    return false;
                }
                Proxies.Add(Bound->GetRenderProxy());
                Names.Add(Base->GetPathName());
                if (First)
                    UE_LOG(LogTemp, Display, TEXT("Quest smoke tick %d %s slot %d bound %s parent %s feature %d pending assets %d"),
                           SmokeTicks, *Part->GetName(), Slot, *Bound->GetPathName(), *Names.Last(), int(Level),
                           FAssetCompilingManager::Get().GetNumRemainingAssets());
            }
        }
        TPromise<FString> Result;
        SmokeFallback = Result.GetFuture();
        ENQUEUE_RENDER_COMMAND(QuestCheckMaterials)(
            [Level, Proxies, Names, Result = MoveTemp(Result)](FRHICommandListImmediate &) mutable {
                FString Missing;
                for (int I = 0; I < Proxies.Num(); ++I)
                {
                    const FMaterialRenderProxy *Fallback = nullptr;
                    Proxies[I]->GetMaterialWithFallback(Level, Fallback);
                    if (Fallback)
                        Missing += Names[I] + TEXT(" ");
                }
                Result.SetValue(MoveTemp(Missing));
            });
        return false;
    }
    if (!SmokeFallback.IsReady())
        return false;
    const FString Missing = SmokeFallback.Get();
    SmokeFallback = {};
    if (!Missing.IsEmpty())
    {
        if (SmokeTicks < 50 || SmokeTicks % 120 < 3)
            UE_LOG(LogTemp, Display, TEXT("Quest waiting for render fallback to clear: %s"), *Missing);
        return false;
    }
    const FString Folder = FPlatformMisc::GetEnvironmentVariable(TEXT("QUEST_SMOKE_DIR"));
    SmokePath = Folder / (Panel ? TEXT("Live-Panel.png") : TEXT("Live-Field.png"));
    if (Folder.IsEmpty() || FPaths::FileExists(SmokePath))
    {
        UE_LOG(LogTemp, Error, TEXT("Quest needs a fresh smoke path: %s"), *SmokePath);
        FPlatformMisc::RequestExit(false);
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("Quest requesting %s at tick %d without fallback"), *SmokePath, SmokeTicks);
    FScreenshotRequest::RequestScreenshot(SmokePath, false, false);
    return false;
}
#endif
