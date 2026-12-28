//! Points in Act I that a tester can start from.
//!
//! Every jump builds the whole account again, so the same jump always starts
//! from the same place. The numbers come from recorded full playthroughs, so a
//! hero arrives about as strong as a player who walked there. Quest's own
//! functions build each part, and the gates it checks are met rather than
//! switched off.
use crate::Session;
use quest::{
    achievements::AchievementId,
    character::get_next_prestige_tier,
    core::constants::{EXPANSE_ZONE_ID, KILLS_FOR_BOSS},
    deep::{self, DeepState, GuildRank, MercArchetype, MercQuality},
    fixtures, haven,
    items::generate_item_with_rng,
    loom::{self, LoomNodeRef, LoomState, Resource, Shuttle},
    zones::{self, FractureRegion},
    EnhancementProgress, GameState, Haven, Rarity,
};

/// A hero and an account as they stood on first reaching a zone.
#[derive(Clone, Copy)]
pub(super) struct Mark {
    pub zone: u32,
    pub part: u32,
    pub level: u32,
    pub prestige: u32,
    pub ascension: u32,
    pub item_level: u32,
    pub rarity: Rarity,
    pub weapon: Rarity,
    pub soulforge: u8,
    pub rooms: u8,
    pub fishing: u32,
    pub glass: u64,
    pub layer: u32,
    pub patterns: usize,
}

