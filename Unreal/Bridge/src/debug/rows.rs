//! What the playtest menu lists. Each row says what it shows, how it can be
//! changed and whether undo covers it. acts.rs does the work.
use super::{
    jump::{self, CHAPTERS, LAST_ZONE},
    time::SPEEDS,
};
use crate::{Session, GEAR_SLOTS};
use quest::{
    achievements::AchievementId,
    challenges::menu::{create_challenge, ChallengeType},
    core::KILLS_FOR_BOSS,
    deep::GuildRank,
    dungeon::DungeonSize,
    haven::HavenRoomId,
    items::names::get_base_name,
    zones, Rarity,
};

pub(super) const TABS: [&str; 10] = [
    "Jump",
    "Hero",
    "Gear",
    "World",
    "Time",
    "Challenges",
    "Haven & Forge",
    "Deep & Loom",
    "Popups",
    "Saves",
];

#[derive(Clone, Copy, PartialEq, Debug)]
pub(super) enum Kind {
    Head,
    /// Runs and leaves the menu open.
    Do,
    /// Runs and shows the game.
    Go,
    /// Changes at once, with left and right or by typing.
    Set,
    /// Chooses first, then runs with Enter and shows the game.
    Pick,
    Switch,
}

impl Kind {
    pub fn word(self) -> &'static str {
        match self {
            Self::Head => "head",
            Self::Do => "do",
            Self::Go => "go",
            Self::Set => "set",
            Self::Pick => "pick",
            Self::Switch => "switch",
        }
    }
}

pub(super) struct Row {
    pub id: String,
    pub label: String,
    pub value: String,
    pub hint: String,
    pub kind: Kind,
    /// Useful values in order. The first and the last are the limits.
    pub stops: Vec<i64>,
    pub now: i64,
    /// A plain number, so typing one makes sense.
    pub typed: bool,
    pub undo: bool,
    /// Opens a hero first when none is playing.
    pub hero: bool,
}

impl Row {
    fn new(kind: Kind, id: &str, label: &str, hint: &str) -> Self {
        Self {
            id: id.into(),
            label: label.into(),
            value: String::new(),
            hint: hint.into(),
            kind,
            stops: Vec::new(),
            now: 0,
            typed: false,
            undo: true,
            hero: true,
        }
    }
    pub fn head(label: &str) -> Self {
        Self::new(Kind::Head, "", label, "")
    }
    fn value(mut self, value: impl Into<String>) -> Self {
        self.value = value.into();
        self
    }
    fn number(mut self, now: impl Into<i128>, stops: &[i64]) -> Self {
        let now = now.into();
        // The controls use signed steps, but a saved rank can exceed them.
        self.now = i64::try_from(now).unwrap_or(i64::MAX);
        self.value = grouped(now);
        self.stops = stops.to_vec();
        self.typed = true;
        self
    }
    /// One of a few names, by position.
    fn choice(mut self, now: usize, names: &[&str]) -> Self {
        self.now = now as i64;
        self.value = names.get(now).copied().unwrap_or("Something else").into();
        self.stops = (0..names.len() as i64).collect();
        self
    }
    fn on(self, on: bool) -> Self {
        self.value(if on { "On" } else { "Off" })
    }
    /// Changes the tools, not the hero.
    fn tool(mut self) -> Self {
        self.undo = false;
        self.hero = false;
        self
    }
    fn passing(mut self) -> Self {
        self.undo = false;
        self
    }
}

pub(super) fn grouped(number: impl Into<i128>) -> String {
    let number = number.into();
    let digits = number.unsigned_abs().to_string();
    let mut text = String::from(if number < 0 { "-" } else { "" });
    for (index, digit) in digits.chars().enumerate() {
        if index > 0 && (digits.len() - index).is_multiple_of(3) {
            text.push(',');
        }
        text.push(digit);
    }
    text
}

fn act(id: &str, label: &str, hint: &str) -> Row {
    Row::new(Kind::Do, id, label, hint)
}
fn go(id: &str, label: &str, hint: &str) -> Row {
    Row::new(Kind::Go, id, label, hint)
}
fn set(id: &str, label: &str, hint: &str) -> Row {
    Row::new(Kind::Set, id, label, hint)
}
fn pick(id: &str, label: &str, hint: &str) -> Row {
    Row::new(Kind::Pick, id, label, hint)
}
fn switch(id: &str, label: &str, hint: &str) -> Row {
    Row::new(Kind::Switch, id, label, hint)
}

