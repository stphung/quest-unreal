//! What each row of the playtest menu does. Quest's own functions do the work
//! wherever it has one. The rest sets the same fields that play would.
use super::{
    jump::{self, CHAPTERS},
    rows::{grouped, DUNGEONS, RARITIES, TIERS, TRIALS},
    time::SPEEDS,
};
use crate::{Session, GEAR_SLOTS};
use quest::{
    achievements::AchievementId,
    challenges::{self, menu, ActiveMinigame},
    character::prestige::get_next_prestige_tier,
    core::{clock::UtcTime, KILLS_FOR_BOSS},
    deep::{self, GuildRank},
    dungeon::{self, RoomState, RoomType, DIR_OFFSETS},
    fishing::{self, FishingPhase},
    fixtures, god_items,
    haven::HavenRoomId,
    input::GameOverlay,
    items::{generate_item_with_rng, names::get_base_name},
    loom::{self, PatternMilestone},
    stormglass::sigils::{
        generate_sigil_choices, Sigil, SigilEffectType, SigilGrade, StormSigils, MAX_SIGIL_SLOTS,
    },
    zones::{self, FractureRegion},
};

type Done = Result<String, String>;

fn done() -> Done {
    Ok(String::new())
}

impl Session {
    pub(super) fn debug_press(&mut self, id: &str) -> Done {
        let (name, rest) = id.split_once('.').unwrap_or((id, ""));
        let index = rest.parse::<usize>().unwrap_or(usize::MAX);
        match (name, rest) {
            ("jump", "zone") => {
                let mark = jump::mark(self.debug.picks.zone as u32);
                self.close_screens();
                self.arrive(mark, &mut rand::rng());
                self.stop_skip();
                return self.arrived();
            }
            ("jump", key) => {
                let chapter = CHAPTERS.iter().find(|c| c.key == key);
                let chapter = chapter.ok_or("There is no such chapter")?;
                self.close_screens();
                self.stop_skip();
                self.chapter(chapter);
                return Ok(chapter.note.into());
            }
            ("match", _) => {
                let mark = jump::mark(self.state.zone_progression.current_zone_id);
                self.grow(mark.level, mark.prestige, mark.ascension);
                jump::dress(&mut self.state, &mark, &mut rand::rng());
            }
            ("levelup", _) => {
                let goal = quest::core::xp::xp_for_next_level(self.state.character_level);
                self.state.character_xp = goal.saturating_sub(1);
                return done();
            }
            ("ready", _) => {
                let tier = get_next_prestige_tier(self.state.prestige_rank);
                let needed = u32::try_from(tier.required_level)
                    .map_err(|_| "The next prestige requires more than the maximum hero level")?;
                let level = needed.max(self.state.character_level);
                self.grow(level, self.state.prestige_rank, self.state.ascension_level);
                self.settle();
                return Ok(format!("Press P to reach {}", tier.name));
            }
            ("heal", _) => {
                self.state.combat_state.is_regenerating = false;
                self.debug.clock.heal = true;
                return done();
            }
            ("immortal", _) => {
                self.debug.cheats.immortal ^= true;
                return done();
            }
            ("onehit", _) => {
                self.debug.cheats.one_hit ^= true;
                return done();
            }
            ("gear", "all") => {
                for slot in 0..GEAR_SLOTS.len() {
                    self.wear(slot, None);
                }
            }
            ("gear", "gods") => {
                for god in [
                    god_items::asprika_definition(),
                    god_items::sleipnir_definition(),
                    god_items::megingjord_definition(),
                ] {
                    self.state.equipment.set(god.slot, Some(god.to_item()));
                }
            }
            ("gear", "none") => {
                for slot in GEAR_SLOTS {
                    self.state.equipment.set(slot, None);
                }
            }
            ("sigils", kind) => self.etch(kind),
            ("foe", _) => self.next_foe(),
            ("boss", part) => {
                let place = &mut self.state.zone_progression;
                if part == "last" {
                    let zone = zones::get_zone(place.current_zone_id);
                    place.current_subzone_id = zone.map_or(1, |z| z.subzones.len() as u32);
                }
                self.next_foe();
                self.state.zone_progression.kills_in_subzone = KILLS_FOR_BOSS;
                self.state.zone_progression.fighting_boss = true;
                self.state.combat_state.boss_fight_timer = 0.;
                quest::core::enemy_spawning::spawn_enemy_if_needed(
                    &mut self.state,
                    &mut rand::rng(),
                );
            }
            ("win", _) => {
                let foe = self.state.combat_state.current_enemy.as_mut();
                foe.ok_or("There is no fight right now")?.current_hp = 1;
            }
            ("lose", _) => {
                let interval = quest::combat::logic::effective_enemy_attack_interval(&self.state);
                let fight = &mut self.state.combat_state;
                fight
                    .current_enemy
                    .as_ref()
                    .ok_or("There is no fight right now")?;
                fight.player_current_hp = 1;
                fight.player_attack_timer = 0.;
                fight.enemy_attack_timer = interval;
                self.debug.cheats.immortal = false;
                self.debug.clock.heal = false;
                return done();
            }
            ("dungeon", "") => return self.enter_dungeon(),
            ("dungeon", "boss") => return self.reach_dungeon_boss(),
            ("dungeon", _) => {
                self.state.active_dungeon.take().ok_or("Not in a dungeon")?;
                self.state.combat_state.current_enemy = None;
            }
            ("fish", "") => {
                self.close_screens();
                self.state.active_dungeon = None;
                self.next_foe();
                self.state.active_fishing =
                    Some(fishing::generate_fishing_session(&mut rand::rng()));
            }
            ("fish", "catch") => {
                let trip = self.state.active_fishing.as_mut();
                let trip = trip.ok_or("Nobody is fishing")?;
                trip.phase = FishingPhase::Reeling;
                trip.ticks_remaining = 1;
            }
            ("fish", "leave") => {
                self.state
                    .active_fishing
                    .take()
                    .ok_or("Nobody is fishing")?;
            }
            ("fish", _) => self.state.fishing.storm_lure_active ^= true,
            ("popups", _) => {
                self.debug.clock.close_popups ^= true;
                return done();
            }
            ("skip", "stop") => {
                let stopped = self.stop_skip();
                return Ok(if stopped {
                    "Stopped"
                } else {
                    "Nothing to stop"
                }
                .into());
            }
            ("skip", "find") => return Ok(self.skip(2 * 86400, true)),
            ("skip", seconds) => {
                let seconds = seconds.parse().map_err(|_| "How long?")?;
                return Ok(self.skip(seconds, false));
            }
            ("away", seconds) => {
                let seconds = seconds.parse().map_err(|_| "How long?")?;
                return self.come_back_after(seconds);
            }
            ("play", _) => {
                let kind = TRIALS.get(index).ok_or("There is no such challenge")?;
                self.close_screens();
                let list = &mut self.state.challenge_menu;
                list.challenges.retain(|c| c.challenge_type != *kind);
                list.add_challenge(menu::create_challenge(kind));
                list.open();
                list.selected_index = list.challenges.len() - 1;
                list.open_detail();
                list.selected_difficulty = self.debug.picks.tier as usize;
                menu::process_input(&mut self.state, menu::MenuInput::Select);
                self.state.challenge_menu.close();
                return done();
            }
            ("invite", _) => {
                self.close_screens();
                let list = &mut self.state.challenge_menu;
                for kind in TRIALS {
                    if !list.has_challenge(&kind) {
                        list.add_challenge(menu::create_challenge(&kind));
                    }
                }
                return Ok("Press Tab to see them".into());
            }
            ("game", ending) => return self.end_game(ending),
            ("haven", _) => self.haven.discovered ^= true,
            ("soulforge", _) => self.enhancement.discovered ^= true,
            ("leviathan", _) => {
                let caught = self.state.fishing.leviathan_caught;
                self.state.fishing.leviathan_caught = !caught;
                self.state.fishing.leviathan_encounters = if caught { 9 } else { 10 };
                self.toggle_mark(AchievementId::StormLeviathan, !caught);
            }
            ("stormbreaker", _) => {
                let armed = self
                    .achievements
                    .is_unlocked(AchievementId::TheStormbreaker);
                self.toggle_mark(AchievementId::TheStormbreaker, !armed);
                self.state.zone_progression.has_stormbreaker = !armed;
            }
            ("overcharge", _) => self.state.debug_force_overcharge ^= true,
            ("deep", part) => self.deep_act(part)?,
            ("cores", _) => {
                let ready = UtcTime::now().as_secs() - 2 * 86400;
                let cores = quest::power_cores::get_unlocked_cores(&self.achievements);
                if cores.is_empty() {
                    return Err("Power cores come with layers 3, 7, 12, 18, 25 and 30".into());
                }
                let granted = &mut self.deep.persistent.power_core_last_granted;
                granted.extend(cores.iter().map(|core| (core.achievement_id, ready)));
            }
            ("loom", part) => self.loom_act(part)?,
            ("signal", _) => self.state.vessel_signal_discovered ^= true,
            ("launch", _) => {
                let hero = &mut self.state;
                hero.vessel_signal_discovered = true;
                hero.ascension_level = quest::vessel::LAUNCH_REQUIRED_ASCENSION;
                hero.prestige_rank = hero.prestige_rank.max(quest::vessel::LAUNCH_PR_COST);
                self.open_loom();
                jump::weave(&mut self.loom, quest::vessel::LAUNCH_REQUIRED_PATTERNS);
                self.credit();
            }
            ("popup", _) => return self.popup(index),
            ("undo", _) => return self.undo(),
            ("point", "") => return self.save_point(),
            ("point", _) => return self.load_point(index),
            _ => return Err(format!("There is no action named {id}")),
        }
        self.settle();
        done()
    }

