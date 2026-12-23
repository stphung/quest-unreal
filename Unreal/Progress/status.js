receiveQuestStatus({
  "areas": [
    "Travel & fishing",
    "Combat & equipment",
    "Progression",
    "Challenges",
    "Menus & saves",
    "Build & controls",
    "Future scope"
  ],
  "states": {
    "done": "Finished",
    "doing": "In progress",
    "todo": "Not started",
    "hold": "Set aside"
  },
  "covers": {
    "bay": [
      "moon",
      "SwiftPond-Clean-2",
      0,
      "Moonlit Bay",
      "0:16"
    ],
    "walk": [
      "carry",
      "SwiftPond-Clean-2",
      7.8,
      "Leaving Moonlit Bay",
      "0:08"
    ],
    "catch": [
      "bank",
      "TwoPonds-4",
      0,
      "Two fishing spots",
      "0:31"
    ],
    "road": [
      "trail",
      "Act-I-Journeys",
      0,
      "Travel through Act I",
      "1:07"
    ],
    "room": [
      "pit",
      "ThroughTwelveRooms-3",
      0,
      "Through twelve rooms",
      "0:17"
    ],
    "chest": [
      "gold",
      "ThroughTwelveRooms-3",
      14.5,
      "Opening the coffer",
      "0:02"
    ],
    "duel": [
      "blade",
      "Act-I-Combat",
      0,
      "Seven weapon forms",
      "1:36"
    ],
    "pack": [
      "wilds",
      "Act-I-Combat",
      21,
      "Creature movement",
      "1:15"
    ],
    "drake": [
      "flare",
      "Act-I-Combat",
      54,
      "Drakes and wyrms",
      "0:42"
    ],
    "arms": [
      "blade",
      "Act-I-Combat",
      7,
      "Equipment in motion",
      "1:29"
    ],
    "all": [
      "sky",
      "Act-I-Challenges",
      0,
      "Fourteen challenge finishes",
      "1:03"
    ],
    "arcade": [
      "swimmer",
      "Act-I-Challenges",
      9,
      "Serpent’s Path",
      "0:54"
    ],
    "strategy": [
      "go",
      "Act-I-Challenges",
      54,
      "Territory Control",
      "0:09"
    ],
    "tablet": [
      "tiles",
      "Act-I-Challenges",
      40.5,
      "Ancient Tablet",
      "0:23"
    ],
    "lift": [
      "reach",
      "SwiftPond-Clean-2",
      8.6,
      "A hand on the handle",
      "0:07"
    ],
    "misty": [
      "misty",
      "FishingTrip-2",
      0,
      "Misty Pond",
      "0:32"
    ],
    "precast": [
      "setup",
      "PrestigeSetup",
      0,
      "Before the first bite",
      "0:15"
    ],
    "lantern": [
      "lantern",
      "SwiftPond-3",
      0,
      "Moonlit Bay with the HUD",
      "0:16"
    ],
    "reset": [
      "retain",
      "PrestigePier-3",
      0,
      "Prestige during a catch",
      "0:15"
    ],
    "clash": [
      "duel",
      "SwiftPond-Clean-2",
      0,
      "Storm Citadel",
      "0:16"
    ]
  },
  "items": [
    {
      "id": "support",
      "area": "Travel & fishing",
      "state": "done",
      "name": "Hand placement on the way out",
      "summary": "The supporting hand comes around the hip to help lift the filled bucket.",
      "evidence": "The revised motion clears the belt in 416 measured frames. At the hardest part of the pivot, the glove and the sleeve both stay outside the tunic. The clip starts at the handoff.",
      "media": "lift"
    },
    {
      "id": "bucket",
      "area": "Travel & fishing",
      "state": "done",
      "name": "Carrying and filling the bucket",
      "summary": "The hero carries it in, sets it down, puts the rod back and takes the catch home.",
      "evidence": "Tested 33 fishing recordings, including every fish species and two sets of rapid double catches. An early prestige leaves the bucket empty. No fishing rewards, odds or costs changed.",
      "media": "bay"
    },
    {
      "id": "pond",
      "area": "Travel & fishing",
      "state": "done",
      "name": "Eight fishing locations",
      "summary": "The road leads to a shoreline, then back to the next encounter.",
      "evidence": "In one continuous run Aster catches eight fish at Crystal Lake and eight at Serpent Cove, with just one fight in between. Opening the journal does not consume a catch.",
      "media": "catch"
    },
    {
      "id": "travel",
      "area": "Travel & fishing",
      "state": "done",
      "name": "Travel between scenes",
      "summary": "The hero walks out and the location changes under a short fade.",
      "evidence": "Seventeen travel recordings cover exits, returns, retreats, new enemies, and movement through cleared rooms. They include 119 covered changes of scene.",
      "media": "road"
    },
    {
      "id": "dungeon",
      "area": "Travel & fishing",
      "state": "done",
      "name": "Dungeon exploration",
      "summary": "Room changes, keys, bosses, retreats and treasure all follow the original adventure.",
      "evidence": "The chained gate holds until the key arrives. The chest opens on approach. The hero walks back through cleared passages, or turns away after a defeat.",
      "media": "room"
    },
    {
      "id": "leviathan",
      "area": "Travel & fishing",
      "state": "done",
      "name": "The Storm Leviathan",
      "summary": "Fishing progression leads to the Leviathan encounter and the Stormbreaker path.",
      "evidence": "The long playtest reached fishing rank 40, caught the Leviathan and forged Stormbreaker. The encounter screen shows one stage of that journey.",
      "media": "leviathan"
    },
    {
      "id": "hero",
      "area": "Combat & equipment",
      "state": "done",
      "name": "Hero and equipment",
      "summary": "Seven equipment slots change the hero’s appearance as items are equipped.",
      "evidence": "The mesh and fitted armor follow the posed body. The weapon study shows how grip, stance and swing vary across the seven forms.",
      "media": "arms"
    },
    {
      "id": "strike",
      "area": "Combat & equipment",
      "state": "done",
      "name": "Full-body attacks",
      "summary": "The feet plant, the hips turn and the torso follows the weapon through contact.",
      "evidence": "Two swings in each of eight loadouts reached the same target within 2.37 cm of one another. Both the supporting wrist and the hands were checked. The film shows animation studies.",
      "media": "duel"
    },
    {
      "id": "enemies",
      "area": "Combat & equipment",
      "state": "done",
      "name": "Creature rigs and animation",
      "summary": "Enemy families have their own movement, reactions and attacks.",
      "evidence": "All 151,760 generated encounter names and variants resolve to 282 enemy meshes. Movement was checked at two scales per mesh. Related enemies share models.",
      "media": "pack"
    },
    {
      "id": "boss",
      "area": "Combat & equipment",
      "state": "done",
      "name": "Zone guardians",
      "summary": "Each of the 50 zone finales uses a distinct enemy model.",
      "evidence": "The encounter list was matched by zone and boss name. No final guardian model was assigned to ordinary enemies. The reel shows a sample of the late-game creatures.",
      "media": "drake"
    },
    {
      "id": "visuals",
      "area": "Combat & equipment",
      "state": "done",
      "name": "Lighting and materials",
      "summary": "The landscape, characters and equipment share a painted look under moving light.",
      "evidence": "Unreal uses Lumen, contact shadows and materials with individual surface properties. This capture shows the Mac playtest at full resolution with the HUD hidden.",
      "media": "clash"
    },
    {
      "id": "combat",
      "area": "Combat & equipment",
      "state": "done",
      "name": "Combat readouts",
      "summary": "The HUD shows strike timing, damage estimates and the health of the enemy on screen.",
      "evidence": "The previous foe stays at zero health until the next entrance. A killing blow now replaces the enrage timer with the defeat message.",
      "media": "sunny"
    },
    {
      "id": "act",
      "area": "Progression",
      "state": "done",
      "name": "The full Act I route",
      "summary": "A fresh hero met the launch requirements and resumed with the Vessel docked.",
      "evidence": "The accelerated playtest used 23,346,001 original ticks, 121 prestige resets and 3,593 dungeons. Reaching zone 50 alone does not finish Act I. These are one run’s results, not progression targets.",
      "media": "hero"
    },
    {
      "id": "prestige",
      "area": "Progression",
      "state": "done",
      "name": "Prestige and unlocks",
      "summary": "The original prerequisites, resets, permanent bonuses and branches drive progress.",
      "evidence": "The playtest checked resets in the world and at the water. It followed the original requirements to the later regions, then reloaded checkpoints along the way.",
      "media": "prestige"
    },
    {
      "id": "haven",
      "area": "Progression",
      "state": "done",
      "name": "Haven",
      "summary": "Build rooms, decide which upgrades to take and store gear in the equipment Vault.",
      "evidence": "The run built 14 rooms. Storage, both build paths, previews, demolition and room actions were exercised with the original controls. This Vault stores equipment.",
      "media": "settlement"
    },
    {
      "id": "forge",
      "area": "Progression",
      "state": "done",
      "name": "Soulforge",
      "summary": "The forge shows the price, outcome risk and hammer timing of each attempt.",
      "evidence": "Successful and failed attempts, protection, offerings and recipes were checked through Quest’s original handlers.",
      "media": "forge"
    },
    {
      "id": "shop",
      "area": "Progression",
      "state": "done",
      "name": "Stormglass",
      "summary": "The exchange handles purchases, challenge invitations and Chrono Surge.",
      "evidence": "A live test bought eleven invitations. The shop disabled another draw when fewer than three eligible choices remained, just as it does in terminal Quest.",
      "media": "shop"
    },
    {
      "id": "deep",
      "area": "Progression",
      "state": "done",
      "name": "The Deep",
      "summary": "Recruit, build a squad, send missions, respond to decisions and collect reports.",
      "evidence": "The run reached layer 30 and activated six Power Cores. On reload, 31 mission reports kept their experience rewards.",
      "media": "deep",
      "extra": [
        "core",
        "View Power Cores"
      ]
    },
    {
      "id": "loom",
      "area": "Progression",
      "state": "done",
      "name": "Fractures and Loom of Worlds",
      "summary": "Regional progression opens the weaving and pattern systems.",
      "evidence": "The complete run reached all 28 Loom patterns and verified that the account could reopen the network after loading.",
      "media": "loom"
    },
    {
      "id": "ascension",
      "area": "Progression",
      "state": "done",
      "name": "Ascension and the Vessel",
      "summary": "The journey tracks the final requirements and the return to the dock.",
      "evidence": "The same hero reached Ascension X. The final check used Quest’s launch eligibility and stopped at the Act I boundary.",
      "media": "ascend"
    },
    {
      "id": "live",
      "area": "Challenges",
      "state": "doing",
      "name": "Live victories in Unreal",
      "summary": "Two games have verified live wins. All fourteen have recorded wins and live input checks.",
      "evidence": "Master Runic Lights paid out after a solution entered through the viewport. Skyward Gauntlet finished all ten gates. The other twelve live checks played an action and exercised the forfeit and return paths.",
      "media": "lights",
      "next": "Work toward complete wins using the live viewport in the remaining games."
    },
    {
      "id": "boards",
      "area": "Challenges",
      "state": "done",
      "name": "All 14 challenge boards",
      "summary": "Browse invitations, choose a difficulty, play and collect the result.",
      "evidence": "The reel shows the closing moments of fourteen victories recorded with the Rust game and replayed in Unreal. The live viewport test also checked the menu, controls, result timing and win count.",
      "media": "all"
    },
    {
      "id": "timed",
      "area": "Challenges",
      "state": "done",
      "name": "Real-time games",
      "summary": "Skyward Gauntlet, Containment Breach, Serpent’s Path and Sigil Surge all use the original timing.",
      "evidence": "Launch, movement, pause, resume and forfeit prompts were checked. The live Skyward win finished with all three retries available.",
      "media": "arcade"
    },
    {
      "id": "puzzles",
      "area": "Challenges",
      "state": "done",
      "name": "Puzzles and deduction",
      "summary": "Solve Shard Fusion, Runic Lights, Sigil Matrix, Trap Detection, Vault Warden and Ancient Tablet.",
      "evidence": "The boards use Quest’s own legal moves, move budgets and reward screens. This clip starts at the final tablet guesses.",
      "media": "tablet"
    },
    {
      "id": "strategy",
      "area": "Challenges",
      "state": "done",
      "name": "Strategy games",
      "summary": "Five Stones, the Millkeeper’s Game, Territory Control and the Hooded Challenger have playable boards.",
      "evidence": "Go was exercised at normal speed and at a low frame rate while the opponent was thinking. The board accepted a queued move and Escape in the right order.",
      "media": "strategy"
    },
    {
      "id": "roster",
      "area": "Menus & saves",
      "state": "done",
      "name": "Heroes and local saves",
      "summary": "Create a hero, return to the roster, switch accounts and pick up where you left off.",
      "evidence": "The Mac viewport tests cover a new hero, independent profiles, local restarts and a resumed late-game character.",
      "media": "save"
    },
    {
      "id": "import",
      "area": "Menus & saves",
      "state": "done",
      "name": "Import a terminal save",
      "summary": "Preview a folder or hero file and continue in a separate Unreal copy.",
      "evidence": "107 imported checkpoints matched the original files before play. The original contents and timestamps stayed unchanged. As in the terminal game, the current cast and open challenge board reset on load. Fishing rank and an active dungeon carry over.",
      "media": "save"
    },
    {
      "id": "journal",
      "area": "Menus & saves",
      "state": "done",
      "name": "Character and Journey",
      "summary": "Check attributes, equipped gear, next requirements, the battle log and later systems.",
      "evidence": "Character and Journey were opened in the live playtest and during four fishing trips. In those trips the same catches and movements were preserved with the menus open.",
      "media": "hero"
    },
    {
      "id": "achievements",
      "area": "Menus & saves",
      "state": "done",
      "name": "Achievements and titles",
      "summary": "Browse achievements, progress, account records and earned titles.",
      "evidence": "The long run unlocked 158 of 240 achievements. The browser, notifications and title selection were checked. This is not a claim that every achievement was earned.",
      "media": "record",
      "extra": [
        "prize",
        "View achievement"
      ]
    },
    {
      "id": "play",
      "area": "Build & controls",
      "state": "done",
      "name": "Playable Mac build",
      "summary": "Start Quest from Finder with the installed Unreal editor and Rust tools.",
      "evidence": "The Mac launcher builds the game and Rust library. A separate smoke test opens an isolated session without using a personal save.",
      "media": "sunny"
    },
    {
      "id": "quality",
      "area": "Build & controls",
      "state": "done",
      "name": "Rendering options",
      "summary": "Local play uses a lighter rendering preset. Native resolution is also available.",
      "evidence": "In the same opening scene at 1600 × 900 on the test Mac, the local preset measured 33.2 fps and native measured 23.3 fps. Both keep the interface at full resolution. Performance varies by scene and machine.",
      "media": "duel"
    },
    {
      "id": "controls",
      "area": "Build & controls",
      "state": "done",
      "name": "Keyboard controls",
      "summary": "Play from the keyboard, inspect menus and hide the HUD with F2.",
      "evidence": "Live checks cover paired key events, a held key, the opponent’s turn, invitation lists, roster actions and achievement screens.",
      "media": "lights"
    },
    {
      "id": "audio",
      "area": "Build & controls",
      "state": "todo",
      "name": "Music and sound effects",
      "summary": "The current captures are silent. A game soundtrack and sound effects have not been implemented.",
      "evidence": "Possible production work. No soundtrack, cue list or sound direction has been agreed."
    },
    {
      "id": "input",
      "area": "Build & controls",
      "state": "todo",
      "name": "Controller and mouse gameplay",
      "summary": "The playtest currently uses keyboard input.",
      "evidence": "Possible production work. Controller support, gameplay pointer controls and remapping have not been committed to this milestone."
    },
    {
      "id": "settings",
      "area": "Build & controls",
      "state": "todo",
      "name": "In-game settings",
      "summary": "The launcher has quality choices. There is no in-game settings screen yet.",
      "evidence": "Possible production work. The local and native rendering presets can already be chosen at launch."
    },
    {
      "id": "package",
      "area": "Future scope",
      "state": "hold",
      "name": "Standalone release",
      "summary": "Cooking and packaging are on hold for milestone review.",
      "evidence": "This is a Mac editor playtest. Shipping binaries, a standalone Rust library bundle and platform installers have not been produced."
    },
    {
      "id": "act2",
      "area": "Future scope",
      "state": "hold",
      "name": "Act II",
      "summary": "Work stops with the Vessel ready at the dock.",
      "evidence": "Act II is outside this pass. The character remains in Act I after meeting all launch requirements."
    },
    {
      "id": "vault",
      "area": "Future scope",
      "state": "hold",
      "name": "Time Vault and in-game Git",
      "summary": "Excluded from this build by request.",
      "evidence": "A replacement has not been chosen. The equipment Vault and Vault Warden puzzle are separate, playable systems."
    },
    {
      "id": "cloud",
      "area": "Future scope",
      "state": "hold",
      "name": "Cloud synchronization",
      "summary": "The importer and the game use local copies.",
      "evidence": "Cloud saves are outside this milestone. The importer never syncs progress back into the terminal account."
    }
  ],
  "updates": [
    [
      "2026-12-22T22:32:10-08:00",
      "Browse the test recordings by topic",
      "Filter the Videos page by activity. Each development update now keeps a link to its own recording or screenshot.",
      "play",
      "sunny"
    ],
    [
      "2026-12-22T22:27:20-08:00",
      "Two short fishing trips refreshed",
      "The revised reach is visible in two shore visits separated by a single battle. The fast Moonlit Bay trip also has a version with the full interface.",
      "pond",
      "catch"
    ],
    [
      "2026-12-22T22:18:35-08:00",
      "The supporting hand now clears the belt",
      "The revised grip passed all 416 measured turn frames. Watch the updated Moonlit Bay film in the report, or start at the handoff below.",
      "support",
      "lift"
    ],
    [
      "2026-12-22T22:10:39-08:00",
      "The glove clears the belt in Moonlit Bay",
      "The first retest of the wider reach passed at the fast fishing speed. Other outfits, full trips and a new recording are being checked.",
      "support",
      "lift"
    ],
    [
      "2026-12-22T22:01:13-08:00",
      "A clear view of the catch",
      "The 1440p recording follows two pairs onto the pier with the HUD hidden. A close-up review exposed a brief glove overlap.",
      "bucket",
      "bay"
    ],
    [
      "2026-12-22T21:55:06-08:00",
      "Every challenge opened in the Mac build",
      "The shop offered eleven invitations. The last three came from adventuring. Master Runic Lights was solved and the reward collected.",
      "live",
      "lights"
    ],
    [
      "2026-12-22T21:37:18-08:00",
      "A slow opponent turn in Go",
      "The computer completed its turn under a low frame rate. The queued cursor move and forfeit prompt arrived in sequence.",
      "strategy",
      "strategy"
    ],
    [
      "2026-12-22T21:30:26-08:00",
      "Safer save reviews",
      "A mixed import copied six valid files, skipped three damaged exports and left the original contents and timestamps untouched. All warnings can be read before confirming.",
      "import",
      "save"
    ],
    [
      "2026-12-22T21:17:37-08:00",
      "A locked door stays shut",
      "A second visual review confirmed the gate waits for the key, fishing messages stay at the water and the defeated boss loses its timer.",
      "dungeon",
      "room"
    ],
    [
      "2026-12-22T20:08:23-08:00",
      "The bucket travels with the hero",
      "The hero now sets it down before picking up the rod and lifts it by the handle on departure. Each caught fish follows its line to the water inside.",
      "bucket",
      "bay"
    ],
    [
      "2026-12-22T19:31:36-08:00",
      "The last zone and the Vessel",
      "The Journey screen distinguishes a zone clear from readiness to leave Act I.",
      "act",
      "hero"
    ],
    [
      "2026-12-22T15:27:04-08:00",
      "Fifty distinct zone guardians",
      "Each zone finale received its own silhouette. The creatures remain part of the same combat system.",
      "boss",
      "drake"
    ],
    [
      "2026-12-22T09:55:07-08:00",
      "The first playable meadow",
      "Sunny Fields runs on the Rust game clock inside Unreal.",
      "play",
      "sunny"
    ]
  ],
  "checks": [
    [
      "50 / 50",
      "Zones reached",
      "A fresh character met every launch condition on a separate, accelerated clock. The normal game clock and balance were left intact.",
      "act"
    ],
    [
      "107",
      "Save checkpoints",
      "Each save opened twice, once through the CLI importer and once as a local account. The checks covered all 50 zones.",
      "import"
    ],
    [
      "14 / 14",
      "Live input checks",
      "Every challenge was opened and played through the viewport. Recorded wins cover all 14. Two live wins have been verified independently.",
      "live"
    ],
    [
      "282",
      "Enemy models",
      "The rig audit matched all 151,760 generated records. It checked each enemy at two scales. Related variants can share art.",
      "enemies"
    ],
    [
      "25 / 25",
      "Fish species",
      "The landing order matched every recorded pair. The bucket was checked against the handle, boots, rim and boards.",
      "bucket"
    ],
    [
      "17",
      "Travel recordings",
      "The travel test covered 13,155 frames and 119 changes of scene. The largest measured heel slip was 0.27 cm in this set.",
      "travel"
    ],
    [
      "16",
      "Weapon motions",
      "Two swings for each of eight loadouts. Both hit on the same animation beat while taking visibly different paths.",
      "strike"
    ],
    [
      "158 / 240",
      "Achievements earned",
      "The account collected these in the full playthrough. This is a count of unlocks in one run.",
      "achievements"
    ],
    [
      "172",
      "Bridge tests passed",
      "These checks cover the connection between Rust and Unreal. The longer progression run was exercised separately.",
      "play"
    ]
  ],
  "focus": {
    "id": "support",
    "label": "Latest change",
    "title": "Taking the catch home",
    "media": "bay",
    "body": "Aster sets the bucket on the pier, lands four fish and carries them home. The free hand now sweeps around the belt to steady the load.",
    "next": "Play more challenge victories through the running game and save footage of the controls in use."
  },
  "updated": "2026-12-22T22:32:10-08:00",
  "videos": [
    [
      "bay",
      "Fishing",
      "The full round trip in the F2 view. Two pairs take the bait on back-to-back casts."
    ],
    [
      "misty",
      "Fishing",
      "Rowan takes a first trip to the water and returns with a carp, minnow and bluegill."
    ],
    [
      "catch",
      "Fishing",
      "A single fight separates two fishing trips. Each arrival starts with an empty bucket."
    ],
    [
      "room",
      "Travel",
      "Check the key, the locked gate and the treasure reveal at the end."
    ],
    [
      "road",
      "Travel",
      "Seven scenes from the road, including a boss, a retreat and a successful exit."
    ],
    [
      "duel",
      "Combat",
      "Compare weight shifts and weapon grips, then watch the creature families attack."
    ],
    [
      "all",
      "Challenges",
      "The final moves and victory screens from all fourteen games."
    ],
    [
      "lantern",
      "Fishing",
      "Watch the catch counter and fishing phase update during a fast trip."
    ],
    [
      "reset",
      "Progression",
      "A reset interrupts the next cast. Only the earned fish enter the bucket."
    ],
    [
      "precast",
      "Progression",
      "A reset happens during setup. The hero carries an empty bucket away."
    ]
  ],
  "trials": [
    {
      "id": "FlappyBird",
      "name": "Skyward Gauntlet",
      "frame": 0
    },
    {
      "id": "Jezzball",
      "name": "Containment Breach",
      "frame": 135
    },
    {
      "id": "Snake",
      "name": "Serpent's Path",
      "frame": 270
    },
    {
      "id": "RunicShift",
      "name": "Sigil Surge",
      "frame": 405
    },
    {
      "id": "ShardFusion",
      "name": "Shard Fusion",
      "frame": 540
    },
    {
      "id": "RunicLights",
      "name": "Runic Lights",
      "frame": 675
    },
    {
      "id": "Sudoku",
      "name": "Sigil Matrix",
      "frame": 810
    },
    {
      "id": "Minesweeper",
      "name": "Trap Detection",
      "frame": 945
    },
    {
      "id": "VaultWarden",
      "name": "Vault Warden",
      "frame": 1080
    },
    {
      "id": "Rune",
      "name": "Ancient Tablet",
      "frame": 1215
    },
    {
      "id": "Gomoku",
      "name": "Five Stones",
      "frame": 1350
    },
    {
      "id": "Morris",
      "name": "The Millkeeper's Game",
      "frame": 1485
    },
    {
      "id": "Go",
      "name": "Territory Control",
      "frame": 1620
    },
    {
      "id": "Chess",
      "name": "The Hooded Challenger",
      "frame": 1755
    }
  ],
  "victories": {
    "RunicLights": {
      "proof": "lights",
      "tier": "Master"
    },
    "FlappyBird": {
      "proof": "skywin",
      "tier": "Novice"
    }
  }
});
