#!/usr/bin/env python3
"""Install the verified UE 5.9 XeSS source adapter and its unmodified SDK inside this checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
import zipfile

import host

ROOT = Path(__file__).resolve().parents[1]
SHA256 = "21dce073872a87569b375204a1ccf5670fff8ce78f717f072f138ea396e18968"
NOTICES = ("LICENSE.txt", "xess-sdk-license.txt", "xess-sdk-third-party-programs.txt")
HEADER = '#include "../../../../../Source/Quest/QuestXeSS.h"'


def edit(path, changes):
    text = path.read_text(encoding="utf-8-sig")
    for old, new in changes:
        if text.count(old) != 1:
            raise ValueError(f"Unexpected adapter source in {path.name} near {old}")
        text = text.replace(old, new)
    path.write_text(text, encoding="utf-8")


def adapt(plugin):
    # UE glue is MIT licensed. Let Quest observe the quality ratios queried
    # by the view extension and the real result of each SDK submission.
    # The global pre-pass shaders are registered even with -XeSSDisabled.
    # This module only maps their source path. Keep SDK startup disabled.
    startup = "void OnStartupModule() override;"
    edit(plugin / "Source/XeSSPrePass/Private/XeSSPrePassModule.h", [
        (startup, startup + "\n\tvoid OnDisabledCommandlineOption() override { OnStartupModule(); }"),
    ])
    private = plugin / "Source/XeSS/Private"
    register = "XeSSUpscalerViewExtension = FSceneViewExtensions::NewExtension<FXeSSUpscalerViewExtension>(XeSSUpscaler.Get());"
    remove = "XeSSUpscalerViewExtension = nullptr;"
    edit(private / "XeSSModule.cpp", [
        ('#include "XeSSUtil.h"', '#include "XeSSUtil.h"\n' + HEADER + '\nFQuestXeSS GQuestXeSS;'),
        (register, register + """
    for (int I = 0; I < int(UE_ARRAY_COUNT(GQuestXeSS.Fractions)); ++I)
        GQuestXeSS.Fractions[I] = XeSSRHI->GetOptimalResolutionFraction(XeSS::ToXeSSQualitySetting(I));
    UE_LOG(LogTemp, Display, TEXT("Quest XeSS ratios %f %f %f %f %f %f %f"),
        GQuestXeSS.Fractions[0], GQuestXeSS.Fractions[1], GQuestXeSS.Fractions[2], GQuestXeSS.Fractions[3],
        GQuestXeSS.Fractions[4], GQuestXeSS.Fractions[5], GQuestXeSS.Fractions[6]);
    IModularFeatures::Get().RegisterModularFeature(FQuestXeSS::Name(), &GQuestXeSS);"""),
        (remove, """if (XeSSUpscalerViewExtension)
        IModularFeatures::Get().UnregisterModularFeature(FQuestXeSS::Name(), &GQuestXeSS);
    """ + remove),
    ])
    execute = "LocalXeSSRHI->RHIExecuteXeSS(ExecArgsXeSS, Cmd, XeSSState->GetXeSSContext());"
    edit(private / "XeSSUpscaler.cpp", [
        ('#include "XeSSUpscaler.h"', '#include "XeSSUpscaler.h"\n' + HEADER + '\nextern FQuestXeSS GQuestXeSS;'),
        ("[LocalXeSSRHI, ExecArgsXeSS, XeSSState]", "[LocalXeSSRHI, ExecArgsXeSS, XeSSState, InitArgsXeSS]"),
        ('UE_LOG(LogXeSSUpscaler, Warning, TEXT("Failed to initialize XeSS,',
         """GQuestXeSS.Record(false, InitArgsXeSS.QualitySetting, {}, {}, true);
                        UE_LOG(LogXeSSUpscaler, Warning, TEXT("Failed to initialize XeSS,"""),
        (execute, """const auto Size = ExecArgsXeSS.SrcViewRect.Size();
                    const auto& Min = XeSSState->QuestMin;
                    const auto& Max = XeSSState->QuestMax;
                    if (!XeSSState->QuestReady || uint32(Size.X) < Min.x || uint32(Size.X) > Max.x ||
                        uint32(Size.Y) < Min.y || uint32(Size.Y) > Max.y)
                    {
                        GQuestXeSS.Record(false, InitArgsXeSS.QualitySetting, Size, {}, false);
                        return;
                    }
                    auto QuestResult = """ + execute + """
                    XeSSState->QuestReady = XESS_SUCCEEDED(QuestResult);
                    GQuestXeSS.Record(XeSSState->QuestReady, InitArgsXeSS.QualitySetting,
                        ExecArgsXeSS.SrcViewRect.Size(), ExecArgsXeSS.DstViewRect.Size(), ExecArgsXeSS.bCameraCut != 0);"""),
    ])
    # Query the real output dimensions on the same RHI queue and context as
    # the SDK calls. The adapter's nominal fraction table uses a square view.
    destructor = "virtual ~FXeSSState();"
    edit(private.parent / "Public/XeSSRHI.h", [
        (destructor, destructor + """
    bool QuestReady = false;
    xess_2d_t QuestMin{}, QuestMax{};
    xess_result_t QuestLimits(const FXeSSInitArguments& Args);"""),
    ])
    definition = "FXeSSState::~FXeSSState()"
    edit(private / "XeSSRHI.cpp", [
        (definition, """xess_result_t FXeSSState::QuestLimits(const FXeSSInitArguments& Args)
{
    QuestReady = false;
    xess_2d_t Size{uint32(Args.OutputWidth), uint32(Args.OutputHeight)}, Optimal{};
    const auto Result = XeSSSDKWrapper->xessGetOptimalInputResolution(
        XeSSContext, &Size, XeSS::ToXeSSQualitySetting(Args.QualitySetting), &Optimal, &QuestMin, &QuestMax);
    if (XESS_SUCCEEDED(Result))
        UE_LOG(LogTemp, Display, TEXT("Quest XeSS limits %d %u %u %u %u %u %u %u %u"),
            int(Args.QualitySetting), Size.x, Size.y, Optimal.x, Optimal.y, QuestMin.x, QuestMin.y,
            QuestMax.x, QuestMax.y);
    return Result;
}

""" + definition),
    ])
    init = "LocalXeSSRHI->RHIInitializeXeSS(InitArgsXeSS, XeSSState->GetXeSSContext());"
    stats = "LocalXeSSRHI->UpdateXeSSMemoryStats("
    edit(private / "XeSSUpscaler.cpp", [
        (init, """XeSSState->QuestLimits(InitArgsXeSS);
                        if (XESS_SUCCEEDED(Result))
                            Result = """ + init),
        (stats, "XeSSState->QuestReady = true;\n                            " + stats),
    ])
    stage = "\n".join(f'            RuntimeDependencies.Add("$(PluginDir)/Licenses/{name}", StagedFileType.NonUFS);'
                      for name in NOTICES)
    edit(plugin / "Source/XeSSSDK/XeSSSDK.Build.cs", [
        ("PublicIncludePaths.Add(XeSSIncPath);", "PublicIncludePaths.Add(XeSSIncPath);\n" + stage),
    ])


