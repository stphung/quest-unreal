# Bring terminal Quest saves into Unreal

Each import creates an independent Act I account. Unreal reads your terminal saves without changing them. Act II heroes and Time Vault history stay in terminal Quest.

## Import your heroes

Finish an active fishing trip or challenge before quitting terminal Quest. The original save keeps fishing progress and an active dungeon, but the current cast and challenge board reset on load. Close terminal Quest, then run this command from the project root to preview your saves.

```sh
./Unreal/play.sh --import-cli
```

Already playing? Press **Tab** on **Choose a hero** or the first **Create a hero** screen. Select **Import a CLI save**.

1. Press **O** for a folder of up to three heroes or **F** for one hero’s JSON file.
2. Check the heroes and **Shared progress**. Even a single hero brings along any matching `achievements.json`, `haven.json`, `enhancement.json` (Soulforge), `deep.json` and `loom.json` in the same folder. These are matched by filename. Keep only files from that account together. Missing systems appear under **Will start fresh**.
3. Use **Left/Right** to read additional warnings, including any skipped files. Press **Enter** to review. The first page returns so you can check shared progress again. Press **Enter** a second time to create the copy. **Esc** backs out.
4. Choose a hero with **Up/Down** and press **Enter** to play. Opening that hero applies eligible offline progress. Play before renaming because a rename resets the save time.

If you deleted your last hero in terminal Quest, choose the original folder with **O**. The preview will say **Shared progress only** if the folder contains just the recognized account files. Review the systems listed, create the copy and name a new hero. Your shared unlocks carry over. An unreadable or unsupported hero file in a folder with no usable heroes can prevent this option.

The default folder is `~/.quest`. If configured, `QUEST_CLI_DIR` takes priority over `QUEST_DIR`. You can also supply a folder or file directly with `./Unreal/play.sh --import-cli "$HOME/Downloads/My hero.json"`.

## Older terminal saves

Current Quest writes version 2 character JSON. The preview also accepts version 1 when the original loader can read the character and the required fields are present. The old single-character migration used the name **Imported Character**. That name still opens. Raw `save.dat` files are outside this importer’s scope.

A character named **Deep**, **Haven**, **Achievements**, **Enhancement** or **Loom** can occupy a filename now used for shared progress. The preview displays both the terminal name and the available name for the copy, such as **Deep 2**. Check the shared systems marked **Will start fresh**. A character file cannot supply the missing system data.

For these names, only the character name changes in the copy. The character ID, stored time and other fields stay intact. An existing **Deep 2** in the same import keeps its name. The older hero then gets **Deep 3**. Back out before confirming if you want to keep the terminal name. Each original file stays untouched.

## Switch accounts

Press **Esc** in the field to return to the roster. If warned about pending challenges, **Enter** forfeits them and **Esc** keeps you in the game. Press **Tab** on the roster, highlight **Local heroes** or a dated **CLI copy** with **Up/Down**, then press **Enter**.

Back up `Unreal/Saved/QuestProfiles` before clearing Unreal’s generated files. It holds every local hero and imported copy.

## If you see a warning

- **Missing or changed files.** Close other sessions. Press **R** in Accounts to refresh or choose the new location with **O** or **F**.
- **Skipped or unsupported data.** Check the listed heroes before confirming. Try a compatible Act I backup for damaged or newer saves. A legacy Loom warning means its progress resets when the copy opens.
- **Account protected.** Saving is paused. Use **Tab** if offered to reopen a restored copy or switch accounts. If only **Esc** is available, quit and check permissions. Keep Unreal profiles separate from terminal saves and select files and folders without links.