pub(super) const RARITIES: [Rarity; 5] = [
    Rarity::Common,
    Rarity::Magic,
    Rarity::Rare,
    Rarity::Epic,
    Rarity::Legendary,
];
pub(super) const DUNGEONS: [DungeonSize; 5] = [
    DungeonSize::Small,
    DungeonSize::Medium,
    DungeonSize::Large,
    DungeonSize::Epic,
    DungeonSize::Legendary,
];
pub(super) const TIERS: [&str; 4] = ["Novice", "Apprentice", "Journeyman", "Master"];
pub(super) const TRIALS: [ChallengeType; 14] = {
    use ChallengeType::*;
    [
        Chess,
        Go,
        Gomoku,
        Morris,
        Minesweeper,
        Sudoku,
        Rune,
        RunicLights,
        VaultWarden,
        ShardFusion,
        FlappyBird,
        Snake,
        Jezzball,
        RunicShift,
    ]
};
pub(super) const SKIPS: [u64; 5] = [60, 600, 3600, 8 * 3600, 24 * 3600];
pub(super) const AWAY: [i64; 3] = [3600, 8 * 3600, 3 * 86400];
pub(super) const POPUPS: [(&str, &str); 13] = [
    ("Achievement", "One achievement unlocked."),
    ("Several achievements", "Four achievements in one card."),
    ("Haven found", ""),
    ("Soulforge found", ""),
    ("Stormglass found", ""),
    ("The Deep found", ""),
    ("The Loom found", ""),
    ("A Fracture region opens", ""),
    ("A pattern milestone", ""),
    ("The Leviathan escapes", "Counts one more escape."),
    ("The Leviathan slips the line", ""),
    ("Prestige question", "Answering yes really does prestige."),
    ("Ascension question", "Answering yes really does ascend."),
];

pub(super) fn all(s: &Session) -> Vec<Row> {
    (0..TABS.len()).flat_map(|index| tab(s, index)).collect()
}

pub(super) fn tab(s: &Session, index: usize) -> Vec<Row> {
    match index {
        0 => jump(s),
        1 => hero(s),
        2 => gear(s),
        3 => world(s),
        4 => time(s),
        5 => challenges(s),
        6 => haven(s),
        7 => deep(s),
        8 => popups(),
        _ => saves(s),
    }
}

fn zone_name(zone: i64) -> String {
    let name = zones::get_zone(zone as u32).map_or("", |z| z.name);
    format!("{zone}   {name}")
}

fn jump(s: &Session) -> Vec<Row> {
    let mark = jump::mark(s.debug.picks.zone as u32);
    let mut rows = vec![
        Row::head("Any zone"),
        Row {
            hint: format!(
                "Enter starts there at level {}, prestige {}, ascension {}, in item level {} gear.",
                grouped(mark.level),
                grouped(mark.prestige),
                mark.ascension,
                mark.item_level
            ),
            kind: Kind::Pick,
            ..pick("jump.zone", "Start in zone", "")
                .number(
                    s.debug.picks.zone,
                    &(1..=LAST_ZONE.into()).collect::<Vec<_>>(),
                )
                .value(zone_name(s.debug.picks.zone))
        },
    ];
    for chapter in CHAPTERS {
        if !chapter.group.is_empty() {
            rows.push(Row::head(chapter.group));
        }
        let id = format!("jump.{}", chapter.key);
        rows.push(go(&id, chapter.label, chapter.note));
    }
    rows
}

const LEVELS: [i64; 22] = [
    1, 5, 10, 25, 50, 75, 100, 150, 200, 300, 500, 750, 1_000, 2_000, 3_000, 5_000, 7_500, 10_000,
    20_000, 40_000, 65_000, 100_000,
];
const RANKS: [i64; 25] = [
    0, 1, 2, 3, 5, 8, 10, 15, 20, 25, 50, 75, 100, 150, 200, 300, 500, 1_000, 2_000, 5_000, 15_000,
    30_000, 50_000, 100_000, 250_000,
];

