//! Branch the real ascent at disposable Rowan checkpoints. Run Tools/ascent.py
//! through LaunchReady first, then run this ignored test. QUEST_CAPTURE_FIXTURES=1
//! exports the same Session::render frames used in play, keyed by menu decision.
//! Only disposable copies are writable. Never access the player's roster.
use super::Session;
use quest::{
    ascension::{ascension_cost, can_ascend},
    deep::{self, DeepState, MercStatus},
    enhancement::{soul_tithe_cost, MAX_ENHANCEMENT_LEVEL},
    input::GameOverlay,
    items::EquipmentSlot,
    loom::{self, graph::LoomGraphNode, BuildStep},
    stormglass::{
        sigils::ETCH_COST,
        types::{CHRONO_SURGE_OPTIONS, INVOKE_TRIAL_COST},
    },
};
use serde_json::{to_value, Value};
use std::{
    collections::BTreeMap,
    env, fs,
    path::{Path, PathBuf},
    process::Command,
    time::{Duration, SystemTime, UNIX_EPOCH},
};

type Views = BTreeMap<String, Value>;
const CHILD: &str = "QUEST_PANEL_BRANCH";

fn capture() -> bool {
    env::var("QUEST_CAPTURE_FIXTURES").as_deref() == Ok("1")
}

fn check_save(s: &Session, name: &str) {
    let warning = &s.ui.profiles.save_warning;
    assert!(warning.is_empty(), "{name} failed to save: {warning}");
}

fn shot(s: &mut Session, views: &mut Views, name: &str) {
    check_save(s, name);
    s.render(vec![]);
    let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
    let panel = &frame["panel"];
    assert!(
        panel.as_object().is_some_and(|p| !p.is_empty()),
        "{name}: missing menu"
    );
    assert!(
        views.insert(name.into(), frame).is_none(),
        "{name}: duplicate panel"
    );
}

fn text(v: &Views, name: &str) -> String {
    v[name]["panel"]["runs"]
        .as_array()
        .unwrap()
        .iter()
        .map(|r| r[5].as_str().unwrap())
        .collect()
}

fn market(s: &mut Session, v: &mut Views, name: &str, caption: &str) {
    // Wait out Quest's 180ms reveal and the short roll skip guard.
    std::thread::sleep(Duration::from_millis(230));
    shot(s, v, name);
    if !v[name]["panel"]["runs"].is_array() {
        return;
    }
    let body = text(v, name);
    assert!(
        body.contains(caption),
        "{name}: expected '{caption}', saw {body}"
    );
}

fn keys(s: &mut Session, sequence: &str) {
    for key in sequence.split_whitespace() {
        // Match the printable-key transport used in Meadow.cpp.
        match key {
            "SpaceBar" => s.input("Text: "),
            k if k.len() == 1 => s.input(&format!("Text:{}", k.to_ascii_lowercase())),
            _ => s.input(key),
        }
    }
}

fn load() -> Session {
    let mut s = Session::new();
    s.resume()
        .expect("Ascent checkpoint must load via Quest's profile manager");
    assert_eq!(s.state.character_name, "Rowan");
    assert!(s.state.stormglass_discovered);
    if matches!(s.ui.overlay, GameOverlay::OfflineWelcome { .. }) {
        s.input("Enter");
    }
    s
}

// Loading a profile applies offline progress, saves a new timestamp and
// takes ownership of subsequent writes. Reopen the menu in that session
// instead of letting a stale instance overwrite the newly loaded profile.
fn reopen(s: &mut Session, name: &str) {
    check_save(s, name);
    *s = load();
}

fn checkpoints() -> Vec<PathBuf> {
    let mut out = vec![];
    for run in fs::read_dir("../Saved/Ascent")
        .expect("Run Tools/ascent.py first")
        .flatten()
    {
        if !run.file_name().to_string_lossy().starts_with("run-")
            || !run.file_type().unwrap().is_dir()
        {
            continue;
        }
        for save in fs::read_dir(run.path()).unwrap().flatten() {
            if !save.file_name().to_string_lossy().starts_with("save-")
                || !save.file_type().unwrap().is_dir()
            {
                continue;
            }
            let path = save.path();
            if path.join("clock").is_file() && path.join("rowan.json").is_file() {
                out.push(path)
            }
        }
    }
    out.sort();
    out
}

fn read(path: &Path, name: &str) -> Value {
    let file = path.join(format!("{name}.json"));
    if !file.is_file() {
        return Value::Null;
    }
    serde_json::from_slice(&fs::read(file).unwrap()).unwrap()
}

