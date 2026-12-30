# Bring terminal Quest saves into Unreal

Each import creates an independent Act I account. Unreal reads your terminal saves without changing them. The importer skips Act II heroes, legacy Git history and credentials.

## In the packaged game

The first time you open Quest, press **Tab** to bring your heroes. If you play the terminal game on this computer, they are already listed. Otherwise press **O** and choose your Quest folder. It is usually `.quest` in your home folder, and choosing the home folder works too.

Press **Enter** to review, again to copy, and again to open the copy. All your heroes come over with your Haven, Soulforge, achievements, Deep and Loom. This happens once. The two games then keep separate progress.

The rest of this guide is for `./Unreal/play.sh`. The keys are the same.

## Find a hero you already played

At **Choose a hero**, look under **Other accounts**. From an imported roster, press **L**, then **Enter** to open **Local heroes**. Press **Tab** to see all accounts, including any older copies. Use **↑ ↓** to compare hero names, levels, ranks and play time. Press **Enter** to open a roster, then choose your hero. There is no need to import again.

Each roster has its own hero slots and shared progress. Copy numbers are display labels, ordered from oldest to newest. They can change if you move a folder out of the library. Your selection follows the original folder.

## Import your heroes

Finish an active fishing trip or challenge before quitting terminal Quest. The original save keeps fishing progress and an active dungeon, but the current cast and challenge board reset on load. Close terminal Quest, then run this command from the project root to preview your saves.

```sh
./Unreal/play.sh --import-cli
```

Already playing? Press **Tab** on **Choose a hero** or the first **Create a hero** screen. Press **I** to highlight **Import a CLI save**. Once you have copies, **Tab** starts on your current account.

1. Press **O** for a folder of up to three heroes or **F** for one hero’s JSON file.
2. Check the heroes and **Shared progress**. Even a single hero brings along any matching `achievements.json`, `haven.json`, `enhancement.json` (Soulforge), `deep.json` and `loom.json` in the same folder. These are matched by filename. Keep only files from that account together. Missing systems appear under **Fresh in this copy**.
3. Use **Left/Right** to check warnings. Press **Enter** to review and **Enter** again to create a separate copy. If the same hero ID already exists in Unreal, **E** shows the matching roster. **Enter** at confirmation also highlights that roster. Only **C** at this repeat-import confirmation makes another independent copy.
4. At **Your copy is ready**, **Enter** opens the new roster. **Esc** keeps the current roster and saves the copy for later. Even if you quit here, the new roster stays available under **Tab**.
5. Choose a hero with **↑ ↓** and press **Enter** to play. Opening that hero applies eligible offline progress. Play before renaming because a rename resets the save time. Imported heroes, and heroes created before the choice existed, start as the male hero. Press **← →** on the hero list to switch. Terminal Quest has no such choice, so Unreal keeps it in its own `.hero-figures` file beside the saves. An import from a folder that has this file, such as one of the game’s own backups, brings the choice with it.

If you deleted your last hero in terminal Quest, choose the original folder with **O**. The preview will say **Shared progress only** if the folder contains just the recognized account files. Review the systems listed, create the copy, open its roster and name a new hero. Your shared unlocks carry over. An unreadable or unsupported hero file in a folder with no usable heroes can prevent this option.

The default folder is `~/.quest`. If configured, `QUEST_CLI_DIR` takes priority over `QUEST_DIR`. You can also supply a folder or file directly with `./Unreal/play.sh --import-cli "$HOME/Downloads/My hero.json"`.

## If a save was interrupted

Choose the original collection or hero. Quest checks the entire pending save before preview and again before copying. When all parts match, the preview includes the finished save. The original files stay untouched. If the save is busy, Quest retries for up to six seconds. **Esc** cancels. A change can require a new review.

If recovery files are missing or conflict, Quest can offer a dated backup from the same account with matching hero IDs. Check the date, hero ranks and shared progress. Any progress after that backup may be missing. **Enter** reviews it. If Quest finds an existing hero, **Enter** selects that account and **C** makes a separate copy. Otherwise, a second **Enter** confirms the copy. **Esc** goes back. To try the original again, close the other game and press **R**. You can also leave Accounts and keep playing your current roster.

## Older terminal saves

Current Quest writes version 2 character JSON. The preview also accepts version 1 when the original loader can read the character and the required fields are present. The old single-character migration used the name **Imported Character**. That name still opens. Raw `save.dat` files are outside this importer’s scope.

A character named **Deep**, **Haven**, **Achievements**, **Enhancement** or **Loom** can occupy a filename now used for shared progress. The preview displays both the terminal name and the available name for the copy, such as **Deep 2**. Check the shared systems marked **Fresh in this copy**. A character file cannot supply the missing system data.

For these names, only the character name changes in the copy. The character ID, stored time and other fields stay intact. An existing **Deep 2** in the same import keeps its name. The older hero then gets **Deep 3**. Back out before confirming if you want to keep the terminal name. Each original file stays untouched.

A character named **Colony** or **Voyage** keeps its name, and plays and saves as before. Quest has reserved both names for Act II, so you can no longer give them to a new character.

## Switch accounts

Press **Esc** in the field to return to the roster. If warned about pending challenges, **Enter** forfeits them and **Esc** keeps you in the game. Press **Tab** on the roster, highlight **Local heroes** or a numbered **CLI copy** with **↑ ↓**, then press **Enter**. Quest remembers the roster you open. Browsing other rosters and pressing **Esc** keeps your current choice.

Back up `Unreal/Saved/QuestProfiles` before clearing Unreal’s generated files. It holds every local hero and imported copy.

## If you see a warning

- **Previous copy unavailable.** Quest shows your local account. If you restore the missing copy without choosing another roster, Quest can reopen it next time. Opening the local roster, playing a local hero or creating one remembers Local heroes instead. If Quest cannot save this choice, it will ask you to choose the roster again next time.
- **Missing or changed files.** Close other sessions. Press **R** in Accounts to refresh or choose the new location with **O** or **F**.
- **Skipped or unsupported data.** Check the listed heroes before confirming. Try a compatible Act I backup for damaged or newer saves. A legacy Loom warning means its progress resets when the copy opens.
- **Cannot load shared progress.** If a character file named like a shared file, such as `loom.json`, was copied into an Unreal account by hand, that account stays locked so that nothing overwrites the character. Copy the folder to a place outside Unreal and import it. The character gets a free name such as **Loom 2**.
- **Account protected.** Saving is paused. Use **Tab** if offered to reopen a restored copy or switch accounts. If only **Esc** is available, quit and check permissions. Keep Unreal profiles separate from terminal saves and select files and folders without links.