def install(archive, root=ROOT, frames=False):
    destination = root / "Plugins/XeSS"
    if destination.exists() or destination.is_symlink():
        raise FileExistsError(f"Will not replace {destination}")
    if destination.parent.resolve() != destination.parent or (root / "Saved").resolve() != root / "Saved":
        raise ValueError("Use local Plugins and Saved directories")
    with archive.open("rb") as source:
        digest = hashlib.sha256()
        for part in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(part)
        if digest.hexdigest() != SHA256:
            raise ValueError("Expected Intel's XeSS_UE5.9_Plugin_v3.2.2.zip")
        source.seek(0)
        with zipfile.ZipFile(source) as package:
            descriptor = json.loads(package.read("XeSS.uplugin"))
            if descriptor["EngineVersion"] != "5.9.0" or descriptor["IsBetaVersion"]:
                raise ValueError("Unsupported XeSS adapter")
            # A separate opt-in keeps the SR-only build independent.
            wanted = ("XeSS", "XeFG", "XeLL") if frames else ("XeSS",)
            descriptor["Modules"] = [m for m in descriptor["Modules"] if m["Name"].startswith(wanted)]
            descriptor.update(EnabledByDefault=True, Installed=False, SupportedTargetPlatforms=["Win64"])
            (root / "Saved").mkdir(exist_ok=True)
            with tempfile.TemporaryDirectory(prefix="XeSS-", dir=root / "Saved") as folder:
                stage = Path(folder) / "XeSS"
                for name in package.namelist():
                    if name.startswith(("Binaries/ThirdParty/", *("Source/" + p for p in wanted), "Licenses/", "Content/",
                                        "Shaders/", "Resources/")):
                        package.extract(name, stage)
                (stage / "XeSS.uplugin").write_text(json.dumps(descriptor, indent=4), encoding="utf-8")
                adapt(stage)
                if frames:
                    from install_xefg import adapt_frames
                    adapt_frames(stage)
                destination.parent.mkdir(exist_ok=True)
                stage.rename(destination)
    print("Installed", destination)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--frames", action="store_true", help="also build the optional XeFG and XeLL adapter")
    args = parser.parse_args()
    if not host.WINDOWS:
        parser.error("XeSS integration requires Win64")
    install(args.archive, frames=args.frames)