    pub(super) fn debug_set(&mut self, id: &str, value: i64) -> Done {
        let (name, rest) = id.split_once('.').unwrap_or((id, ""));
        let index = rest.parse::<usize>().unwrap_or(usize::MAX);
        let count = value as u32;
        match (name, rest) {
            ("jump", _) => {
                self.debug.picks.zone = value;
                return done();
            }
            ("level", _) => {
                self.grow(count, self.state.prestige_rank, self.state.ascension_level);
            }
            ("prestige", _) => {
                self.state.prestige_rank = value as u64;
                let total = &mut self.state.total_prestige_count;
                *total = (*total).max(self.state.prestige_rank.min(120));
            }
            ("ascension", _) => self.state.ascension_level = count,
            ("attributes", _) => fixtures::set_attributes(&mut self.state, value as u64),
            ("gear", "rarity") => {
                self.debug.picks.rarity = value;
                return done();
            }
            ("gear", "level") => {
                self.debug.picks.item_level = value;
                return done();
            }
            ("gear", "forge") => {
                let found = value > 0 || self.enhancement.discovered;
                self.enhancement = jump::soulforge_at(value as u8);
                self.enhancement.discovered = found;
            }
            ("gear", slot) => {
                let slot = slot.strip_prefix("slot.").and_then(|s| s.parse().ok());
                let slot = slot
                    .filter(|&s| s < GEAR_SLOTS.len())
                    .ok_or("Which slot?")?;
                if value == 0 {
                    self.state.equipment.set(GEAR_SLOTS[slot], None);
                } else {
                    self.wear(slot, Some(value as usize));
                }
            }
            ("zone", _) => return self.travel(count, 1),
            ("part", _) => return self.travel(self.state.zone_progression.current_zone_id, count),
            ("kills", _) => {
                self.state.zone_progression.kills_in_subzone = count;
                if count < KILLS_FOR_BOSS && self.state.zone_progression.fighting_boss {
                    self.next_foe();
                }
            }
            ("dungeon", _) => {
                self.debug.picks.dungeon = value;
                return done();
            }
            ("fish", "rank") => {
                self.state.fishing.rank = count;
                self.state.fishing.fish_toward_next_rank = 0;
            }
            ("fish", _) => self.state.fishing.leviathan_encounters = value as u8,
            ("speed", _) => {
                self.debug.clock.speed = (value as usize).min(SPEEDS.len() - 1);
                return done();
            }
            ("tier", _) => {
                self.debug.picks.tier = value.min(TIERS.len() as i64 - 1);
                return done();
            }
            ("haven", _) => {
                self.haven.discovered = true;
                for room in HavenRoomId::ALL {
                    self.haven
                        .rooms
                        .insert(room, room.max_tier().min(value as u8));
                }
            }
            ("room", _) => {
                let room = HavenRoomId::ALL.get(index).ok_or("Which room?")?;
                self.haven.discovered = true;
                self.haven.rooms.insert(*room, value as u8);
            }
            ("glass", _) => {
                self.state.stormglass = value as u64;
                self.state.stormglass_discovered |= value > 0;
            }
            ("deep", "layer") => {
                let old = std::mem::replace(&mut self.deep, jump::deep_at(count));
                self.deep.persistent.power_core_last_granted =
                    old.persistent.power_core_last_granted;
                self.credit();
            }
            ("deep", "rank") => {
                self.open_deep();
                self.deep.persistent.guild_rank = GuildRank(value as u8);
                jump::refresh_missions(&mut self.deep);
                jump::refresh_recruits(&mut self.deep);
            }
            ("deep", _) => {
                self.open_deep();
                self.deep.session.warband_marks = count;
            }
            ("loom", "patterns") => {
                self.open_loom();
                jump::weave(&mut self.loom, value as usize);
                self.credit();
            }
            ("loom", _) => {
                self.open_loom();
                jump::extractors(&mut self.loom, count);
            }
            _ => return Err(format!("{id} takes no value")),
        }
        self.settle();
        done()
    }