#[rustfmt::skip]
#[allow(clippy::type_complexity)]
const CURVE: &[(u32, u32, u32, u32, u32, Rarity, Rarity, u8, u8, u32, u64, u32, usize)] = {
    use Rarity::*;
    // zone level prestige asc ilvl gear weapon +n rooms fish glass layer patterns
    &[
        ( 1,     1,     0,  0,   0, Common,    Common,    0, 0,  1,         0,  0,  0),
        ( 2,    14,     1,  0,  10, Magic,     Rare,      0, 0,  1,         0,  0,  0),
        ( 3,    32,     5,  0,  20, Rare,      Epic,      0, 0,  5,         0,  0,  0),
        ( 4,    45,     5,  0,  30, Rare,      Epic,      0, 0,  6,         0,  0,  0),
        ( 5,    60,    10,  0,  40, Epic,      Legendary, 0, 0, 12,         0,  0,  0),
        ( 6,    95,    10,  0,  50, Epic,      Legendary, 0, 1, 12,         0,  0,  0),
        ( 7,   199,    15,  0,  60, Legendary, Legendary, 0, 2, 20,         0,  0,  0),
        ( 8,   300,    15,  0,  70, Legendary, Legendary, 0, 3, 25,       900,  0,  0),
        ( 9,   409,    20,  0,  80, Legendary, Legendary, 2, 3, 30,    87_000,  0,  0),
        (10,   600,    20,  0,  90, Legendary, Legendary, 4, 3, 40,   700_000,  0,  0),
        (11,   750,    25,  0, 100, Legendary, Legendary, 4, 3, 40, 1_400_000,  0,  0),
        (12,  1_350,   50,  1, 110, Legendary, Legendary, 5, 3, 40, 1_400_000,  3,  0),
        (13,  2_000,   60,  1, 120, Legendary, Legendary, 7, 3, 40, 1_400_000,  5,  0),
        (14,  2_800,   75,  1, 130, Legendary, Legendary, 8, 3, 40, 1_400_000,  6,  0),
        (15,  3_100,   85,  2, 140, Legendary, Legendary, 8, 3, 40, 1_500_000,  7,  0),
        (16,  3_400,   95,  2, 150, Legendary, Legendary, 8, 3, 40, 1_500_000, 10,  0),
        (17,  3_800,  110,  2, 160, Legendary, Legendary, 9, 3, 40, 1_500_000, 11,  0),
        (18,  4_250,  129,  3, 170, Legendary, Legendary, 9, 3, 40, 1_600_000, 12,  0),
        (19,  4_700,  130,  3, 180, Legendary, Legendary, 9, 3, 40, 1_600_000, 15,  0),
        (20,  5_200,  135,  3, 190, Legendary, Legendary, 9, 3, 40, 1_600_000, 17,  0),
        (21,  5_400,  150,  4, 200, Legendary, Legendary, 9, 3, 40, 1_700_000, 18,  0),
        (22,  5_700,  167,  4, 210, Legendary, Legendary, 9, 3, 40, 1_700_000, 21,  0),
        (23,  5_800,  190,  4, 220, Legendary, Legendary, 9, 3, 40, 1_700_000, 23,  0),
        (24,  5_900,  217,  5, 230, Legendary, Legendary, 9, 3, 40, 1_800_000, 25,  0),
        (25,  6_500,  324,  5, 240, Legendary, Legendary, 9, 3, 40, 1_800_000, 27,  0),
        (26,  6_600,  380,  5, 250, Legendary, Legendary, 9, 3, 40, 1_900_000, 28,  0),
        (27,  6_700,  420,  6, 260, Legendary, Legendary, 9, 3, 40, 2_000_000, 30,  1),
        (28,  6_800,  449,  6, 270, Legendary, Legendary, 9, 3, 40, 2_000_000, 30,  2),
        (29,  9_500,  600,  6, 280, Legendary, Legendary, 9, 3, 40, 2_100_000, 30,  3),
        (30, 16_500, 1_000,  6, 290, Legendary, Legendary, 9, 3, 40, 2_200_000, 30,  3),
        (31, 20_000, 2_400, 6, 300, Legendary, Legendary, 9, 3, 40, 2_300_000, 30,  4),
        (32, 24_000, 3_000, 6, 310, Legendary, Legendary, 9, 3, 40, 2_300_000, 30,  5),
        (33, 28_000, 3_800, 6, 320, Legendary, Legendary, 9, 3, 40, 2_400_000, 30,  6),
        (34, 32_000, 4_600, 6, 330, Legendary, Legendary, 9, 3, 40, 2_400_000, 30,  7),
        (35, 36_000, 6_000, 7, 340, Legendary, Legendary, 10, 3, 40, 2_500_000, 30,  8),
        (36, 38_000, 7_500, 7, 350, Legendary, Legendary, 10, 3, 40, 2_500_000, 30, 10),
        (37, 40_000, 9_500, 7, 360, Legendary, Legendary, 10, 3, 40, 2_500_000, 30, 12),
        (38, 42_000, 12_000, 7, 370, Legendary, Legendary, 10, 3, 40, 2_600_000, 30, 14),
        (39, 44_000, 16_000, 8, 380, Legendary, Legendary, 10, 3, 40, 2_600_000, 30, 16),
        (40, 46_000, 19_000, 8, 390, Legendary, Legendary, 10, 3, 40, 2_600_000, 30, 18),
        (41, 48_000, 22_000, 8, 400, Legendary, Legendary, 10, 3, 40, 2_700_000, 30, 19),
        (42, 50_000, 26_000, 8, 410, Legendary, Legendary, 10, 3, 40, 2_700_000, 30, 20),
        (43, 52_000, 31_000, 9, 420, Legendary, Legendary, 10, 3, 40, 2_700_000, 30, 22),
        (44, 54_000, 35_000, 9, 430, Legendary, Legendary, 10, 3, 40, 2_700_000, 30, 24),
        (45, 56_000, 40_000, 9, 440, Legendary, Legendary, 10, 3, 40, 2_800_000, 30, 25),
        (46, 58_000, 45_000, 9, 450, Legendary, Legendary, 10, 3, 40, 2_800_000, 30, 26),
        (47, 60_000, 51_000, 10, 460, Legendary, Legendary, 10, 3, 40, 2_800_000, 30, 28),
        (48, 62_000, 54_000, 10, 470, Legendary, Legendary, 10, 3, 40, 2_800_000, 30, 28),
        (49, 72_000, 60_000, 10, 480, Legendary, Legendary, 10, 3, 40, 2_800_000, 30, 28),
        (50, 90_000, 68_000, 10, 490, Legendary, Legendary, 10, 3, 40, 2_800_000, 30, 28),
    ]
};

/// Quest's ticks in a boss fight of three seconds.
const WORTH_WATCHING: u32 = 30;

/// Quest's last zone in Act I.
pub(super) const LAST_ZONE: u32 = CURVE.len() as u32;

pub(super) fn mark(zone: u32) -> Mark {
    let row = CURVE[(zone.clamp(1, LAST_ZONE) - 1) as usize];
    let (zone, level, prestige, ascension, item_level, rarity, weapon, ..) = row;
    let (.., soulforge, rooms, fishing, glass, layer, patterns) = row;
    Mark {
        zone,
        part: 1,
        level,
        prestige,
        ascension,
        item_level,
        rarity,
        weapon,
        soulforge,
        rooms,
        fishing,
        glass,
        layer,
        patterns,
    }
}

/// What still has to happen at a chapter. A chapter stops just before its
/// moment, so that the tester sees the moment itself.
#[derive(Clone, Copy, PartialEq)]
enum Before {
    Nothing,
    Prestige,
    Haven,
    Soulforge,
    Leviathan,
    Stormbreaker,
    StormCitadel,
    Deep,
    Region,
    Loom,
    Ascension,
    Milestone,
    LastBoss,
    Launch,
}

