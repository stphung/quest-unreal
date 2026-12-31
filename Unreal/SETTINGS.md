# Settings and controls

What the game menu offers, and why. The research covers platform guidelines, recent games and Unreal’s own documentation, read in December 2026. The code is in [Preferences.cpp](Source/Quest/Preferences.cpp), [QuestUserSettings.cpp](Source/Quest/QuestUserSettings.cpp), [Menu.cpp](Source/Quest/Menu.cpp) and [Controls.cpp](Source/Quest/Controls.cpp).

## What most games offer, and what Quest does

| Common setting | In Quest | Reason |
| --- | --- | --- |
| Window mode and size | Windowed or borderless fullscreen, with the sizes that fit the display | A new window goes back after 15 seconds unless the player keeps it. Alt+Enter and F11 return to the size of the last window. |
| Frame rate limit | 30, 60, 120 or unlimited. 60 at first | [Minecraft’s energy study](https://learn.microsoft.com/en-us/gaming/sustainability/case-studies/case-studies-minecraft) found that limits save real power. Quest often runs for hours beside other work. |
| Limit in the background | 30 fps at first | The clock and the rewards keep full speed. |
| VSync, brightness, frame counter | Yes | Standard on PC. |
| Graphics preset | Low, Medium, High or Custom | One choice covers every area and live scene. Changing a detail starts Custom from the current picture. |
| Image detail | Low, Medium or High | Combines world resolution and sharpening. Text stays sharp at every level. |
| Anti-aliasing | Off, FXAA, TAA or TSR | [Temporal reconstruction](https://dev.epicgames.com/documentation/en-us/unreal-engine/temporal-super-resolution-in-unreal-engine) can keep fine edges steady in motion. |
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

## Audio

**Sound effects** includes the Journey chime, boss entrances and the first welcome to a new land, which combines wind and a short musical phrase. **Films** controls the complete soundtrack of a story scene, including its music. In the [gameplay audio trial](https://github.com/stphung/quest-unreal/issues/13), **Music** controls the gameplay score and **Sound effects** also covers ambience, menu navigation, actions and challenges. A slider preview plays on its own, without a second menu click.

## Graphics choices

| Preset | Image detail | Anti-aliasing | Lighting | Ray tracing | Shadows | Reflections |
| --- | --- | --- | --- | --- | --- | --- |
| Low | 67% | TAA | Low | Off | Low | Off |
| Medium | 83% | TAA | Low | Off | Medium | Standard |
| High | 100% | TSR | High | Auto when supported. Off for players on a Mac | High when supported, otherwise Medium | Standard |

First launch saves Medium before running Unreal’s [hardware benchmark](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UGameUserSettings/RunHardwareBenchmark). A failed or interrupted check leaves a usable setting. Quest calls the underlying scalability benchmark directly to avoid changing Unreal’s saved quality groups. It discounts GPU results above 1920 × 1080 in proportion to drawable pixels. The lower of Unreal’s shadow and global illumination tiers selects Low below engine High, Medium at engine High and High at Epic. When hardware rays are available, automatic High also requires at least 10 GiB of dedicated video memory. That conservative cutoff leaves headroom for ray tracing, which the synthetic benchmark does not measure. High remains selectable on smaller cards. This is an estimate for a 60 fps target. Calibrate it with sustained game measurements on each platform. **Check my system again** updates the recommendation on success. **Apply preset** changes the picture. **Cancel** keeps it.

Select **Custom** to start with what you see. Your first edit saves one independent mix. Selecting **Custom** again brings back your last edits. Confirm before replacing a different mix from a named preset. Older Performance and Smooth choices become Low and Medium. An existing Native selection keeps its full reflections until you change it. An older custom scale or sharpening between levels shows as Custom until you change Image detail. Presets leave Comfort alone after setup.

[Diablo IV’s accessibility menu](https://news.blizzard.com/en-us/article/23954932/combatting-demons-with-accessibility-in-diablo-iv) and [Baldur’s Gate 3’s graphics menu](https://www.pcgamesn.com/baldurs-gate-3/best-settings-pc) were useful comparisons.

## Left out on purpose

- **Field of view, camera shake and mouse sensitivity.** The camera is fixed. Quest uses the system’s pointer speed and draws its own sword at the display scale.
- **Textures, foliage, view distance and frame generation.** The scenes are small, or the choice would do nothing on this Mac.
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
