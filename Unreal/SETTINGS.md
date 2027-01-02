# Settings and controls

What the game menu offers, and why. The research covers platform guidelines, recent games and Unreal’s own documentation, reviewed in January 2027. The code is in [Preferences.cpp](Source/Quest/Preferences.cpp), [QuestUserSettings.cpp](Source/Quest/QuestUserSettings.cpp), [Menu.cpp](Source/Quest/Menu.cpp) and [Controls.cpp](Source/Quest/Controls.cpp).

## What most games offer, and what Quest does

| Common setting | In Quest | Reason |
| --- | --- | --- |
| Window mode and size | Windowed or borderless fullscreen, with the sizes that fit the display | A new window goes back after 15 seconds unless the player keeps it. Alt+Enter and F11 return to the size of the last window. |
| Frame rate limit | 30, 60, 120, Match display or Unlimited. Starts at 60 fps. | Match display follows the active screen’s refresh rate, falling back to 60 fps if unknown. VSync is independent. [Minecraft’s energy study](https://learn.microsoft.com/en-us/gaming/sustainability/case-studies/case-studies-minecraft) found that limits save real power. |
| Limit in the background | 30 fps at first | The clock and the rewards keep full speed. |
| VSync, brightness, performance | Off, FPS or Detailed for the counter. Detailed shows the engine’s smoothed frame time and approximate world resolution. | Standard on PC. |
| HDR output | Off by default. Available on a compatible Mac display with extended range enabled. | Try for 15 seconds, then keep for this session or restore SDR. |
| Graphics preset | Low, Medium, High, Ultra or Custom | One choice covers every area and live scene. Changing a detail starts Custom from the current picture. |
| World resolution | 67%, 83% or Native, plus 50% on Macs with frame generation | Only the 3D scene changes resolution. Text stays sharp. Native uses the full window resolution when the dynamic target is off. |
| Dynamic target | Off, 30, 60 or 120 fps | [Unreal dynamic resolution](https://dev.epicgames.com/documentation/unreal-engine/dynamic-resolution-in-unreal-engine) varies the world resolution from 50% up to the selected resolution. The foreground limit caps the target. A busy CPU can still slow the game. |
| Sharpening | 0–100% | Raise this to emphasize edges, or lower it to avoid bright outlines. Changing resolution leaves this slider alone. |
| Anti-aliasing | Off, FXAA, TAA, TSR, plus MetalFX and Spatial on supported Macs | [TSR](https://dev.epicgames.com/documentation/en-us/unreal-engine/temporal-super-resolution-in-unreal-engine) and MetalFX use recent frames to reconstruct detail. Try 83% first. [MetalFX Spatial](https://developer.apple.com/documentation/metalfx/mtlfxspatialscaler) enlarges one frame after TAA. Try it at 67% or 83% in SDR. At native size only TAA runs. Both Apple modes work with a dynamic target and fall back to TSR if unavailable. |
| Frame generation | Off by default, or MetalFX 2× on a compatible Mac | [MetalFX interpolation](https://developer.apple.com/documentation/metalfx/interpolating-frames-with-metalfx) draws an extra image between rendered frames in the field. The game still processes input at the base frame rate. |
| Lighting | Off, Low, Medium or High | Sets the sampling budget for bounced light (global illumination). Direct lights remain when off. |
| Ray tracing | Auto or Off | Auto permits hardware rays for compatible effects. Unsupported devices use software tracing. Off, Low and Medium also stop Unreal from preparing rays. **Players on a Mac can't turn it on**: the row says “Disabled due to compatibility issues”, because UE 5.9 leaks memory while it traces rays there ([#427](https://github.com/stphung/quest-unreal/issues/427)). Development builds keep it. Set `Quest.PlayerRays 1` to see what a player on a Mac gets. [#435](https://github.com/stphung/quest-unreal/issues/435) tracks the fix from Epic. Quest manages MegaLights internally. |
| Shadows | Low, Medium or High | High needs virtual shadow maps. Lower levels use standard maps. |
| Reflections | Off, Standard or High | Standard uses the current view. High uses Lumen to reflect objects outside the picture. |
| Separate volumes | Main, Music, Sound effects, Films, and mute in the background | [Xbox guideline 105](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/105). Main scales every category. **Play a test sound** uses Main alone. Moving a category slider previews that category at the current Main volume. |
| Key remapping | Every shortcut, by swapping two keys | [Xbox guideline 107](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/107). A swap can’t leave an action without a key. |
| Text size | Standard or large for the small text | [Xbox guideline 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) and the [Steam Deck requirements](https://partner.steamgames.com/doc/steamhardware/compat?l=english). |
| Color vision | Off, Deutan, Protan or Tritan with strength 1–10 | [Unreal’s correction](https://dev.epicgames.com/documentation/unreal-engine/BlueprintAPI/Widget/Accessibility/SetColorVisionDeficiencyType) starts off. Compare the two red–green modes or try blue–yellow. Check without color affects just the sample. Sudoku also marks entries with a line and repeats with a box and an exclamation mark. |
| Menu contrast and sword pointer | Standard or High contrast, Standard or Large sword | Emphasize focus and enlarge the hardware cursor while keeping the tip on target. |
| Reduce motion and background blur | Independent switches | Reduce motion calms cloth and leaves story scenes for replay. Turn off background blur to see distant detail. |
| Combat numbers | All, Key events or Off | Key events keeps critical hits, blocks and healing. Health bars and combat rules stay the same. |
| Restore defaults | For each page | On Graphics, **R** uses the last recommendation without testing again. |

## Try MetalFX frame generation

Use a supported Mac running macOS 26 or later and a display running at 60 Hz or faster. Windowed and borderless fullscreen work up to 3840 × 2160, including letterboxed views. For HDR, turn on **Display → HDR output** and keep the preview. The game verifies extended range on the current screen. HDR starts off each launch.

In **Graphics**, select **Frame generation → MetalFX 2×**. It takes effect on returning to the field. Quest selects MetalFX temporal anti-aliasing, turns Dynamic target off and keeps the current world resolution. Try 83% on the built-in screen or 50% at 4K. The HUD stays at output resolution. Changing to another anti-aliasing method or enabling a dynamic target turns off generation. A named preset suspends the Custom mix until you restore it.

**Display → Frame rate limit** caps the target including generated images. Choose **Match display** to follow the current screen. For variable refresh with no fixed rate reported, the Mac uses the screen’s maximum as its target. A limit below 60 disables generation.

| Screen | Frame rate limit | Render cap in the field | Target with generation |
| --- | --- | --- | --- |
| 60 Hz | 120 fps | 30 fps | 60 fps |
| 120 Hz | 60 fps | 30 fps | 60 fps |
| 120 Hz | Match display | 60 fps | 120 fps |
| 144 Hz | Unlimited | 72 fps | 144 fps |

These are targets. The Mac may run slower, especially at 4K. [Physical high-refresh testing](https://github.com/stphung/quest-unreal/issues/608) remains separate. Try generation when the game can sustain half the target. If regular rendering is already smooth, leave generation off for faster input. Fast motion can leave trails.

Generation temporarily uses VSync. Menus, timed boards, display previews and background play restore the usual settings. **Display → Performance → Detailed** shows rendered FPS and the rate of generated images confirmed by the display. Frame time refers to rendering. Quest cannot measure a combined display rate. After four seconds without confirmations, Quest restores normal rendering. Lower world resolution and return to the field to retry. A MetalFX device or encoding failure requires a restart.

## Audio

**Sound effects** includes the Journey chime, boss entrances and the first welcome to a new land, which combines wind and a short musical phrase. **Films** controls the complete soundtrack of a story scene, including its music. In the [gameplay audio trial](https://github.com/stphung/quest-unreal/issues/13), **Music** controls the gameplay score and **Sound effects** also covers ambience, menu navigation, actions and challenges. A slider preview plays on its own, without a second menu click.

## HDR on Mac

Open **Display → HDR output**. If you see **SDR only**, check that the display supports HDR and that macOS has enabled it. Quest checks the active display’s [potential extended range](https://developer.apple.com/documentation/appkit/nsscreen/maximumpotentialextendeddynamicrangecolorcomponentvalue) and Unreal’s output support. It leaves the system setting alone. Offscreen games stay in SDR.

Quest allows five seconds for the active display to report headroom above 1.0 and the viewport to switch to scRGB or PQ. If either is missing, Quest restores SDR. Keep the preview within 15 seconds. Escape, focus loss during the trial, an unsupported output or switching monitors brings back SDR. The next launch starts in SDR too. While HDR is active, match **Peak brightness** to the display. [Unreal’s HDR output](https://dev.epicgames.com/documentation/en-us/unreal-engine/high-dynamic-range-display-output-in-unreal-engine) uses a fixed 203-nit paper white on this Metal path. Changing the peak leaves SDR brightness alone. Physical HDR checks and Windows integration are tracked in [#490](https://github.com/stphung/quest-unreal/issues/490) and [#525](https://github.com/stphung/quest-unreal/issues/525).

## Graphics choices

| Preset | Resolution and sharpening | Anti-aliasing | Lighting | Ray tracing | Shadows | Reflections |
| --- | --- | --- | --- | --- | --- | --- |
| Low | 67%, 80% | TAA | Low | Off | Low | Off |
| Medium | 83%, 65% | TAA | Low | Off | Medium | Standard |
| High | 100%, 55% | TSR | High | Auto when supported. Off for players on a Mac | High when supported, otherwise Medium | Standard |
| Ultra | 100%, 55% | TSR | High | Same as High | Same as High | High |

**Ultra** adds Lumen reflections at native world resolution. Try it near polished surfaces or water. It is never recommended automatically. Like High, it respects the current device’s ray tracing and shadow limits.

When comparing anti-aliasing, watch leaves against the sky and flags against their poles as the camera moves. [Wind motion](MATERIALS.md#use-the-library-in-another-material) follows the scene clock on every preset. Holding a story frame stops that motion. Pausing combat can leave the wind running.

**Compare presets** keeps the scene playing. Click a preset or use Left and Right on the keyboard or controller. Watch the rendered FPS, frame time in milliseconds and world resolution. Each change starts a fresh average after one second of warmup. The first reading appears after another half second. Frame time includes waits for the frame limit and VSync. Choose **Keep** to save, or **Restore** to return. Losing focus or waiting 30 seconds after the last selection also restores the original. A saved Custom mix stays available.

First launch saves Medium before running Unreal’s [hardware benchmark](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UGameUserSettings/RunHardwareBenchmark). A failed or interrupted check leaves a usable setting. Quest calls the underlying scalability benchmark directly to avoid changing Unreal’s saved quality groups. It discounts GPU results above 1920 × 1080 in proportion to drawable pixels. The lower of Unreal’s shadow and global illumination tiers selects Low below engine High, Medium at engine High and High at Epic. When hardware rays are available, automatic High also requires at least 10 GiB of dedicated video memory. That conservative cutoff leaves headroom for ray tracing, which the synthetic benchmark does not measure. High remains selectable on smaller cards. This is an estimate for a 60 fps target. Calibrate it with sustained game measurements on each platform. **Check my system** runs the hardware check again. From the field it first measures the current scene using [Unreal’s frame timing data](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/IPerformanceDataConsumer). The hero continues playing. Compare the same encounter at the same window size and frame limit. The result describes what happened on screen, including movement, combat and effects present during the sample. A quiet field cannot predict a crowded battle.

The check allows one second to settle, then collects ten seconds of rendered frames. It reports average FPS and the time within which 95% of frames finished. Lower times mean smoother play. Quest discards the sample if a frame takes longer than two seconds, the window changes size or display, or the refresh rate or frame target changes. Back or loss of focus cancels it. A slow sample can lower the hardware recommendation when average FPS falls below 93% of the target or the 95th percentile exceeds 1.5 frame budgets. These starting thresholds need calibration on more devices. The check uses the chosen dynamic target or 60, bounded by the foreground frame limit and, with VSync, the known refresh rate. **Apply preset** changes the picture. **Cancel** keeps the current settings. The last successful recommendation is available with **R**.

Select **Custom** to start with what you see. Your first edit saves one independent mix. Selecting **Custom** again brings back your last edits. Confirm before replacing a different mix from a named preset. Older Performance and Smooth choices become Low and Medium. An existing Native selection keeps its full reflections until you change it. An older scale between levels shows as Custom until you change World resolution. Its sharpening value stays independent. Named presets keep a fixed world resolution. Presets leave Comfort alone after setup.

[Diablo IV’s accessibility menu](https://news.blizzard.com/en-us/article/23954932/combatting-demons-with-accessibility-in-diablo-iv) and [Baldur’s Gate 3’s graphics menu](https://www.pcgamesn.com/baldurs-gate-3/best-settings-pc) were useful comparisons.

## Left out on purpose

- **Field of view, camera shake and mouse sensitivity.** The camera is fixed. Quest uses the system’s pointer speed and draws its own sword at the display scale.
- **Textures, foliage and view distance.** The scenes are small.
- **Windows upscalers and frame generation.** [Milestone 25](https://github.com/stphung/quest-unreal/milestone/25) tracks these separately.
- **Subtitles and languages.** The scenes have no speech, and Quest has only English text.
- **Difficulty and game speed.** Those are Quest’s rules.

## How the controls work

- Each prompt on the screen is also a button. Rows, tabs, squares and boards take clicks. The controller has an on-screen grid for typing a name.
- A click moves Quest’s own cursor and then presses the key that the screen shows. The rules can’t tell a mouse from a keyboard.
- One press counts per picture, so a pile of clicks after a stall can’t confirm something unseen. Timed boards are exempt.
- A button acts when it is released on the place where it was pressed. Moving away first cancels it.
- Timed boards pause through Quest’s own forfeit prompt when the menu opens or the window loses focus.
- A mouse can be faster than keys on the boards that ask for a direction or a column. The rules, timing and rewards are the same.

The [controller guide](README.md#controls) lists the defaults. Automatic uses the model reported by Unreal. If a driver reports only a generic gamepad, choose Xbox or PlayStation here. Confirm defaults to the bottom button. Swapping it also moves Back. Back resumes at the forfeit question. To give up, highlight Forfeit and confirm, or press the top button at the question. [Issue #23](https://github.com/stphung/quest-unreal/issues/23) tracks hardware testing.

## Where settings are kept

Unreal owns the window, the frame rate limits and VSync. It opens the window before any of Quest’s code runs, from the settings object that [DefaultEngine.ini](Config/DefaultEngine.ini) names. [DefaultGameUserSettings.ini](Config/DefaultGameUserSettings.ini) holds the first window. The object saves a window only once the player keeps it, so a game that closes or fails during those 15 seconds opens the previous one. The menu keeps no second copy.

An ordinary game writes these to `[/Script/Quest.QuestUserSettings]` and everything else to `[Quest.Preferences]`, both in `Unreal/Saved/Config/MacEditor/GameUserSettings.ini`, `WindowsEditor` on Windows or `LinuxEditor` on Linux. The file belongs to this computer. It holds nothing about a hero, and Quest’s accounts and imports never see it. Another section, `[Quest.Memory]`, keeps the names of mercenaries who did not come back from The Deep, because Quest itself only counts them. Their lamps over the camp come from there. It also keeps which hair and which dye each mercenary wears. On another computer the lamps burn without names, and the people choose their colors again. Checks and live tests use Medium (Smooth) by default. Screenshot and motion reviews use Native. These runs neither read nor write personal settings. A check that needs its own file names one with `-GameUserSettingsINI=`. `--smooth` and `--native` replace the quality for one launch.