pub(super) struct Chapter {
    pub key: &'static str,
    pub label: &'static str,
    pub note: &'static str,
    /// Printed above the first chapter of a group.
    pub group: &'static str,
    zone: u32,
    before: Before,
}

const fn at(
    key: &'static str,
    zone: u32,
    before: Before,
    label: &'static str,
    note: &'static str,
) -> Chapter {
    Chapter {
        key,
        label,
        note,
        group: "",
        zone,
        before,
    }
}

const fn group(name: &'static str, first: Chapter) -> Chapter {
    Chapter {
        group: name,
        ..first
    }
}

#[rustfmt::skip]
pub(super) const CHAPTERS: &[Chapter] = &[
    group("The first ten zones",
    at("start", 1, Before::Nothing, "A brand new hero", "Level 1 in Zone 1 with nothing found yet.")),
    at("prestige", 2, Before::Prestige, "Ready for a first prestige", "High enough level to press P."),
    at("zone3", 3, Before::Nothing, "Zone 3, five prestiges in", "The first zone behind a prestige gate."),
    at("haven", 5, Before::Haven, "Just before the Haven", "Prestige 10. It takes about two hours of play to find. Time has a skip to it."),
    at("soulforge", 7, Before::Soulforge, "Before Soulforge and Stormglass", "Prestige 15 with a Haven. Time can skip to each discovery."),
    at("leviathan", 10, Before::Leviathan, "Hunting the Storm Leviathan", "Fishing rank 40, nine escapes, and a line in the water."),
    at("forge", 10, Before::Stormbreaker, "Ready to forge Stormbreaker", "Leviathan caught and the Storm Forge built. Open the Haven."),
    at("citadel", 10, Before::StormCitadel, "The last boss of Zone 10", "Stormbreaker in hand, boss on the way."),
    group("The Expanse and the Deep",
    at("expanse", 11, Before::Deep, "The Expanse, before the Deep", "Beat the last boss here once to find the Deep.")),
    at("fault", 12, Before::Region, "Red Fault opens", "Layer 3 is waiting to be broken. The mission is on its way back."),
    at("ascend", 12, Before::Ascension, "Ready for a first Ascension", "Enough prestige to press U in Zone 12."),
    at("mirror", 15, Before::Region, "Mirror Scar opens", "The mission that breaks layer 7 is on its way back."),
    at("mouth", 18, Before::Region, "Black Mouth opens", "The mission that breaks layer 12 is on its way back."),
    at("throne", 21, Before::Region, "Hollow Throne opens", "The mission that breaks layer 18 is on its way back."),
    at("reach", 24, Before::Region, "Wailing Reach opens", "The mission that breaks layer 25 is on its way back."),
    at("wound", 27, Before::Loom, "The Gateway, before the Loom", "The Gateway mission is on its way back. The Loom follows."),
    group("The Loom",
    at("loom", 28, Before::Nothing, "Weaving the first patterns", "A new Loom with two patterns done.")),
    at("wilds", 31, Before::Milestone, "Fourth pattern, Zone 31", "One pattern short of the Thread Wilds."),
    at("frontier", 35, Before::Milestone, "Eighth pattern, Zone 35", "One pattern short of the Woven Frontier."),
    at("unravel", 39, Before::Milestone, "Sixteenth pattern, Zone 39", "One pattern short of the Unraveling."),
    at("design", 43, Before::Milestone, "Twenty-second pattern, Zone 43", "One pattern short of the Grand Design."),
    at("final", 47, Before::Milestone, "Last pattern, Zone 47", "One pattern short of the Final Weave."),
    group("The end of Act I",
    at("last", 50, Before::LastBoss, "The last boss of Act I", "Zone 50, with the final boss on the way.")),
    at("vessel", 50, Before::Launch, "The Vessel is ready", "Everything done, with the prestige that the launch asks for."),
];

/// Level points are shared out at random. Over many levels each attribute gets
/// an even share, so give it that share and stay under the cap.
pub(super) fn attributes_at(level: u32, cap: u32) -> u32 {
    (10 + level.saturating_sub(1) / 2).min(cap)
}

pub(super) fn guild_rank(layer: u32) -> GuildRank {
    (1..=GuildRank::MAX.0)
        .map(GuildRank)
        .filter(|rank| {
            rank.required_breakthrough_layer()
                .is_none_or(|need| layer >= need)
        })
        .max_by_key(|rank| rank.0)
        .unwrap_or_default()
}