    fn arrived(&self) -> Done {
        let hero = &self.state;
        let place = &hero.zone_progression;
        let zone = zones::get_zone(place.current_zone_id).map_or("", |z| z.name);
        Ok(format!(
            "Zone {}, {zone}, at level {} and prestige {}",
            place.current_zone_id,
            grouped(hero.character_level),
            grouped(hero.prestige_rank)
        ))
    }

    fn grow(&mut self, level: u32, prestige: u64, ascension: u32) {
        let hero = &mut self.state;
        hero.character_level = level;
        hero.character_xp = 0;
        hero.prestige_rank = prestige;
        hero.ascension_level = ascension;
        let share = jump::attributes_at(level, hero.get_attribute_cap());
        fixtures::set_attributes(hero, share);
    }

    fn wear(&mut self, slot: usize, model: Option<usize>) {
        let picks = self.debug.picks;
        let level = if picks.item_level > 0 {
            picks.item_level as u32
        } else {
            self.state.zone_progression.current_zone_id * 10
        };
        let slot = GEAR_SLOTS[slot];
        let names = get_base_name(slot);
        let gods = [
            god_items::asprika_definition(),
            god_items::sleipnir_definition(),
            god_items::megingjord_definition(),
        ];
        // The first model is an empty slot and the last can be a god item.
        if model.is_some_and(|model| model > names.len()) {
            if let Some(god) = gods.iter().find(|god| god.slot == slot) {
                self.state.equipment.set(slot, Some(god.to_item()));
            }
            return;
        }
        let rarity = RARITIES[(picks.rarity as usize).min(RARITIES.len() - 1)];
        let mut item = generate_item_with_rng(slot, rarity, level, &mut rand::rng());
        if let Some(name) = model.and_then(|model| names.get(model - 1)) {
            // Keep Quest's decoration around the kind of item.
            let old = names
                .iter()
                .filter(|n| item.base_name.contains(**n))
                .max_by_key(|n| n.len());
            for text in [&mut item.display_name, &mut item.base_name] {
                *text = match old {
                    Some(old) if text.contains(*old) => text.replacen(*old, name, 1),
                    _ => name.to_string(),
                };
            }
        }
        self.state.equipment.set(slot, Some(item));
    }