fn branch(views: &mut Views, name: &str, from: &Path) {
    let nonce = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap()
        .as_nanos();
    let root = env::temp_dir().join(format!("quest-panels-{}-{nonce}", std::process::id()));
    fs::create_dir(&root).unwrap();
    let dir = root.join("Saved/QuestProfiles");
    fs::create_dir_all(&dir).unwrap();
    for file in [
        "rowan.json",
        "haven.json",
        "achievements.json",
        "deep.json",
        "loom.json",
        "enhancement.json",
    ] {
        if from.join(file).is_file() {
            fs::copy(from.join(file), dir.join(file)).unwrap();
        }
    }
    eprintln!("{name} from {}", from.display());
    let result = Command::new(env::current_exe().unwrap())
        .args([
            "--exact",
            "playtests::progression::late_panels",
            "--ignored",
            "--nocapture",
        ])
        .env(CHILD, name)
        .env("QUEST_DIR", &dir)
        .env("QUEST_UNREAL_SAVE", "1")
        .env_remove("QUEST_UNREAL_ROSTER")
        .env_remove("QUEST_ACT2")
        .output()
        .unwrap();
    let output = fs::read(root.join("panels.json"));
    fs::remove_dir_all(root).unwrap();
    assert!(
        result.status.success() && String::from_utf8_lossy(&result.stdout).contains("1 passed"),
        "{}\n{}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    let photos: Views = serde_json::from_slice(&output.unwrap()).unwrap();
    eprintln!(
        "{} verified panels: {}",
        photos.len(),
        photos.keys().cloned().collect::<Vec<_>>().join(" ")
    );
    for (key, value) in photos {
        assert!(views.insert(key, value).is_none());
    }
}

#[test]
#[ignore = "Requires disposable snapshots from Tools/ascent.py"]
fn late_panels() {
    let mut views = Views::new();
    if let Ok(name) = env::var(CHILD) {
        let dir = PathBuf::from(env::var_os("QUEST_DIR").unwrap());
        assert!(dir.ends_with("Saved/QuestProfiles"));
        let root = dir.parent().unwrap().parent().unwrap();
        assert_eq!(root.parent().unwrap(), env::temp_dir());
        assert!(root
            .file_name()
            .unwrap()
            .to_string_lossy()
            .starts_with("quest-panels-"));
        assert_eq!(quest::core::paths::get_quest_dir().unwrap(), dir);
        let mut state = load();
        let s = &mut state;
        let v = &mut views;
        match name.as_str() {
            "Exchange" => exchange(s, v),
            "Surge" => surge(s, v),
            "Promotion" => promotion(s, v),
            "Deploy" => deploy(s, v),
            "Vault" => vault(s, v),
            "Loom" => loom(s, v),
            "Ascend" => ascend(s, v),
            "Tithe" => forge(s, v, true),
            "Insufficient" => forge(s, v, false),
            "Honors" => honors(s, v),
            _ => panic!("unknown checkpoint branch"),
        }
        check_save(s, &name);
        fs::write(
            root.join("panels.json"),
            serde_json::to_vec(&views).unwrap(),
        )
        .unwrap();
        return;
    }
    let saves = checkpoints();
    let late = saves
        .iter()
        .filter_map(|p| {
            let rowan = read(p, "rowan");
            (rowan["vessel_signal_discovered"] == true
                && rowan["vessel_launched"] == false
                && rowan["storm_sigils"]["slots_unlocked"] == 0)
                .then_some((rowan["stormglass"].as_u64()?, p))
        })
        .max()
        .expect("Run Tools/ascent.py through LaunchReady")
        .1;
    branch(&mut views, "Promotion", promotion_save(&saves));
    branch(&mut views, "Deploy", late);
    branch(&mut views, "Vault", vault_save(&saves));
    branch(&mut views, "Loom", late);
    branch(&mut views, "Ascend", ascension_save(&saves));
    branch(&mut views, "Tithe", forge_save(&saves, true));
    branch(&mut views, "Insufficient", forge_save(&saves, false));
    branch(&mut views, "Honors", late);
    branch(&mut views, "Exchange", late);
    branch(&mut views, "Surge", late);
    if capture() {
        let out = Path::new("../Saved/ArtReview");
        fs::create_dir_all(out).unwrap();
        fs::write(
            out.join("LatePanels.json"),
            serde_json::to_vec(&views).unwrap(),
        )
        .unwrap();
    }
}

fn exchange(s: &mut Session, v: &mut Views) {
    // The Ascent route caught the Leviathan before discovering Stormglass.
    // Even with the money and rank, this action must remain unavailable.
    let funds = s.state.stormglass;
    assert!(s.state.fishing.leviathan_caught);
    keys(s, "G Down Down Down Enter");
    assert!(!s.state.fishing.storm_lure_active);
    market(s, v, "StormLureLocked", "Stormglass Exchange");
    keys(s, "Up Up Up Enter");
    market(s, v, "TrialConfirm", "Invoke Challenge?");
    s.input("N");
    assert_eq!(s.state.stormglass, funds);

    // Pay, back out of the forfeit once, then accept it. No challenge or refund.
    keys(s, "Enter Y");
    assert_eq!(s.state.stormglass, funds - INVOKE_TRIAL_COST);
    market(s, v, "TrialRoll", "Casting the Lot");
    s.input("Enter");
    s.input("Escape");
    market(s, v, "TrialForfeit", "Abandon Trial?");
    s.input("Escape");
    keys(s, "Escape Enter");
    assert!(s.state.challenge_menu.challenges.is_empty());
    assert_eq!(s.state.stormglass, funds - INVOKE_TRIAL_COST);

    keys(s, "G Enter Y");
    std::thread::sleep(Duration::from_millis(230));
    s.input("Enter");
    s.input("Down");
    market(s, v, "TrialPick", "Stormglass shatters");
    s.input("Enter");
    assert!(s.state.challenge_menu.is_open);
    assert_eq!(s.state.challenge_menu.challenges.len(), 1);
    let name = &s.state.challenge_menu.challenges[0].title;
    if v["TrialPick"]["panel"]["runs"].is_array() {
        let pick = text(v, "TrialPick");
        assert!(pick.contains(&format!("> {name}")), "{pick}");
    }
    keys(s, "Enter D");
    assert!(s.state.challenge_menu.challenges.is_empty());
    let paid = funds - 2 * INVOKE_TRIAL_COST;
    assert_eq!(s.state.stormglass, paid);
    if s.state.challenge_menu.is_open {
        s.input("Escape");
    }

    keys(s, "G Down Down Enter");
    let unlock = s.state.storm_sigils.next_unlock_cost().unwrap();
    s.input("Enter");
    market(s, v, "SigilUnlock", "Unlock Sigil Slot?");
    s.input("N");
    assert_eq!(s.state.stormglass, paid);
    assert_eq!(s.state.storm_sigils.slots_unlocked, 0);
    keys(s, "Enter Y");
    assert_eq!(s.state.storm_sigils.slots_unlocked, 1);
    assert_eq!(s.state.stormglass, paid - unlock);
    s.input("Enter");
    market(s, v, "SigilEtch", "Etch Sigil?");
    s.input("Y");
    market(s, v, "SigilRoll", "Sigil Inscription");
    assert_eq!(s.state.stormglass, paid - unlock - ETCH_COST);
    std::thread::sleep(Duration::from_millis(230));
    s.input("Enter");
    keys(s, "Down Escape");
    market(s, v, "SigilForfeit", "Abandon Sigil?");
    s.input("Escape");
    market(s, v, "SigilPick", "Choose a Sigil");
    s.input("Enter");
    let sigil = s.state.storm_sigils.sigils[0].as_ref().unwrap();
    let first = to_value(sigil).unwrap();
    if v["SigilPick"]["panel"]["runs"].is_array() {
        let chosen = text(v, "SigilPick");
        let selected = chosen
            .split_once("> ")
            .unwrap()
            .1
            .chars()
            .take(48)
            .collect::<String>();
        assert!(
            selected.contains(&sigil.effect.format_value(sigil.value)),
            "{chosen}"
        );
        assert!(selected.contains(sigil.grade.label()));
    }
    market(s, v, "SigilResult", "Sigil Etched!");

    // Paying for a reroll destroys the previous sigil immediately.
    s.input("Enter");
    market(s, v, "SigilList", "Etch Storm Sigils");
    s.input("Enter");
    market(s, v, "SigilReroll", "Reroll Sigil?");
    s.input("N");
    assert_eq!(to_value(&s.state.storm_sigils.sigils[0]).unwrap(), first);
    assert_eq!(s.state.stormglass, paid - unlock - ETCH_COST);
    keys(s, "Enter Y");
    assert!(s.state.storm_sigils.sigils[0].is_none());
    std::thread::sleep(Duration::from_millis(230));
    s.input("Enter");
    keys(s, "Escape Enter");
    assert!(s.state.storm_sigils.sigils[0].is_none());
    assert_eq!(s.state.stormglass, paid - unlock - 2 * ETCH_COST);

    keys(s, "Enter Y");
    std::thread::sleep(Duration::from_millis(230));
    s.input("Enter");
    keys(s, "Down Down Enter Enter Escape Escape");
    assert!(!s.has_panel() && s.state.storm_sigils.sigils[0].is_some());
    assert_eq!(s.state.stormglass, paid - unlock - 3 * ETCH_COST);
    s.input("Escape");
    assert!(s.ui.quit);
    let resumed = load();
    assert_eq!(resumed.state.stormglass, s.state.stormglass);
    assert_eq!(
        to_value(resumed.state.storm_sigils).unwrap(),
        to_value(&s.state.storm_sigils).unwrap()
    );
}

fn surge(s: &mut Session, v: &mut Views) {
    let (ticks, cost, label) = CHRONO_SURGE_OPTIONS[0];
    let before = s.state.stormglass;
    let elapsed = s.state.play_time_seconds;
    keys(s, "G Down Enter Down Up");
    market(s, v, "SurgeDuration", label);
    s.input("Enter");
    assert!(s.state.chrono_surge_active);
    assert_eq!(s.state.stormglass, before - cost);
    while s.state.chrono_surge_active
        && s.state.play_time_seconds
            < elapsed + (ticks / 2) / quest::core::constants::TICKS_PER_SECOND as u64
    {
        s.step();
    }
    assert!(s.state.chrono_surge_active);
    shot(s, v, "SurgePlaying");
    s.input("Escape");
    assert!(!s.state.chrono_surge_active);
    assert_eq!(
        s.state.play_time_seconds,
        elapsed + ticks / quest::core::constants::TICKS_PER_SECOND as u64
    );
    assert_eq!(s.state.stormglass, before - cost);
    shot(s, v, "SurgeReport");
    if v["SurgeReport"]["panel"]["runs"].is_array() {
        assert!(text(v, "SurgeReport").contains("Chrono Surge Complete"));
    }
    s.input("Enter");
    let resumed = load();
    assert_eq!(resumed.state.play_time_seconds, s.state.play_time_seconds);
    assert_eq!(resumed.state.stormglass, s.state.stormglass);
}

// Resolve an actual report, then promote a merc from the same company. The
// Ascent runner reaches promotion eligibility before spending marks on upgrades.
fn promotion_save(saves: &[PathBuf]) -> &Path {
    saves
        .iter()
        .find(|path| {
            let Ok(d) = serde_json::from_value::<DeepState>(read(path, "deep")) else {
                return false;
            };
            !d.prestige.pending_results.is_empty()
                && d.prestige.roster.values().any(|m| {
                    !matches!(m.status, MercStatus::Lost)
                        && deep::can_promote(m, d.persistent.guild_rank, d.prestige.warband_marks)
                            .is_ok()
                })
        })
        .expect("Need an Ascent checkpoint with an earned promotion and a mission report")
}

fn promotion(s: &mut Session, v: &mut Views) {
    let reports = s.deep.prestige.pending_results.len();
    assert!(reports > 0);
    keys(s, "D Escape Right");
    assert_eq!(s.deep.prestige.pending_results.len(), reports);
    shot(s, v, "DeepReport");
    let earned = s
        .deep
        .prestige
        .pending_results
        .iter()
        .filter_map(|m| m.result.as_ref())
        .map(|r| r.xp_earned as u64)
        .sum::<u64>();
    let before = s.state.character_xp;
    for remaining in (0..reports).rev() {
        s.input("Enter");
        assert_eq!(s.deep.prestige.pending_results.len(), remaining);
    }
    assert_eq!(s.state.character_xp, before + earned);
    assert!(!s
        .deep
        .prestige
        .roster
        .values()
        .any(|m| matches!(m.status, MercStatus::Lost)));

    keys(s, "Left Left");
    let marks = s.deep.prestige.warband_marks;
    let rank = s.deep.persistent.guild_rank;
    let (index, merc, (target, cost)) = s
        .deep
        .prestige
        .roster
        .values()
        .enumerate()
        .find_map(|(i, m)| Some((i, m.clone(), deep::can_promote(m, rank, marks).ok()?)))
        .unwrap();
    for _ in 0..index {
        s.input("Down");
    }
    s.input("P");
    shot(s, v, "DeepPromotion");
    s.input("Escape");
    assert_eq!(s.deep.prestige.warband_marks, marks);
    assert_eq!(s.deep.prestige.roster[&merc.id].quality, merc.quality);
    keys(s, "P Enter");
    assert_eq!(s.deep.prestige.roster[&merc.id].quality, target);
    assert_eq!(s.deep.prestige.warband_marks, marks - cost);
    shot(s, v, "DeepPromoted");
    let resumed = load();
    assert!(resumed.deep.prestige.pending_results.is_empty());
    assert_eq!(resumed.deep.prestige.roster[&merc.id].quality, target);
    assert_eq!(resumed.deep.prestige.warband_marks, marks - cost);
    assert_eq!(resumed.state.character_xp, before + earned);
}

fn deploy(s: &mut Session, v: &mut Views) {
    let roster = s.deep.prestige.roster.len();
    let marks = s.deep.prestige.warband_marks;
    assert!(s.deep.prestige.active_missions.is_empty());
    assert!(s.deep.prestige.pending_results.is_empty());
    s.input("D");
    shot(s, v, "DeepFrontier");
    s.input("?");
    shot(s, v, "DeepHelp");
    keys(s, "? Left Down");
    let pool = &s.deep.prestige.recruit_pool;
    let recruits = pool.candidates.len();
    let recruit = pool.candidates[1].clone();
    let fee = pool.recruit_costs[1];
    shot(s, v, "DeepRecruit");
    s.input("Enter");
    assert_eq!(s.deep.prestige.recruit_pool.candidates.len(), recruits - 1);
    assert_eq!(s.deep.prestige.roster.len(), roster + 1);
    assert_eq!(s.deep.prestige.warband_marks, marks - fee);
    let new_id = s.deep.prestige.roster.keys().copied().max().unwrap();
    assert_eq!(s.deep.prestige.roster[&new_id].name, recruit.name);
    assert_eq!(s.deep.prestige.roster[&new_id].quality, recruit.quality);
    s.input("Left");
    shot(s, v, "DeepRoster");
    s.input("Left");
    shot(s, v, "DeepMissions");
    let (index, mission) = s
        .deep
        .prestige
        .available_missions
        .iter()
        .enumerate()
        .find(|(_, m)| m.marks_cost > 0 && m.marks_cost <= marks - fee)
        .map(|(i, m)| (i, m.clone()))
        .unwrap();
    for _ in 0..index {
        s.input("Down");
    }
    keys(s, "Enter Enter");
    assert!(s.deep.prestige.active_missions.is_empty());
    shot(s, v, "DeepEmptySquad");
    keys(s, "SpaceBar Escape");
    assert!(s.deep.prestige.active_missions.is_empty());
    assert_eq!(s.deep.prestige.warband_marks, marks - fee);
    for _ in 0..index {
        s.input("Down");
    }
    let squad: Vec<_> = s
        .deep
        .prestige
        .roster
        .values()
        .filter(|m| m.is_available())
        .take(3)
        .map(|m| m.id)
        .collect();
    assert_eq!(squad.len(), 3);
    keys(s, "Enter SpaceBar Down SpaceBar Down SpaceBar");
    shot(s, v, "DeepSquad");
    s.input("Enter");
    assert_eq!(s.deep.prestige.active_missions.len(), 1);
    let order = &s.deep.prestige.active_missions[0];
    assert_eq!(order.layer, mission.layer);
    assert_eq!(order.mission_type, mission.mission_type);
    assert_eq!(order.squad, squad);
    assert_eq!(
        s.deep.prestige.warband_marks,
        marks - fee - mission.marks_cost
    );
    for id in &squad {
        assert!(
            matches!(s.deep.prestige.roster[id].status,MercStatus::OnMission(n) if n==order.id)
        );
    }
    shot(s, v, "DeepDispatched");
    let resumed = load();
    assert_eq!(resumed.deep.prestige.active_missions[0].squad, squad);
    assert_eq!(
        resumed.deep.prestige.warband_marks,
        marks - fee - mission.marks_cost
    );
}

fn vault_save(saves: &[PathBuf]) -> &Path {
    saves
        .iter()
        .filter_map(|p| {
            let rowan = read(p, "rowan");
            let rank = rowan["prestige_rank"].as_u64()? as u32;
            let required = quest::character::prestige::get_next_prestige_tier(rank).required_level;
            (rowan["character_level"].as_u64()? >= u64::from(required)
                && read(p, "haven")["last_vault_selections"] == serde_json::json!(["Weapon"])
                && !rowan["equipment"]["armor"].is_null())
            .then_some((rank, p))
        })
        .max()
        .expect("Need a level-eligible Rowan with a Haven vault")
        .1
}

fn vault(s: &mut Session, v: &mut Views) {
    let old_rank = s.state.prestige_rank;
    let old_level = s.state.character_level;
    let old_deep = s.deep.clone();
    let old_fishing = s.state.fishing.rank;
    let old_ascension = s.state.ascension_level;
    let old_gear = to_value(&s.state.equipment).unwrap();
    let progress = s.loom.persistent.completed_pattern_count();
    s.input("P");
    assert!(matches!(s.ui.overlay, GameOverlay::PrestigeConfirm));
    shot(s, v, "PrestigeConfirm");
    keys(s, "N P Y Enter");
    let GameOverlay::VaultSelection {
        selected_slots,
        confirm_pending,
        ..
    } = &s.ui.overlay
    else {
        panic!("No vault confirmation")
    };
    assert!(*confirm_pending);
    assert_eq!(selected_slots, &[EquipmentSlot::Weapon]);
    shot(s, v, "HavenVaultConfirm");
    keys(s, "Escape Escape");
    assert!(matches!(s.ui.overlay, GameOverlay::None));
    assert_eq!(s.state.character_level, old_level);
    assert_eq!(to_value(&s.state.equipment).unwrap(), old_gear);
    assert_eq!(s.state.prestige_rank, old_rank);
    keys(s, "P Y Down SpaceBar");
    shot(s, v, "HavenVault");
    let keep = [EquipmentSlot::Weapon, EquipmentSlot::Armor];
    keys(s, "Enter Enter");
    assert_eq!(s.haven.last_vault_selections, keep);
    assert_eq!(s.state.prestige_rank, old_rank + 1);
    assert_eq!(s.state.character_level, 1);
    assert_eq!(s.state.character_xp, 0);
    assert!(s.state.active_dungeon.is_none() && s.state.active_fishing.is_none());
    let kept = to_value(&s.state.equipment).unwrap();
    assert_eq!(kept["weapon"], old_gear["weapon"]);
    assert_eq!(kept["armor"], old_gear["armor"]);
    assert_eq!(
        kept.as_object()
            .unwrap()
            .values()
            .filter(|item| !item.is_null())
            .count(),
        keep.len()
    );
    assert_eq!(s.state.fishing.rank, old_fishing);
    assert_eq!(s.state.ascension_level, old_ascension);
    assert_eq!(s.loom.persistent.completed_pattern_count(), progress);
    // Quest's on_prestige records the generation and keeps mercs and marks.
    assert_eq!(
        s.deep.persistent.generation_counter,
        old_deep.persistent.generation_counter + 1
    );
    assert_eq!(
        s.deep.persistent.deepest_layer_reached,
        old_deep.persistent.deepest_layer_reached
    );
    assert_eq!(s.deep.persistent.guild_rank, old_deep.persistent.guild_rank);
    assert_eq!(
        s.deep.prestige.warband_marks,
        old_deep.prestige.warband_marks
    );
    assert_eq!(s.deep.prestige.roster.len(), old_deep.prestige.roster.len());
    s.input("D");
    shot(s, v, "DeepFarewell");
    keys(s, "Enter Escape");
    let resumed = load();
    assert_eq!(resumed.haven.last_vault_selections, keep);
    assert_eq!(resumed.state.prestige_rank, old_rank + 1);
    assert_eq!(to_value(&resumed.state.equipment).unwrap(), kept);
    assert_eq!(
        resumed.deep.persistent.generation_counter,
        s.deep.persistent.generation_counter
    );
}

fn loom(s: &mut Session, v: &mut Views) {
    // At the Act I boundary all four launch gates pass, but the game has
    // Act II disabled. Pressing V must not consume anything or launch.
    let patterns = s.loom.persistent.completed_pattern_count();
    assert!(quest::vessel::can_launch(&s.state, patterns));
    let rank = s.state.prestige_rank;
    s.input("V");
    assert!(!s.has_panel() && !s.state.vessel_launched);
    keys(s, "U Y");
    assert!(matches!(s.ui.overlay, GameOverlay::AscensionConfirm));
    shot(s, v, "AscensionMax");
    s.input("Escape");
    assert_eq!(s.state.prestige_rank, rank);

    let count = s.loom.persistent.shuttles.len();
    assert_eq!(count, s.loom.persistent.max_shuttles());
    s.input("L");
    shot(s, v, "LoomComplete");
    keys(s, "B Right");
    shot(s, v, "LoomTier");
    s.input("Enter");
    assert!(matches!(
        s.ui.loom.build.as_ref().unwrap().step,
        BuildStep::Blocked { .. }
    ));
    shot(s, v, "LoomAtCapacity");
    s.input("Escape");
    s.panel(); // Refresh the real graph and default selection.
    s.input("Right");
    let graph = &s.ui.loom.loom_graph.as_ref().unwrap().graph;
    let LoomGraphNode::Shuttle(index) = graph[s.ui.loom.selected_graph_node.unwrap()] else {
        panic!("no downstream shuttle")
    };
    let level = s.loom.persistent.shuttles[index].level;
    keys(s, "U D");
    assert_eq!(s.loom.persistent.shuttles[index].level, level);
    assert!(s.ui.loom.demolish_pending);
    shot(s, v, "LoomDemolish");
    s.input("Enter"); // Only a second D commits.
    assert!(!s.ui.loom.demolish_pending);
    assert_eq!(s.loom.persistent.shuttles.len(), count);
    keys(s, "D D");
    assert_eq!(s.loom.persistent.shuttles.len(), count - 1);
    assert!(s.ui.loom.selected_graph_node.is_none());
    shot(s, v, "LoomRemoved");
    reopen(s, "LoomRemoved");
    assert_eq!(s.loom.persistent.shuttles.len(), count - 1);
    s.input("L");
    assert!(s.ui.loom.open);
    s.panel();
    s.input("B");
    let plan = s.ui.loom.build.as_ref().unwrap();
    let recipe = &loom::recipes::all_recipes()[plan.recipe_index];
    let initial = loom::logic::available_resource(&s.loom, recipe.input_a);
    let cost = loom::shuttle_build_cost(recipe.tier);
    assert!(initial >= cost);
    shot(s, v, "LoomRecipe");
    keys(s, "Enter Enter"); // An empty source must not advance.
    assert!(matches!(
        s.ui.loom.build.as_ref().unwrap().step,
        BuildStep::SelectSourcesA { .. }
    ));
    s.input("SpaceBar");
    shot(s, v, "LoomSourceA");
    keys(s, "Enter SpaceBar");
    assert!(matches!(
        s.ui.loom.build.as_ref().unwrap().step,
        BuildStep::SelectSourcesB { .. }
    ));
    shot(s, v, "LoomSourceB");
    s.input("Enter");
    assert!(matches!(
        s.ui.loom.build.as_ref().unwrap().step,
        BuildStep::Confirm
    ));
    shot(s, v, "LoomConfirm");
    s.input("Escape");
    assert_eq!(s.loom.persistent.shuttles.len(), count - 1);
    assert_eq!(
        loom::logic::available_resource(&s.loom, recipe.input_a),
        initial
    );
    keys(s, "B Enter SpaceBar Enter SpaceBar Enter Enter");
    assert_eq!(s.loom.persistent.shuttles.len(), count);
    assert_eq!(
        loom::logic::available_resource(&s.loom, recipe.input_a),
        initial - cost
    );
    let built = s.loom.persistent.shuttles.last().unwrap();
    assert!(built.under_construction);
    assert_eq!(built.output, recipe.output);
    assert_eq!(
        built.construction_secs_remaining,
        loom::shuttle_construction_secs(recipe.tier)
    );
    shot(s, v, "LoomConstructing");
    let resumed = load();
    assert_eq!(resumed.loom.persistent.shuttles.len(), count);
    assert!(
        resumed
            .loom
            .persistent
            .shuttles
            .last()
            .unwrap()
            .under_construction
    );
}

fn forge_save(saves: &[PathBuf], affordable: bool) -> &Path {
    saves
        .iter()
        .find(|p| {
            let gear = read(p, "enhancement");
            let Some(levels) = gear["levels"].as_array() else {
                return false;
            };
            let hero = read(p, "rowan");
            let rank = hero["prestige_rank"].as_u64().unwrap() as u32;
            let cost = soul_tithe_cost(MAX_ENHANCEMENT_LEVEL).unwrap();
            levels.iter().any(|n| n == MAX_ENHANCEMENT_LEVEL - 1)
                && rank >= quest::enhancement::enhancement_cost(MAX_ENHANCEMENT_LEVEL)
                && (rank >= cost) == affordable
        })
        .expect("Need a slot within one level of its Soulforge limit")
}

fn forge(s: &mut Session, v: &mut Views, affordable: bool) {
    let level = MAX_ENHANCEMENT_LEVEL;
    let index = s
        .enhancement
        .levels
        .iter()
        .position(|n| *n == level - 1)
        .unwrap();
    let paid = soul_tithe_cost(level).unwrap();
    let before = s.state.prestige_rank;
    let attempts = s.enhancement.total_attempts;
    s.input("S");
    for _ in 0..index {
        s.input("Down");
    }
    keys(s, "Enter Right");
    if !affordable {
        shot(s, v, "TitheUnavailable");
        keys(s, "Escape Escape");
        assert!(!s.has_panel());
        assert_eq!(s.state.prestige_rank, before);
        assert_eq!(s.enhancement.total_attempts, attempts);
        return;
    }
    shot(s, v, "TitheConfirm");
    keys(s, "Enter Escape");
    assert_eq!(s.state.prestige_rank, before);
    for i in 1..=60 {
        s.step();
        if i == 24 {
            shot(s, v, "TitheHammer");
        }
        if s.enhancement.total_attempts != attempts {
            break;
        }
    }
    assert_eq!(s.enhancement.total_attempts, attempts + 1);
    assert_eq!(s.enhancement.levels[index], level);
    assert_eq!(s.state.prestige_rank, before - paid);
    shot(s, v, "TitheResult");
    let resumed = load();
    assert_eq!(resumed.enhancement.levels[index], level);
    assert_eq!(resumed.state.prestige_rank, before - paid);
}

fn ascension_save(saves: &[PathBuf]) -> &Path {
    saves
        .iter()
        .find(|p| {
            let r = read(p, "rowan");
            let deep = read(p, "deep");
            let Some(layer) = deep["persistent"]["deepest_layer_reached"].as_u64() else {
                return false;
            };
            let level = r["ascension_level"].as_u64().unwrap() as u32;
            let rank = r["prestige_rank"].as_u64().unwrap() as u32;
            can_ascend(level, rank, layer as u32, 0)
        })
        .expect("Need a Deep-gated Ascension checkpoint")
}

fn ascend(s: &mut Session, v: &mut Views) {
    let level = s.state.ascension_level;
    let rank = s.state.prestige_rank;
    let layer = s.deep.persistent.deepest_layer_reached;
    let cost = ascension_cost(level + 1);
    let xp = s.state.character_xp;
    let gear = to_value(&s.state.equipment).unwrap();
    s.input("U");
    assert!(matches!(s.ui.overlay, GameOverlay::AscensionConfirm));
    shot(s, v, "AscensionReady");
    s.input("N");
    assert_eq!(s.state.prestige_rank, rank);
    assert_eq!(s.state.ascension_level, level);
    keys(s, "U Y");
    assert_eq!(s.state.ascension_level, level + 1);
    assert_eq!(s.state.prestige_rank, rank - cost);
    assert_eq!(s.deep.persistent.deepest_layer_reached, layer);
    assert_eq!(s.state.character_xp, xp);
    assert_eq!(to_value(&s.state.equipment).unwrap(), gear);
    keys(s, "U Y");
    assert!(matches!(s.ui.overlay, GameOverlay::AscensionConfirm));
    shot(s, v, "AscensionLocked");
    assert_eq!(s.state.prestige_rank, rank - cost);
    let resumed = load();
    assert_eq!(resumed.state.ascension_level, level + 1);
    assert_eq!(resumed.state.prestige_rank, rank - cost);
}

fn honors(s: &mut Session, v: &mut Views) {
    use quest::achievements::{get_unlocked_titles, AchievementCategory as Category, Act};
    let unlocked = get_unlocked_titles(&s.achievements);
    assert!(unlocked.len() > 1);
    let start = s.achievements.selected_title;
    let categories = Act::ActI.categories();
    keys(s, "A");
    for &category in categories {
        keys(s, "Down");
        let GameOverlay::Achievements { browser, .. } = &s.ui.overlay else {
            panic!("Expected browser")
        };
        assert_eq!(browser.selected_act, Act::ActI);
        assert_eq!(browser.selected_category, category);
        assert_eq!(browser.selected_index, 1);
        let key = format!("Honor{category:?}");
        shot(s, v, &key);
        let a = &v[&key]["panel"]["achievements"];
        assert_eq!(
            a["categories"][a["category"].as_u64().unwrap() as usize]["name"],
            category.name()
        );
        assert_eq!(a["score"], s.achievements.achievement_score());
        if category == Category::Deep {
            let core = quest::achievements::get_achievements_by_category(category)
                .iter()
                .position(|def| quest::power_cores::get_power_core_def(def.id).is_some())
                .unwrap();
            s.input("Up");
            for _ in 0..core {
                s.input("Down");
            }
            shot(s, v, "HonorCore");
            let entry = &v["HonorCore"]["panel"]["achievements"]["entries"][core];
            assert!(entry["prPerDay"].as_u64().unwrap() > 0);
            assert!(!entry["core"].as_str().unwrap().is_empty());
        }
        if category == Category::Stats {
            for _ in 0..100 {
                s.input("Down");
            }
            shot(s, v, "HonorStatsEnd");
            let GameOverlay::Achievements { browser, .. } = &s.ui.overlay else {
                unreachable!()
            };
            let end = browser.selected_index;
            assert!(end > 1 && end < 99, "Stats must clamp to actual content");
            s.input("Up");
            let GameOverlay::Achievements { browser, .. } = &s.ui.overlay else {
                unreachable!()
            };
            assert_eq!(browser.selected_index, end - 1);
        }
        s.input("Right");
    }
    let GameOverlay::Achievements { browser, .. } = &s.ui.overlay else {
        unreachable!()
    };
    assert_eq!(browser.selected_category, categories[0]);
    assert_eq!(browser.selected_index, 0);

    // T is handled exclusively by the achievement browser here.
    keys(s, "T Down Escape");
    assert_eq!(s.achievements.selected_title, start);
    keys(s, "T");
    for _ in 0..unlocked.len() {
        s.input("Down");
    }
    let GameOverlay::Achievements { title_browser, .. } = &s.ui.overlay else {
        unreachable!()
    };
    assert!(title_browser.showing);
    assert_eq!(title_browser.selected_index, unlocked.len() - 1);
    shot(s, v, "HonorTitles");
    s.input("Enter");
    let picked = unlocked.last().unwrap();
    assert_eq!(s.achievements.selected_title, Some(picked.achievement_id));
    assert_eq!(s.title(), picked.title_text);
    reopen(s, "HonorEquipped");
    assert_eq!(s.title(), picked.title_text);
    keys(s, "A T");
    for _ in 0..unlocked.len() {
        s.input("Down");
    }
    shot(s, v, "HonorEquipped");
    let equipped = &v["HonorEquipped"]["panel"]["achievements"];
    assert_eq!(equipped["activeTitle"], picked.title_text);
    assert_eq!(equipped["titles"][unlocked.len() - 1]["active"], true);
    keys(s, "BackSpace Escape");
    assert!(!s.has_panel());
    assert!(s.achievements.selected_title.is_none());
    assert!(load().title().is_empty());
}