pub(super) fn fracture_cap(layer: u32) -> u32 {
    (1..=layer)
        .filter_map(FractureRegion::from_layer)
        .map(|region| region.end_zone_id())
        .max()
        .unwrap_or(EXPANSE_ZONE_ID)
}

/// Quest wears whatever is better than the last find, so a player arrives in
/// the best of several drops. One roll a slot would sometimes be hopeless.
pub(super) fn dress(hero: &mut GameState, mark: &Mark) {
    if mark.item_level == 0 {
        return;
    }
    let rng = &mut rand::rng();
    for slot in crate::GEAR_SLOTS {
        let rarity = if slot == quest::EquipmentSlot::Weapon {
            mark.weapon
        } else {
            mark.rarity
        };
        let best = (0..5)
            .map(|_| generate_item_with_rng(slot, rarity, mark.item_level, rng))
            .max_by_key(|item| item.power());
        hero.equipment.set(slot, best);
    }
}

/// Every layer down to this one broken, with a company that could have done it.
pub(super) fn deep_at(layer: u32) -> DeepState {
    use MercArchetype::*;
    let mut rng = rand::rng();
    let mut deep = DeepState::default();
    deep.persistent.guild_rank = guild_rank(layer);
    deep::complete_discovery(&mut deep, &mut rng);
    let kept = &mut deep.persistent;
    for index in 1..=layer {
        deep::mark_layer_cleared(kept, index);
        let record = kept.layer_record_mut(index);
        record.familiarity = record.familiarity.max(60);
    }
    kept.first_orders_queued = layer > 0;
    kept.fracture_zone_cap = fracture_cap(layer);
    kept.gateway_opened = layer >= deep::GATEWAY_LAYER;
    if layer > 0 {
        let quality = match kept.guild_rank.0 {
            1 => MercQuality::Common,
            2 => MercQuality::Uncommon,
            _ => MercQuality::Rare,
        };
        deep.session.roster.clear();
        for kind in [Vanguard, Scout, Arcanist, Medic, Saboteur] {
            let id = kept.next_merc_id();
            let mut merc = deep::generate_mercenary(id, kind, quality, &mut rng);
            // The recorded companies gained about two and a half levels a layer.
            merc.level = 1 + layer * 5 / 2;
            merc.missions_completed = layer * 2;
            deep.session.roster.insert(id, merc);
        }
        deep.session.warband_marks = 200 + layer * 30;
    }
    refresh_missions(&mut deep);
    refresh_recruits(&mut deep);
    deep
}

pub(super) fn refresh_missions(deep: &mut DeepState) {
    deep.session.available_missions = deep::generate_mission_pool(
        &deep.persistent,
        &deep.session.active_missions,
        &mut rand::rng(),
    );
    deep.session.pool_refreshed_at = Some(quest::chrono::Utc::now());
}

pub(super) fn refresh_recruits(deep: &mut DeepState) {
    let kept = &mut deep.persistent;
    deep.session.recruit_pool =
        deep::generate_recruit_pool(kept.guild_rank, || kept.next_merc_id(), &mut rand::rng());
}

/// Send the company on the mission that breaks the next layer, almost home.
fn almost_through(deep: &mut DeepState, layer: u32) {
    use deep::MissionType::{Breakthrough, GatewayExpedition};
    let now = quest::chrono::Utc::now();
    let kind = if layer >= deep::GATEWAY_LAYER {
        GatewayExpedition
    } else {
        Breakthrough
    };
    let squad: Vec<_> = deep.session.roster.keys().copied().collect();
    let id = deep.persistent.next_mission_id();
    for merc in deep.session.roster.values_mut() {
        merc.status = deep::MercStatus::OnMission(id);
        // Success depends on power. This squad does not come back without it.
        merc.power = merc.power.max(400);
    }
    deep.session.active_missions.push(deep::Mission {
        id,
        mission_type: kind,
        layer,
        squad,
        started_at: now - quest::chrono::Duration::hours(6),
        ends_at: now + quest::chrono::Duration::seconds(8),
        events: Vec::new(),
        pending_event_index: 0,
        status: deep::MissionStatus::Active,
        result: None,
        is_first_orders: false,
    });
}

/// Let Quest finish the last upgrade so it sets the store size too.
pub(super) fn extractors(state: &mut LoomState, level: u32) {
    for node in &mut state.persistent.nodes {
        node.unlocked = true;
        node.level = level - 1;
        node.upgrading = true;
        node.upgrade_remaining_secs = 0.;
    }
    loom::logic::tick_node_upgrades(state, 0.);
    for node in &mut state.persistent.nodes {
        node.buffer = node.buffer.min(node.buffer_capacity);
    }
}