fn hero(s: &Session) -> Vec<Row> {
    let hero = &s.state;
    let cap = i64::try_from(hero.get_attribute_cap()).unwrap_or(i64::MAX);
    let attributes = quest::character::AttributeType::all();
    let mean = attributes
        .into_iter()
        .map(|a| i128::from(hero.attributes.get(a)))
        .sum::<i128>()
        / attributes.len() as i128;
    let mut steps: Vec<i64> = vec![10, 20, 30, 50, 75, 100, 200, 500, 1_000, 5_000, 20_000];
    steps.retain(|&step| step < cap);
    steps.push(cap);
    let need =
        quest::character::prestige::get_next_prestige_tier(hero.prestige_rank).required_level;
    vec![
        Row::head("Growth"),
        set(
            "level",
            "Level",
            "Shares out the attribute points for that level again.",
        )
        .number(hero.character_level, &LEVELS),
        set(
            "prestige",
            "Prestige rank",
            "Opens every zone that this rank allows.",
        )
        .number(hero.prestige_rank, &RANKS),
        set("ascension", "Ascension", "")
            .number(hero.ascension_level, &(0..=10).collect::<Vec<_>>()),
        set(
            "attributes",
            "All six attributes",
            "The last step is the cap for this prestige rank.",
        )
        .number(mean, &steps),
        act(
            "match",
            "Match the hero to this zone",
            "Level, prestige, attributes and gear of a player who got here.",
        ),
        Row::head("Moments"),
        act(
            "levelup",
            "One kill from the next level",
            "Leaves one point of experience to earn.",
        ),
        act(
            "ready",
            "Ready to prestige",
            &format!("Sets level {}. Then press P.", grouped(need)),
        ),
        act(
            "heal",
            "Heal",
            "Fills the health bar and ends any recovery.",
        ),
        Row::head("Cheats, on until you turn them off"),
        switch(
            "immortal",
            "Can't die",
            "Heals before every hit and softens the ones that would kill.",
        )
        .on(s.debug.cheats.immortal)
        .tool(),
        switch(
            "onehit",
            "Kill with one hit",
            "Works on bosses as well. A boss that needs a weapon still needs it.",
        )
        .on(s.debug.cheats.one_hit)
        .tool(),
    ]
}

/// The models a slot can show, with the god item last where there is one.
pub(super) fn models(slot: usize) -> Vec<&'static str> {
    use quest::god_items::{asprika_definition, megingjord_definition, sleipnir_definition};
    let slot = GEAR_SLOTS[slot];
    let mut names = vec!["Empty"];
    names.extend(get_base_name(slot));
    for god in [
        asprika_definition(),
        sleipnir_definition(),
        megingjord_definition(),
    ] {
        if god.slot == slot {
            names.push(god.name);
        }
    }
    names
}

fn gear(s: &Session) -> Vec<Row> {
    let picks = s.debug.picks;
    let level = if picks.item_level > 0 {
        picks.item_level
    } else {
        i64::from(s.state.zone_progression.current_zone_id) * 10
    };
    let auto = picks.item_level == 0;
    let mut rows = vec![
        Row::head("New items use"),
        set("gear.rarity", "Rarity", "Used by every new item below.")
            .choice(picks.rarity as usize, &RARITIES.map(|r| r.name()))
            .tool(),
        set(
            "gear.level",
            "Item level",
            "Zero follows the zone, which is what a player finds.",
        )
        .number(
            picks.item_level,
            &(0..=50).map(|n| n * 10).collect::<Vec<_>>(),
        )
        .value(if auto {
            format!("{level}, from the zone")
        } else {
            grouped(level)
        })
        .tool(),
        Row::head("Wear"),
        act(
            "gear.all",
            "A full new set",
            "Seven random items of this rarity and item level.",
        ),
    ];
    let worn = crate::equipment_view(&s.state.equipment);
    for (slot, item) in worn.iter().enumerate() {
        let names = models(slot);
        let model = item[2].as_str().unwrap_or_default();
        let now = names.iter().position(|name| *name == model).unwrap_or(0);
        let id = format!("gear.slot.{slot}");
        let row = set(
            &id,
            item[0].as_str().unwrap_or_default(),
            "Left and right swap the item, so you can see each model.",
        );
        rows.push(row.choice(now, &names));
    }
    let forged = i64::from(*s.enhancement.levels.iter().max().unwrap_or(&0));
    let etched = s.state.storm_sigils.etched_count();
    rows.extend([
        act(
            "gear.gods",
            "All three god items",
            "Asprika, Sleipnir and Megingjord.",
        ),
        act("gear.none", "Take everything off", ""),
        Row::head("Soulforge and sigils"),
        set(
            "gear.forge",
            "Soulforge level, all gear",
            "Also finds the Soulforge.",
        )
        .number(forged, &(0..=10).collect::<Vec<_>>()),
        act("sigils.random", "Etch five random sigils", "").value(format!("{etched} etched")),
        act("sigils.best", "Etch five perfect sigils", "Each one S+."),
        act(
            "sigils.none",
            "Clear the sigils",
            "Locks the five slots again.",
        ),
    ]);
    rows
}