    fn etch(&mut self, kind: &str) {
        let mut sigils = StormSigils::new();
        if kind != "none" {
            sigils.slots_unlocked = MAX_SIGIL_SLOTS as u8;
            self.state.stormglass_discovered = true;
            for (slot, sigil) in sigils.sigils.iter_mut().enumerate() {
                *sigil = Some(if kind == "best" {
                    let effect = SigilEffectType::ALL[slot];
                    Sigil {
                        effect,
                        value: effect.range().1,
                        grade: SigilGrade::SPlus,
                    }
                } else {
                    generate_sigil_choices(&mut rand::rng(), &SigilEffectType::ALL)[0].clone()
                });
            }
        }
        self.state.storm_sigils = sigils;
    }

    /// The next tick brings whoever Quest wants there.
    fn next_foe(&mut self) {
        self.state.active_dungeon = None;
        self.state.active_fishing = None;
        self.state.zone_progression.fighting_boss = false;
        let fight = &mut self.state.combat_state;
        fight.current_enemy = None;
        fight.is_regenerating = false;
        self.encounter = self.encounter.wrapping_add(1);
    }

    fn travel(&mut self, zone: u32, part: u32) -> Done {
        let armed = self.state.zone_progression.has_stormbreaker;
        fixtures::advance_to_zone(&mut self.state, zone, part);
        self.state.zone_progression.has_stormbreaker = armed;
        self.next_foe();
        self.settle();
        let missing = jump::missing(self, zone);
        Ok(if missing.is_empty() {
            missing
        } else {
            format!("Visiting. Zone {zone} {missing}")
        })
    }