/// The first `count` patterns woven, with shuttles working on the next.
pub(super) fn loom_at(count: usize) -> LoomState {
    let mut state = LoomState::new();
    loom::complete_discovery(&mut state);
    weave(&mut state, count);
    // The recorded extractors kept pace with the patterns, then stopped at 11.
    let level = [1, 1, 1, 1, 2, 2, 3, 6, 7, 9, 11][count.min(10)];
    extractors(&mut state, level);
    for node in &mut state.persistent.nodes {
        node.buffer = node.buffer_capacity * 0.6;
    }
    build_shuttles(&mut state);
    state
}

/// Mark exactly this many patterns as done and turn to the next one.
pub(super) fn weave(state: &mut LoomState, count: usize) {
    let kept = &mut state.persistent;
    for (index, pattern) in kept.patterns.iter_mut().enumerate() {
        let done = index < count && !pattern.eternal;
        pattern.completed = done;
        for need in &mut pattern.requirements {
            need.completed = done;
            need.sustained_secs = if done { need.sustain_duration_secs } else { 0. };
        }
    }
    kept.active_pattern = count.min(kept.patterns.len().saturating_sub(1));
    kept.pending_pattern_milestones.clear();
    state.rate_trackers.clear();
    state.graph_dirty = true;
}

/// Everything the current pattern needs, as far as the shuttle limit allows.
pub(super) fn build_shuttles(state: &mut LoomState) {
    fn needs(resource: Resource, plan: &mut Vec<Resource>) {
        let made = loom::recipes::all_recipes()
            .iter()
            .find(|r| r.output == resource);
        if let Some(recipe) = made.filter(|_| !plan.contains(&resource)) {
            needs(recipe.input_a, plan);
            needs(recipe.input_b, plan);
            plan.push(resource);
        }
    }
    let mut plan = Vec::new();
    let kept = &state.persistent;
    if let Some(pattern) = kept.patterns.get(kept.active_pattern) {
        for need in &pattern.requirements {
            needs(need.resource, &mut plan);
        }
    }
    let tiers = loom::unlocked_tiers(state);
    state.persistent.shuttles.clear();
    for output in plan {
        let recipe = loom::recipes::all_recipes()
            .iter()
            .find(|r| r.output == output);
        let Some(recipe) = recipe.filter(|r| tiers.contains(&r.tier)) else {
            continue;
        };
        if state.persistent.shuttles.len() >= state.persistent.max_shuttles() {
            break;
        }
        let from = |resource| -> Vec<LoomNodeRef> {
            let mut all = loom::logic::eligible_sources_for_tier(state, recipe.tier, resource);
            all.truncate(1);
            all
        };
        let (a, b) = (from(recipe.input_a), from(recipe.input_b));
        if a.is_empty() || b.is_empty() {
            continue;
        }
        let mut shuttle = Shuttle::new(
            recipe.input_a,
            recipe.input_b,
            recipe.node_nature,
            recipe.output,
            recipe.amount,
            recipe.tier,
            a,
            b,
        );
        shuttle.buffer = 100.;
        state.persistent.shuttles.push(shuttle);
    }
    state.graph_dirty = true;
}

/// Every room at this tier, or its own highest one. The Storm Forge has a
/// single tier that costs far more, so it waits for the fishing dock.
pub(super) fn haven_at(tier: u8, dock: bool, forge: bool) -> Haven {
    let mut home = Haven::new();
    home.discovered = true;
    for room in haven::HavenRoomId::ALL {
        let built = match room {
            haven::HavenRoomId::StormForge => u8::from(forge),
            haven::HavenRoomId::FishingDock if dock => room.max_tier(),
            _ => tier.min(room.max_tier()).min(3),
        };
        home.rooms.insert(room, built);
    }
    home
}

pub(super) fn soulforge_at(level: u8) -> EnhancementProgress {
    let mut forge = EnhancementProgress::new();
    forge.discovered = true;
    for slot in 0..forge.levels.len() {
        forge.set_level(slot, level);
    }
    let made = u32::from(level) * forge.levels.len() as u32;
    forge.total_attempts = made;
    forge.total_successes = made;
    forge.highest_level_reached = level;
    forge
}