fn world(s: &Session) -> Vec<Row> {
    let place = &s.state.zone_progression;
    let parts = zones::get_zone(place.current_zone_id).map_or(1, |z| z.subzones.len() as i64);
    let part = zones::get_subzone(place.current_zone_id, place.current_subzone_id)
        .map_or("", |(_, part)| part.name);
    let missing = jump::missing(s, place.current_zone_id);
    let foe = s.state.combat_state.current_enemy.as_ref();
    let foe = foe.map_or("nobody", |foe| foe.name.as_str());
    let fish = &s.state.fishing;
    let max = quest::fishing::get_max_fishing_rank(s.haven.fishing_rank_bonus());
    vec![
        Row::head("Travel, keeping this hero"),
        Row {
            hint: if missing.is_empty() {
                "Moves this hero as they are. Jump gives a matching one.".into()
            } else {
                format!("Visiting. This zone {missing}.")
            },
            ..set("zone", "Zone", "")
                .number(
                    place.current_zone_id,
                    &(1..=LAST_ZONE.into()).collect::<Vec<_>>(),
                )
                .value(zone_name(place.current_zone_id.into()))
        },
        set(
            "part",
            "Part of the zone",
            "The last part has the zone's own boss.",
        )
        .number(place.current_subzone_id, &(1..=parts).collect::<Vec<_>>())
        .value(format!("{} of {parts}   {part}", place.current_subzone_id)),
        Row::head("Fight"),
        set("kills", "Kills toward the boss", "")
            .number(
                place.kills_in_subzone,
                &(0..=KILLS_FOR_BOSS.into()).collect::<Vec<_>>(),
            )
            .value(format!("{} of {KILLS_FOR_BOSS}", place.kills_in_subzone)),
        go(
            "boss",
            "Bring the boss now",
            "The boss of this part comes next.",
        ),
        go(
            "boss.last",
            "Bring the zone's last boss",
            "Moves to the last part first.",
        ),
        go("foe", "Meet someone else", "Sends this opponent away.").value(foe),
        go("win", "Win this fight", "The next hit ends it."),
        go("lose", "Lose this fight", "The next hit on you ends it."),
        Row::head("Dungeon"),
        pick(
            "dungeon",
            "Enter a dungeon",
            "Left and right choose the size. Enter goes in.",
        )
        .choice(
            s.debug.picks.dungeon as usize,
            &["Small", "Medium", "Large", "Epic", "Legendary"],
        ),
        act(
            "dungeon.boss",
            "Walk to the dungeon's boss",
            "Clears the way and hands you the key.",
        ),
        act("dungeon.leave", "Leave the dungeon", ""),
        Row::head("Fishing"),
        go("fish", "Start fishing", ""),
        act("fish.catch", "Land this fish now", ""),
        act("fish.leave", "Pack up the rod", ""),
        set(
            "fish.rank",
            "Fishing rank",
            "Rank 40 with a full Fishing Dock hunts the Leviathan.",
        )
        .number(fish.rank, &[1, 5, 10, 15, 20, 25, 30, 35, 40]),
        set(
            "fish.escapes",
            "Leviathan escapes",
            "After ten it can be caught.",
        )
        .number(fish.leviathan_encounters, &(0..=10).collect::<Vec<_>>()),
        switch(
            "fish.lure",
            "Storm Lure",
            &format!("Best rank here is {max}."),
        )
        .on(fish.storm_lure_active),
    ]
}

