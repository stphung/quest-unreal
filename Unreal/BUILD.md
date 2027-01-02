# Building Act I from source

A Mac and a Windows PC build the game with the same commands. Start in the root of `quest-unreal` with the editor closed. Both need Unreal Engine 5.9, Rust and Cargo, Python 3.9 or newer and Blender 5.3.1. A Mac also needs Xcode with Metal. A PC needs [the tools below](#set-up-a-windows-pc). Use [the shallow clone instructions](../README.md#get-the-project) on a new machine. On the first build Cargo may need to download dependencies.

```sh
make setup
python3 -B Unreal/Tools/check_project.py
./Unreal/play.sh --build
python3 -B Unreal/Tools/check_project.py --built
./Unreal/play.sh --check
```

The first check reads only tracked inputs and the pinned Quest rules. The launcher builds the Rust library and QuestEditor, then prepares all playable art. `--build` finishes before any hero is loaded. `--built` verifies all cached hashes. `--check` runs the editor game offscreen with disposable data. Run `./Unreal/play.sh` to play. To make a game that opens without the editor, follow [the release guide](RELEASING.md).

## Set up a Mac

- Check `git --version`, `make --version`, `python3 --version` and `clang++ --version`. Use `xcode-select --install` for missing command line tools. Install Python 3.9 or newer and [rustup](https://rustup.rs/) if absent. Install the pinned toolchain with `rustup toolchain install` from the repository root.
- For editor builds, install full Xcode and select it in Xcode’s Locations settings. Check `xcodebuild -version` and `xcodebuild -showComponent MetalToolchain`. If Metal is missing, run `xcodebuild -downloadComponent MetalToolchain`.
- Install UE 5.9 with Templates and Feature Packs from the Epic Games Launcher and [Blender 5.3.1](https://www.blender.org/download/previous-versions/). Check `make doctor` again. FFmpeg and FFprobe are optional for movies and recordings.
- After the [build](#building-act-i-from-source), [connect the editor](#use-unreal-mcp).

## Set up Ubuntu

The Linux editor path is experimental. The core checks run without Unreal or Blender. Packaging and rendering the standalone finale still require a Mac or Windows PC.

### Reuse an existing installation

Start in the repository root in Bash. Run `make setup` in each new worktree and check what it finds. The launcher looks for Unreal Engine 5.9 in `~/UE_5.9` and Blender 5.3.1 on `PATH`, including Snap. If either lives elsewhere, set `UE_ROOT` to the directory containing `Engine` or `BLENDER` to the full executable path. Keep both programs outside the worktree.

### Prepare a new machine

Install the missing dependencies. Clang compiles the scene checks. FFmpeg and FFprobe are optional for recordings.

```bash
sudo apt-get update
sudo apt-get install build-essential clang git gh python3 nodejs curl wget unzip pkg-config vulkan-tools
```

Install [rustup](https://rustup.rs/) if needed. Run `rustup toolchain install` from the repository root to get the compiler, rustfmt and Clippy in `rust-toolchain.toml`. Run `make setup` and then `make check`. Resolve any failures before starting the editor build.

For the editor, check `vulkaninfo --summary` for the physical GPU. Install [Blender 5.3.1](https://www.blender.org/download/previous-versions/) and check `blender --background --version`. Ask the user to sign in to [Epic's Linux downloads](https://www.unrealengine.com/en-US/linux) and save the precompiled 5.9 Linux ZIP to `~/Downloads`. The 5.9.0 ZIP and extracted engine together need about 123 GiB, plus space for builds and caches. A terminal with a fresh signed URL can download it without putting the URL in shell history. Resume only the same archive.

```bash
mkdir -p ~/Downloads
archive=~/Downloads/Linux_Unreal_Engine_5.9.0.zip
read -rsp 'Epic download URL: ' url && echo
printf '%s\n' "$url" | wget -q --show-progress -c -O "$archive" -i -
unset url
```

After the download completes, extract it once into a new directory as your normal user. If the directory already exists, inspect it before proceeding.

```bash
mkdir ~/UE_5.9 && unzip -q ~/Downloads/Linux_Unreal_Engine_5.9.0.zip -d ~/UE_5.9
make doctor
./Unreal/play.sh --build
python3 -B Unreal/Tools/check_project.py --built
make check-engine
```

The 5.9.0 archive includes Unreal's own C++ toolchain. On Ubuntu 26.04.1, UE 5.9.0 CL 61469031 used v26 Clang 20.1.8 with Blender 5.3.1 and Vulkan SM6 on a GeForce RTX 3070. Verify the SDK without installing updates with `"${UE_ROOT:-$HOME/UE_5.9}/Engine/Build/BatchFiles/RunUAT.sh" Turnkey -command=VerifySdk -platform=Linux -unattended -NoCompile`. Check the actual adapter and shader platform in `Saved/Checks/play.log`. The first build generates the missing art. The editor checks run offscreen with disposable heroes. Inspect `Unreal/Saved/Checks` and `Unreal/Saved/Screenshots/LinuxEditor`. A skipped check still needs verification. The shared art cache defaults to `~/.cache/QuestUnreal/Art` and respects `XDG_CACHE_HOME`.

Linux editor checks use disposable homes in `Unreal/Saved/Checks` and keep Zen derived data in `Unreal/Saved/Zen` across checks. Leave at least 10 GiB free for editor scratch space and Zen. Checks use the launcher’s shared art cache even when their home directory is temporary. For a cold comparison, use a new empty Zen directory for the first `make smoke` and reuse it for the warm run. Keep both runs’ logs and images private. Compare the [capture and controller results](PLAYTEST.md#build-and-smoke-test) before retrying. Vulkan can report unfreed buffers at shutdown even on exit 0. Preserve these warnings with the process status. To use another disk, set `UE_ZenDataPath` to a dedicated cache directory and `TMPDIR` to an existing temporary directory. Use separate cache directories for concurrent worktrees.

## Set up a Windows PC

Install Unreal Engine 5.9 from the Epic Games Launcher. Then run these in PowerShell and approve the prompts:

```powershell
winget install --exact --id Git.Git
winget install --exact --id Python.Python.3.13
winget install --exact --id Rustlang.Rustup
winget install --exact --id OpenJS.NodeJS.LTS
winget install --exact --id ezwinports.make
winget install --exact --id GitHub.cli
winget install --exact --id BlenderFoundation.Blender --version 5.3.1
winget install --exact --id Gyan.FFmpeg
winget install --exact --id Microsoft.VisualStudio.2022.Community --override "--passive --wait --add Microsoft.VisualStudio.Workload.NativeDesktop --add Microsoft.VisualStudio.Workload.NativeGame --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100 --add Microsoft.VisualStudio.Component.VC.Llvm.Clang --add Microsoft.Net.Component.4.8.SDK --add Microsoft.Net.Component.4.8.TargetingPack"
```

- Use Visual Studio 2022. Unreal 5.9 refuses some of the compilers in later versions.
- Get Blender from winget or [blender.org](https://www.blender.org/download/). The Microsoft Store's copy hides what it prints, so the art build can't use it.
- Turn on **Developer Mode** in Windows Settings, under System. The tests make symbolic links to prove that a link can't redirect a save.

Open a new terminal in the project and run `python -B Unreal/Tools/verify.py setup`. It keeps the line endings of the Quest rules, adds the `python3` command that the hooks and guides use, turns on the hooks and lists anything still missing.

These guides write their commands for Git Bash, which comes with Git. In PowerShell, use `Unreal\play.cmd` for `./Unreal/play.sh`, with the same options, and set a variable such as `QUEST_BLESS` on its own line first, with `$env:QUEST_BLESS = "1"`.

Run `make check` or `py -3 -B Unreal/Tools/verify.py core` to check the project. Add `--strict` to the Python command to fail if a check is skipped.

If an older checkout reports a contract or golden file mismatch, check `git ls-files --eol Unreal/Bridge/frame.contract Unreal/Bridge/upstream.lock "Unreal/Bridge/*.golden" .githooks`. Save files marked `i/lf w/crlf` with LF line endings, preserve any local edits and rerun the checks.

### When Windows can't find a tool

An app keeps the PATH it started with and hands it to every terminal inside it. After installing tools, restart the app, whether it is a terminal, an editor or an agent. Until then `make`, `cargo` and `gh` are missing, and `python3` reaches a placeholder that prints “Python was not found”. To carry on without a restart, load the current PATH first. In Git Bash:

```sh
export PATH="/usr/bin:$(cygpath -pu "$(powershell.exe -NoProfile -Command "[Environment]::GetEnvironmentVariable('Path','Machine') + ';' + [Environment]::GetEnvironmentVariable('Path','User')")")"
```

In PowerShell:

```powershell
$env:Path = [Environment]::GetEnvironmentVariable('Path','Machine') + ';' + [Environment]::GetEnvironmentVariable('Path','User')
```

If only `python3` is still missing, run `python -B Unreal/Tools/verify.py setup`, which adds it.

### Optional Intel XeSS on Windows

The stock build uses Unreal’s scalers. To test XeSS on Win64 DX12, close Quest and the editor. Download `XeSS_UE5.9_Plugin_v3.2.2.zip` from [Intel’s 3.2.2 release](https://github.com/GameTechDev/XeSSUnrealPlugin/releases/tag/v3.2.2). Read the Intel SDK terms, third-party notices and adapter license under `Licenses`. Put the original archive in `Unreal/Saved` and run from the project root.

```sh
python3 -B Unreal/Tools/install_xess.py Unreal/Saved/XeSS_UE5.9_Plugin_v3.2.2.zip
./Unreal/play.sh --build
```

The installer checks SHA-256 `21dce073872a87569b375204a1ccf5670fff8ce78f717f072f138ea396e18968` and the production UE 5.9 descriptor. It installs only into this checkout’s ignored `Unreal/Plugins/XeSS`, refuses to overwrite an existing plugin and builds the MIT adapter from source. The adapter records the SDK’s actual queries and submissions. The SDK binaries stay unchanged. Keep all three notices with the plugin.

For #526, add `--frames` to the install command **before the first install** to build Intel’s XeFG and XeLL modules too. The default install remains XeSS upscaling only. The [Windows checks](PLAYTEST.md#intel-frame-generation-on-windows) pass `-QuestXeFG` to the game when they need Intel’s DXGI proxy. Without that launch flag, Unreal retains its own swap chain. Close and restart without the flag to remove the proxy completely. Selecting Off in play stops generation and releases XeLL’s pacing and markers for that session.

The optional installer adapts the UE source in this specific archive. In particular, the game uses the SDK's presentation status, camera cuts and UI layer. [Intel’s guide](https://github.com/intel/xess/blob/main/doc/xess_fg_developer_guide_english.md) describes the proxy and latency requirements. Do not combine XeLL with another latency provider. No NVIDIA frame generation, ray reconstruction or higher multipliers are enabled by this adapter.

To test without the provider for one run, pass `-XeSSDisabled` to the game. To restore the stock build, close Quest and the editor, move this checkout’s `XeSS` folder outside the project and rebuild. Keep this optional plugin out of Git.

## Where the two computers differ

Keep platform paths, programs and system calls in [host.py](Tools/host.py). The [portability checks](Tools/test_host.py) cover top-level Python tools, Departure 07 scripts and tracked Python files nested under `Unreal/Tools`, including `deepset`, `company` and `bestiary`. Stage new generator files before running the checks. For Cycles, [ask Blender which devices the driver supports](Tools/deepset/studio.py) before assigning a backend. The guard permits backend comparisons and flags literal assignments to `compute_device_type` in nested generators.

[play.py](Tools/play.py) is the only launcher. `play.sh`, `play.cmd` and `Play Quest.command` just start it. [Compiler.h](Source/Quest/Compiler.h) quiets the few Visual Studio warnings that a Mac never shows. `.gitattributes` gives every file the same bytes on both.

Both render the reference film of the departure, [a Mac with Metal and a PC with Direct3D](../Cinematics/Departure-07/README.md#how-both-computers-draw-it). Two jobs still need one particular computer:

- **Packaging a game** takes the computer that the game is for. [The release guide](RELEASING.md#what-each-computer-can-make) says why, and how to have the other computer do its half.
- **Rebuilding cut 06**, the old animatic, takes a Mac. [Its guide](../Cinematics/Departure-06/README.md#rebuild-on-a-mac) says why. The film uses that cut's music on either computer.

## Build the reference film

The game needs no movie. Every scene plays in the engine, and `check_project.py` fails if a movie file or a movie player gets into the project. Film 07 stays beside the game as a reference for picture and sound. To render it, install FFmpeg with FFprobe, close the editor and run `bash Cinematics/Departure-07/render.sh` from the repository root. Add `--master` for the 3840 × 1920 edition.

The [film build](../Cinematics/Departure-07/README.md) uses the Meadow generators, a dedicated editor export of Rowan’s gear to `Unreal/Saved/DepartureParts`, and the original audio inputs. The render streams frames directly into the encoder. Keep all of `Cinematics/Departure-07/cache`, movie files and review captures local. For a new machine, clone the sources and run the render there.

## Where each asset comes from

Edit generators and original inputs. Back up generated work before hand edits. Track intentional source assets with a tested rebuild recipe. Keep generated assets, caches, recordings, signed URLs and review archives private. Keep credentials, profiles, logs and preferences out of Git.

Install **Templates and Feature Packs** with Unreal 5.9. The [motion bake](Tools/bake_motion.py) reads Quinn’s forward walk and Manny’s standing idle from the installed templates. Both share the target skeleton. The full idle supplies the roster stance, including the relaxed arms and wrists. The [Unreal license](https://www.unrealengine.com/en-US/eula/unreal) covers installed template examples. The separate Game Animation Sample needs a Fab download and is unnecessary for this build. No Epic motion goes to a model.

The Motion build also installs the Simple Quinn and Manny meshes, their shared `SK_Mannequin` skeleton and runtime dependencies from that template. Unreal [measures each bind pose and collar opening](Tools/measure_mannequins.py). Blender [fits the Meadow heads](Tools/sculpt_heads.py), then Unreal [imports three detail levels](Tools/import_heads.py). Edit the faces in [Aspen](Tools/aspen.py) and [Rowan](Tools/rowan.py). Keep the template packages, intermediate FBX files and generated heads out of Git.

In gameplay and hero selection Aspen uses Quinn and Rowan uses Manny. The [animation graph](Source/Quest/HeroMotion.cpp) runs on the visible component. Each head follows that component through Leader Pose. [HeroMannequin.cpp](Source/Quest/HeroMannequin.cpp) swaps the mesh, head and clothing coverage. The Meadow imports still supply fitting measurements, clothing and attachment points. In a one-handed fight the free bare arm stays in the animation. Two Bone IK reaches the handle at the palm and Unreal?s aim constraint limits the sword wrist relative to the forearm. Check both the visible hand and the weapon before changing a grip. Check both heroes without gear, in partial gear and in plate.

[Cleave.json](Motion/Cleave.json) is the editable greatsword cut for both heroes. The original performance came from Unreal 5.9’s offline Kimodo plugin with SOMA-RP 1.1, seed 153, 100 steps, five constrained poses and variation four. See the [SOMA-RP 1.1 model card](https://huggingface.co/nvidia/Kimodo-SOMA-RP-v1.1) and [model license](https://www.nvidia.com/en-us/agreements/enterprise-software/nvidia-open-model-license/). During the bake, Unreal’s IK Retargeter maps each SOMA performance once to the shared skeleton. Guard comes from the first retargeted pose. The rising cut, crosscut and thrust use [Rise](Motion/Rise.json), [Cross](Motion/Cross.json) and [Thrust](Motion/Thrust.json). [The source list](Tools/build_motion.py) maps each take to its contact frame. The montage reaches that frame at Quest’s hit cue. Keep the exact prompt record alongside each source.

When replacing a hero mesh, check its Skeleton asset first. For `SK_Mannequin`, reuse the same seven `Hero*` sequences. For other sources map the limb chains in [IK Rig](https://dev.epicgames.com/documentation/en-us/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine). Always start from the original take. In Unreal 5.9 edit the complete Skeleton pose before selecting Simple mesh tracks by name. The Skeleton has extra joints and its parent indices can exceed the Simple mesh array. Verify reference axes, palms, planted feet, headgear and twist and finger motion on both visible meshes in play.

The isolated bake needs the neutral SOMA mesh from the bundled experimental Kimodo plugin. The build enables Kimodo and AnimGenOffline only in staging, with Python package installation disabled. Building from the saved tracks needs no generation, model download, encoder or online account. Only the resulting sequences in `Content/Motion` go into the game. Keep those packages out of Git.

After changing the shared motion or either hero, close the editor and run `./Unreal/play.sh --build`. The first upgrade moves the old generated hero sequences into `Art/Preserved`. Verify the new clips with `python3 -B Unreal/Tools/check_hero_motion.py` and inspect both heroes in play.

The same [bake](Tools/bake_motion.py) fits a strike to the field boar and grass hare. The [encounter graph](Source/Quest/BeastMotion.cpp) blends that sequence on the visible mesh. The [family controls](Source/Quest/Bestiary.cpp) solve the gait, aim, hit reaction and fall against the current bind pose. Every rig uses its own `Forward` marker to map one metre to stage −Y. The two meadow rigs have `Body → Spine → Head → Impact` and near and far `Front` and `Hind` chains ending in `Shin → Foot`. Preserve those parents when replacing a rig. Rebuild both clips after a Meadow import and run the [rig and binding checks](PLAYTEST.md#review-travel-and-attacks).

Helmets and crests attach to `head` on the visible mannequin. On a wardrobe or figure change, `Wear` uses the shared animation instance’s reference transform to bind the gear about its modeled skull pivot. The head mesh follows the same bone through Leader Pose. Review mode checks the worn pivot and scale after IK. The old Meadow import’s Helmet socket is still validated as part of that source asset.

### Record Kimodo takes

Check the installed Unreal clips and the Game Animation Sample first. Retarget a suitable clip to both heroes and check it in play. Solve grip, contact and timing issues with the shared Unreal setup. Describe the missing action or the remaining problem in the issue or PR before generating new motion. Never feed Epic animation data to a model.

For every Kimodo export, including private experiments, use [kimodo_take.save(path, tracks, generation)](Tools/kimodo_take.py) once per variation. Use a fresh directory under `Unreal/Saved` for each round and a distinct JSON filename per variation. Pass the actual settings from the generation request as in [Cleave.prompt.json](Motion/Cleave.prompt.json). The helper supplies `track` from the filename and writes the matching `.prompt.json` beside the tracks.

With `Unreal/Tools` on the Python path, save the whole batch from the exporter. Here `settings` holds the request fields except `track` and `variation_index`.

```python
import kimodo_take

for index, tracks in enumerate(variations):
    path = round_dir / f"Cut{index}.json"
    kimodo_take.save(path, tracks, dict(settings, variation_index=index))
```

The exporter refuses to overwrite either file. The art build checks each pair before using the cache. `study_motion.py --cut` checks a private pair before creating a project. Each take needs 70 keys at 30 Hz in Unreal axes on `soma_neutral`. When the record includes the action, contact frame, stance or guard source, these must agree with the bake. Keep historical generation settings and guard hashes intact when editing tracks. Only the track data goes into the staging project.

- Preserve the exact prompt, including whitespace. Set `prompt` to `""` only when the run intentionally used constraints alone. If a historical prompt is unknown, report that gap and keep the take private.
- Record the generator, model, skeleton, seed, preset, steps, post-processing, frame count, frame rate, batch size, zero-based variation index and any pose or trajectory constraints. Keep the original record alongside any hand edits and describe those edits separately.
- To compare wording, hold the other inputs fixed. Retarget each take to both heroes with the same cue, equipment, opponent and camera. Keep all rounds for comparison. Commit only the reviewed original tracks and matching record under `Unreal/Motion`. Only the tracks drive the bake.

### Compare motion privately

To compare motion privately, first build normally. Run the following from the repository root. Omit either option to keep the normal source for that action. Omit both for a matching control project.

```sh
python3 -B Unreal/Tools/record.py --journey
python3 -B Unreal/Tools/study_motion.py --sample "/path/to/GameAnimationSample" --cut "/path/to/Cleave.json"
```

The [study](Tools/study_motion.py) keeps each disposable project under `Unreal/Saved/MotionStudies`. Only a comparison with `--sample` needs the Game Animation Sample. The sample supplies `M_Relaxed_Walk_Loop_F`. The route owns distance, so the bake removes root travel. Both walks keep their L/R markers. The fitted lead heel starts the route cycle and the number of left footfalls sets the stride count. The sample also contributes its contact, speed, warping and phase keys.

To change the cut once for both heroes, edit the shared file or try a private alternative with `--cut`. The JSON object uses Unreal Kimodo neutral SOMA bone names. Each bone has 70 parent-relative samples at 30 Hz, with XYZ translation in cm, XYZW quaternion and XYZ scale in Unreal axes. Keep scale at one and the action in place. Both heroes use the first pose for guard, key 34 for contact and the remaining keys for recovery. A new source needs its own contact timing. Keep unapproved takes, model files, Epic packages and previews private.

Use the same Trail recording for both projects. The study checks the walk and runs the moving-target cut and thrust checks on both heroes. It flags stalls, reversals at contact and edge errors above eight degrees. Compare its `Saved/ArtReview/MotionCut.log` with the control, then inspect edge direction, fitted grips, boots, gear and turns in the study project before adopting a clip. Contact alone cannot establish that a take fits.

| What you want to edit | Source | Local result |
| --- | --- | --- |
| Both heroes, boar, hare | [sculpt.py](Tools/sculpt.py), [rowan.py](Tools/rowan.py), [aspen.py](Tools/aspen.py), their shared [figure.py](Tools/figure.py), their [two bodies](Tools/company/physique) as [road.py](Tools/company/road.py) fits them to the overworld, [meadow_beasts.py](Tools/meadow_beasts.py) | Meadow.blend and four FBX files |
| Other encounter models | [bestiary.py](Tools/bestiary.py) and [its sculpting modules](Tools/bestiary) | Bestiary.blend and 280 FBX files |
| The captain in the scene that finds the Deep | [captain.py](Tools/captain.py), with the head of [rowan.py](Tools/rowan.py) and parts of [figure.py](Tools/figure.py) | One more FBX file, and a rig in Meadow.blend |
| Mercenaries of the Deep, four people for each class and grade | [warband.py](Tools/warband.py) and [its sculpting modules](Tools/company), with [two shared bodies](Tools/company/physique), which borrow the heads of [rowan.py](Tools/rowan.py) and [aspen.py](Tools/aspen.py) | Warband.blend with the skeletons and 80 FBX files |
| Scenery of the Deep | [deep_set.py](Tools/deep_set.py) and [its sculpting modules](Tools/deepset) | 458 FBX files. Each hall comes in ten rooms and a far view that also carries its lamps. Each depth has one flank of rock that closes both sides of its halls |
| Story creature | [storm_leviathan.py](Tools/storm_leviathan.py) and shared sculpting modules | StormLeviathan.blend and one FBX file |
| Wearable gear and held weapons | [Traveler.cpp](Source/Quest/Traveler.cpp), its fit on the female hero in [Tailor.cpp](Source/Quest/Tailor.cpp), [Armory.h](Source/Quest/Armory.h), [equipment_atlas.py](Tools/equipment_atlas.py) | Game geometry and 33 inventory portraits on one sheet |
| [Material library](MATERIALS.md) | [grain.cpp](Tools/grain.cpp), [Grain.h](Source/Quest/Grain.h) | Grain.dds and T_Grain |
| Terrain and sunlight | [paint_tile.cpp](Tools/paint_tile.cpp), [sunbreak.cpp](Tools/sunbreak.cpp) | Fieldwork.tga and Sunbreak.tga |
| Materials and textures | [surface builder](Tools/import_surfaces.py), [shared functions](Tools/finish_graph.py), material scripts and `.ush` shaders | Twenty materials, three material functions and four texture assets |
| Level layout, lighting and animation | [Quest runtime](Source/Quest) and [render settings](Config) | Built by the game at runtime |

The [build driver](Tools/build_art.py) creates a temporary Unreal project with the compiled module, configuration and font. Blender runs with a fresh scene. The importer verifies every requested mesh and saves its matching skeleton. The gear export runs before the normal game requests assets. No previous `.blend`, FBX, Unreal packages, art backups, movies, wiki or profile are required.

### Choose art workers

Run one build at a time. Let the build choose the counts for this machine. To see the current limits for a full build, run the following from the repository root. If Blender is installed it also checks the lighting device in a fresh background session. It makes no art and starts no Unreal editor.

```sh
python3 -B Unreal/Tools/build_art.py --workers
```

The build samples the resources available to the process at the start of generation and again before import. The two stages run in sequence. A partial build can use fewer workers. The smallest applicable limit wins, with at least one worker when a stage has work. The optional environment variables can only lower those limits. A change of worker count keeps cached art valid.

| Stage | Allow one process for each | Optional cap |
| --- | --- | --- |
| Generate models, join libraries, paint maps and make portraits together | One logical CPU, 3 GiB of total RAM and 2 GiB currently available | `QUEST_BLENDER_JOBS` |
| Deep and Warband, each within that pool | 4 GiB total and 3 GiB available. Deep also budgets 2 GiB per process when free NVIDIA memory is known. Warband has ten independent casts. | Same shared cap |
| Import into separate Unreal projects | Three logical CPUs (round up), 4 GiB of available RAM and 30 models (round down). Also reserve 3 GiB of total RAM for the system. Use at most six editors. | `QUEST_IMPORTERS` |

Available memory is an estimate. Linux also checks the process's CPU quota, memory throttle and hard limit in the cgroup v2 hierarchy. Windows reports available physical memory. On macOS the build counts free and inactive pages. If the availability reading fails the total RAM limits still apply. A large program opening mid-build can still affect the result.

**GPU use.** Blender chooses a [supported Cycles device](https://docs.blender.org/manual/en/latest/render/cycles/gpu_rendering.html) for the Deep's ambient shadows. Look for `Deep lighting` in `Unreal/Saved/SourceBuild/Deep.log`. On RTX cards Blender can use OptiX, then CUDA if the driver does not support OptiX. On Apple silicon it can use Metal. CPU baking works if no GPU is available. The build checks the devices that Blender reports and leaves personal preferences alone.

Each scenery process has its own scene. When `nvidia-smi` reports free VRAM, the build uses the lowest reading across cards. A Mac [shares memory between the CPU and GPU](https://developer.apple.com/documentation/metal/mtldevice/hasunifiedmemory). The same RAM budget covers both. Faster graphics do not increase the number of C++ compilers or import editors. Most model construction uses the CPU and the import projects run without rendering.

On an eight-thread Linux PC with 15 GiB of RAM and an RTX 3070, a quiet machine allowed five generation processes and then three import editors. In the [full build trials](https://github.com/stphung/quest-unreal/issues/361#issuecomment-8242888014), five finished ahead of four and six with the same character limit. Three editors imported and validated 824 models in 9m 26s. Two took 12m 05s and used about 2 GiB less at peak. A ten-thread computer with 24 GiB total and 20 GiB available would allow eight generation processes and four editors. Use the stage timings to compare limits on your own machine.

The editors take the largest FBX first, then the rest in name order. This starts the slowest level-of-detail work early and spreads out the other large meshes. Each editor takes the next available model when it finishes one. With a custom local cache path, the first editor starts the Zen cache before the others join.

Each editor validates up to 24 assets at a time. With less than 4 GiB available per editor the batch falls to 12, and below 3 GiB the editor checks one at a time. The build combines the projects only after validation passes and every requested model has arrived exactly once.

The full asset audit uses the same limits. It groups similar assets and keeps each asset’s result, errors and warnings. Unreal counts how many assets each validator checked in a batch. If a rule ran on only some assets, Unreal included external objects or details are missing, the audit checks those assets individually to identify their validators. Missing results and errors from the first pass still fail the audit.

For cache restores, installation and `--verify`, the build uses one file reader per two logical CPUs (round up), up to eight. All checks finish before the build replaces any installed files. On an unchanged repeat the build checks file metadata and reuses the recorded checksums.

### When the art build runs out of memory

Check the last build message and logs in `Unreal/Saved/SourceBuild`. A library name such as `Warband.log` points to generation. The import editors write `import.log`, `import-1.log` and so on. If the build stops with no error of its own, check the system log for an out-of-memory kill. On Ubuntu run `journalctl --user --since "-1 hour" | grep -i oom`.

Close other programs and retry with `QUEST_BLENDER_JOBS=2 ./Unreal/play.sh --build` for generation or `QUEST_IMPORTERS=1 ./Unreal/play.sh --build` for import. To run both stages one process at a time, use `QUEST_BLENDER_JOBS=1 QUEST_IMPORTERS=1 ./Unreal/play.sh --build`. Completed Blender libraries enter the shared cache before import, so a failed import can reuse them. Leave the cache in place.

On Ubuntu a kill can also end the terminal or agent that started the build. Start the build as its own job to keep them apart. This example passes both limits to the service and returns the build’s exit status.

```sh
systemd-run --user --wait --collect --pipe --working-directory="$PWD" --setenv=PATH="$PATH" \
  --setenv=QUEST_BLENDER_JOBS=2 --setenv=QUEST_IMPORTERS=1 ./Unreal/play.sh --build
```

A stopped build can leave a `Build-` folder of several gigabytes in `Unreal/Saved/SourceBuild`. With no build running, delete only those folders.

### Asset validation

Unreal’s Data Validation checks the generated art in three places. The build validates each import and installs nothing if one asset fails. Saving or choosing **Validate Assets** in the editor runs the same rules. `make check-engine` runs [check_assets.py](Tools/check_assets.py) over every asset and compares the results with the packages that the build should make.

[init_unreal.py](Content/Python/init_unreal.py) registers the rules in Quest and in every [import project](Tools/build_art.py). [validate_scenery.py](Tools/validate_scenery.py) holds them:

| Assets | An error means |
| --- | --- |
| Scenery in `/Game/Deep` | More or fewer than one material slot, fewer than the four UV channels Finish, Glow, Ember and Order, or no ray tracing. [Halls.cpp](Source/Quest/Halls.cpp) paints only slot 0. `DeepCard` can omit the UVs. |
| [Ten physical material parents](MATERIALS.md#use-the-library-in-another-material) | Wrong shading model or normal space, disconnected or crossed PBR outputs, or the wrong role or UV inputs. Vision must apply growth to the finished color. Deep must feed the shared normal into its vault relief. |
| Deep materials | A missing parameter that [Halls.cpp](Source/Quest/Halls.cpp) or [Descent.cpp](Source/Quest/Descent.cpp) sets by name |
| Textures | Wrong sRGB, compression or mips. Only the Armory sheet stores color. |
| `M_Meadow`, `M_Defeat`, `M_Company` | A missing usage flag. A cooked game would draw the default material. |
| Particles in `/Game/Impacts` | A mesh with a material that it must not have, or a system with no enabled emitter |
| Figures and legends | A missing or scaled bone, a grip or foot on the wrong joint, a figure that faces the wrong way, no ray tracing, or [lost or mixed finishes](MATERIALS.md#find-surfaces-that-are-still-plain-paint). Heroes need clothes in slot 0 and hands in slot 1, so that gloves can hide bare hands. |
| Hero and enemy clips in `/Game/Motion` | The wrong skeleton, length or frame rate, root motion, or a missing track, timing marker or sample curve |
| Levels | A static light, or a volume that turns Lumen off. Quest builds its scenes at runtime, so this is only for a level that someone authors. |
| Everything | A reference to a missing package. Unreal supplies this check and leaves it off. |

Scenery uses Unreal’s default material until the game paints it, so that is not an error. The rules cannot see runtime lights, collision, motion quality or whether a grip looks right. Keep [check_rigs.py](Tools/check_rigs.py), the [fabric checks](Tools/check_fabrics.py), [playtests](PLAYTEST.md#what-each-test-proves) and visual review for those.

**Severity.** An error means that the game would lose something, and it stops the build and the check. A warning asks for a review and stops neither. A spare material slot on a monster is a warning. Keep optimization advice out of the rules.

**Exceptions.** Name the exact asset beside its rule with the reason, as for `DeepCard`. Never skip a folder, a class or a whole rule for one asset. An exception needs the same review as a rule.

**To add a rule,** extend the validator for that folder and name the repair in its message. Add a valid, a broken and an exempt case to [test_validate_scenery.py](Tools/test_validate_scenery.py). Break a real asset in a copy of the project and run `python3 -B Unreal/Tools/check_assets.py --project FOLDER`. For a new validator, also add it to `RULES` in both scripts. To disable one, remove it from both. Changing a rule does not rebuild any art.

An exit code is not enough. Unreal’s DataValidation commandlet also exits with 0 when Quest’s rules never loaded. `check_assets.py` fails if an asset is missing, a rule skipped its share, Unreal stopped or nothing was validated. Read `Unreal/Saved/AssetReport.json` for each asset. Validate rebuilt particle systems in a new editor process, because Unreal 5.9 can crash when it validates them in the process that replaced them. The build always starts from an empty project.

### Load gameplay assets

Use [GameplayAssets](Source/Quest/GameplayAssets.h) for a gameplay request. Keep the request on the object that needs the result. A stable group name identifies one set of packages with a shared lifetime. Use separate requests for pieces that change independently. The world primes the fonts, hero rigs, reusable surfaces and motion clips needed at startup. Leave later loads asynchronous.

Keep the previous presentation while a replacement is pending. Read the current selection by its expected path or index. A failed group may still supply individual objects, but a partial room cannot open. An empty selection cancels the request. Reset on exit and discard one-shot sounds that missed their moment. A still capture must let Unreal finish pending requests before freezing its pose.

In an editor game, a loaded texture can still be a placeholder. Let the request check Unreal's asynchronous compilation state before displaying it. Switch an opponent and its health bar together. After the final fade, call `Bestiary::ReleaseRig` to detach the animation instance, mesh and material overrides. An invisible component can otherwise keep a skeleton loaded.

The world also primes a separate group of six optional camera sequences. A resumed session can need a road or Deep cue immediately. If a cue is missing, keep the ordinary view and written timing. Use `Quest.Scenes.Road` and `Quest.Scenes.Deep` to check those paths.

Run `Quest.Assets.Streaming` and `Quest.Environment.StoneRelief` for cancellation, partial loads and room changes. Repeat a cold entry, quick reversal and return on the same route when checking stalls. Check the active handles after exit as well as the frame times.

### Local files

- Open `Unreal/Saved/SourceBuild/Art/Sculpt` for the generated Blender scenes and exports. Generated paint and inventory maps are under `Unreal/Saved/SourceBuild/Art/Surfaces`.
- Meshes and skeletons appear under `Unreal/Content/Figures` and `Unreal/Content/Legends`. The generated materials and textures sit directly under `Unreal/Content`. The font and its license remain tracked.
- Logs and `manifest.json` are in `Unreal/Saved/SourceBuild`. The manifest records recipe and model keys derived from inputs and tool versions, plus individual output hashes. A normal launch checks metadata first. An explicit `--built` check hashes every output.
- Run `python3 -B Unreal/Tools/build_art.py --plan` to see the affected stages, models and reasons without installing anything. A proposed cache hit still has to pass verification. After compiling, with the editor closed, `--force Captain` regenerates one model and compares it before import. `--force 'Import Captain'` reimports its mesh and skeleton. Use `--force Motion` for a bake or `--force Bestiary` to regenerate that library. Repeat the option to combine targets. Other pending source changes and repairs still run. A bare `--force` or `--force all` rebuilds all art.
- Finished art is also kept in `~/Library/Caches/QuestUnreal/Art` on a Mac and `%LOCALAPPDATA%\QuestUnreal\Art` on Windows. A worktree with matching inputs can restore it without preparing an editor project. The build verifies each copy by checksum and checks that it stayed unchanged until installation. The last four versions of each recipe stay. Set `QUEST_ART_CACHE` to use another folder. Keep it on a local disk and clear it only when builds are idle.
- Worktrees sharing that folder coordinate missing recipes by name and input key. A second builder waits for the first to publish, checks the result and builds any remaining misses. Locks release when the process exits. The empty files under `.locks` can remain. A forced target bypasses the matching shared result and refreshes it after successful installation. If locking fails, the build can continue locally.
- Keep each worktree’s generated files private. On APFS the launcher clones files so unchanged data can share disk blocks. Other platforms copy files. Unreal’s [Derived Data Cache](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-derived-data-cache-in-unreal-engine) handles derived data once Quest’s source assets exist.
- On Windows the checks keep Unreal's shaders in `%LOCALAPPDATA%\QuestUnreal\Unreal`, so that they never stop the cache server of a game that runs in another checkout. You can delete it at any time.
- Rebuilds stage and validate outputs before installation. A newly discovered or edited generated file is moved to `Unreal/Art/Preserved/Build-…` before replacement. The older `Unreal/Art/Sculpt` and `Unreal/Art/Surfaces` folders are left alone. Preserve your own edits separately before changing branches.
- **Never clear the whole Saved folder.** `Unreal/Saved/QuestProfiles` contains real players. Logs, recordings, build caches and local backups stay outside Git.

## Find out what rebuilt

Run `./Unreal/play.sh --build` twice in the same checkout with the editor closed. The summary reports elapsed time. Rust, QuestEditor and the read-only art tool version checks start together. Art preparation waits for both compilers to succeed. On an unchanged repeat, expect an up-to-date target and no generation or import.

When QuestEditor needs a native build, the launcher enables [.NET quick JIT](https://learn.microsoft.com/en-us/dotnet/core/runtime-config/compilation) and sets the [.NET worker thread minimum](https://learn.microsoft.com/en-us/dotnet/core/runtime-config/threading#minimum-threads) to one more than the logical CPU count. This lets the build lock finish while other threads scan engine files. Existing runtime overrides take precedence. The number of C++ compiler processes stays under Unreal’s control.

- **Rust** prints the crates it compiles. The editor, playtest and viewport builds share Cargo intermediates in this checkout’s `Unreal/Bridge/target`. Cargo tracks features separately and writes the playable, playtest and viewport libraries to distinct destinations. Debug and release profiles compile separately. Keep other worktrees and the private Ascent and Deep clocks separate even when their manifests match. Their sources can differ.
- **QuestEditor** reports the actions UnrealBuildTool ran. A native build creates its own intermediate files. A repeat build should report an up-to-date target. An edit to a shared header can affect many translation units. On a Mac [the editor target](Source/QuestEditor.Target.cs) keeps only line numbers for Quest’s own code, which compiles in under half the time. Crash reports and breakpoints still name the file and line. To inspect variables in a debugger, add `-ForceDebugInfo` to the UnrealBuildTool command. That compiles every file again, and so does the next build without it.
- **Art** reports `restore` or `rebuild` for each stale recipe. A `changed` line names files, tools or upstream recipes compared with the local manifest, or the most recently used shared version in a fresh checkout. Older entries can lack `inputs.json`. This file explains decisions and never authorizes reuse. A missing or edited output also names an affected file. Changes to the literal material C++ source list, shaders or surface names affect Materials alone. A fresh checkout can restore every model from the shared cache. Compare [worker counts](#choose-art-workers) only for runs that actually generated or imported the same assets with the same cache state. Record elapsed time and peak memory. A change to shared build logic can require a full rebuild once. If the next unchanged build repeats it, compare recipe keys in `Unreal/Saved/SourceBuild/manifest.json` and check the tool versions and cache location.

### Repeat a build on Mac

After a successful `./Unreal/play.sh --build` or ordinary launch, look for `Build up to date` on an unchanged build. The launcher checks a local receipt in `Unreal/Saved/SourceBuild/launcher.stamp` before starting Cargo, UnrealBuildTool or Blender. It checks the checkout, relevant environment, toolchain, source trees, plugin, build products and installed art. File identities, sizes and modification and change times catch replacements and backdated edits. Watching directories catches added files.

Any difference returns control to the build tools. The receipt stays local to this checkout and is safe to delete when idle. Use `QUEST_BINARY_CACHE=0 ./Unreal/play.sh --build` to request the native dependency checks explicitly, including after hand edits inside an installed engine or SDK. Debug, smoke, release and configured audio builds keep their usual checks. Use `python3 -B Unreal/Tools/build_art.py --verify` for a full art integrity check.

UE 5.9 allows one second of clock skew on direct prerequisites. A second save can land inside that window. Before a Mac editor compile, the launcher and checks discard only an affected generated object in `Intermediate/Build` so UnrealBuildTool recompiles and relinks it. They leave source timestamps alone.

Normal art planning reuses the last Python dependency analysis in `.model-analysis.json` under the shared art cache. It still reads and hashes the sources. A change to the analysis code, Python version, library inputs or model list requires a fresh scan. A damaged or missing cache does too. Planning with `--plan`, verifying and forcing a rebuild always recompute the analysis.

### Share compiler results between worktrees

On a Mac, `./Unreal/play.sh --build` can skip compilation in a fresh worktree. A successful first build in an empty output folder seeds the cache. Look for `Restored Bridge` and `Restored QuestEditor` in the next checkout. A later `Verified local` means the launcher checked the restored binaries again. No additional service is needed.

- The ordinary Rust library, the `--debug` playtest library and the Development editor module have separate keys. A Rust change can still reuse QuestEditor. Keys include on-disk sources, build settings, launcher scripts and tool versions. The editor also needs the same installed engine build and relative library search paths. Sibling worktrees usually match.
- QuestMetalFX travels with the editor. Its descriptor, source and shaders contribute to the key. The launcher checks both modules and the project products in the Unreal target receipt before installing either. Other project plugins or existing plugin build state return the editor to UnrealBuildTool.
- The launcher checks file hashes, bridge exports and Unreal manifests before installing a complete set into an empty output folder. Worktrees waiting for the same build can use the first successful result. No intermediate files travel between checkouts. An input change after restore, a damaged local copy or an existing native build hands that target back to Cargo or UnrealBuildTool. The first edit can therefore cost a full local build with compiler caches.
- Use `QUEST_BINARY_CACHE=0 ./Unreal/play.sh --build` to go straight to the native builds, including for debugging when source locations may refer to the producer. Custom compiler settings can also disable sharing. The compiler switches below bypass finished outputs for their own target. Standalone compilation and release packaging keep their own paths.
- The cache holds executable code. Use a private local folder and trusted worktrees only. It keeps four versions per target under `Binaries` in the compiler cache. You can delete that cache folder when builds are idle. Leave each project's own output folders in place.

On a Mac, run `brew install sccache` once for Rust. The launcher and checks detect [sccache](https://github.com/mozilla/sccache/blob/main/docs/Rust.md) 0.23 or later on Mac and Linux. They keep up to 1 GiB of compiler results on the local disk. On a finished-library miss, Cargo still runs build scripts and links the bridge. Existing wrapper or sccache environment variables take precedence. Setting `CARGO_INCREMENTAL=1` also leaves the compiler alone. Use `QUEST_RUST_CACHE=0` to turn off the automatic wrapper.

Mac editor builds use the [Unreal Build Accelerator](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-configuration-for-unreal-engine) cache included with UE 5.9. During compilation one builder holds a lock and runs a loopback service on a free port with a 2 GiB limit. A second builder can compile Rust while waiting. Once UnrealBuildTool exits, the launcher stops the service. A missing service or a startup failure leaves the normal editor build available. Use `QUEST_UBA_CACHE=0` for the ordinary compiler paths, including when debugging source locations. Changing between modes can trigger a rebuild.

On a native Mac build, the launcher and checks ask UBA to reuse compiled objects and let the local linker write the signed libraries. A cached link can cause [a macOS code-signing crash](https://developer.apple.com/documentation/security/updating-mac-software) when the editor loads the module. This setting applies only to UnrealBuildTool for that build. A fresh checkout can still restore complete, verified binaries into empty folders.

The Mac target uses virtual paths with a module precompiled header so the same compiler inputs can match in different directories. UnrealHeaderTool still embeds paths in generated identifiers. Expect some misses even with identical sources. Keep the worktree’s own `Intermediate`, `Binaries` and Cargo targets. Never point them at another checkout.

On Mac look under `~/Library/Caches/QuestUnreal` for `Binaries`, `Rust`, `UBA` and the `Clang` cache used by the [C++ studies](PLAYTEST.md#measure-test-time). Linux uses `$XDG_CACHE_HOME/QuestUnreal` or `~/.cache/QuestUnreal` for Rust. Set `QUEST_COMPILER_CACHE` to an absolute local directory to relocate the build caches independently of art. A long Unix socket path can disable automatic Rust caching. To inspect a Mac build, look for `[Cache]` in the compiler output, read `UBA/service.log` after the build and run `SCCACHE_SERVER_UDS="$HOME/Library/Caches/QuestUnreal/Rust/server.sock" sccache --show-stats` while the server is active.

For a comparison, build fresh copies of the same sources on a quiet machine. First run `QUEST_RUST_CACHE=0 QUEST_UBA_CACHE=0 ./Unreal/play.sh --build` in one copy. Run `QUEST_BINARY_CACHE=0 ./Unreal/play.sh --build` in another to measure warm compiler caches. Run `./Unreal/play.sh --build` in two more sibling copies to populate and then reuse finished binaries. Use the same art cache each time. Compare the launcher’s elapsed times and verify the cache hits. An unchanged repeat in the same directory measures incremental work instead.

### Choose compiler processes

UnrealBuildTool picks its own C++ process count. The art limits above apply only after compilation. Leave `MaxParallelActions` at its automatic value of zero so Unreal can reduce concurrency when memory is tight.

On the four-core Linux test machine, a cold editor build alongside Rust took 237 seconds with four compiler processes, 224 with six and 213 with eight. Eight used about 29% more CPU time than four. Extra processes did not consistently speed up unchanged builds.

For frequent cold builds on an idle machine with hardware threads, try [UnrealBuildTool’s `bAllCores` setting](https://dev.epicgames.com/documentation/unreal-engine/build-configuration-for-unreal-engine) in the project's local `Unreal/Saved/UnrealBuildTool/BuildConfiguration.xml`. Set `<bAllCores>true</bAllCores>` inside `<BuildConfiguration>`. Compare the elapsed time on the same workload. Leave the default in place if the computer needs to stay responsive.

## Use Unreal MCP

Prefer [Epic’s Unreal MCP](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor) for live inspection, edits and verification. Keep reproducible changes in source assets and generators.

1. If launching an editor, [pick a free port](#run-more-than-one-editor) before opening this worktree’s `Unreal/Quest.uproject` in UE 5.9. [Quit it](#quit-your-editor) when you are done.
2. In **Edit > Plugins**, check **Unreal MCP** (`ModelContextProtocol`) and **All Toolsets** (`AllToolsets`). Enable missing selections and restart if prompted.
3. In **Editor Preferences > Agentic Workflows > Model Context Protocol**, turn on **Auto Start Server** and **Enable Tool Search**. Use **Generate Client Config** for Claude Code (`.mcp.json`) and Codex (`.codex/config.toml`). Merge only the Unreal entry into the repository root configs. Preserve other settings, use the actual loopback URL and keep both files local.
4. After every launch or restart, reconnect, list tools and [resolve the project path](#confirm-the-project) before editing. Verify results in the editor. If MCP or a tool is unavailable, report the gap and use existing project scripts or native editor tools.

Check both plugins with `PluginToolset.PluginToolset.IsEnabled` using `pluginName` values `ModelContextProtocol` and `AllToolsets`. Both should return true. For Tool Search, find systems with `list_toolsets`, inspect matches with `describe_toolsets` and read their schemas with `describe_tools`. Use `call_tool` for read-only inspection of relevant assets or settings.

## Run more than one editor

Unreal MCP defaults to `http://127.0.0.1:8000/mcp`. Only one program can hold a port. A second editor on 8000 can open without a server, so an agent would control the first editor instead. The launcher and the checks already choose free ports.

Leave 8000 to the person at the computer. To open an agent’s editor on a free port, run these commands from the repository root in Bash.

```sh
quest_host() { (cd Unreal/Tools && python3 -B -c "import host; print($1)"); }
PORT=$(quest_host 'host.free_port()')
EDITOR_APP=$(quest_host 'host.EDITOR')
MCP=$(quest_host 'host.ENGINE / "Extras/AgentTools/mcp/mcp_smoke.py"')
"$EDITOR_APP" "$PWD/Unreal/Quest.uproject" -ModelContextProtocolPort=$PORT &
python3 -B "$MCP" wait --port $PORT
```

If the server does not start, check [MCP settings](#use-unreal-mcp) in that editor. After a restart, relaunch on your chosen port if necessary and repeat the wait. Never fall back to a different editor on 8000. Connect to the chosen port.

- **A new Claude Code or Codex session** reads the address when it starts. Put the port in this worktree’s own `.mcp.json` or `.codex/config.toml` first. Git ignores both.
- **An agent that is already running**, or a T3 Code thread whose `unreal-mcp` tools stay on 8000, uses Epic’s own client for each call.

### Confirm the project

Resolve `/Game/` with `FileSystemToolset.FileSystemToolset.ResolvePath` in the client you will use. It must return your worktree’s `Unreal/Content` directory. For Epic’s client, use the variables above.

```sh
python3 -B "$MCP" live --port $PORT --out Unreal/Saved/Mcp --call call_tool --arguments \
  '{"toolset_name":"FileSystemToolset.FileSystemToolset","tool_name":"ResolvePath","arguments":{"path":"/Game/"}}'
cat Unreal/Saved/Mcp/mcp.json
```

The server can answer before the editor has finished loading. If a call reports a slow task, wait and try again. If the path differs, stop and check the port.

Use the same port for [Tool Search](../AGENTS.md#design-for-unreal-from-the-start). The smoke test shortens long responses in `mcp.json`. For the full list, call Epic’s client directly.

```sh
python3 -B - "$MCP" "$PORT" <<'PY'
import sys
from contextlib import closing
from pathlib import Path

sys.path.insert(0, str(Path(sys.argv[1]).parent))
from mcp_smoke import Client

with closing(Client(f"http://127.0.0.1:{sys.argv[2]}/mcp")) as client:
    client.initialize()
    for block in client.call("list_toolsets", {})["content"]:
        print(block["text"])
PY
```

Use `client.call` with `describe_toolsets` and `describe_tools` to inspect matches. The tools can run Python, delete files and save assets, so follow [the asset rules](#where-each-asset-comes-from).

Both plugins are on by default in Unreal 5.9. Quest.uproject needs no entry for them, and an edit to it imports all the art again.

### Quit your editor

An editor started with `&` outlives the agent and even its worktree. It keeps its memory and its port, and slows down every build and check. Quit yours as soon as you no longer need it, and always before you end your turn, hand off or remove the worktree. Do so after a failed or stopped task too. Leave it open only when the user asks. Start it again if a later step needs it.

Save what you want to keep, then run these from the root of the worktree on a Mac or Ubuntu. They stop only the editor that has this worktree’s project open. A loaded editor quits in seconds. One that is still loading may not react, so the last loop ends it after a minute.

```sh
editors() { for id in $(pgrep UnrealEditor); do ps -o pid=,etime=,command= -p "$id"; done; }
mine() { editors | grep -F " $PWD/Unreal/Quest.uproject" | awk '{print $1}'; }
for id in $(mine); do kill "$id"; done
for _ in $(seq 60); do [ -z "$(mine)" ] && break; sleep 1; done
for id in $(mine); do kill -9 "$id"; done
editors
```

The last line lists every editor still open on the computer, with its number, how long it has run and its project. Run `editors` before you start an editor or an engine check too, and look for ones that were left behind.

- **The project’s folder is gone.** Nobody can use that editor any more. Quit it with `kill` and its number, or `kill -9` if it is still there after a minute. As it quits, it can put the folder back with only `Unreal/Saved/Config` inside. Delete that.
- **The folder still exists and you did not start it.** It may be in use. Leave it open and tell the user.

On Windows, list them in PowerShell with `Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'" | Select-Object ProcessId, CommandLine`. Stop yours with `Stop-Process -Id` and its number.

## Change and repair

Run `make doctor` for tool failures. Without Make use `python3 -B Unreal/Tools/verify.py` with the relevant command. Keep platform differences in `host.py` and launch behavior in `play.py`.

1. Edit the source and run `./Unreal/play.sh --build`. [Model inputs](Tools/model_inputs.py) track the builders, their shared helpers and the casts that use each hero. An edit to the Captain can regenerate one model. A shared sculpt or tier can change several. The build updates a private copy of the gallery and keeps unaffected exports installed. Unknown dependencies or an unverifiable gallery can require the complete library.
2. For suspected corruption run `python3 -B Unreal/Tools/build_art.py --verify`. A missing Unreal mesh or skeleton is restored with its partner from the shared cache. If that copy is missing or damaged, the editor imports the pair from the local FBX. See [named rebuilds](#local-files) to retry one step.
3. Check the bindings and the ground of the Deep, and [render a review scene](PLAYTEST.md#recreate-the-remaster-review). The second and the third check start their own Blender.

```sh
python3 -B Unreal/Tools/check_rigs.py
python3 -B Unreal/Tools/check_bindings.py
python3 -B Unreal/Tools/check_ground.py
```

To inspect just one library in a new folder without touching a build, run `python3 -B Unreal/Tools/build_figures.py /tmp/QuestMeadowStudy --group Meadow`. Choose a new directory if the path already exists.

Keep equipment export and its inputs in [build_armory.py](Tools/build_armory.py) and motion staging in [build_motion.py](Tools/build_motion.py). An equipment change updates portraits and materials. The Cleave take and motion staging affect motion alone. Only the heroes and quadrupeds feed the bake. Import settings can repeat an import without starting Blender. Worker limits, comments and message wording in the build driver leave the art keys unchanged. Keep surface package names and shader filenames in the literal `SURFACES` and `SHADERS` tuples in [build_art.py](Tools/build_art.py) so edits affect only Materials. Unrecognized shared logic can invalidate all groups.

After Blender finishes, the build checks the inputs again and caches complete export libraries before Unreal import. If import fails, fix the reported error and run `./Unreal/play.sh --build` again. Matching libraries can be restored even on the first build. The installed files and manifest change only after validation succeeds.

All five libraries compare regenerated FBXs with their verified predecessors when packages need checking. [The comparison](Tools/figure_fbx.py) allows only a new export time and consistent renumbering of objects, including their pose and connection references. A matching figure keeps its installed mesh and skeleton if both checksums match and the importer, tools and settings are unchanged. Static scenery keeps its checked mesh. A different or unfamiliar export goes through Unreal.

A fresh worktree can reuse siblings from a previous shared library when the model keys match. The build checks the model record against the recipe key and verifies every copied file. [The upgrade reader](Tools/art_upgrade.py) also recognizes the two older driver versions on either side of the Cleave input change. It reconstructs their keys from current sources and tool versions. Only reviewed, equivalent versions qualify.

### Adding original assets

A generated model can contain a new hand edit that its Python source cannot reproduce. Save such work separately, then either transfer the change into the generator or give the original file a tracked source location, explicit import recipe, dependency check and clean-build test. Review the storage plan for any large authored file before publishing. Keep hand-authored levels, Blueprints and textures outside the named generated paths. Do not silently ignore all of Content.

## Review material

[GitHub Issues](https://github.com/stphung/quest-unreal/issues) tracks work. [Progress.html](Progress.html) contains milestone notes and test results. The original machine and complete offline exports also have historical captures. Copy a full report separately to review past footage on another computer. The [recorded scenes](Review/Remaster) reproduce selected takes from the new build. Generated art can match the original even when binary timestamps, editor identifiers or embedded paths differ. Compare rigs, framing and rendered output for visual changes.

## Deliver a change

- Track scope, holds, blockers, evidence, tested revisions and next steps in GitHub Issues. Give each open task one status (`Not started`, `In progress` or `Set aside`). Close only after verification and requested review.
- Run the [project checks](../AGENTS.md#verify-and-deliver). For escaped defects, show a failing regression test before fixing it. Maintain checks in `Unreal/Tools/verify.py`. Review `git diff --check`, `git diff --cached --stat` and `git status -sb`. Commit only intended sources on the authorized branch.
- Push and open or update the linked PR without waiting for a coordinator. The author owns every push through verified merge, including documentation and retries. Confirm Actions started on that commit. Watch checks and reviews in the owning thread. If only the parent receives events, send it the PR URL and commit so it can relay them.
- Check required jobs, reviews, logs and annotations on the latest revision. Missing, skipped, cancelled or superseded checks cannot prove success. Resolve conflicts and failures, recheck every push and report blockers. Keep hooks and the required “Game logic and project assets” check aligned with branch rules. Pin Actions to full commit SHAs.
- For ordinary features, fixes and retirement of old paths, required CI is the sole verification gate. Preserve functional acceptance and required reviews. The user and Majula own [release verification](https://github.com/stphung/quest-unreal/issues/210). Once acceptance, checks and reviews pass, squash-merge to main. Verify the tested change on remote main and record the tested commit, PR and merge commit.