impl Session {
    /// Put this hero at the start of a zone with everything a player would
    /// have by then. Keeps only the name and the figure.
    pub(super) fn arrive(&mut self, mark: Mark) {
        let now = quest::chrono::Utc::now().timestamp();
        let mut hero = GameState::new(self.state.character_name.clone(), now);
        hero.character_id = self.state.character_id.clone();
        hero.character_level = mark.level;
        hero.prestige_rank = mark.prestige;
        hero.total_prestige_count = u64::from(mark.prestige.min(120));
        hero.ascension_level = mark.ascension;
        hero.play_time_seconds = u64::from(mark.zone - 1) * 9 * 3600;
        let share = attributes_at(mark.level, hero.get_attribute_cap());
        fixtures::set_attributes(&mut hero, share);
        fixtures::advance_to_zone(&mut hero, mark.zone, mark.part);
        dress(&mut hero, &mark);
        hero.fishing.rank = mark.fishing;
        hero.stormglass = mark.glass;
        hero.stormglass_discovered = mark.glass > 0;
        self.state = hero;

        let armed = mark.zone > 10;
        self.haven = if mark.rooms > 0 {
            haven_at(mark.rooms, mark.fishing >= 40, armed)
        } else {
            Haven::new()
        };
        self.enhancement = if mark.soulforge > 0 {
            soulforge_at(mark.soulforge)
        } else {
            EnhancementProgress::new()
        };
        self.deep = if mark.layer > 0 {
            deep_at(mark.layer)
        } else {
            DeepState::default()
        };
        self.loom = if mark.patterns > 0 {
            loom_at(mark.patterns)
        } else {
            LoomState::default()
        };
        self.achievements = quest::Achievements::default();
        if armed {
            self.arm();
        }
        self.tick = 0;
        self.credit();
        self.settle();
    }

    /// The Leviathan is caught, Stormbreaker is forged and Zone 10 is beaten.
    pub(super) fn arm(&mut self) {
        let name = self.state.character_name.clone();
        self.state.fishing.leviathan_encounters = 10;
        self.state.fishing.leviathan_caught = true;
        self.achievements.on_storm_leviathan_caught(Some(&name));
        self.achievements
            .unlock(AchievementId::TheStormbreaker, Some(name.clone()));
        self.achievements.on_storms_end(Some(&name));
        self.state.zone_progression.has_stormbreaker = true;
    }

    /// Record what the account shows, without a popup for each line of it.
    pub(super) fn credit(&mut self) {
        let hero = &self.state;
        let name = Some(hero.character_name.as_str());
        let list = &mut self.achievements;
        list.sync_from_game_state(
            hero.character_level,
            hero.prestige_rank,
            hero.fishing.rank,
            hero.fishing.total_fish_caught,
            &hero.zone_progression.defeated_bosses,
            name,
        );
        // Quest counts the fights themselves only as they happen.
        let bosses = hero.zone_progression.defeated_bosses.len() as u64;
        while list.total_bosses_defeated < bosses {
            list.on_enemy_killed(true, name);
        }
        while list.total_kills < bosses * u64::from(KILLS_FOR_BOSS) {
            list.on_enemy_killed(false, name);
        }
        list.sync_from_ascension(hero.ascension_level, name);
        list.sync_from_haven(self.haven.discovered, &self.haven.rooms, name);
        let forge = &self.enhancement;
        if forge.discovered {
            list.on_soulforge_discovered(name);
            let (top, all) = (forge.highest_level_reached, &forge.levels);
            list.on_enhancement_upgraded(top, all, forge.total_attempts, name);
        }
        let deep = &self.deep.persistent;
        let (rank, deepest) = (u32::from(deep.guild_rank.0), deep.deepest_layer_reached);
        list.sync_from_deep(deep.discovered, rank, deepest, name);
        if deep.gateway_opened {
            list.on_deep_gateway_opened(name);
        }
        let loom = &self.loom.persistent;
        list.sync_from_loom(loom.discovered, loom.completed_pattern_count(), name);
        self.hush();
        // A core that never paid out counts as full. Start the new ones empty.
        let now = quest::chrono::Utc::now().timestamp();
        for core in quest::power_cores::get_unlocked_cores(&self.achievements) {
            let granted = &mut self.deep.persistent.power_core_last_granted;
            granted.entry(core.achievement_id).or_insert(now);
        }
        let granted = &mut self.loom.persistent.wr_pr_last_granted_at;
        if self.loom.persistent.discovered && *granted == 0 {
            *granted = now;
        }
    }

    pub(super) fn hush(&mut self) {
        let list = &mut self.achievements;
        list.newly_unlocked.clear();
        list.pending_notifications.clear();
        list.modal_queue.clear();
        list.recently_unlocked.clear();
        list.accumulation_start = None;
        list.refresh_progress();
    }