fn time(s: &Session) -> Vec<Row> {
    let clock = &s.debug.clock;
    let names: Vec<_> = SPEEDS.iter().map(|(_, name)| *name).collect();
    let mut rows = vec![
        Row::head("Speed"),
        set("speed", "Game speed", "Everything speeds up: fights, fishing, missions and the Loom.")
            .choice(clock.speed, &names).tool(),
        switch("popups", "Close popups for me", "Discoveries and achievements close themselves. Questions still wait.")
            .on(clock.close_popups).tool(),
        Row::head("Play through"),
        act("skip.find", "Skip to the next discovery", "Plays until Quest shows something new, such as the Haven or a region. Two days at most."),
    ];
    for seconds in SKIPS {
        let label = format!("Skip {}", super::time::span(seconds));
        rows.push(act(
            &format!("skip.{seconds}"),
            &label,
            "Really plays every moment of it, then tells you what happened.",
        ));
    }
    rows.push(act("skip.stop", "Stop skipping", "").tool());
    rows.push(Row::head("Close the game and come back"));
    for seconds in AWAY {
        let label = format!("Come back after {}", super::time::span(seconds as u64));
        rows.push(go(
            &format!("away.{seconds}"),
            &label,
            "Shows what Quest gives you for the time away.",
        ));
    }
    rows
}

fn trial_name(kind: &ChallengeType) -> String {
    let title = create_challenge(kind).title;
    title.split(':').next().unwrap_or_default().trim().into()
}

fn challenges(s: &Session) -> Vec<Row> {
    let mut rows = vec![
        Row::head("Play"),
        set("tier", "Difficulty", "Used by every challenge below.")
            .choice(s.debug.picks.tier as usize, &TIERS)
            .tool(),
    ];
    for (index, kind) in TRIALS.iter().enumerate() {
        rows.push(go(
            &format!("play.{index}"),
            &trial_name(kind),
            "Starts at once at the chosen difficulty.",
        ));
    }
    rows.extend([
        Row::head("The one being played"),
        go(
            "game.win",
            "Win it",
            "Leaves the board so you can see the ending and the reward.",
        ),
        go("game.lose", "Lose it", ""),
        go("game.draw", "Draw it", "Chess, Go and Gomoku."),
        Row::head("Offers"),
        go(
            "invite",
            "Receive every challenge",
            "Fills the list that Tab opens.",
        ),
    ]);
    rows
}

fn haven(s: &Session) -> Vec<Row> {
    let home = &s.haven;
    let caught = s.state.fishing.leviathan_caught;
    let armed = s.achievements.is_unlocked(AchievementId::TheStormbreaker);
    let mut rows = vec![
        Row::head("The Haven"),
        switch("haven", "Haven found", "").on(home.discovered),
        set(
            "haven.all",
            "Every room",
            "The Storm Forge has one tier and the Fishing Dock four.",
        )
        .number(
            home.rooms.values().min().copied().unwrap_or(0),
            &(0..=4).collect::<Vec<_>>(),
        )
        .value(format!(
            "{} of {} built",
            home.rooms_built(),
            home.total_rooms()
        )),
    ];
    for (index, room) in HavenRoomId::ALL.iter().enumerate() {
        let tiers: Vec<i64> = (0..=room.max_tier().into()).collect();
        let row = set(&format!("room.{index}"), room.name(), "");
        let tier = home.room_tier(*room);
        rows.push(row.number(tier, &tiers).value(if tier == 0 {
            "Not built".into()
        } else {
            format!("Tier {tier}")
        }));
    }
    rows.extend([
        Row::head("Forging"),
        switch("soulforge", "Soulforge found", "").on(s.enhancement.discovered),
        switch(
            "leviathan",
            "Storm Leviathan caught",
            "Lets the Storm Forge make Stormbreaker.",
        )
        .on(caught),
        switch(
            "stormbreaker",
            "Stormbreaker forged",
            "The last boss of Zone 10 can't be hurt without it.",
        )
        .on(armed),
        Row::head("Stormglass"),
        set("glass", "Stormglass", "Any amount also finds the exchange.").number(
            s.state.stormglass,
            &[
                0, 1_000, 10_000, 25_000, 100_000, 500_000, 1_000_000, 5_000_000,
            ],
        ),
        switch("overcharge", "Next Chrono Surge overcharged", "")
            .on(s.state.debug_force_overcharge),
    ]);
    rows
}

