# Make a release of Quest

A release is a game that opens by itself, with no Unreal Editor, no source checkout and no `play.sh`. Make one when you choose to. No push, pull request or git hook builds one.

| | Mac | Windows |
| --- | --- | --- |
| Game rules and saves | Tested on every push | [Passed on December 24, 2026](https://github.com/stphung/quest-unreal/actions/runs/51694041439). Only the [release workflow](../.github/workflows/release.yml) tests them, so run it again before a release |
| Packaged game | Built, played and resumed on an Apple silicon Mac | Built, played and resumed on the Windows PC that built it. Not tried on a PC without the developer tools |
| Signature | Ad hoc. Steam needs a notarized app, which needs an Apple Developer ID | Unsigned |

**Working on Steam?** [Issue #22](https://github.com/stphung/quest-unreal/issues/22) lists what must be proved again before the first upload. [Issue #6](https://github.com/stphung/quest-unreal/issues/6) tracks what is left, including clean computers and the save transfer. [Issue #10](https://github.com/stphung/quest-unreal/issues/10) holds the full checklist before anyone is invited.

## What each computer can make

| | On a Mac | On a Windows PC |
| --- | --- | --- |
| Package the Mac game | Yes | No. The Unreal that Epic installs on Windows can't build for a Mac |
| Sign and notarize it | Yes | No. Apple's tools run only on a Mac |
| Package the Windows game | No. Microsoft's compiler and libraries run only on Windows | Yes |
| Prepare the Steam upload | Both games | Only the Windows game. Windows loses the permissions and links inside a Mac app |

So whichever one you work on, have the other do its half from the same commit:

1. Get the commit onto the other computer and run [`make release`](#build-and-check-the-game) there. You can do that by hand, or start an agent on it from this one, for example with T3 Code's linked computers.
2. Copy the finished Windows folder to the Mac. It holds only ordinary files, so any copy will do. The next steps check that every file arrived.
3. Leave the Mac folder on the Mac. If it has to travel, pack it with `ditto -c -k --keepParent FOLDER game.zip` and unpack it only on a Mac.
4. [Prepare the upload](#prepare-the-steam-upload) on the Mac with both folders.

## Release to Steam, step by step

An agent does these only when the user asks for a release. Stop at the first failure and report it.

1. **Choose the commit.** Use one that is on main with passing checks. Check out the same one on the Mac and the Windows PC, and run `make setup` on both. `git status` must show no changes, because an edited build can't be uploaded.
2. **Find the Steam numbers.** The app and depot IDs belong in [issue #22](https://github.com/stphung/quest-unreal/issues/22). The Playtest and the release game have different ones. If they are missing, ask the user and never guess.
3. **Prepare signing on the Mac.** Set `QUEST_SIGN_IDENTITY` and `QUEST_NOTARY_PROFILE` as in [Sign the Mac app](#sign-the-mac-app-for-steam). Without them the build works, but the upload refuses it.
4. **Test on both.** Close the editor, run `./Unreal/play.sh --build`, then `make check-engine`. Record each result and its `assets` line.
5. **Build on both.** Run `make release STEAM_APP=ID` for Quest Playtest, or `make release EDITION=release STEAM_APP=ID` for Quest. [Read what it checks](#build-and-check-the-game) and look at the screenshots in `logs`.
6. **Bring the folders together.** Copy the whole Windows release folder to the Mac. Leave the Mac folder where it is.
7. **Preview the upload on the Mac.** Run [`release.py steam`](#prepare-the-steam-upload) with both folders and `--branch internal`. Fix every line that starts with `NOT READY TO UPLOAD`, then run it again with `--upload`.
8. **Hand over to the user.** Give them the printed `steamcmd` command. Only they sign in, upload and set a branch live. Never ask for their Steam password or code.
9. **Check what Steam installed** on both computers with [`release.py installed`](#check-what-steam-installed), then finish [the list for a person](#before-anyone-else-plays). Record the commit and results in #22.

## Build and check the game

For changes to `Standalone.cpp`, build rules, targets, `Unreal/Build` or packaging settings, build and test the actual Quest Playtest package on the target host. Preserve save paths and sandbox behavior. [Steam Cloud](#set-up-steam-cloud) syncs only `Cloud/heroes.json`.

Unreal release builds, release workflows and uploads require an explicit user request. Never trigger them on push, PR, hook or schedule. Recheck both platforms for [Steam](https://github.com/stphung/quest-unreal/issues/22).

Close the editor, commit your work, then run this on the platform you are building for.

```sh
make release                   # Quest Playtest
make release EDITION=release   # Quest
```

This runs `make smoke`, then packages the game with `python3 -B Unreal/Tools/release.py build`. Without Make, run `python3 -B Unreal/Tools/verify.py --strict --only smoke` and then that command, with `--edition release` for Quest.

First run `make check-engine` on the same commit and record its `assets` line with the release. That is the only check that runs Unreal’s [asset validation](BUILD.md#asset-validation) over all the art. It never builds a release or uploads anything, and `release.py` does not repeat it.

Add `STEAM_APP=ID` for a build that goes to Steam, or `--steam-app ID` without Make. It gives each Steam player their own heroes and turns on Steam Cloud. Without it, the game never looks for Steam.

Each run makes a new folder in `Unreal/Saved/Releases`, about 1 GB. Delete old ones by hand.

| In the folder | What it is |
| --- | --- |
| `game` | Exactly what Steam installs. Ship nothing else |
| `release.json` | The revision, Quest rules, tool versions, check results and a hash of every file |
| `logs` | Build output, Unreal's file lists and screenshots from the check |
| `symbols` | What you need to read a crash report. Keep it for as long as anyone plays that build |

The build then checks the finished files. Run `release.py check FOLDER` to repeat this.

- **contents**: every model, font, setting, library and [license notice](#give-credit-in-the-package) is there, and no saves, editable art, debug files or credentials are.
- **icon**: Quest's sunrise crest is inside both Windows programs. On a Mac, open `logs/icon.png` and look, because Xcode compresses the picture again.
- **privacy**: no file names your home folder or this checkout, or holds [the playtest tools](PLAYTEST.md#jump-to-any-point-in-act-i). If only the Rust library fails, it may be left from an older build. Delete `Unreal/Bridge/target/package` and build again.
- **library**: the library inside the package saves, resumes and imports a terminal roster.
- **signature**: on a Mac, the app is sealed, has no sandbox and lets the Steam overlay load. A notarized app must also pass the test that a player's Mac runs before it first opens.
- **play**: the game opens three times in throwaway folders. The first run creates a hero, plays and shows the start of every cinematic. The second must find that hero with its progress. The third plays another computer that gets only the Steam Cloud file, and must find the hero too. A window appears for a minute or two. Look at `logs/1-Package-Arrival-*.png`, the hero's first two seconds. `play-1.json` counts the shaders that were still compiling at each one.

A release built from uncommitted work can be tested but not uploaded.

## Where players' saves go

| | Mac | Windows |
| --- | --- | --- |
| Quest Playtest | `~/Library/Application Support/Quest Playtest` | `%LOCALAPPDATA%\Quest Playtest` |
| Quest | `~/Library/Application Support/Quest` | `%LOCALAPPDATA%\Quest` |

A Steam build adds a folder named after the player's Steam ID, so two people can share a computer. Inside it:

| | |
| --- | --- |
| `Saved/QuestProfiles` | The heroes that the game plays |
| `Cloud/heroes.json` | A copy of every roster, and of the look chosen for each hero, in one file. The only file that Steam moves |
| `Backups` | Older copies. See [Steam Cloud](#set-up-steam-cloud) |

A build without a Steam app has only `Saved/QuestProfiles`, directly in the first folder.

The two games never open each other's saves, and neither one opens `Unreal/Saved/QuestProfiles`. Steam leaves these folders alone when it updates or removes the game. **Settle the folder names and the missing Mac sandbox before the first outside invitation.** Changing either one later hides everyone's heroes.

To give a tester a way back, ask for a copy of the `QuestProfiles` folder with the game closed. Never ask for `~/.quest`. It can hold a GitHub token.

A new player can press **Tab** to bring heroes from the terminal game. The game finds `~/.quest` by itself, and **O** opens a window to choose another folder.

## Set up a Windows PC

Follow [the setup steps](BUILD.md#set-up-a-windows-pc), then run `Unreal\play.cmd --build` to generate the art and `python3 -B Unreal/Tools/release.py build` to package the game.

To ship exactly the art that a Mac made, or to package on a PC without Blender, save a pack from the revision you are releasing:

```sh
python3 -B Unreal/Tools/release.py save-art ~/Desktop/quest-art.zip
```

Then, on the Windows PC:

```sh
git clone https://github.com/stphung/quest-unreal.git
cd quest-unreal
python -B Unreal/Tools/verify.py setup
python -B Unreal/Tools/release.py load-art C:\path\to\quest-art.zip
python -B Unreal/Tools/release.py build
```

`load-art` refuses a pack from other art sources, and never replaces a file that you edited.

## Sign the Mac app for Steam

[Steam requires](https://partner.steamgames.com/doc/store/application/platforms) Mac apps that Apple has notarized. With an Apple Developer account, install a **Developer ID Application** certificate and [store a notarytool profile](https://developer.apple.com/documentation/security/customizing-the-notarization-workflow) in your keychain. Then name both and build as usual.

```sh
export QUEST_SIGN_IDENTITY="Developer ID Application: NAME (TEAM)"
export QUEST_NOTARY_PROFILE="PROFILE"
```

The build looks for the certificate and tries the profile first, so a missing one does not cost you an hour of packaging. If Apple refuses the app, the build stops and keeps Apple's reasons in `logs/notarization.json`.

This path is written but not yet tested with Apple, because it needs that account. Every build already uses the hardened runtime and permissions that notarization expects.

## Set up Steam Cloud

The game needs only settings on Steam's website. In Steamworks, open your app, then **Application › Steam Cloud**. A Playtest has its own app ID and its own copy of these settings.

1. Set **Byte quota per user** to `50000000` and **Number of files allowed per user** to `10`.
2. Leave **Dynamic Cloud Sync** off. The game does not expect its file to change while it runs.
3. Under **Steam Auto-Cloud**, add this root path:

   | Setting | Value |
   | --- | --- |
   | Root | `WinAppDataLocal` |
   | Subdirectory | `Quest Playtest/{64BitSteamID}/Cloud`, or `Quest/{64BitSteamID}/Cloud` for the release |
   | Pattern | `heroes.json` |
   | OS | Cross-Platform |
   | Recursive | Off |

4. Add this root override. Leave its path empty:

   | Setting | Value |
   | --- | --- |
   | Original root | `WinAppDataLocal` |
   | OS | macOS |
   | New root | `MacAppSupport` |

5. **Save**, then **Publish**. Steam can take 10 minutes to notice.

### What a player sees

Steam brings the file before the game starts and sends it after the game closes. Playing on a second computer continues from the first one.

If both computers changed, Steam asks which version to keep. The game never merges them. The version that was on this computer moves to `Backups`, whole. If Steam's version has less progress, the game says so, and **Tab**, then **I**, brings the older heroes back in a separate roster.

`Backups` also gets one copy a day. The newest 20 stay. Each is an ordinary save folder that the import can read.

An older build refuses heroes that a newer Quest saved, because it would drop what it does not know. It asks the player to update.

### Try it before inviting anyone

Use two computers with the same Steam account and a build from a private branch.

1. On each one, open `steam://open/console` in a browser. Enter `testappcloudpaths ID` with your app ID, then `set_spew_level 4 4`.
2. Play on the first computer and quit. The console must show `heroes.json` going up.
3. Start the game on the second one. The same hero must be there.
4. Turn off the network on both, play on both, then turn it on again. Steam must ask. Try each answer.
5. Enter `testappcloudpaths 0` and `set_spew_level 0 0`.

If nothing moves, read `logs/cloud_log.txt` in Steam's own folder. [Steam's guide](https://partner.steamgames.com/doc/features/cloud) explains each setting.

## Prepare the Steam upload

Create the app and one depot for each platform in Steamworks. A Steam Playtest has its own app ID. Then give both finished folders to the tool. Upload from the Mac, which keeps the permissions inside the Mac app.

```sh
python3 -B Unreal/Tools/release.py steam MAC_FOLDER WINDOWS_FOLDER \
  --app 000 --mac-depot 001 --windows-depot 002 --branch internal
```

This writes the [SteamPipe scripts](https://partner.steamgames.com/doc/sdk/uploading) and prints the `steamcmd` command. It uploads nothing, and the scripts only preview until you add `--upload`. That option refuses a release with uncommitted work, a failed check, no Steam app or a Mac app that is not notarized, and platforms from different revisions. Steam sets the default branch only from its website.

In Steamworks, set the launch options to `Quest Playtest.app` or `Quest.app` on macOS and `Quest.exe` on Windows. Mark the Mac build as 64-bit and notarized. The game needs Apple silicon and macOS 14, so say so in the system requirements.

### Check what Steam installed

On the computer that made the release, install it through Steam. Choose **Manage › Browse local files** to find the folder, then compare the two. Do it again after the first update.

```sh
python3 -B Unreal/Tools/release.py installed RELEASE_FOLDER INSTALLED_FOLDER
```

Every file must be the one that passed the checks, with none left over from an older build. On a Mac it checks the seal and notarization again, which lost links or permissions would break. A clean computer without developer tools still needs a person to install and play there.

## Prepare the review materials

A Playtest's store review covers only its library images and icons, [says Valve](https://partner.steamgames.com/doc/features/playtest). A public store page needs more. Make the artwork before you ask for a review, in a folder outside Git:

```sh
python3 -B Unreal/Tools/icon.py steam FOLDER       # the two icon files
python3 -B Unreal/Tools/steam_art.py FOLDER        # what the Playtest still needs
python3 -B Unreal/Tools/steam_art.py FOLDER --store
```

The second tool knows the sizes on Valve's [library](https://partner.steamgames.com/doc/store/assets/libraryassets), [icon](https://partner.steamgames.com/doc/store/assets/community) and [store](https://partner.steamgames.com/doc/store/assets/standard) pages. It can't judge the picture. Capsules may show only the game's art, its name and an official subtitle. The library hero may have no words at all. Screenshots must show the game being played. Valve's [rules](https://partner.steamgames.com/doc/store/assets/rules) have the rest.

[Issue #172](https://github.com/stphung/quest-unreal/issues/172) holds the content survey's facts and the open decisions.

### The icon

Quest's icon is the sunrise crest from the Sunny Fields screen. `python3 -B Unreal/Tools/icon.py` draws it for Windows and the Mac, and Unreal packages both by itself. Edit the drawing in that file, never the pictures.

### Give credit in the package

Each build writes `Third-party notices.txt` beside the game. It names every Rust package in the library, with its license, and holds the license of the Spectral typeface. The list comes from the locked dependencies, so it needs no upkeep.

It does not list what Unreal itself contains. Unreal can name those parts, with their license files under `Engine/Source/ThirdParty/Licenses`. Run this from Unreal's `Engine/Build/BatchFiles` folder, with `RunUAT.bat` and `Win64` on Windows:

```sh
./RunUAT.sh ListThirdPartySoftware "-Target=Quest|Mac|Shipping" -Project=PATH/TO/Quest.uproject
```

The list includes parts that only the editor uses. Someone must decide what to credit before a public release.

## Run it on GitHub

Open **Actions › Release build › Run workflow**, or:

```sh
gh workflow run release.yml -f edition=playtest
```

This tests the rules, saves and players' library on Mac and Windows. GitHub's computers have no Unreal, so it packages nothing. Package on your own computers with [`make release`](#build-and-check-the-game) instead.

Leave the workflow’s `package` option off. It waits for self-hosted runners with the label `unreal-5.9`, and none are registered. Don’t add one while the repository is public, because a fork’s pull request could run code on it.

To use this from a release workflow of your own, add a job with `uses: ./.github/workflows/release.yml`.

## Before anyone else plays

A passing release still needs a person to check these. Record the results in the issues.

- [ ] Install and start each platform's build on a clean computer without developer tools.
- [ ] Update from an older build and go back, with an existing hero.
- [ ] Move a playtest hero into the release game. Nothing does this automatically. **Tab**, then **O**, can import the playtest's `QuestProfiles` folder.
- [ ] Play on two computers with [Steam Cloud](#set-up-steam-cloud), one Mac and one Windows PC.
- [ ] Install privately through Steam, [compare the files](#check-what-steam-installed) and try the overlay.
- [ ] Look at Quest's icon in the Dock, the taskbar and Steam.
- [ ] Decide whether to include [the departure film](../Cinematics/Departure-07/README.md). `release.json` says whether a build has it.