    pub(super) fn chapter(&mut self, chapter: &Chapter) -> Result<(), String> {
        let goal = mark(chapter.zone);
        let waits = matches!(
            chapter.before,
            Before::Region | Before::Loom | Before::Milestone
        );
        // While the next zones are closed, a player waits in the last open one.
        let mut mark = if waits { mark(goal.zone - 1) } else { goal };
        let parts = |zone| zones::get_zone(zone).map_or(1, |z| z.subzones.len() as u32);
        let last_part = parts(mark.zone);
        if waits {
            mark.part = last_part;
            mark.prestige = goal.prestige;
        }
        match chapter.before {
            Before::Prestige => {
                mark.zone = 1;
                mark.prestige = 0;
            }
            Before::Ascension => {
                mark.ascension = 0;
                mark.prestige += quest::ascension::ascension_cost(1);
            }
            Before::Haven => mark.rooms = 0,
            Before::Soulforge => mark.glass = 0,
            Before::StormCitadel | Before::LastBoss => mark.part = last_part,
            Before::Region | Before::Loom => mark.layer = goal.layer - 1,
            Before::Milestone => mark.patterns = goal.patterns - 1,
            Before::Launch => {
                mark.part = last_part;
                mark.prestige = quest::vessel::LAUNCH_PR_COST + 5_000;
            }
            _ => (),
        }
        self.arrive(mark);
        let name = self.state.character_name.clone();
        match chapter.before {
            Before::Prestige => {
                self.state.character_level = get_next_prestige_tier(0).required_level;
            }
            Before::Leviathan => {
                self.state.fishing.leviathan_encounters = 9;
                self.state.active_fishing =
                    Some(quest::fishing::generate_fishing_session(&mut rand::rng()));
            }
            Before::Stormbreaker => {
                let need = quest::core::constants::STORMBREAKER_PRESTIGE_REQUIREMENT;
                self.state.prestige_rank = self.state.prestige_rank.max(need);
                self.haven = haven_at(3, true, true);
                self.state.fishing.leviathan_encounters = 10;
                self.state.fishing.leviathan_caught = true;
                self.achievements.on_storm_leviathan_caught(Some(&name));
            }
            Before::StormCitadel => {
                self.haven = haven_at(3, true, true);
                self.state.fishing.leviathan_encounters = 10;
                self.state.fishing.leviathan_caught = true;
                self.achievements.on_storm_leviathan_caught(Some(&name));
                self.achievements
                    .unlock(AchievementId::TheStormbreaker, Some(name));
                self.state.zone_progression.has_stormbreaker = true;
                self.state.zone_progression.kills_in_subzone = KILLS_FOR_BOSS;
            }
            Before::Region | Before::Loom => {
                almost_through(&mut self.deep, goal.layer);
                self.debug.clock.promise = Some(goal.layer);
            }
            Before::Milestone => finish_pattern_soon(&mut self.loom),
            Before::LastBoss => {
                self.state.zone_progression.kills_in_subzone = KILLS_FOR_BOSS;
            }
            Before::Launch => {
                self.state.zone_progression.defeat_boss(50, last_part);
                self.state.vessel_signal_discovered = true;
            }
            Before::Nothing
            | Before::Haven
            | Before::Soulforge
            | Before::Deep
            | Before::Ascension => (),
        }
        self.credit();
        self.settle();
        if matches!(chapter.before, Before::StormCitadel | Before::LastBoss) {
            self.dress_to_win(&mark);
        } else if chapter.before == Before::Launch {
            // A single lucky critical hit can disguise a poor loadout.
            for _ in 0..32 {
                if (0..3).all(|_| self.wins_on_the_road()) {
                    return Ok(());
                }
                dress(&mut self.state, &mark);
                self.settle();
            }
            return Err("No winning Vessel loadout found. Try the jump again.".into());
        }
        Ok(())
    }

    /// The Vessel boss is already beaten. Try the opening road encounter
    /// on an unsaved copy. Require a win within half the timeout.
    fn wins_on_the_road(&self) -> bool {
        use quest::TickEvent::*;
        let mut trial = Session::new();
        trial.put_back(self.snap(""));
        let ticks = quest::core::constants::MOB_FIGHT_TIMEOUT_SECONDS * 500.
            / quest::TICK_INTERVAL_MS as f64;
        for _ in 0..ticks as u32 {
            for event in trial.tick_game() {
                match event {
                    EnemyDefeated { .. } => return true,
                    PlayerDied | CombatRetreat { .. } => return false,
                    _ => (),
                }
            }
        }
        false
    }

