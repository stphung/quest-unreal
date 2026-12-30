# Settings and controls

What the game menu offers, and why. The research covers platform guidelines, recent games and Unreal’s own documentation, read in December 2026. The code is in [Preferences.cpp](Source/Quest/Preferences.cpp), [QuestUserSettings.cpp](Source/Quest/QuestUserSettings.cpp), [Menu.cpp](Source/Quest/Menu.cpp) and [Controls.cpp](Source/Quest/Controls.cpp).

## What most games offer, and what Quest does

| Common setting | In Quest | Reason |
| --- | --- | --- |
| Window mode and size | Windowed or full screen, with the sizes that fit the display | A new window goes back after 15 seconds unless the player keeps it. Alt+Enter and F11 return to the size of the last window. |
| Frame rate limit | 30, 60, 120 or unlimited. 60 at first | [Minecraft’s energy study](https://learn.microsoft.com/en-us/gaming/sustainability/case-studies/case-studies-minecraft) found that limits save real power. Quest often runs for hours beside other work. |
| Limit in the background | 30 fps at first | The clock and the rewards keep full speed. |
| VSync, brightness, frame counter | Yes | Standard on PC. |
| Quality presets | Smooth by default, Native, Performance or Custom | One choice covers every area and live scene. Changing a detail starts Custom from the current picture. Press **R** on Graphics to restore Smooth. |
| Resolution scale, anti-aliasing, depth of field, sharpening | Yes | These have a visible effect or cost here. See Unreal’s [scalability reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/scalability-reference-for-unreal-engine) and [TSR guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/temporal-super-resolution-in-unreal-engine). |
| Global illumination | Off, Low, High or Cinematic | Cinematic uses the densest Lumen sampling. Lower it to save time on each frame. |
| Hardware ray tracing | Auto or Off | Auto lets Lumen and MegaLights use hardware rays when available. Off allows software tracing. Hardware support varies by computer. |
| MegaLights | On or Off | Controls how groups of lamps cast shadows in the world. |
| Shadows | Low, High or Virtual | Virtual shadow maps preserve fine detail on supported hardware. Low and High use conventional shadow maps. |
| Reflections | Off, Screen space or Lumen | Screen space uses the current view. Lumen can also reflect objects outside the picture. |
| Separate volumes | Main, music, effects, films, and mute in the background | [Xbox guideline 105](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/105). Only the film has sound today. Music and effects wait for [issue #13](https://github.com/stphung/quest-unreal/issues/13). |
| Key remapping | Every shortcut, by swapping two keys | [Xbox guideline 107](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/107). A swap can’t leave an action without a key. |
| Text size | Standard or large for the small text | [Xbox guideline 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) and the [Steam Deck requirements](https://partner.steamgames.com/doc/steamhardware/compat?l=english). |
| Reduce motion, combat numbers | Yes. Reduce motion also calms the wind in cloaks and long hair. Story scenes then play only when the player picks them in Journey, without camera shake or flashes | [Xbox guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117). |
| Restore defaults | For each page | A bad choice is always reversible. |

[Diablo IV’s accessibility menu](https://news.blizzard.com/en-us/article/23954932/combatting-demons-with-accessibility-in-diablo-iv) and [Baldur’s Gate 3’s graphics menu](https://www.pcgamesn.com/baldurs-gate-3/best-settings-pc) were useful comparisons.

## Left out on purpose

- **Field of view, camera shake and mouse sensitivity.** The camera is fixed. Quest uses the system’s pointer speed and draws its own sword at the display scale.
- **Textures, foliage, view distance and frame generation.** The scenes are small, or the choice would do nothing on this Mac.
- **Color filters.** No screen should rely on color alone. A filter would hide that problem.
- **Subtitles and languages.** The film has no speech, and Quest has only English text.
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

An ordinary game writes these to `[/Script/Quest.QuestUserSettings]` and everything else to `[Quest.Preferences]`, both in `Unreal/Saved/Config/MacEditor/GameUserSettings.ini`, or `WindowsEditor` on a PC. The file belongs to this computer. It holds nothing about a hero, and Quest’s accounts and imports never see it. Another section, `[Quest.Memory]`, keeps the names of mercenaries who did not come back from The Deep, because Quest itself only counts them. Their lamps over the camp come from there. It also keeps which hair and which dye each mercenary wears. On another computer the lamps burn without names, and the people choose their colors again. Checks and live tests use Smooth by default. Screenshot and motion reviews use Native. These runs neither read nor write personal settings. A check that needs its own file names one with `-GameUserSettingsINI=`. `--smooth` and `--native` replace the quality for one launch.