fn deep(s: &Session) -> Vec<Row> {
    let kept = &s.deep.persistent;
    let company = &s.deep.session;
    let loom = &s.loom.persistent;
    let hurt = company
        .roster
        .values()
        .filter(|m| !m.is_available())
        .count();
    let out = company.active_missions.len();
    let patterns = loom.completed_pattern_count();
    let ready = quest::vessel::can_launch(&s.state, patterns);
    let cores = quest::power_cores::get_unlocked_cores(&s.achievements).len();
    let extractor = loom.nodes.iter().map(|n| n.level).max().unwrap_or(1);
    vec![
        Row::head("The Deep"),
        switch("deep", "The Deep found", "").on(kept.discovered),
        set(
            "deep.layer",
            "Layers broken",
            "Opens the Fracture zones at 3, 7, 12, 18, 25 and 30.",
        )
        .number(
            kept.deepest_layer_reached,
            &[0, 2, 3, 6, 7, 11, 12, 17, 18, 24, 25, 29, 30],
        ),
        set("deep.rank", "Guild rank", "")
            .number(
                kept.guild_rank.0,
                &(1..=GuildRank::MAX.0.into()).collect::<Vec<_>>(),
            )
            .value(format!(
                "{}   {}",
                kept.guild_rank.0,
                kept.guild_rank.display_name()
            )),
        set("deep.marks", "Warband marks", "")
            .number(company.warband_marks, &[0, 100, 500, 1_000, 5_000, 20_000]),
        act(
            "deep.finish",
            "Finish every mission",
            "They report back at once.",
        )
        .value(format!("{out} out")),
        act("deep.missions", "New missions", ""),
        act("deep.recruits", "New recruits", ""),
        act("deep.heal", "Everyone fit for duty", "").value(format!("{hurt} away or hurt")),
        act("cores", "Fill the power cores", "").value(format!("{cores} running")),
        Row::head("The Loom"),
        switch("loom", "The Loom found", "").on(loom.discovered),
        set(
            "loom.patterns",
            "Patterns woven",
            "Opens zones at 4, 8, 16, 22 and 28.",
        )
        .number(
            patterns as i64,
            &[0, 1, 2, 3, 4, 7, 8, 12, 15, 16, 21, 22, 27, 28],
        ),
        act(
            "loom.finish",
            "Finish this pattern",
            "It completes the way it would in play.",
        ),
        act("loom.fill", "Fill every store", ""),
        set("loom.level", "Extractor level", "").number(extractor, &[1, 2, 3, 5, 8, 11, 15, 20]),
        act("loom.shuttles", "Build shuttles for this pattern", "")
            .value(format!("{} built", loom.shuttles.len())),
        Row::head("The Vessel"),
        switch("signal", "Signal heard", "").on(s.state.vessel_signal_discovered),
        act(
            "launch",
            "Meet everything the launch needs",
            "Changes prestige, ascension and patterns. Quest still decides.",
        )
        .value(if ready { "Ready" } else { "Not ready" }),
    ]
}

fn popups() -> Vec<Row> {
    let mut rows = vec![Row::head("Show one now, without the event behind it")];
    for (index, (label, hint)) in POPUPS.iter().enumerate() {
        rows.push(go(&format!("popup.{index}"), label, hint).passing());
    }
    rows
}

fn saves(s: &Session) -> Vec<Row> {
    let last = s
        .debug
        .undo
        .last()
        .map_or("Nothing yet", |snap| &snap.label);
    let mut rows = vec![
        Row::head("Go back"),
        act(
            "undo",
            "Undo",
            "Takes back one change made in this menu, and anything played since.",
        )
        .value(last)
        .passing(),
        Row::head("Moments to return to"),
        act(
            "point",
            "Save this moment",
            "Keeps the hero and the whole account beside the test heroes.",
        )
        .passing(),
    ];
    for (index, point) in s.debug.points.list.iter().enumerate() {
        let row = go(
            &format!("point.{index}"),
            &point.label,
            "Puts this hero back in that moment.",
        );
        rows.push(row.value(point.when.as_str()));
    }
    rows
}