    /// The same gear roll can make a boss impossible, since every hit below
    /// its defence counts as one, or end it in a single blow. Neither shows
    /// the fight, so look for a set that wins one worth watching.
    fn dress_to_win(&mut self, mark: &Mark) {
        let mut best = (0, self.state.equipment.clone());
        for _ in 0..200 {
            // A lucky fight proves little. Win three in a row.
            let fights = (0..3).map(|_| self.beats_the_boss());
            let shortest = fights.collect::<Option<Vec<_>>>();
            let shortest = shortest.and_then(|all| all.into_iter().min());
            if let Some(ticks) = shortest.filter(|&ticks| ticks > best.0) {
                best = (ticks, self.state.equipment.clone());
            }
            if best.0 >= WORTH_WATCHING {
                break;
            }
            dress(&mut self.state, mark);
            self.settle();
        }
        self.state.equipment = best.1;
        self.settle();
    }

    /// Fight on from here to the boss of this part, then forget all of it.
    /// Returns how many ticks the boss stood, or nothing if it won.
    fn beats_the_boss(&mut self) -> Option<u32> {
        let start = self.snap("");
        let place = &self.state.zone_progression;
        let (zone, part) = (place.current_zone_id, place.current_subzone_id);
        self.debug.clock.holding = true;
        let (mut won, mut stood) = (false, 0);
        for _ in 0..3000 {
            let foe = self.state.combat_state.current_enemy.is_some();
            stood += u32::from(foe && self.state.zone_progression.fighting_boss);
            self.tick_game();
            won = self.state.zone_progression.is_boss_defeated(zone, part);
            if won || self.state.consecutive_deaths > 0 {
                break;
            }
        }
        self.put_back(start);
        self.close_screens();
        self.debug.clock.holding = false;
        won.then_some(stood)
    }
}

impl Session {
    /// Even Quest's strongest squad comes back with nothing one time in twenty.
    /// A chapter is about what follows, so send it again.
    pub(super) fn keep_promise(&mut self) {
        let Some(layer) = self.debug.clock.promise else {
            return;
        };
        let deep = &mut self.deep;
        let gone = |m: &deep::Mission| m.layer == layer && m.status == deep::MissionStatus::Active;
        if deep.session.active_missions.iter().any(gone) {
            return;
        }
        let broken = if layer >= deep::GATEWAY_LAYER {
            deep.persistent.gateway_opened
        } else {
            deep.persistent.deepest_layer_reached >= layer
        };
        if broken || deep.session.roster.is_empty() {
            self.debug.clock.promise = None;
        } else {
            almost_through(deep, layer);
        }
    }
}

/// Leave a few seconds of weaving in the current pattern.
pub(super) fn finish_pattern_soon(state: &mut LoomState) {
    let kept = &mut state.persistent;
    if let Some(pattern) = kept.patterns.get_mut(kept.active_pattern) {
        for need in &mut pattern.requirements {
            need.sustained_secs = need.sustain_duration_secs;
            need.completed = true;
        }
    }
}

/// Zones ask for more than a rank. Name what a hero is missing, or nothing.
pub(super) fn missing(session: &Session, zone: u32) -> String {
    let hero = &session.state;
    let need = zones::get_zone(zone).map_or(0, |z| z.prestige_requirement);
    let ascension = zones::access::required_ascension(zone);
    if hero.prestige_rank < need {
        format!("needs prestige {need}")
    } else if hero.ascension_level < ascension {
        format!("needs ascension {ascension}")
    } else {
        String::new()
    }
}

#[test]
fn the_curve_meets_every_gate() {
    for zone in 1..=LAST_ZONE {
        let mark = mark(zone);
        assert_eq!(mark.zone, zone);
        let data = zones::get_zone(zone).unwrap();
        assert!(
            mark.prestige >= data.prestige_requirement || zone == 1,
            "Zone {zone}"
        );
        assert!(mark.ascension >= zones::access::required_ascension(zone));
        for level in 1..=mark.ascension {
            assert!(
                quest::ascension::types::ascension_deep_gate(level)
                    .is_none_or(|layer| mark.layer >= layer),
                "Zone {zone} has ascension {level} too early"
            );
            let patterns = quest::ascension::types::ascension_pattern_gate(level);
            assert!(patterns.is_none_or(|need| mark.patterns >= need));
        }
        if (12..=30).contains(&zone) {
            assert!(fracture_cap(mark.layer) >= zone, "Zone {zone}");
        }
        if zone > 30 {
            assert!(loom::loom_zone_cap_for_patterns(mark.patterns) >= zone);
        }
        assert!(mark.patterns == 0 || mark.layer >= deep::GATEWAY_LAYER);
    }
    assert!(zones::get_zone(LAST_ZONE + 1).is_none());
}