    fn enter_dungeon(&mut self) -> Done {
        let size = DUNGEONS[self.debug.picks.dungeon as usize];
        let zone = self.state.zone_progression.current_zone_id;
        // Quest rolls the size from the hero's progress, so try several heroes.
        let made = (0..4000).find_map(|n| {
            let (level, prestige) = [(1, 0), (40, 4), (120, 10), (500, 30)][n % 4];
            let made =
                dungeon::generation::generate_dungeon(level, prestige, zone, &mut rand::rng());
            (made.size == size).then_some(made)
        });
        let made = made.ok_or("Quest never rolled that size")?;
        self.close_screens();
        self.next_foe();
        self.state.active_dungeon = Some(made);
        self.settle();
        done()
    }

    fn reach_dungeon_boss(&mut self) -> Done {
        let run = self
            .state
            .active_dungeon
            .as_mut()
            .ok_or("Not in a dungeon")?;
        let boss = run.boss_position;
        let doors = run
            .get_room(boss.0, boss.1)
            .ok_or("No boss here")?
            .connections;
        let side = doors.iter().position(|&open| open).ok_or("No way in")?;
        let (x, y) = DIR_OFFSETS[side];
        let door = ((boss.0 as i32 + x) as usize, (boss.1 as i32 + y) as usize);
        let mut cleared = 0;
        for room in run.grid.iter_mut().flatten().flatten() {
            if room.room_type != RoomType::Boss {
                room.state = RoomState::Cleared;
                cleared += 1;
            } else {
                room.state = RoomState::Revealed;
            }
        }
        if let Some(room) = run.get_room_mut(door.0, door.1) {
            room.state = RoomState::Current;
        }
        run.player_position = door;
        run.rooms_cleared = cleared;
        run.has_key = true;
        run.current_room_cleared = true;
        run.move_timer = 0.;
        self.state.combat_state.current_enemy = None;
        self.settle();
        done()
    }

    fn toggle_mark(&mut self, id: AchievementId, on: bool) {
        if on {
            let name = self.state.character_name.clone();
            self.achievements.unlock(id, Some(name));
        } else {
            self.achievements.unlocked.remove(&id);
        }
        self.hush();
    }

    fn end_game(&mut self, ending: &str) -> Done {
        let game = self.state.active_minigame.as_mut();
        let game = game.ok_or("No challenge is being played")?;
        macro_rules! finish {
            ($($name:ident $result:ident)* | $($drawn:ident $draw:ident)*) => {
                match (game, ending) {
                    $((ActiveMinigame::$name(g), "win") =>
                        g.game_result = Some(challenges::$result::Win),
                    (ActiveMinigame::$name(g), "lose") =>
                        g.game_result = Some(challenges::$result::Loss),)*
                    $((ActiveMinigame::$drawn(g), "draw") =>
                        g.game_result = Some(challenges::$draw::Draw),)*
                    _ => return Err("This challenge can't end in a draw".into()),
                }
            };
        }
        finish!(
            Chess ChessResult
            FlappyBird FlappyBirdResult
            Morris MorrisResult
            Gomoku GomokuResult
            Minesweeper MinesweeperResult
            Rune RuneResult
            RunicLights RunicLightsResult
            RunicShift RunicShiftResult
            ShardFusion ShardFusionResult
            Go GoResult
            Jezzball JezzballResult
            Snake SnakeResult
            Sudoku SudokuResult
            VaultWarden VaultWardenResult
            | Chess ChessResult Gomoku GomokuResult Go GoResult
        );
        done()
    }

    fn open_deep(&mut self) {
        deep::complete_discovery(&mut self.deep, &mut rand::rng());
    }

    fn open_loom(&mut self) {
        loom::complete_discovery(&mut self.loom);
    }

    fn deep_act(&mut self, part: &str) -> Result<(), String> {
        if part.is_empty() {
            if self.deep.persistent.discovered {
                self.deep = deep::DeepState::default();
            } else {
                self.open_deep();
            }
            return Ok(());
        }
        if !self.deep.persistent.discovered {
            return Err("The Deep has not been found".into());
        }
        match part {
            "finish" => {
                let company = &mut self.deep.session;
                let last = company
                    .active_missions
                    .iter()
                    .map(|m| m.ends_at)
                    .max()
                    .ok_or("Nobody is out on a mission")?;
                let now = UtcTime::now();
                if last > now {
                    // Quest stops each mission at its end, when injury recovery starts.
                    deep::missions::accelerate_missions(company, last - now);
                }
            }
            "missions" => jump::refresh_missions(&mut self.deep),
            "recruits" => jump::refresh_recruits(&mut self.deep),
            _ => {
                for merc in self.deep.session.roster.values_mut() {
                    if matches!(merc.status, deep::MercStatus::Injured { .. }) {
                        merc.status = deep::MercStatus::Available;
                    }
                }
            }
        }
        Ok(())
    }

    fn loom_act(&mut self, part: &str) -> Result<(), String> {
        if part.is_empty() {
            if self.loom.persistent.discovered {
                self.loom = loom::LoomState::default();
            } else {
                self.open_loom();
            }
            return Ok(());
        }
        if !self.loom.persistent.discovered {
            return Err("The Loom has not been found".into());
        }
        match part {
            "finish" => jump::finish_pattern_soon(&mut self.loom),
            "fill" => {
                for node in &mut self.loom.persistent.nodes {
                    node.buffer = node.buffer_capacity;
                }
                for shuttle in &mut self.loom.persistent.shuttles {
                    shuttle.buffer = shuttle.buffer_capacity;
                }
            }
            _ => jump::build_shuttles(&mut self.loom),
        }
        Ok(())
    }

    fn popup(&mut self, index: usize) -> Done {
        use GameOverlay::*;
        let some = [
            AchievementId::SlayerI,
            AchievementId::BossHunterI,
            AchievementId::StormsEnd,
            AchievementId::StormLeviathan,
        ];
        let tired = self.state.fishing.leviathan_encounters.min(9) + 1;
        let overlay = match index {
            0 => AchievementUnlocked {
                achievements: some[..1].to_vec(),
            },
            1 => AchievementUnlocked {
                achievements: some.to_vec(),
            },
            2 => HavenDiscovery,
            3 => SoulforgeDiscovery,
            4 => StormglassDiscovery,
            5 => DeepDiscovery,
            6 => LoomDiscovery,
            7 => FractureRegionUnlock {
                region: FractureRegion::from_layer(self.next_region()).unwrap(),
            },
            8 => PatternMilestoneUnlock {
                milestone: PatternMilestone::from_count(self.next_milestone()).unwrap(),
            },
            9 => {
                self.state.fishing.leviathan_encounters = tired;
                LeviathanEncounter {
                    encounter_number: tired,
                    lure_consumed: false,
                }
            }
            10 => LeviathanCatchMiss {
                lure_consumed: false,
            },
            11 => PrestigeConfirm,
            12 => AscensionConfirm,
            _ => return Err("There is no such popup".into()),
        };
        self.close_screens();
        self.ui.overlay = overlay;
        done()
    }

    /// The region or milestone ahead of this account, so that each can be seen.
    fn next_region(&self) -> u32 {
        let deepest = self.deep.persistent.deepest_layer_reached;
        let all = [3, 7, 12, 18, 25, 30];
        all.into_iter().find(|&l| l > deepest).unwrap_or(30)
    }
    fn next_milestone(&self) -> usize {
        let woven = self.loom.persistent.completed_pattern_count();
        let all = [4, 8, 16, 22, 28];
        all.into_iter().find(|&c| c > woven).unwrap_or(28)
    }
}
