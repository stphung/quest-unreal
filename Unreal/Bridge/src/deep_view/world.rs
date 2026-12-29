//! The whole Deep at once, whichever tab is open.
//!
//! Each of Quest's tabs shows one list. The place that Unreal builds shows the
//! people, the shaft and the orders together, so it needs all of them in every
//! frame. Each entry keeps its row in the list it comes from, so that a click
//! on it can walk Quest's own cursor there. Nothing here is a rule.
use super::*;
use quest::{
    deep::GATEWAY_LAYER, power_cores::ALL_POWER_CORES, zones::FractureRegion, Achievements,
};
use std::cmp::Reverse;

/// As in Quest's squad screen, which stops adding people here.
pub(super) const SQUAD: usize = 5;
/// The people whom Quest sends along when the Deep is found.
const FOUNDERS: u64 = 3;

fn member(m: &Mercenary, now: UtcTime) -> Value {
    let (status, mission) = match m.status {
        MercStatus::Available => ("Ready", 0),
        MercStatus::OnMission(id) => ("Deployed", id),
        MercStatus::Injured { .. } => ("Injured", 0),
        MercStatus::Lost => ("Lost", 0),
    };
    let wait = match m.status {
        MercStatus::Injured { recover_at } => injury_status_display(recover_at, now).0,
        _ => String::new(),
    };
    json!({"id":m.id,"name":m.name,"first":m.id<=FOUNDERS,"archetype":m.archetype.display_name(),
        "quality":quality_display_name(m.quality),"color":rgb(quality_display_color(m.quality)),
        "power":m.effective_power(),"level":m.level,"status":status,"mission":mission,"wait":wait})
}

fn job(kind: MissionType, layer: u32, row: usize) -> Value {
    let build = match kind {
        MissionType::Construction(infra) => infra.display_name(),
        MissionType::SupplyRun
        | MissionType::Recon
        | MissionType::Expedition
        | MissionType::Breakthrough
        | MissionType::GatewayExpedition => "",
    };
    json!({"kind":mission_type_code(kind),"name":mission_type_label(kind),"layer":layer,"build":build,"row":row})
}

/// What sleeps behind six of the seals, in Quest's words and numbers.
fn cores() -> Vec<Value> {
    ALL_POWER_CORES
        .iter()
        .filter_map(|core| {
            let region = FractureRegion::from_layer(core.required_layer)?;
            Some(
                json!({"layer":core.required_layer,"headline":region.unlock_headline(),
                "story":region.unlock_atmospheric(),"income":core.pr_per_day,
                "firstZone":region.start_zone_id(),"lastZone":region.end_zone_id()}),
            )
        })
        .collect()
}

/// What to tell about a mission. Quest's words for some seals are the order to
/// break them, which is out of date once they are broken.
pub(super) fn story(d: &DeepState, m: &Mission) -> String {
    let names = names(d, &m.squad);
    if let Some(result) = m.result.as_ref() {
        let hurt = self::names(d, &result.injured_mercs);
        let (job, turn) = (m.mission_type, m.id);
        let own = match result.outcome {
            MissionOutcome::Failure => Some(errands::setback(job, turn, &names, &hurt, weak(d, m))),
            MissionOutcome::PartialSuccess => errands::halfway(job, turn, &names, &hurt),
            MissionOutcome::Success => errands::triumph(job, turn, &names),
        };
        if let Some(tale) = own {
            return tale;
        }
    }
    if m.mission_type == MissionType::SupplyRun {
        if let Some(tale) = errands::tale(LayerTier::from_layer(m.layer), m.id, &names) {
            return tale;
        }
    }
    tidings(d, m).to_owned()
}

/// How they are getting on while they are still below.
pub(super) fn news(d: &DeepState, m: &Mission, now: UtcTime) -> String {
    let names = names(d, &m.squad);
    if m.mission_type == MissionType::Breakthrough && m.layer == GATEWAY_LAYER {
        return errands::news_of_the_last(m.progress(now), &names, m.id);
    }
    errands::news(m.mission_type, m.progress(now), &names, weak(d, m), m.id)
}

fn names<'a>(d: &'a DeepState, ids: &[u64]) -> Vec<&'a str> {
    let people = ids.iter().filter_map(|&id| d.session.find_merc(id));
    people.map(|hand| called(d, hand)).collect()
}

/// A first name is enough for a story, unless somebody else has it too.
fn called<'a>(d: &DeepState, hand: &'a Mercenary) -> &'a str {
    let given = |name: &'a str| name.split(' ').next().unwrap_or(name);
    let first = given(&hand.name);
    let twin =
        |other: &Mercenary| other.id != hand.id && other.name.split(' ').next() == Some(first);
    if d.session.roster.values().any(twin) {
        &hand.name
    } else {
        first
    }
}

/// Whether a squad went where it was not strong enough to go.
fn weak(d: &DeepState, m: &Mission) -> bool {
    let need = deep::mission_power_threshold(m.layer, m.mission_type);
    !is_safe(m.mission_type) && strength(d, m) < need
}

fn tidings(d: &DeepState, m: &Mission) -> &'static str {
    if is_seal(m) && !opens(d, m) {
        return if open(d, m) {
            "It stood open when they got there. Another squad had been faster."
        } else if weak(d, m) {
            "They came close enough to touch it, and it did not give. It takes a stronger squad."
        } else {
            // The dice do not remember, so these promise nothing.
            match tries(d, m) {
                0 | 1 => "It gave way, and closed again before anybody was through. They were strong enough. The next try can go better.",
                2 => "It opened, and it closed again. Nobody did anything wrong. A squad like this one gets through far more often than not.",
                _ => "The guardian knows their names by now, and they know how it breathes. Today it was awake a moment longer than they were.",
            }
        };
    }
    if m.mission_type == MissionType::Breakthrough {
        if let Some(region) = FractureRegion::from_layer(m.layer) {
            return region.unlock_atmospheric();
        }
        match m.layer {
            13 => return "The drowned guardian has left its post. The gate stands open for the first time in centuries.",
            14 => return "The outer barrier lies in pieces. That was the first of three locks.",
            15 => return "The middle lock broke, and the air changed at once.",
            16 => return "The guardian has left the throne. Nobody has sat down on it.",
            17 => return "The inner seal has cracked. Only the deepest one is left.",
            _ => {}
        }
    }
    if m.mission_type == MissionType::GatewayExpedition {
        return "Behind the ring lies green land, and a loom as wide as a valley. The threads on it are roads. Somebody touched one, and up here the ground shook.";
    }
    deep::narratives::layer_narrative(m.layer, &m.mission_type)
}

/// How often the way was tried in vain, as far as Quest's log remembers.
fn tries(d: &DeepState, m: &Mission) -> usize {
    let name = m.mission_type.display_name();
    let log = d.session.warband_log.iter();
    log.filter(|e| e.layer == m.layer && e.mission_name == name)
        .filter(|e| e.outcome != MissionOutcome::Success)
        .count()
}

/// Whether this squad left the way as shut as it was.
pub(super) fn holds(d: &DeepState, m: &Mission) -> bool {
    is_seal(m) && !won(m) && !open(d, m)
}

fn is_seal(m: &Mission) -> bool {
    is_seal_order(m.mission_type)
}

fn is_seal_order(kind: MissionType) -> bool {
    matches!(
        kind,
        MissionType::Breakthrough | MissionType::GatewayExpedition
    )
}

fn won(m: &Mission) -> bool {
    matches!(&m.result, Some(r) if r.outcome == MissionOutcome::Success)
}

/// Whether this squad opened the way for everybody. Quest pins a seal to its
/// board even while a squad is there, so a second one can succeed as well.
fn opens(d: &DeepState, m: &Mission) -> bool {
    is_seal(m) && won(m) && !open(d, m)
}

/// Whether the way was open already when this squad was done. Another one may
/// have opened it since, whose report is still to be read.
fn open(d: &DeepState, m: &Mission) -> bool {
    let (p, s) = (&d.persistent, &d.session);
    let by_now = match m.mission_type {
        MissionType::GatewayExpedition => p.gateway_opened,
        _ => p.layer_record(m.layer).is_some_and(|l| l.cleared),
    };
    let unread = s.pending_results.iter().skip_while(|one| one.id != m.id);
    let since = unread
        .filter(|one| one.mission_type == m.mission_type && one.layer == m.layer && won(one))
        .count();
    let name = m.mission_type.display_name();
    let ever = s
        .warband_log
        .iter()
        .filter(|e| e.layer == m.layer && e.mission_name == name)
        .filter(|e| e.outcome == MissionOutcome::Success)
        .count();
    // Quest forgets old entries of its log. Whoever has worked on the next layer went through here.
    let beyond = p.layer_record(m.layer + 1);
    by_now && (since == 0 || ever > since || beyond.is_some_and(|l| l.familiarity > 0))
}

/// The power that Quest rolled against, before anybody learned from the trip.
pub(super) fn strength(d: &DeepState, m: &Mission) -> u32 {
    let members = m.squad.iter().filter_map(|&id| d.session.find_merc(id));
    let recommended = m
        .recommended_archetype
        .filter(|_| deep::can_fail(m.mission_type));
    let Some(result) = &m.result else {
        return deep::squad::squad_power(&members.collect::<Vec<_>>(), recommended);
    };
    let before: Vec<_> = members
        .cloned()
        .map(|mut member| {
            if let Some((_, learned)) = result.merc_level_ups.iter().find(|up| up.0 == member.id) {
                member.level = member.level.saturating_sub(*learned).max(1);
            }
            member
        })
        .collect();
    deep::squad::squad_power(&before.iter().collect::<Vec<_>>(), recommended)
}

/// A word from below, while a squad waits with news that has a scene of its
/// own. It gives nothing away. Quest tells the news on the road as well, and
/// whoever goes down first can still be surprised.
pub(crate) fn call(d: &DeepState) -> Value {
    let great = |m: &&Mission| {
        opens(d, m)
            && match m.mission_type {
                MissionType::GatewayExpedition => true,
                MissionType::Breakthrough => FractureRegion::from_layer(m.layer).is_some(),
                _ => false,
            }
    };
    let Some(m) = d.session.pending_results.iter().find(great) else {
        return Value::Null;
    };
    let place = match m.mission_type {
        MissionType::GatewayExpedition => "the Gateway".into(),
        _ => format!("the seal of layer {}", m.layer),
    };
    let id = format!("{} {} {}", m.id, mission_type_code(m.mission_type), m.layer);
    crate::decision_view::word_from_below(&id, &place, m.layer)
}

/// What a mission changed for the whole company, for the report of the squad
/// that did it. After a setback, what was missing.
pub(super) fn prizes(panel: &mut Value, d: &DeepState, m: &Mission) {
    let core = ALL_POWER_CORES
        .iter()
        .find(|core| core.required_layer == m.layer);
    let (won, opens) = (won(m), opens(d, m));
    match (m.mission_type, core, FractureRegion::from_layer(m.layer)) {
        (MissionType::Breakthrough, Some(core), Some(region)) if opens => {
            line(
                panel,
                core.name,
                format!("+{} prestige a day", core.pr_per_day),
                GOLD,
            );
            let (first, last) = (region.start_zone_id(), region.end_zone_id());
            line(
                panel,
                "Open on the road",
                format!("Zones {first} to {last}"),
                MINT,
            );
        }
        (MissionType::GatewayExpedition, ..) if opens => {
            if let Some(core) = core {
                line(
                    panel,
                    core.name,
                    format!("+{} prestige a day", core.pr_per_day),
                    GOLD,
                );
            }
            line(panel, &format!("Layer {}", m.layer), "Cleared", MINT);
            line(panel, "Beyond the Gateway", "The Loom of Worlds", MINT);
            line(panel, "It weaves", "New zones and prestige", GOLD);
            line(panel, "Where to find it", "Close the Deep, then L", COOL);
        }
        (MissionType::Construction(infra), ..) if won => {
            line(
                panel,
                infra.display_name(),
                texts::building_effect(infra),
                MINT,
            );
            line(
                panel,
                "Use",
                texts::building_lasts(&d.persistent, infra, m.layer),
                MUTED,
            );
        }
        _ => {}
    }
    if m.mission_type == MissionType::Breakthrough && opens {
        let below = format!("Layer {} is open", m.layer + 1);
        line(panel, "The way down", below, MINT);
        let rank = d.persistent.guild_rank;
        let squads = |deepest| deep::effective_concurrent_missions(rank, deepest);
        let (before, now) = (squads(m.layer - 1), squads(m.layer));
        if now > before {
            let more = format!("{before} → {now}");
            line(panel, "Squads at once", more, GOLD);
        }
        let next = rank.next();
        if let Some(next) = next.filter(|n| n.required_breakthrough_layer() == Some(m.layer)) {
            let fee = deep::guild_upgrade_cost(rank).unwrap_or_default();
            line(
                panel,
                "At the Roster",
                format!("Guild rank {}, {fee} marks", next.0),
                GOLD,
            );
        }
    }
    let behind = deep::layers::MISSION_LAYERS_BEHIND_FRONTIER;
    if m.mission_type == MissionType::Breakthrough && opens && m.layer > behind {
        let left = format!("Layer {}", m.layer - behind);
        line(panel, &left, "Too far up for new orders", MUTED);
    }
    if is_seal(m) && won && !opens {
        let (what, who) = match m.mission_type {
            MissionType::GatewayExpedition => ("The Gateway", "Another squad opened it"),
            _ => ("The seal", "Another squad broke it"),
        };
        line(panel, what, who, MINT);
    }
    if won || m.result.is_none() || is_safe(m.mission_type) {
        return;
    }
    match m.mission_type {
        MissionType::Breakthrough if open(d, m) => {
            line(panel, "The seal", "Another squad broke it", MINT);
        }
        MissionType::Breakthrough => line(panel, "The seal", "It still holds", RED),
        _ => {}
    }
    let power = strength(d, m);
    let need = deep::mission_power_threshold(m.layer, m.mission_type);
    let tint = if power < need { RED } else { MUTED };
    line(panel, "Squad power", format!("{power} of {need}"), tint);
}

/// What the company knows about a layer now, and what that is good for. Quest
/// teaches it after every mission, including a failed one.
pub(super) fn learned(panel: &mut Value, d: &DeepState, m: &Mission) {
    let Some(layer) = d.persistent.layer_record(m.layer) else {
        return;
    };
    // The result stores neither the previous percentage nor how much of a
    // Watchtower bonus was left at the cap. Report the current reading.
    let level = FamiliarityLevel::from_familiarity(layer.familiarity);
    line(
        panel,
        "Familiarity",
        format!("{}%  ·  {}", layer.familiarity, level.display_name()),
        COOL,
    );
}

/// The squad behind the quick launch and the numbers printed beside it.
pub(super) struct Plan {
    ids: Vec<u64>,
    pub(super) forecast: SquadForecast,
}

pub(super) fn plans(d: &DeepState, aim: &Aim) -> Vec<Plan> {
    let ready = deep::available_mercs(&d.session.roster);
    d.session
        .available_missions
        .iter()
        .map(|m| {
            let ids: Vec<_> = crew(d, m, aim)
                .into_iter()
                .map(|row| ready[row].id)
                .collect();
            let forecast = deep::squad_forecast(m, &ids, &d.session, &d.persistent);
            Plan { ids, forecast }
        })
        .collect()
}

/// Marks in an hour, after the price of the order.
fn hourly(m: &AvailableMission, forecast: &SquadForecast) -> i64 {
    let (low, high) = forecast.marks;
    let gain = i64::from(low) + i64::from(high) - 2 * i64::from(m.marks_cost);
    gain * 1800 / forecast.duration_secs.max(1) as i64
}

/// Compare orders using the people who would actually go.
fn earners(d: &DeepState, plans: &[Plan], within: Option<i64>) -> (Option<usize>, Option<usize>) {
    let orders = d
        .session
        .available_missions
        .iter()
        .zip(plans)
        .enumerate()
        .filter(|(_, (m, plan))| {
            m.marks_cost <= d.session.warband_marks
                && (!deep::can_fail(m.mission_type)
                    || plan.forecast.power >= plan.forecast.recommended_power)
        });
    let earn = orders
        .clone()
        .filter(|(_, (_, plan))| {
            within.is_none_or(|limit| plan.forecast.duration_secs as i64 <= limit)
        })
        .map(|(row, (m, plan))| (hourly(m, &plan.forecast), Reverse(row)))
        .filter(|&(gain, _)| gain > 0)
        .max()
        .map(|(_, Reverse(row))| row);
    let night = orders
        .filter(|(_, (m, plan))| {
            !is_seal_order(m.mission_type) && plan.forecast.duration_secs >= 4 * 3600
        })
        .map(|(row, (m, plan))| {
            (
                income(&plan.forecast) as i64 - i64::from(m.marks_cost),
                Reverse(row),
            )
        })
        .filter(|&(marks, _)| marks > 0)
        .max()
        .map(|(_, Reverse(row))| row);
    (earn, night)
}

/// A bridge that somebody could build now. It is the one thing that helps on
/// every deeper layer, for a company that has more marks than it needs.
fn bridge(d: &DeepState) -> Option<usize> {
    let s = &d.session;
    s.available_missions.iter().position(|m| {
        m.mission_type == MissionType::Construction(Infrastructure::Bridge)
            && m.marks_cost <= s.warband_marks
    })
}

/// A squad that could go to the seal: who, how strong, and in how many seconds.
struct Party {
    wait: i64,
    crew: Vec<u64>,
    power: u32,
}

/// The strongest squad for each moment at which somebody comes home or gets well.
/// A squad comes home as a whole, so everybody of that minute counts.
fn parties(d: &DeepState, now: UtcTime, order: Option<&AvailableMission>) -> Vec<Party> {
    let away = |m: &Mercenary| match m.status {
        MercStatus::OnMission(id) => {
            let mut out = d.session.active_missions.iter();
            let sent = out.find(|m| m.id == id);
            sent.map_or(0, |m| (m.ends_at - now).as_secs().max(0))
        }
        MercStatus::Injured { recover_at } => (recover_at - now).as_secs().max(0),
        MercStatus::Available | MercStatus::Lost => 0,
    };
    let mut people: Vec<_> = roster(d)
        .map(|m| (away(m), Reverse(m.effective_power()), m.id))
        .collect();
    people.sort_unstable();
    let (mut all, mut best) = (Vec::new(), Vec::new());
    let mut rest = people.as_slice();
    while let Some(&(since, ..)) = rest.first() {
        // Whoever is here now waits for nobody.
        let until = if since == 0 { 1 } else { since + 60 };
        let (group, later) = rest.split_at(rest.partition_point(|who| who.0 < until));
        best.extend(group.iter().map(|&(_, power, id)| (power, id)));
        best.sort_unstable();
        best.truncate(SQUAD);
        let crew: Vec<_> = best.iter().map(|who| who.1).collect();
        let power = order.map_or_else(
            || best.iter().map(|who| who.0 .0).sum(),
            |m| deep::squad_forecast(m, &crew, &d.session, &d.persistent).power,
        );
        all.push(Party {
            wait: group.last().map_or(since, |who| who.0),
            crew,
            power,
        });
        rest = later;
    }
    all
}

/// Earliest projected squad with a chance of full success. A partial result
/// pays marks but cannot clear a seal or open the Gateway.
pub(crate) fn squad_wait(d: &DeepState, now: UtcTime, order: &AvailableMission) -> Option<i64> {
    let need = deep::mission_power_threshold(order.layer, order.mission_type);
    parties(d, now, Some(order)).into_iter().find_map(|party| {
        // The clock can reach zero before Quest releases a returning squad.
        let ready = party.wait > 0
            || party
                .crew
                .iter()
                .all(|&id| d.session.find_merc(id).is_some_and(Mercenary::is_available));
        (ready && chance(party.power, need) > 0.).then_some(party.wait)
    })
}

/// When the seal gets its answer: the squad there that is strong enough and due
/// first, or the first of them if none is. Null while nobody is there.
pub(crate) fn back(d: &DeepState, kind: MissionType, layer: u32, now: UtcTime) -> Option<i64> {
    let need = deep::mission_power_threshold(layer, kind);
    let there = d.session.active_missions.iter();
    there
        .filter(|m| m.mission_type == kind && m.layer == layer)
        .map(|m| {
            let left = (m.ends_at - now).as_secs().max(0);
            (strength(d, m) < need, left)
        })
        .min()
        .map(|(_, left)| left)
}

/// What the company works for, and whom it needs for that.
pub(super) struct Aim {
    kind: MissionType,
    layer: u32,
    cost: u32,
    /// The people of the seal, once it can be paid and nobody is there yet.
    crew: Vec<u64>,
    /// In how many seconds all of them can go, and how much later would do no harm.
    due: i64,
    slack: i64,
    hurry: Option<i64>,
    /// A squad that is worth waiting for, although the people at the fire would do.
    better: String,
    view: Value,
}

impl Aim {
    fn is(&self, order: &AvailableMission) -> bool {
        (order.mission_type, order.layer) == (self.kind, self.layer)
    }

    fn place(&self) -> String {
        match self.kind {
            MissionType::GatewayExpedition => "the Gateway".into(),
            _ => format!("the seal of layer {}", self.layer),
        }
    }

    /// The people whom the seal needs before this order ends.
    fn needs(&self, order: &AvailableMission, duration: u64) -> &[u64] {
        let late = duration as i64 > self.due + self.slack;
        if late && !self.is(order) {
            &self.crew
        } else {
            &[]
        }
    }
}

// Quest keeps an unopened Gateway on the board even if an older save has advanced beyond it.
pub(crate) fn progression(p: &deep::DeepPersistent) -> (MissionType, u32) {
    let front = p.frontier_layer();
    if deep::clearing_mission(p, GATEWAY_LAYER) == Some(MissionType::GatewayExpedition) {
        (MissionType::GatewayExpedition, GATEWAY_LAYER)
    } else {
        (MissionType::Breakthrough, front)
    }
}

/// The strongest squad that could leave now, against the seal that is in the way.
pub(super) fn aim(d: &DeepState, now: UtcTime) -> Aim {
    let (p, s) = (&d.persistent, &d.session);
    // A squad is back from a seal, and another report is read first. It must not give
    // away how that ended.
    let unread = s.pending_results.iter().skip(1).find(|m| is_seal(m));
    let (kind, layer) = match unread {
        Some(m) => (m.mission_type, m.layer),
        None => progression(p),
    };
    // Quest pins this order to its board, and pins it again as soon as it is
    // launched. The board can still be empty until the first tick.
    let board = &s.available_missions;
    let row = board
        .iter()
        .position(|m| m.mission_type == kind && m.layer == layer);
    let order = row.map(|row| &board[row]);
    let cost = order.map_or(0, |m| m.marks_cost);
    let lasts = order.map_or(0, |m| deep::offer_duration_secs(m, p) as i64);
    let back = unread.map(|_| 0).or_else(|| back(d, kind, layer, now));
    let need = deep::mission_power_threshold(layer, kind);

    let all = parties(d, now, order);
    let power = all.first().filter(|p| p.wait == 0).map_or(0, |p| p.power);
    let able = all.iter().position(|p| p.power >= need);
    let first = able.map(|at| &all[at]);
    // A seal that holds costs a day and its price. To wait for somebody is worth it
    // while that takes less time than it saves on average.
    let worth = |p: &Party| chance(p.power, need) * lasts as f64 - p.wait as f64;
    let best = able.and_then(|at| {
        let mut later = all[at..].iter();
        let first = later.next()?;
        Some(later.fold(first, |a, b| if worth(b) > worth(a) { b } else { a }))
    });
    // Without the marks for it, or while a squad is there, nobody is needed yet.
    let soon = back.is_none() && row.is_some() && cost <= s.warband_marks;
    let mut crew = best
        .filter(|_| soon)
        .map(|p| p.crew.clone())
        .unwrap_or_default();
    let spare = slots(d) > s.active_mission_count() + 1;
    if let Some(m) = order {
        crew.truncate(enough(d, m, &crew, spare));
    }
    let due = best.map_or(0, |p| p.wait);
    // Whoever is needed at the seal soon must not leave for longer.
    let hurry = first
        .map(|p| if p.wait > 0 { p.wait } else { due })
        .filter(|&wait| wait > 0 && soon);

    let better = best.filter(|p| soon && p.wait > 0 && first.is_some_and(|f| f.wait == 0));
    let words = better.map(|p| {
        let missing = |id: &&u64| s.find_merc(**id).is_some_and(|m| !m.is_available());
        let missing: Vec<u64> = p.crew.iter().filter(missing).copied().collect();
        let who = listed(&names(d, &missing), "more");
        let odds = 100. * chance(p.power, need);
        format!("Wait {} for {who}, and it is {odds:.0}%.", span(p.wait))
    });
    let view = json!({"kind":mission_type_code(kind),"layer":layer,"power":power,
        "need":need,"row":row,"cost":cost,"underWay":back.is_some(),"back":back,
        "later":first.or(all.last()).map_or(0, |p| p.power),"wait":first.map(|p| p.wait),
        "better":better.map(|p| json!({"wait":p.wait,"chance":(100. * chance(p.power, need)).round() as u32})),
        "crew":crew,"due":due,"slack":lasts / 10,"unread":unread.is_some(),
        "bridge":bridge(d)});
    Aim {
        kind,
        layer,
        cost,
        crew,
        due,
        slack: lasts / 10,
        hurry,
        better: words.unwrap_or_default(),
        view,
    }
}

/// "Yrsa and Odda", or how many of them.
fn listed(names: &[&str], of_them: &str) -> String {
    match names {
        [] => "nobody".into(),
        [one] => (*one).into(),
        [one, two] => format!("{one} and {two}"),
        many => format!("{} {of_them}", many.len()),
    }
}

fn span(secs: i64) -> String {
    match secs {
        ..60 => format!("{secs}s"),
        60..3600 => format!("{}m {}s", secs / 60, secs % 60),
        _ => format!("{}h {}m", secs / 3600, secs % 3600 / 60),
    }
}

/// Marks that a squad brings home on average.
fn income(forecast: &SquadForecast) -> f64 {
    let (low, high) = forecast.marks;
    forecast.success_chance * f64::from(low + high) / 2.
}

/// Estimate trips to cover the missing marks, including squads already out.
fn trips(d: &DeepState, cost: u32, earn: Option<usize>, plans: &[Plan]) -> Option<u32> {
    let s = &d.session;
    let short = f64::from(cost.checked_sub(s.warband_marks).filter(|&m| m > 0)?);
    let coming: f64 = s
        .active_missions
        .iter()
        .map(|m| income(&outlook(d, m)))
        .sum();
    let row = earn?;
    let gain = income(&plans[row].forecast) - f64::from(s.available_missions[row].marks_cost);
    Some(((short - coming) / gain.max(1.)).ceil().max(0.) as u32)
}

/// What the player should know before these people take this order: that others
/// are worth waiting for, or that the next seal goes short.
fn advice(d: &DeepState, aim: &Aim, order: &AvailableMission, squad: &[u64]) -> String {
    if aim.is(order) {
        return aim.better.clone();
    }
    let needs = aim.needs(
        order,
        deep::squad_forecast(order, squad, &d.session, &d.persistent).duration_secs,
    );
    let taken: Vec<u64> = needs
        .iter()
        .filter(|id| squad.contains(id))
        .copied()
        .collect();
    let mut place = aim.place();
    place[..1].make_ascii_uppercase();
    if !taken.is_empty() {
        let who = listed(&names(d, &taken), "of them");
        return format!("{place} needs {who} before they are back.");
    }
    let last = slots(d) <= d.session.active_mission_count() + 1;
    if !needs.is_empty() && aim.due == 0 && last {
        return format!("This takes the last free squad. {place} needs one.");
    }
    let left = d.session.warband_marks.saturating_sub(order.marks_cost);
    if !needs.is_empty() && aim.due <= aim.slack && left < aim.cost {
        return format!("{place} needs these marks.");
    }
    String::new()
}

fn slots(d: &DeepState) -> usize {
    let p = &d.persistent;
    deep::effective_concurrent_missions(p.guild_rank, p.deepest_layer_reached) as usize
}

fn is_safe(kind: MissionType) -> bool {
    !deep::can_fail(kind)
}

fn chance(power: u32, need: u32) -> f64 {
    deep::squad::success_chance(f64::from(power) / f64::from(need.max(1)))
}

/// A class bonus can disappear when the last person stays home. Compare
/// forecasts for each prefix, even when raw Power would be enough.
fn enough(d: &DeepState, order: &AvailableMission, ids: &[u64], spare: bool) -> usize {
    let odds =
        |n: usize| deep::squad_forecast(order, &ids[..n], &d.session, &d.persistent).success_chance;
    let best = odds(ids.len());
    if best < deep::squad::success_chance(1.) {
        return ids.len();
    }
    let least = if spare { best - 0.02 } else { best };
    let some = (1..ids.len()).find(|&n| odds(n) >= least);
    some.unwrap_or(ids.len())
}

/// A sensible squad for an order, as rows of Quest's squad screen.
///
/// Power means nothing on a safe job, and everybody who comes along learns from
/// it. So the people at the fire are shared out over the squads that are still
/// free, and the strongest stay at home. Elsewhere the strongest go, and nobody
/// who would not make it more likely: they could be hurt for nothing. Whoever
/// the next seal needs in the meantime stays, as long as there is somebody else.
fn crew(d: &DeepState, order: &AvailableMission, aim: &Aim) -> Vec<usize> {
    let ready = deep::available_mercs(&d.session.roster);
    let power = |row: usize| ready[row].effective_power();
    let mut free = slots(d).saturating_sub(d.session.active_mission_count());
    let needed = aim.needs(order, deep::offer_duration_secs(order, &d.persistent));
    let everybody: Vec<_> = (0..ready.len()).collect();
    let mut others = everybody.clone();
    others.retain(|&row| !needed.contains(&ready[row].id));
    if is_safe(order.mission_type) {
        let mut rows = if others.is_empty() { everybody } else { others };
        if !needed.is_empty() && aim.due == 0 {
            free = free.saturating_sub(1); // One of the squads is for the seal.
        }
        rows.sort_by_key(|&row| (power(row), ready[row].id));
        rows.truncate(rows.len().div_ceil(free.max(1)).min(SQUAD));
        return rows;
    }
    let need = deep::mission_power_threshold(order.layer, order.mission_type);
    let strongest = |mut rows: Vec<usize>| {
        rows.sort_by_key(|&row| (Reverse(power(row)), ready[row].id));
        rows.truncate(SQUAD);
        let ids: Vec<_> = rows.iter().map(|&row| ready[row].id).collect();
        rows.truncate(enough(d, order, &ids, free > 1));
        (
            rows,
            deep::squad_forecast(order, &ids, &d.session, &d.persistent).power,
        )
    };
    let (rows, sum) = strongest(others);
    if sum >= need {
        return rows;
    }
    strongest(everybody).0
}

/// A running mission keeps the class from its offer, including across reloads.
fn outlook(d: &DeepState, m: &Mission) -> SquadForecast {
    let order = AvailableMission {
        mission_type: m.mission_type,
        layer: m.layer,
        duration_secs: 0,
        min_squad_power: deep::mission_power_threshold(m.layer, m.mission_type),
        required_archetype: None,
        recommended_archetype: m.recommended_archetype,
        marks_cost: 0,
        description: String::new(),
    };
    deep::squad_forecast(&order, &m.squad, &d.session, &d.persistent)
}

/// The rows of the squad screen to press for that squad, in this order. Space
/// only toggles, and Quest ignores a sixth person, so those who leave go first.
fn suggest(d: &DeepState, ui: &DeepUiState, aim: &Aim) -> Vec<usize> {
    let order = ui
        .staging_mission_index
        .and_then(|index| d.session.available_missions.get(index))
        .filter(|m| Some(*m) == ui.staged_offer.as_ref());
    let Some(order) = order else {
        return Vec::new();
    };
    let ready = deep::available_mercs(&d.session.roster);
    let squad = crew(d, order, aim);
    let chosen = |row: &usize| ui.staged_squad.contains(&ready[*row].id);
    let leaves = (0..ready.len()).filter(|row| chosen(row) && !squad.contains(row));
    let joins = squad.iter().copied().filter(|row| !chosen(row));
    leaves.chain(joins).collect()
}

/// One order, with what it costs and who would go.
fn offer(d: &DeepState, m: &AvailableMission, row: usize, aim: &Aim, plan: &Plan) -> Value {
    let forecast = &plan.forecast;
    let mut v = job(m.mission_type, m.layer, row);
    v["cost"] = json!(m.marks_cost);
    v["duration"] = json!(forecast.duration_secs);
    v["need"] = json!(target_power(m.mission_type, forecast));
    v["safe"] = json!(is_safe(m.mission_type));
    v["power"] = json!(forecast.power);
    v["hourly"] = json!(hourly(m, forecast));
    // Quest pins a seal to its board even while somebody is there.
    let there = |out: &Mission| (out.mission_type, out.layer) == (m.mission_type, m.layer);
    let once = !matches!(
        m.mission_type,
        MissionType::SupplyRun | MissionType::Recon | MissionType::Expedition
    );
    v["underWay"] = json!(once && d.session.active_missions.iter().any(there));
    // Quest's own odds, for the people who would go.
    let (said, color) = forecast_label(m.mission_type, forecast, plan.ids.is_empty());
    v["forecast"] = json!(said);
    v["forecastColor"] = json!(color);
    v["advice"] = json!(advice(d, aim, m, &plan.ids));
    v["crew"] = json!(plan.ids);
    v
}

/// Why somebody cannot be promoted yet. Empty when they can.
pub(super) fn wants(d: &DeepState, m: &Mercenary) -> String {
    use deep::PromotionError::*;
    match deep::can_promote(m, d.persistent.guild_rank, d.session.warband_marks) {
        Ok(_) => String::new(),
        Err(AlreadyElite) => "Highest quality".into(),
        Err(InsufficientMissions { have, need }) => match need - have {
            1 => "Promotion after 1 more mission".into(),
            left => format!("Promotion after {left} more missions"),
        },
        Err(InsufficientRank { need, .. }) => format!("Promotion needs guild rank {need}"),
        Err(InsufficientMarks { have, need }) => {
            format!("Promotion is {} marks short", need - have)
        }
    }
}

/// What the next guild rank gives, or null at the highest.
fn rise(d: &DeepState) -> Value {
    let p = &d.persistent;
    p.guild_rank.next().map_or(Value::Null, |next| {
        // The quality that nobody could be promoted to before.
        let grades = [MercQuality::Uncommon, MercQuality::Rare, MercQuality::Elite];
        let mut grades = grades.into_iter();
        let promotes = grades.find(|&to| deep::promotion_guild_rank_required(to) == next.0);
        json!({"promotes":promotes.map_or("", quality_display_name),
            "rank":next.0,"name":next.display_name(),"people":next.max_roster(),
            "squads":deep::effective_concurrent_missions(next, p.deepest_layer_reached)})
    })
}

pub(super) fn world(
    d: &DeepState,
    ui: &DeepUiState,
    now: UtcTime,
    aim: Aim,
    plans: &[Plan],
) -> Value {
    let p = &d.persistent;
    let s = &d.session;
    let front = p.frontier_layer();
    let (earn, night) = earners(d, plans, aim.hurry);
    let layers: Vec<_> = p
        .layers
        .iter()
        .map(|l| {
            let built: Vec<_> = Infrastructure::ALL
                .iter()
                .map(|&i| l.has_infrastructure(i))
                .collect();
            json!({"layer":l.index,"cleared":l.cleared,"frontier":l.index == front,
                "familiarity":l.familiarity,"built":built})
        })
        .collect();
    let mercs: Vec<_> = roster(d)
        .enumerate()
        .map(|(row, m)| {
            let mut v = member(m, now);
            // What became of them is in a report that nobody has read yet.
            let mut unread = s.pending_results.iter().skip(1);
            if let Some(out) = unread.find(|out| out.squad.contains(&m.id)) {
                v["status"] = json!("Deployed");
                v["mission"] = json!(out.id);
                v["wait"] = json!("");
            }
            v["row"] = json!(row);
            v["promotable"] = json!(deep::can_promote(m, p.guild_rank, s.warband_marks).is_ok());
            v
        })
        .collect();
    let recruits: Vec<_> = s
        .recruit_pool
        .candidates
        .iter()
        .enumerate()
        .map(|(row, m)| {
            let mut v = member(m, now);
            v["row"] = json!(row);
            v["cost"] = json!(s
                .recruit_pool
                .recruit_costs
                .get(row)
                .copied()
                .unwrap_or_default());
            v
        })
        .collect();
    // The same order as the rows of the Active tab.
    let missions: Vec<_> = s
        .pending_results
        .iter()
        .chain(
            hub_active_display_order(d)
                .into_iter()
                .map(|i| &s.active_missions[i]),
        )
        .enumerate()
        .map(|(row, m)| {
            let mut v = job(m.mission_type, m.layer, row);
            v["id"] = json!(m.id);
            v["fill"] = json!(m.progress(now));
            v["squad"] = json!(m.squad);
            v["event"] = json!(m.has_pending_event());
            v["opens"] = json!(opens(d, m));
            v["weak"] = json!(weak(d, m));
            let (said, color) = match &m.result {
                Some(result) => {
                    let (status, color) = outcome(&result.outcome);
                    (status.to_owned(), color)
                }
                None => forecast_label(m.mission_type, &outlook(d, m), m.squad.is_empty()),
            };
            v["forecast"] = json!(said);
            v["forecastColor"] = json!(color);
            v["remaining"] = json!((m.ends_at - now).as_secs().max(0));
            v
        })
        .collect();
    let orders: Vec<_> = s
        .available_missions
        .iter()
        .enumerate()
        .map(|(row, m)| offer(d, m, row, &aim, &plans[row]))
        .collect();
    // Quest's roster leaves them out at once. Until their report is read nobody at the
    // fire knows, so they still belong to the squad that is on its way up.
    let missing: Vec<_> = s
        .pending_results
        .iter()
        .flat_map(|m| m.result.iter().map(move |r| (m, r)))
        .flat_map(|(m, r)| r.lost_mercs.iter().map(move |&id| (m, id)))
        .filter_map(|(m, id)| Some((m, s.find_merc(id)?)))
        .map(|(m, who)| {
            let mut v = member(who, now);
            v["layer"] = json!(m.layer);
            v["mission"] = json!(m.id);
            v
        })
        .collect();
    // The same word for the people who are being chosen by hand.
    let staged = ui
        .staging_mission_index
        .and_then(|index| s.available_missions.get(index))
        .filter(|m| Some(*m) == ui.staged_offer.as_ref())
        .map(|order| advice(d, &aim, order, &ui.staged_squad))
        .unwrap_or_default();
    let suggest = suggest(d, ui, &aim);
    let mut goal = aim.view;
    goal["earn"] = json!(earn);
    goal["night"] = json!(night);
    goal["trips"] = json!(trips(d, aim.cost, earn, plans));
    json!({"layers":layers,"mercs":mercs,"missing":missing,"now":now.as_secs(),"recruits":recruits,"missions":missions,"orders":orders,
        "gateway":p.gateway_opened,"goal":goal,"advice":staged,"suggest":suggest,"cores":cores(),"rise":rise(d),
        "beyond":deep::narratives::layer_narrative(GATEWAY_LAYER, &MissionType::GatewayExpedition)})
}

/// The whole way down, for the evening after the last seal. Quest keeps the dates
/// with its achievements, and counts squads and losses for good.
pub(crate) fn chronicle(d: &DeepState, a: &Achievements) -> Value {
    use quest::achievements::AchievementId;
    let when = |id: AchievementId| a.unlocked.get(&id).map(|found| found.unlocked_at);
    let since = when(AchievementId::TheDeepDiscovered).unwrap_or_default();
    let day = |id| when(id).map_or(0, |at| (at - since).max(0) / 86_400 + 1);
    let cores: Vec<_> = ALL_POWER_CORES
        .iter()
        .map(|core| {
            let day = day(core.achievement_id);
            json!({"name":core.name,"layer":core.required_layer,"day":day})
        })
        .collect();
    let s = &d.session;
    json!({"since":since,"cores":cores,"gatewayDay":day(AchievementId::GatewayOpened),
        "squads":a.total_deep_missions_completed.max(s.total_missions_completed.into()),
        "marks":s.total_marks_earned,"lost":s.total_mercs_lost})
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;
    use crate::Session;
    use quest::deep::{MissionResult, MissionStatus};
    use rand::{rngs::StdRng, SeedableRng};
    use std::collections::BTreeSet;

    const ACTIVE: usize = 1;
    const DEPLOY: usize = 2;
    const ROSTER: usize = 3;
    const RECRUIT: usize = 4;

    /// A rank 5 company of twelve that has cleared every layer above `front`
    /// and built one thing on each. Quest draws its board and its recruits.
    pub(crate) fn company(front: u32) -> Session {
        const GRADES: [MercQuality; 4] = [
            MercQuality::Common,
            MercQuality::Uncommon,
            MercQuality::Rare,
            MercQuality::Elite,
        ];
        let mut rng = StdRng::seed_from_u64(front.into());
        let mut s = Session::new();
        let d = &mut s.deep;
        d.persistent.guild_rank = GuildRank::MAX;
        deep::complete_discovery(d, &mut rng);
        for (i, grade) in GRADES.into_iter().cycle().take(9).enumerate() {
            let class = MercArchetype::ALL[i % MercArchetype::ALL.len()];
            let id = d.persistent.next_merc_id();
            let mut hand = deep::generate_mercenary(id, class, grade, &mut rng);
            hand.level = 150 + i as u32;
            hand.missions_completed = 99;
            d.session.roster.insert(id, hand);
        }
        for layer in 1..front {
            deep::mark_layer_cleared(&mut d.persistent, layer);
            let record = d.persistent.layer_record_mut(layer);
            let infra = Infrastructure::ALL[layer as usize % Infrastructure::ALL.len()];
            deep::build_infrastructure(record, infra).unwrap();
        }
        d.session.warband_marks = 100_000;
        d.session.available_missions = deep::generate_mission_pool(&d.persistent, &[], &mut rng);
        s
    }

    /// Press a key, or click as the viewport does, and return The Deep.
    pub(crate) fn press(s: &mut Session, key: &str) -> Value {
        s.input(key);
        s.render(Vec::new());
        let mut frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
        frame["panel"]["deep"].take()
    }

    /// Click what stands at `row` while its tab is open.
    fn point(s: &mut Session, tab: usize, row: &Value) -> Value {
        press(s, &format!("QuestPick:tabs:0,{tab}"));
        press(s, &format!("QuestPick:crew:{row},0"))
    }

    fn list<'a>(deep: &'a Value, name: &str) -> &'a Vec<Value> {
        deep["world"][name].as_array().unwrap()
    }

    fn ids(list: &[Value]) -> BTreeSet<u64> {
        list.iter().map(|v| v["id"].as_u64().unwrap()).collect()
    }

    /// Open Quest's squad screen on the order at `row` and choose the strongest.
    fn muster(s: &mut Session, row: &Value, hands: usize) -> Value {
        point(s, DEPLOY, row);
        let mut squad = press(s, "Enter");
        assert_eq!(squad["mode"], "Squad", "{}", squad["flash"]);
        let ready = squad["rows"].as_array().unwrap();
        let mut order: Vec<_> = (0..ready.len()).collect();
        order.sort_by_key(|&i| Reverse(ready[i]["power"].as_u64()));
        for hand in order.into_iter().take(hands) {
            squad = press(s, &format!("QuestPick:crew:{hand},0:SpaceBar"));
        }
        squad
    }

    pub(crate) fn launch(s: &mut Session, row: &Value, hands: usize) -> Value {
        muster(s, row, hands);
        let sent = press(s, "Enter");
        assert_eq!(sent["mode"], "Active", "{}", sent["flash"]);
        sent
    }

    /// End the last mission with Quest's own dice, as often as it takes.
    fn finish(s: &mut Session, wanted: fn(&MissionResult) -> bool) -> Value {
        let mut rng = StdRng::seed_from_u64(7);
        let before = s.deep.clone();
        for _ in 0..4096 {
            let mut d = before.clone();
            let mut m = d.session.active_missions.pop().unwrap();
            let length = m.ends_at - m.started_at;
            m.ends_at = UtcTime::now() - SignedDuration::from_secs(1);
            m.started_at = m.ends_at - length;
            let end = m.ends_at;
            deep::resolve_mission(&mut m, &mut d.session, &mut d.persistent, end, &mut rng);
            if wanted(m.result.as_ref().unwrap()) {
                d.session.pending_results.push(m);
                deep::maybe_refresh_mission_pool(&mut d.session, &d.persistent, end, &mut rng);
                s.deep = d;
                return press(s, "Other");
            }
        }
        panic!("Quest never rolled that result");
    }

    fn won(result: &MissionResult) -> bool {
        result.outcome == MissionOutcome::Success && result.lost_mercs.is_empty()
    }

    #[test]
    fn a_click_on_anything_in_the_world_reaches_it_in_its_own_tab() {
        let mut s = company(9);
        press(&mut s, "Text:d");
        for kind in ["RCN", "BLD", "BRK"] {
            let deep = press(&mut s, "Other");
            let order = list(&deep, "orders").iter().find(|o| o["kind"] == kind);
            launch(&mut s, &order.unwrap()["row"], 2);
        }
        // The latest and longest one asks a question, so Quest lists it first.
        let mission = s.deep.session.active_missions.last_mut().unwrap();
        let mut rng = StdRng::seed_from_u64(9);
        mission.events =
            deep::generate_mission_events(mission.mission_type, 9, MercArchetype::ALL, &mut rng);
        mission.events.truncate(1);
        mission.pending_event_index = 1;
        mission.status = MissionStatus::EventPending;
        let asking = mission.id;

        let deep = press(&mut s, "Other");
        let launched: Vec<_> = s
            .deep
            .session
            .active_missions
            .iter()
            .map(|m| m.id)
            .collect();
        let listed: Vec<_> = list(&deep, "missions")
            .iter()
            .map(|m| m["id"].clone())
            .collect();
        assert_ne!(json!(launched), json!(listed));
        for (name, tab, shared) in [
            (
                "missions",
                ACTIVE,
                &["id", "name", "kind", "layer", "event"][..],
            ),
            ("orders", DEPLOY, &["name", "kind", "layer"]),
            (
                "mercs",
                ROSTER,
                &[
                    "id",
                    "name",
                    "archetype",
                    "quality",
                    "color",
                    "power",
                    "level",
                ],
            ),
            (
                "recruits",
                RECRUIT,
                &["id", "name", "archetype", "quality", "color", "power"],
            ),
        ] {
            let things = list(&deep, name);
            assert!(things.len() > 2, "{name} needs a choice to test");
            for thing in things.iter().chain(things.iter().rev()) {
                let shown = point(&mut s, tab, &thing["row"]);
                assert_eq!(shown["selected"], thing["row"], "{name}");
                assert_eq!(
                    shown["rows"].as_array().unwrap().len(),
                    things.len(),
                    "{name}"
                );
                for field in shared {
                    assert_eq!(shown["detail"][field], thing[field], "{name} {field}");
                }
                let row = &shown["rows"][shown["selected"].as_u64().unwrap() as usize];
                match name {
                    "mercs" => assert_eq!(row["promotable"], thing["promotable"]),
                    "recruits" => assert_eq!(row["cost"], thing["cost"]),
                    _ => {}
                }
            }
        }

        // The key that follows a click acts on the same one.
        let first = &list(&deep, "missions")[0];
        point(&mut s, ACTIVE, &first["row"]);
        let asked = press(&mut s, "Enter");
        assert_eq!(asked["modal"]["kind"], "Event");
        assert_eq!(asked["modal"]["id"], asking);
        press(&mut s, "Escape");
        let order = list(&deep, "orders").last().unwrap();
        point(&mut s, DEPLOY, &order["row"]);
        let chosen = press(&mut s, "Enter");
        assert_eq!(chosen["mode"], "Squad");
        assert_eq!(chosen["detail"]["name"], order["name"]);
        assert_eq!(chosen["detail"]["layer"], order["layer"]);
        press(&mut s, "Escape");
        let better = list(&deep, "mercs")
            .iter()
            .rfind(|m| m["promotable"] == true);
        point(&mut s, ROSTER, &better.unwrap()["row"]);
        let offer = press(&mut s, "Text:p");
        assert_eq!(offer["modal"]["kind"], "Promotion");
        assert_eq!(offer["modal"]["id"], better.unwrap()["id"]);
        press(&mut s, "Escape");
        let recruit = &list(&deep, "recruits")[1];
        point(&mut s, RECRUIT, &recruit["row"]);
        let hired = press(&mut s, "Enter");
        let new = &ids(list(&hired, "mercs")) - &ids(list(&deep, "mercs"));
        let new = list(&hired, "mercs")
            .iter()
            .find(|m| new.contains(&m["id"].as_u64().unwrap()));
        assert_eq!(new.unwrap()["name"], recruit["name"]);
        assert_eq!(
            list(&hired, "recruits").len(),
            list(&deep, "recruits").len() - 1
        );
    }

    #[test]
    fn the_company_stays_in_sight_when_a_question_outlives_its_mission() {
        let mut s = company(9);
        let deep = press(&mut s, "Text:d");
        let row = list(&deep, "orders").iter().find(|o| o["kind"] == "RCN");
        launch(&mut s, &row.unwrap()["row"], 1);
        let m = &mut s.deep.session.active_missions[0];
        let (now, half) = (
            UtcTime::now(),
            SignedDuration::from_secs((m.ends_at - m.started_at).as_secs() * 3 / 5),
        );
        (m.started_at, m.ends_at) = (now - half, m.ends_at - half);
        let mut rng = StdRng::seed_from_u64(5);
        m.events =
            deep::generate_mission_events(m.mission_type, m.layer, MercArchetype::ALL, &mut rng);
        deep::tick_mission_events(m, MercArchetype::ALL, now, &mut rng);
        assert!(m.has_pending_event());
        let asked = press(&mut s, "Enter");
        assert_eq!(
            (&asked["modal"]["kind"], &asked["lapsed"]),
            (&json!("Event"), &json!(false))
        );
        let told = finish(&mut s, |_| true);
        assert_eq!(
            (&told["modal"]["kind"], &told["lapsed"]),
            (&json!("Report"), &json!(false))
        );
        let after = press(&mut s, "Enter");
        assert_eq!(
            (&after["modal"], &after["lapsed"]),
            (&Value::Null, &json!(true))
        );
        // The key that closes the question does nothing else.
        let after = press(&mut s, "Escape");
        assert_eq!(
            (&after["mode"], &after["lapsed"]),
            (&json!("Active"), &json!(false))
        );
    }

    #[test]
    fn everyone_on_a_mission_points_at_it() {
        let mut s = company(9);
        press(&mut s, "Text:d");
        let hurt = s.deep.session.roster.values_mut().next().unwrap();
        let mut rng = StdRng::seed_from_u64(4);
        deep::injure_merc(
            hurt,
            deep::InjurySeverity::Moderate,
            UtcTime::now(),
            &mut rng,
        );
        let hurt = hurt.id;
        for hands in 2..5 {
            launch(&mut s, &json!(0), hands);
        }
        let deep = press(&mut s, "Other");
        let missions = list(&deep, "missions");
        assert_eq!(missions.len(), 3);
        let mut away = 0;
        for merc in list(&deep, "mercs") {
            let sent = missions.iter().find(|m| m["id"] == merc["mission"]);
            let named = |m: &&Value| m["squad"].as_array().unwrap().contains(&merc["id"]);
            assert_eq!(
                sent.map(|m| &m["id"]),
                missions.iter().find(named).map(|m| &m["id"])
            );
            let status = match sent {
                Some(_) => "Deployed",
                None if merc["id"] == hurt => "Injured",
                None => "Ready",
            };
            assert_eq!(merc["status"], status);
            assert_eq!(merc["wait"] != "", status == "Injured");
            away += usize::from(sent.is_some());
        }
        assert_eq!(away, 2 + 3 + 4);
        for mission in missions {
            let shown = point(&mut s, ACTIVE, &mission["row"]);
            let crew: Vec<_> = shown["detail"]["rows"].as_array().unwrap().iter().collect();
            let crew: Vec<_> = crew.into_iter().map(|m| m["id"].clone()).collect();
            assert_eq!(json!(crew), mission["squad"]);
        }
    }

    #[test]
    fn the_lost_leave_the_camp_at_once() {
        let mut s = company(9);
        let deep = press(&mut s, "Text:d");
        // One person against a seal that needs five.
        let weakest = |m: &&Mercenary| (m.level, m.id);
        let alone = s
            .deep
            .session
            .roster
            .values()
            .min_by_key(weakest)
            .unwrap()
            .id;
        let ready: Vec<_> = roster(&s.deep).map(|m| m.id).collect();
        let place = ready.iter().position(|id| *id == alone).unwrap();
        point(&mut s, DEPLOY, &deep["world"]["goal"]["row"]);
        press(&mut s, "Enter");
        press(&mut s, &format!("QuestPick:crew:{place},0:SpaceBar"));
        press(&mut s, "Enter");
        let told = finish(&mut s, |result| !result.lost_mercs.is_empty());

        // The report still names them, and it comes before every other mission.
        assert_eq!(told["modal"]["kind"], "Report");
        assert_eq!(told["modal"]["rows"][0]["id"], alone);
        let first = &list(&told, "missions")[0];
        assert_eq!(first["id"], told["modal"]["id"]);
        assert_eq!(first["squad"], json!([alone]));
        assert_eq!(
            (&first["fill"], &first["remaining"]),
            (&json!(1.), &json!(0))
        );
        // Until it is read, they still belong to the squad that is on its way up.
        let missing = &list(&told, "missing")[0];
        assert_eq!(
            (&missing["id"], &missing["layer"]),
            (&json!(alone), &json!(9))
        );
        assert_eq!(told["world"]["chronicle"]["lost"], 1);
        let read = press(&mut s, "Enter");
        assert_eq!(read["world"]["missing"], json!([]));
        for deep in [told, read] {
            let mercs = list(&deep, "mercs");
            assert!(!ids(mercs).contains(&alone));
            assert_eq!(mercs.len(), ready.len() - 1);
            assert_eq!(deep["rosterCount"], mercs.len());
        }
        let deep = press(&mut s, "Other");
        for merc in list(&deep, "mercs") {
            assert_eq!(
                point(&mut s, ROSTER, &merc["row"])["detail"]["id"],
                merc["id"]
            );
        }
    }

    #[test]
    fn buildings_keep_the_order_that_unreal_counts_in() {
        // Descent.cpp turns the name of a job into a place in `built`.
        let names = ["Outpost", "Supply Cache", "Watchtower", "Bridge"];
        assert!(Infrastructure::ALL
            .iter()
            .map(|i| i.display_name())
            .eq(names));
        let mut s = company(30);
        let deep = press(&mut s, "Text:d");
        let layers = list(&deep, "layers");
        assert_eq!(layers.len(), 29);
        for (i, layer) in layers.iter().enumerate() {
            assert_eq!(layer["layer"], i + 1);
            assert_eq!(
                (&layer["cleared"], &layer["frontier"]),
                (&json!(true), &json!(false))
            );
            let built: Vec<_> = (0..names.len())
                .map(|n| n == (i + 1) % names.len())
                .collect();
            assert_eq!(layer["built"], json!(built));
        }
        // A finished job sets the light that its name points at.
        let orders = list(&deep, "orders");
        let order = orders.iter().find(|o| o["kind"] == "BLD").unwrap();
        let place = names.iter().position(|n| order["build"] == *n).unwrap();
        let at = order["layer"].as_u64().unwrap() as usize - 1;
        assert_eq!(layers[at]["built"][place], false);
        let sent = launch(&mut s, &order["row"], 5);
        assert_eq!(list(&sent, "missions")[0]["build"], order["build"]);
        let done = finish(&mut s, won);
        assert_eq!(list(&done, "layers")[at]["built"][place], true);
        assert!(orders
            .iter()
            .all(|o| (o["kind"] == "BLD") == (o["build"] != "")));
    }

    /// Read the goal, and hold it to the board, the squad screen and the shaft.
    fn goal_of(s: &mut Session, kind: &str, layer: u32) -> Value {
        let deep = press(s, "Other");
        let goal = deep["world"]["goal"].clone();
        assert_eq!(
            (&goal["kind"], &goal["layer"]),
            (&json!(kind), &json!(layer))
        );
        assert_eq!(goal["underWay"], false);
        let order = &list(&deep, "orders")[goal["row"].as_u64().unwrap() as usize];
        assert_eq!(
            (&order["kind"], &order["layer"]),
            (&json!(kind), &json!(layer))
        );
        let shown = point(s, DEPLOY, &goal["row"]);
        assert_eq!(shown["detail"]["minimum"], goal["need"]);
        let offered = &shown["rows"][goal["row"].as_u64().unwrap() as usize];
        assert_eq!(offered["cost"], goal["cost"]);
        // Quest leaves the sixth at home.
        let ready = muster(s, &goal["row"], SQUAD + 1);
        let sent = ready["detail"]["rows"].as_array().unwrap().len();
        assert_eq!(sent, SQUAD);
        assert_eq!(ready["detail"]["power"], goal["power"]);
        press(s, "Escape");
        goal
    }

    #[test]
    fn the_goal_is_the_seal_that_quest_pins_to_its_board() {
        for front in [1, 2, 5, 18, 29] {
            let mut s = company(front);
            press(&mut s, "Text:d");
            let goal = goal_of(&mut s, "BRK", front);
            // Another job on the same layer is not the way down.
            let deep = press(&mut s, "Other");
            let side = list(&deep, "orders").iter().find(|o| o["kind"] == "RCN");
            let sent = launch(&mut s, &side.unwrap()["row"], 1);
            assert_eq!(sent["world"]["goal"]["underWay"], false);
            let row = sent["world"]["goal"]["row"].clone();
            let sent = launch(&mut s, &row, 5);
            let now = &sent["world"]["goal"];
            assert_eq!(
                (&now["kind"], &now["layer"]),
                (&goal["kind"], &goal["layer"])
            );
            assert_eq!(now["underWay"], true);
            assert!(now["power"].as_u64() < goal["power"].as_u64());
            let done = finish(&mut s, won);
            let next = &done["world"]["goal"];
            assert_eq!(
                (&next["layer"], &next["underWay"]),
                (&json!(front + 1), &json!(false))
            );
        }
    }

    #[test]
    fn opening_the_gateway_clears_the_last_seal() {
        let mut s = company(GATEWAY_LAYER);
        assert_eq!(press(&mut s, "Text:d")["world"]["gateway"], false);
        let goal = goal_of(&mut s, "GAT", GATEWAY_LAYER);
        let sent = launch(&mut s, &goal["row"], 5);
        assert_eq!(sent["world"]["goal"]["kind"], "GAT");
        assert_eq!(sent["world"]["goal"]["underWay"], true);
        let done = finish(&mut s, won);
        assert_eq!(done["world"]["gateway"], true);
        assert_eq!(done["deepest"], GATEWAY_LAYER);
        assert_eq!(done["world"]["missions"][0]["opens"], true);
        assert!(!list(&done, "orders")
            .iter()
            .any(|m| m["kind"] == "BRK" && m["layer"] == GATEWAY_LAYER));
        press(&mut s, "Enter");
        // Quest has no last layer. It goes on asking for the next seal.
        goal_of(&mut s, "BRK", GATEWAY_LAYER + 1);
    }

    #[test]
    fn a_strong_company_that_is_out_is_told_to_wait_not_to_train() {
        let mut s = company(12);
        press(&mut s, "Text:d");
        let home = press(&mut s, "Other")["world"]["goal"].clone();
        assert_eq!(home["wait"], 0);
        assert!(home["later"].as_u64() >= home["need"].as_u64());
        // Nobody is left at the fire, but all of them come back.
        while press(&mut s, "Other")["ready"].as_u64() > Some(0) {
            let deep = press(&mut s, "Other");
            let safe = list(&deep, "orders").iter().find(|o| o["safe"] == true);
            launch(&mut s, &safe.unwrap()["row"], SQUAD);
        }
        let deep = press(&mut s, "Other");
        let goal = &deep["world"]["goal"];
        assert_eq!(goal["power"], 0);
        assert!(goal["later"].as_u64() >= goal["need"].as_u64());
        let wait = goal["wait"].as_u64().unwrap();
        let last = list(&deep, "missions").iter();
        let last = last.map(|m| m["remaining"].as_u64().unwrap()).max();
        assert!(wait > 0 && wait <= last.unwrap() + 1);
        // Work until then is fine, as long as it ends by then.
        if let Some(row) = goal["earn"].as_u64() {
            let duration = list(&deep, "orders")[row as usize]["duration"]
                .as_u64()
                .unwrap();
            assert!(duration <= wait);
        }

        // Only a company that is too weak with everybody at home has to train.
        for hand in s.deep.session.roster.values_mut() {
            hand.level = 1;
        }
        let goal = press(&mut s, "Other")["world"]["goal"].clone();
        assert!(goal["wait"].is_null());
        assert!(goal["later"].as_u64() < goal["need"].as_u64());
    }

    #[test]
    fn an_order_that_somebody_carries_out_already_says_so() {
        let mut s = company(12);
        let deep = press(&mut s, "Text:d");
        let seal = deep["world"]["goal"]["row"].clone();
        assert!(list(&deep, "orders").iter().all(|o| o["underWay"] == false));
        launch(&mut s, &seal, 5);
        let deep = press(&mut s, "Other");
        let twice: Vec<_> = list(&deep, "orders")
            .iter()
            .filter(|o| o["underWay"] == true)
            .map(|o| (&o["kind"], &o["layer"]))
            .collect();
        assert_eq!(twice, [(&json!("BRK"), &json!(12))]);
    }

    #[test]
    fn an_order_shows_the_odds_that_quest_shows_for_the_same_people() {
        for (front, hands) in [(12, 9), (28, 2)] {
            let mut s = company(front);
            press(&mut s, "Text:d");
            for hand in s.deep.session.roster.values_mut().skip(hands) {
                hand.level = 1;
            }
            let deep = press(&mut s, "Other");
            for order in list(&deep, "orders") {
                point(&mut s, DEPLOY, &order["row"]);
                press(&mut s, "Enter");
                let squad = follow(&mut s);
                let lines = squad["detail"]["lines"].as_array().unwrap();
                let shown = lines.iter().find(|l| l["label"] == "Forecast").unwrap();
                assert_eq!(shown["value"], order["forecast"]);
                assert_eq!(shown["color"], order["forecastColor"]);
                assert_eq!(squad["detail"]["duration"], order["duration"]);
                assert_eq!(squad["detail"]["power"], order["power"]);
                press(&mut s, "Escape");
            }
        }
    }

    /// Follow the suggestion with the keys that Unreal sends.
    fn follow(s: &mut Session) -> Value {
        let deep = press(s, "Other");
        for row in list(&deep, "suggest") {
            press(s, &format!("QuestPick:crew:{row},0:SpaceBar"));
        }
        let deep = press(s, "Other");
        assert!(
            list(&deep, "suggest").is_empty(),
            "it asks for nothing more"
        );
        deep
    }

    #[test]
    fn six_seals_hide_what_quest_says_they_hide() {
        let mut s = company(3);
        let deep = press(&mut s, "Text:d");
        let cores = list(&deep, "cores").clone();
        assert_eq!(cores.len(), ALL_POWER_CORES.len());
        launch(&mut s, &deep["world"]["goal"]["row"], 5);
        let told = finish(&mut s, won);
        let prizes = told["modal"]["lines"].to_string();
        for part in ["income", "firstZone", "lastZone"] {
            assert!(prizes.contains(&cores[0][part].to_string()), "{prizes}");
        }
        press(&mut s, "Enter");
        // An ordinary seal has nothing behind it but the next layer.
        assert!(prizes.contains("Layer 4 is open"), "{prizes}");
        let deep = press(&mut s, "Other");
        launch(&mut s, &deep["world"]["goal"]["row"], 5);
        let told = finish(&mut s, won);
        let prizes = told["modal"]["lines"].to_string();
        assert!(prizes.contains("Layer 5 is open"), "{prizes}");
        // It is also the end of the work two layers further up.
        assert!(prizes.contains("Too far up for new orders"), "{prizes}");
        assert_eq!(told["modal"]["lines"].as_array().unwrap().len(), 3);
        assert!(prizes.contains("Familiarity"));
    }

    #[test]
    fn the_road_hears_that_there_is_news_but_not_what_it_is() {
        let road = |s: &mut Session| {
            s.render(Vec::new());
            let frame: Value = serde_json::from_slice(s.frame.as_bytes()).unwrap();
            assert!(frame["panel"].is_null());
            frame["journal"]["deep"]["call"].clone()
        };
        for (front, word) in [(3, "layer 3"), (4, ""), (GATEWAY_LAYER, "Gateway")] {
            let mut s = company(front);
            s.ui.overlay = quest::input::GameOverlay::None;
            assert!(road(&mut s).is_null());
            let deep = press(&mut s, "Text:d");
            launch(&mut s, &deep["world"]["goal"]["row"], 5);
            press(&mut s, "Escape");
            assert!(road(&mut s).is_null(), "they are still below");
            let before = s.deep.clone();
            finish(&mut s, |r| r.outcome != MissionOutcome::Success);
            assert!(road(&mut s).is_null(), "a setback has no scene");
            s.deep = before;
            finish(&mut s, won);
            let call = road(&mut s);
            assert_eq!(call.is_null(), word.is_empty());
            if !word.is_empty() {
                let said = call.to_string();
                assert!(said.contains(word), "{said}");
                for core in cores() {
                    let name = core["headline"].as_str().unwrap();
                    assert!(!said.to_uppercase().contains(name), "{said}");
                }
                // The Deep opens on the report that belongs to it.
                let told = press(&mut s, "Text:d");
                assert_eq!(told["modal"]["kind"], "Report");
                press(&mut s, "Enter");
                press(&mut s, "Escape");
                assert!(road(&mut s).is_null());
            }
        }
    }

    #[test]
    fn a_broken_seal_is_no_longer_an_order() {
        for front in 13..19 {
            let mut s = company(front);
            let deep = press(&mut s, "Text:d");
            launch(&mut s, &deep["world"]["goal"]["row"], 5);
            let order = deep::narratives::layer_narrative(front, &MissionType::Breakthrough);
            let told = finish(&mut s, won);
            assert_ne!(told["modal"]["body"], order);
            assert_ne!(told["modal"]["body"], "");
        }
    }

    #[test]
    fn a_seal_that_holds_is_not_told_as_a_broken_one() {
        let mut s = company(17);
        let deep = press(&mut s, "Text:d");
        launch(&mut s, &deep["world"]["goal"]["row"], 5);
        let before = s.deep.clone();
        let mut told = BTreeSet::new();
        for outcome in [
            |r: &MissionResult| r.outcome == MissionOutcome::Success,
            |r: &MissionResult| r.outcome == MissionOutcome::PartialSuccess,
        ] {
            s.deep = before.clone();
            let report = finish(&mut s, outcome)["modal"].take();
            told.insert(report["body"].as_str().unwrap().to_owned());
        }
        assert_eq!(told.len(), 2, "{told:?}");
        assert!(
            told.iter().any(|body| body.contains("next try")),
            "{told:?}"
        );
    }

    #[test]
    fn two_people_with_one_first_name_are_told_apart() {
        let mut s = company(6);
        let roster = &mut s.deep.session.roster;
        let mut ids: Vec<_> = roster.keys().copied().collect();
        ids.sort_unstable();
        for id in &ids {
            roster.get_mut(id).unwrap().name = format!("Nils the {id}th");
        }
        roster.get_mut(&ids[0]).unwrap().name = "Odda Shieldborn".into();
        roster.get_mut(&ids[1]).unwrap().name = "Maren Duskwalker".into();
        roster.get_mut(&ids[2]).unwrap().name = "Maren the Careful".into();
        assert_eq!(
            names(&s.deep, &ids[..3]),
            ["Odda", "Maren Duskwalker", "Maren the Careful"]
        );
        s.deep.session.roster.remove(&ids[2]).unwrap();
        assert_eq!(names(&s.deep, &ids[..2]), ["Odda", "Maren"]);
    }

    #[test]
    fn a_setback_says_what_was_missing() {
        let mut s = company(6);
        for merc in s.deep.session.roster.values_mut() {
            merc.level = 1;
            // One mission away from the next level.
            merc.missions_completed = Mercenary::missions_to_next_level(1) - 1;
        }
        let deep = press(&mut s, "Text:d");
        launch(&mut s, &deep["world"]["goal"]["row"], 1);
        let sent = s.deep.session.active_missions[0].squad[0];
        let power = s.deep.session.find_merc(sent).unwrap().effective_power();
        let at_launch = strength(&s.deep, &s.deep.session.active_missions[0]);
        // The trip taught them something, which is no part of what they brought.
        let told = finish(&mut s, |r| {
            r.outcome == MissionOutcome::Failure && !r.merc_level_ups.is_empty()
        });
        assert!(s.deep.session.find_merc(sent).unwrap().effective_power() > power);
        let lines = told["modal"]["lines"].to_string();
        let need = &deep["world"]["goal"]["need"];
        assert!(lines.contains(&format!("{at_launch} of {need}")), "{lines}");
        assert!(lines.contains("still holds"), "{lines}");
    }

    #[test]
    fn a_squad_that_comes_too_late_opens_nothing() {
        for (front, kind) in [(6, "BRK"), (GATEWAY_LAYER, "GAT")] {
            let mut s = company(front);
            for merc in s.deep.session.roster.values_mut() {
                merc.level = 1;
            }
            let deep = press(&mut s, "Text:d");
            assert_eq!(deep["world"]["goal"]["kind"], kind);
            launch(&mut s, &deep["world"]["goal"]["row"], 1);
            // The other squad was faster.
            if kind == "BRK" {
                deep::mark_layer_cleared(&mut s.deep.persistent, front);
            } else {
                s.deep.persistent.gateway_opened = true;
            }
            let told = finish(&mut s, |r| r.outcome == MissionOutcome::Failure);
            assert_eq!(told["modal"]["badge"], "Failure");
            let lines = told["modal"]["lines"].to_string();
            for news in ["is open", "The Loom", "still holds", "Guild rank"] {
                assert!(!lines.contains(news), "{lines}");
            }
            assert_eq!(kind == "BRK", lines.contains("Another squad"), "{lines}");
        }
    }

    #[test]
    fn an_estimate_counts_what_the_company_has_built_and_learned() {
        let mut s = company(9);
        press(&mut s, "Text:d");
        let estimate = |s: &mut Session| {
            let deep = press(s, "Other");
            let order = list(&deep, "orders")
                .iter()
                .find(|o| o["kind"] == "SUP" && o["layer"] != 9);
            let order = order.unwrap().clone();
            let shown = point(s, DEPLOY, &order["row"]);
            let lines = shown["detail"]["lines"].as_array().unwrap().clone();
            let marks = lines.iter().find(|l| l["label"] == "Est. marks").unwrap();
            let layer = order["layer"].as_u64().unwrap() as u32;
            let ends: Vec<u32> = marks["value"]
                .as_str()
                .unwrap()
                .split('–')
                .map(|n| n.parse().unwrap())
                .collect();
            (layer, ends[0], ends[1])
        };
        let (layer, low, high) = estimate(&mut s);
        let record = s.deep.persistent.layer_record_mut(layer);
        record.familiarity = 100;
        deep::build_infrastructure(record, Infrastructure::SupplyCache).unwrap();
        let (_, better, best) = estimate(&mut s);
        assert!(better > high, "{low}–{high}, then {better}–{best}");
        // Quest pays what the card promised.
        let deep = press(&mut s, "Other");
        let order = list(&deep, "orders")
            .iter()
            .find(|o| o["kind"] == "SUP" && o["layer"] != 9);
        point(&mut s, DEPLOY, &order.unwrap()["row"]);
        press(&mut s, "Enter");
        follow(&mut s);
        press(&mut s, "Enter");
        finish(&mut s, won);
        let paid = s.deep.session.pending_results[0].result.as_ref();
        assert!((better..=best).contains(&paid.unwrap().marks_earned));
    }

    #[test]
    fn a_cache_promises_what_quest_pays() {
        let mut s = company(5);
        press(&mut s, "Text:d");
        let detail = press(&mut s, "QuestPick:crew:3,0")["detail"].clone();
        let cache = detail["lines"]
            .as_array()
            .unwrap()
            .iter()
            .find(|l| l["label"] == "Supply Cache")
            .unwrap();
        assert_eq!(
            cache["value"],
            texts::building_effect(Infrastructure::SupplyCache)
        );
        assert!(cache["value"].as_str().unwrap().contains("+75%"));
    }

    #[test]
    fn whoever_cannot_be_promoted_knows_why() {
        let mut s = company(4);
        press(&mut s, "Text:d");
        let deep = press(&mut s, &format!("QuestPick:tabs:0,{ROSTER}"));
        for row in deep["rows"].as_array().unwrap() {
            assert_eq!(row["needs"] == "", row["promotable"] == true, "{row}");
            // The button says the price that Quest takes.
            let merc = s.deep.session.find_merc(row["id"].as_u64().unwrap());
            let merc = merc.unwrap();
            let fee = merc
                .quality
                .next()
                .map(|to| deep::promotion_cost(merc.id, to));
            assert_eq!(row["cost"], json!(fee.unwrap_or_default()));
        }
    }

    #[test]
    fn a_report_says_what_the_company_learned_about_the_layer() {
        let told = |known: u8| {
            let mut s = company(5);
            let deep = press(&mut s, "Text:d");
            let run = list(&deep, "orders").iter().find(|o| o["kind"] == "SUP");
            let run = run.unwrap().clone();
            let layer = run["layer"].as_u64().unwrap() as u32;
            s.deep.persistent.layer_record_mut(layer).familiarity = known;
            launch(&mut s, &run["row"], 1);
            let told = finish(&mut s, |_| true);
            let said = lines(&told).into_iter().find(|l| l.0 == "Familiarity");
            (
                said.map(|l| l.1),
                s.deep.persistent.layer_record(layer).unwrap().familiarity,
            )
        };
        for known in [30, 48, 99, 100] {
            let (said, now) = told(known);
            let level = FamiliarityLevel::from_familiarity(now);
            assert_eq!(
                said.unwrap(),
                format!("{now}%  ·  {}", level.display_name())
            );
        }
    }

    #[test]
    fn a_watchtower_tells_how_much_it_shows() {
        for known in [10, 30, 57, 95] {
            let mut s = company(5);
            press(&mut s, "Text:d");
            let run = s.deep.session.available_missions.iter().position(
                |m| matches!(m.mission_type, MissionType::Construction(i) if i == Infrastructure::Watchtower),
            );
            let run = run.expect("a Watchtower can be built");
            let layer = s.deep.session.available_missions[run].layer;
            s.deep.persistent.layer_record_mut(layer).familiarity = known;
            let card = point(&mut s, DEPLOY, &json!(run));
            let effect =
                texts::building_offer(&s.deep.persistent, Infrastructure::Watchtower, layer);
            assert!(card["detail"]["lines"].to_string().contains(&effect));
            launch(&mut s, &json!(run), 1);
            let told = finish(&mut s, |_| true);
            let now = s.deep.persistent.layer_record(layer).unwrap().familiarity;
            assert_eq!(now, (known + 45).min(100));
            let said = lines(&told).into_iter().find(|l| l.0 == "Familiarity");
            assert!(said.unwrap().1.starts_with(&format!("{now}%")));
        }
    }

    #[test]
    fn a_layer_tells_the_time_of_the_orders_that_wait() {
        let mut s = company(5);
        let deep = press(&mut s, "Text:d");
        let run = list(&deep, "orders").iter().find(|o| o["kind"] == "SUP");
        let run = run.unwrap().clone();
        let layer = run["layer"].as_u64().unwrap() as u32;
        let page = |s: &mut Session| {
            press(s, &format!("QuestPick:tabs:0,{}", 0));
            press(s, &format!("QuestPick:crew:{},0", layer - 1))["detail"].clone()
        };
        s.deep.persistent.layer_record_mut(layer).familiarity = 100;
        let shown = page(&mut s);
        let row = run["row"].as_u64().unwrap() as usize;
        let order = &s.deep.session.available_missions[row];
        let waits = deep::offer_duration_secs(order, &s.deep.persistent);
        assert!(waits < order.duration_secs);
        let time = format_hours(waits);
        assert!(shown["lines"]
            .as_array()
            .unwrap()
            .iter()
            .any(|l| l["label"] == "Supply Run" && l["value"].as_str().unwrap().contains(&time)));
        let board = point(&mut s, DEPLOY, &run["row"]);
        assert!(board["detail"]["duration"].as_u64().unwrap() <= waits);
        assert_eq!(
            board["detail"]["duration"],
            board["world"]["orders"][row]["duration"]
        );
    }

    #[test]
    fn the_next_rank_says_what_it_gives() {
        let mut s = company(9);
        assert!(press(&mut s, "Text:d")["world"]["rise"].is_null());
        s.deep.persistent.guild_rank = GuildRank(2);
        let deep = press(&mut s, &format!("QuestPick:tabs:0,{ROSTER}"));
        let rise = deep["world"]["rise"].clone();
        assert_eq!(rise["promotes"], "Rare");
        let deep = press(&mut s, "Text:g");
        assert_eq!(
            (&deep["rank"], &deep["guild"]),
            (&rise["rank"], &rise["name"])
        );
        assert_eq!(
            (&deep["rosterMax"], &deep["capacity"]),
            (&rise["people"], &rise["squads"])
        );
    }

    #[test]
    fn a_poor_company_is_shown_work_that_it_can_pay_for() {
        let mut s = company(6);
        press(&mut s, "Text:d");
        for marks in [60, 400] {
            s.deep.session.warband_marks = marks;
            let deep = press(&mut s, "Other");
            let row = deep["world"]["goal"]["earn"].as_u64().unwrap() as usize;
            let order = &s.deep.session.available_missions[row];
            assert!(order.marks_cost <= marks);
            assert!(list(&deep, "orders")[row]["hourly"].as_i64().unwrap() > 0);
        }
        s.deep.session.warband_marks = 0;
        s.deep
            .session
            .available_missions
            .retain(|m| m.marks_cost > 0);
        assert!(press(&mut s, "Other")["world"]["goal"]["earn"].is_null());
    }

    #[test]
    fn a_suggested_squad_is_the_strongest_whoever_was_chosen_before() {
        let mut s = company(12);
        let deep = press(&mut s, "Text:d");
        assert!(list(&deep, "suggest").is_empty(), "nobody is being chosen");
        let goal = deep["world"]["goal"].clone();
        let people = list(&deep, "mercs").len();
        assert!(people > 2 * SQUAD);
        // Every person alone, and a full squad from either end of the list.
        let mut before: Vec<Vec<usize>> = (0..people).map(|row| vec![row]).collect();
        before.extend([(0..SQUAD).collect(), (people - SQUAD..people).collect()]);
        for rows in before {
            point(&mut s, DEPLOY, &goal["row"]);
            press(&mut s, "Enter");
            for row in rows {
                press(&mut s, &format!("QuestPick:crew:{row},0:SpaceBar"));
            }
            let squad = follow(&mut s);
            let crew = squad["detail"]["rows"].as_array().unwrap();
            assert!(squad["detail"]["power"].as_u64() >= goal["need"].as_u64());
            // Nobody who stays at the fire is stronger.
            let went = ids(crew);
            let power = |m: &&Value| m["power"].as_u64().unwrap();
            let (sent, home): (Vec<_>, Vec<_>) = list(&squad, "mercs")
                .iter()
                .partition(|m| went.contains(&m["id"].as_u64().unwrap()));
            assert!(sent.iter().map(power).min() >= home.iter().map(power).max());
            // The order itself has named the same people all along.
            let row = goal["row"].as_u64().unwrap() as usize;
            let offered = &list(&squad, "orders")[row];
            assert_eq!(ids(crew).len(), offered["crew"].as_array().unwrap().len());
            assert!(crew
                .iter()
                .all(|m| offered["crew"].as_array().unwrap().contains(&m["id"])));
            assert_eq!(offered["power"], squad["detail"]["power"]);
            press(&mut s, "Escape");
        }
    }

    #[test]
    fn safe_jobs_share_everybody_out_and_keep_the_strongest_for_last() {
        let mut s = company(12);
        let deep = press(&mut s, "Text:d");
        // While it earns for the seal, nobody has to wait for it.
        s.deep.session.warband_marks = deep["world"]["goal"]["cost"].as_u64().unwrap() as u32 - 1;
        let slots = slots(&s.deep);
        let mut last = 0;
        for squad in 1..=slots {
            let deep = press(&mut s, "Other");
            let order = list(&deep, "orders").iter().find(|o| o["kind"] == "SUP");
            point(&mut s, DEPLOY, &order.unwrap()["row"]);
            press(&mut s, "Enter");
            let ready = press(&mut s, "Other")["rows"].as_array().unwrap().len();
            let shown = follow(&mut s);
            let crew = shown["detail"]["rows"].as_array().unwrap().len();
            assert_eq!(crew, ready.div_ceil(slots + 1 - squad).min(SQUAD));
            let strongest = shown["detail"]["rows"].as_array().unwrap();
            let strongest = strongest.iter().map(|m| m["power"].as_u64().unwrap()).max();
            assert!(strongest.unwrap() >= last);
            last = strongest.unwrap();
            press(&mut s, "Enter");
        }
    }

    /// Send the two strongest away, and let them come back in so many seconds.
    fn best_two_away(s: &mut Session, secs: i64) -> Value {
        press(s, "Text:d");
        let deep = press(s, "Other");
        let safe = list(&deep, "orders").iter().find(|o| o["safe"] == true);
        launch(s, &safe.unwrap()["row"].clone(), 2);
        s.deep.session.active_missions[0].ends_at =
            UtcTime::now() + SignedDuration::from_secs(secs);
        press(s, "Other")
    }

    /// A company that can break the next seal without its two best people, but
    /// not as surely as with them.
    fn nearly_all(front: u32) -> Session {
        let mut s = company(front);
        let need = deep::mission_power_threshold(front, MissionType::Breakthrough);
        let mut hands: Vec<_> = s.deep.session.roster.values_mut().collect();
        hands.sort_by_key(|m| m.id);
        for (i, hand) in hands.into_iter().enumerate() {
            hand.level = 1;
            hand.quality = MercQuality::Common;
            hand.power = if i < 2 { need } else { need.div_ceil(4) };
        }
        s
    }

    #[test]
    fn a_seal_is_worth_the_wait_for_somebody_who_is_nearly_home() {
        for (secs, waits) in [(81, true), (40 * 3600, false)] {
            let mut s = nearly_all(12);
            let deep = best_two_away(&mut s, secs);
            let goal = &deep["world"]["goal"];
            assert!(goal["power"].as_u64() >= goal["need"].as_u64());
            assert_eq!(goal["wait"], 0, "the others could go now");
            let row = goal["row"].as_u64().unwrap() as usize;
            let said = list(&deep, "orders")[row]["advice"].as_str().unwrap();
            assert_eq!(goal["better"].is_null(), !waits);
            assert_eq!(said.starts_with("Wait 1m "), waits, "{said}");
            assert_eq!(said.ends_with("and it is 95%."), waits, "{said}");
            let out = s.deep.session.active_missions[0].squad.clone();
            let held: Vec<_> = goal["crew"].as_array().unwrap().iter().collect();
            assert_eq!(out.iter().all(|&id| held.contains(&&json!(id))), waits);
        }
    }

    #[test]
    fn nobody_is_sent_away_whom_the_next_seal_needs() {
        let mut s = nearly_all(12);
        press(&mut s, "Text:d");
        let deep = press(&mut s, "Other");
        let held = deep["world"]["goal"]["crew"].as_array().unwrap().clone();
        assert!(!held.is_empty());
        let mut asked = 0;
        for order in list(&deep, "orders") {
            let (crew, said) = (&order["crew"], order["advice"].as_str().unwrap());
            let kept = crew.as_array().unwrap().iter().all(|id| !held.contains(id));
            if order["safe"] == true {
                assert!(kept, "{order}");
                asked += 1;
            }
            let seal = order["kind"] == "BRK";
            assert!(seal || kept || said.contains(" needs "), "{order}");
        }
        assert!(asked > 0);
        // Whoever chooses them by hand hears it as well.
        let safe = list(&deep, "orders").iter().find(|o| o["safe"] == true);
        let squad = muster(&mut s, &safe.unwrap()["row"].clone(), 2);
        let said = squad["world"]["advice"].as_str().unwrap();
        assert!(said.starts_with("The seal of layer 12 needs "), "{said}");
        press(&mut s, "Escape");
        // Without the marks for the seal they are as free as everybody else.
        s.deep.session.warband_marks = 60;
        let deep = press(&mut s, "Other");
        assert_eq!(deep["world"]["goal"]["crew"], json!([]));
        let all = list(&deep, "orders").iter();
        assert!(all.clone().count() > 0 && all.clone().all(|o| o["advice"] == ""));
    }

    #[test]
    fn a_company_knows_how_many_trips_are_left() {
        let mut s = company(4);
        press(&mut s, "Text:d");
        let deep = press(&mut s, "Other");
        assert!(deep["world"]["goal"]["trips"].is_null(), "it can pay");
        s.deep.session.warband_marks = 40;
        let deep = press(&mut s, "Other");
        let goal = deep["world"]["goal"].clone();
        let left = goal["trips"].as_u64().unwrap();
        let order = &s.deep.session.available_missions[goal["earn"].as_u64().unwrap() as usize];
        let plan =
            &plans(&s.deep, &aim(&s.deep, UtcTime::now()))[goal["earn"].as_u64().unwrap() as usize];
        let gain = income(&plan.forecast) - f64::from(order.marks_cost);
        let short = goal["cost"].as_f64().unwrap() - 40.;
        assert!(left as f64 * gain >= short && (left as f64 - 1.) * gain < short);
        // Whoever is below already counts.
        launch(&mut s, &goal["earn"], 1);
        let deep = press(&mut s, "Other");
        assert!(deep["world"]["goal"]["trips"]
            .as_u64()
            .is_none_or(|now| now <= left));
    }

    #[test]
    fn the_order_for_the_night_is_a_long_one_that_pays() {
        let mut s = company(6);
        press(&mut s, "Text:d");
        let deep = press(&mut s, "Other");
        let goal = &deep["world"]["goal"];
        let night = goal["night"].as_u64().unwrap() as usize;
        let order = &s.deep.session.available_missions[night];
        let plan = &plans(&s.deep, &aim(&s.deep, UtcTime::now()))[night];
        assert!(plan.forecast.duration_secs >= 4 * 3600 && !is_seal_order(order.mission_type));
        assert!(income(&plan.forecast) > f64::from(order.marks_cost));
    }

    #[test]
    fn a_report_does_not_give_away_the_seal_behind_it() {
        for broken in [true, false] {
            let mut s = company(5);
            let deep = press(&mut s, "Text:d");
            launch(&mut s, &deep["world"]["goal"]["row"], 3);
            let ends = |r: &MissionResult| won(r);
            let holds = |r: &MissionResult| {
                r.outcome != MissionOutcome::Success && !r.injured_mercs.is_empty()
            };
            finish(&mut s, if broken { ends } else { holds });
            let seal = s.deep.session.pending_results[0].clone();
            // Another squad is back at the same time, and its report is read first.
            let mut first = seal.clone();
            first.id += 1000;
            (first.mission_type, first.squad) = (MissionType::SupplyRun, vec![]);
            s.deep.session.pending_results.insert(0, first);
            let deep = press(&mut s, "Other");
            let goal = &deep["world"]["goal"];
            assert_eq!(
                (&goal["layer"], &goal["underWay"], &goal["unread"]),
                (&json!(5), &json!(true), &json!(true))
            );
            for who in list(&deep, "mercs") {
                let went = seal.squad.contains(&who["id"].as_u64().unwrap());
                assert_eq!(who["status"], if went { "Deployed" } else { "Ready" });
            }
            assert!(!deep["modal"]["tip"].as_str().unwrap().contains("hurt"));
            let told = press(&mut s, "Enter");
            assert_eq!(told["modal"]["holds"], !broken);
            assert_eq!(told["world"]["goal"]["unread"], false);
            assert_eq!(told["world"]["goal"]["layer"], if broken { 6 } else { 5 });
        }
    }

    #[test]
    fn a_seal_that_holds_again_has_something_else_to_say() {
        let mut s = company(8);
        let mut heard = BTreeSet::new();
        for _ in 0..3 {
            let deep = press(&mut s, "Text:d");
            launch(&mut s, &deep["world"]["goal"]["row"], 5);
            let told = finish(&mut s, |r| r.outcome == MissionOutcome::PartialSuccess);
            assert_eq!(told["modal"]["holds"], true);
            heard.insert(told["modal"]["body"].as_str().unwrap().to_owned());
            press(&mut s, "Enter");
            for hand in s.deep.session.roster.values_mut() {
                hand.status = MercStatus::Available;
            }
        }
        assert_eq!(heard.len(), 3, "{heard:?}");
    }

    #[test]
    fn an_empty_board_has_no_way_down_yet() {
        let mut s = company(3);
        s.deep.session.available_missions.clear();
        let deep = press(&mut s, "Text:d");
        assert!(list(&deep, "orders").is_empty());
        let goal = &deep["world"]["goal"];
        assert!(goal["row"].is_null());
        assert_eq!((&goal["kind"], &goal["layer"]), (&json!("BRK"), &json!(3)));
    }

    fn lines(deep: &Value) -> Vec<(String, String)> {
        let said = |l: &Value, k: &str| l[k].as_str().unwrap().to_owned();
        let all = deep["modal"]["lines"].as_array().unwrap().iter();
        all.map(|l| (said(l, "label"), said(l, "value"))).collect()
    }

    #[test]
    fn the_chance_of_a_squad_is_what_quest_rolls() {
        let mut s = company(12);
        let deep = press(&mut s, "Text:d");
        launch(&mut s, &deep["world"]["goal"]["row"], 1);
        let mission = s.deep.session.active_missions[0].clone();
        // Quest takes up to a tenth off a squad at a seal for check-ins that nobody
        // answers, but it does not send any yet.
        assert!(
            mission.events.is_empty(),
            "Quest asks for answers now: count the silence in `chance` and `crew`, and say so"
        );
        let need = deep::mission_power_threshold(mission.layer, mission.mission_type);
        let mut rng = StdRng::seed_from_u64(11);
        for part in [40, 80, 100, 115, 119, 125, 149, 160] {
            let mut d = s.deep.clone();
            let hand = d.session.roster.get_mut(&mission.squad[0]).unwrap();
            (hand.level, hand.power) = (1, (need * part).div_ceil(100));
            let power = strength(&d, &mission);
            let wins = (0..4000).filter(|_| {
                let (mut d, mut m) = (d.clone(), mission.clone());
                let end = m.ends_at;
                deep::resolve_mission(&mut m, &mut d.session, &mut d.persistent, end, &mut rng);
                m.result.unwrap().outcome == MissionOutcome::Success
            });
            let rolled = wins.count() as f64 / 4000.;
            let told = chance(power, need);
            assert!(
                (rolled - told).abs() < 0.025,
                "{part} %: {rolled} not {told}"
            );
        }
    }

    #[test]
    fn nobody_goes_who_would_not_make_it_more_likely() {
        let mut sizes = BTreeSet::new();
        for (level, spare) in (1..60).flat_map(|l| [(l, true), (l, false)]) {
            let mut s = company(12);
            for (i, hand) in s.deep.session.roster.values_mut().enumerate() {
                hand.level = level + i as u32;
            }
            press(&mut s, "Text:d");
            if !spare {
                // All other squads are out, and took nobody along who matters.
                let out = slots(&s.deep) - 1;
                let deep = press(&mut s, "Other");
                let run = list(&deep, "orders").iter().find(|o| o["kind"] == "SUP");
                let row = run.unwrap()["row"].clone();
                launch(&mut s, &row, 1);
                let one = s.deep.session.active_missions[0].clone();
                s.deep.session.active_missions = vec![one; out];
            }
            // Nobody has to stay for a seal that cannot be paid.
            s.deep.session.warband_marks = 0;
            let aim = aim(&s.deep, UtcTime::now());
            let ready = deep::available_mercs(&s.deep.session.roster);
            let mut best: Vec<_> = ready.iter().map(|m| (m.effective_power(), m.id)).collect();
            best.sort_by_key(|&(power, id)| (Reverse(power), id));
            best.truncate(SQUAD);
            let orders = s.deep.session.available_missions.iter();
            for order in orders.filter(|m| !is_safe(m.mission_type)) {
                let ids: Vec<_> = best.iter().map(|m| m.1).collect();
                let odds = |n: usize| {
                    deep::squad_forecast(order, &ids[..n], &s.deep.session, &s.deep.persistent)
                        .success_chance
                };
                let sent: Vec<_> = crew(&s.deep, order, &aim)
                    .iter()
                    .map(|&row| ready[row].id)
                    .collect();
                let n = sent.len();
                let first: Vec<_> = best[..n].iter().map(|m| m.1).collect();
                assert_eq!(sent, first, "the strongest go first");
                let lost = odds(best.len()) - odds(n);
                assert!(
                    lost <= if spare { 0.02 + 1e-9 } else { 0. },
                    "{n} lose {lost}"
                );
                if n > 1 && odds(n) > 0.5 {
                    assert!(odds(n - 1) < odds(best.len()), "{n} are more than it takes");
                }
                sizes.insert(n);
            }
        }
        assert_eq!(sizes, (1..=SQUAD).collect(), "every size has its order");
    }

    #[test]
    fn only_the_squad_that_opens_a_seal_reports_it_as_broken() {
        let mut s = company(3);
        let deep = press(&mut s, "Text:d");
        for _ in 0..2 {
            launch(&mut s, &deep["world"]["goal"]["row"], 3);
        }
        let first = finish(&mut s, won);
        assert_eq!(list(&first, "missions")[0]["opens"], true);
        assert!(lines(&first).iter().any(|l| l.1 == "Layer 4 is open"));
        let opened = first["modal"]["body"].clone();
        press(&mut s, "Enter");
        let second = finish(&mut s, won);
        assert_eq!(second["modal"]["badge"], "Success");
        assert_eq!(list(&second, "missions")[0]["opens"], false);
        let said = lines(&second);
        assert_eq!(
            said[0],
            ("The seal".into(), "Another squad broke it".into())
        );
        assert!(!said.iter().any(|l| l.1 == "Layer 4 is open"));
        assert_ne!(second["modal"]["body"], opened);
    }

    #[test]
    fn two_reports_of_one_seal_are_told_in_turn() {
        // Both are back before anybody reads the first report.
        let mut s = company(5);
        let deep = press(&mut s, "Text:d");
        for _ in 0..2 {
            launch(&mut s, &deep["world"]["goal"]["row"], 3);
        }
        finish(&mut s, won);
        let told = finish(&mut s, won);
        assert_eq!(told["reports"], 2);
        assert_eq!(list(&told, "missions")[0]["opens"], true);
        let told = press(&mut s, "Enter");
        assert_eq!(told["modal"]["kind"], "Report");
        assert_eq!(list(&told, "missions")[0]["opens"], false);
    }

    #[test]
    fn a_seal_stays_broken_when_the_log_has_forgotten_it() {
        let mut s = company(3);
        let deep = press(&mut s, "Text:d");
        for _ in 0..2 {
            launch(&mut s, &deep["world"]["goal"]["row"], 3);
        }
        finish(&mut s, won);
        press(&mut s, "Enter");
        // Others have worked one layer further down since, long enough to fill the log.
        s.deep.persistent.layer_record_mut(4).familiarity = 5;
        s.deep.session.warband_log.clear();
        let second = finish(&mut s, won);
        assert_eq!(list(&second, "missions")[0]["opens"], false);
    }

    #[test]
    fn a_weak_squad_that_partly_succeeds_came_close() {
        let mut s = company(6);
        for merc in s.deep.session.roster.values_mut() {
            merc.level = 1;
        }
        let deep = press(&mut s, "Text:d");
        launch(&mut s, &deep["world"]["goal"]["row"], 1);
        let told = finish(&mut s, |r| r.outcome == MissionOutcome::PartialSuccess);
        assert_eq!(list(&told, "missions")[0]["opens"], false);
        let body = told["modal"]["body"].as_str().unwrap();
        assert!(body.contains("came close"), "{body}");
        assert!(lines(&told).contains(&("The seal".into(), "It still holds".into())));
        // The past calls it by what matters about a seal.
        let deep = press(&mut s, "Enter");
        assert_eq!(deep["history"][0]["badge"], "Held");
    }

    #[test]
    fn a_seal_that_brings_a_second_squad_says_so() {
        for (front, rank, more) in [(3, 1, true), (4, 1, false), (3, 2, false)] {
            let mut s = company(front);
            s.deep.persistent.guild_rank = GuildRank(rank);
            let deep = press(&mut s, "Text:d");
            let before = deep["capacity"].as_u64().unwrap();
            launch(&mut s, &deep["world"]["goal"]["row"], 5);
            let told = finish(&mut s, won);
            let now = told["capacity"].as_u64().unwrap();
            assert_eq!(now > before, more);
            let said = ("Squads at once".into(), format!("{before} → {now}"));
            assert_eq!(lines(&told).contains(&said), more, "{:?}", lines(&told));
        }
    }

    #[test]
    fn a_squad_below_keeps_the_forecast_that_it_left_with() {
        let mut s = company(12);
        for hand in s.deep.session.roster.values_mut() {
            hand.level = 12;
        }
        let deep = press(&mut s, "Text:d");
        let orders = list(&deep, "orders").clone();
        for kind in ["SUP", "RCN", "BRK"] {
            let order = orders.iter().find(|o| o["kind"] == kind).unwrap();
            let squad = muster(&mut s, &order["row"], 2);
            let said = squad["detail"]["lines"].as_array().unwrap();
            let said = said.iter().find(|l| l["label"] == "Forecast").unwrap();
            let (words, color) = (said["value"].clone(), said["color"].clone());
            let sent = press(&mut s, "Enter");
            let out = list(&sent, "missions").iter().find(|m| m["kind"] == kind);
            let out = out.unwrap();
            assert_eq!((&out["forecast"], &out["forecastColor"]), (&words, &color));
        }
    }

    #[test]
    fn the_goal_waits_for_the_squad_that_can_break_the_seal() {
        let mut s = company(12);
        let deep = press(&mut s, "Text:d");
        let goal = &deep["world"]["goal"];
        assert!(goal["back"].is_null());
        let row = goal["row"].clone();
        launch(&mut s, &row, 3);
        let strong = s.deep.session.active_missions[0].id;
        for hand in s.deep.session.roster.values_mut() {
            if hand.is_available() {
                hand.level = 1;
            }
        }
        // The weak ones are there first, and will not break it.
        launch(&mut s, &row, 6);
        let need = goal["need"].as_u64().unwrap() as u32;
        let weak = s.deep.session.active_missions[1].clone();
        assert!(strength(&s.deep, &weak) < need);
        s.deep.session.active_missions[1].ends_at =
            s.deep.session.active_missions[0].ends_at - SignedDuration::from_mins(50);
        let deep = press(&mut s, "Other");
        let left = |id: u64| {
            let mut all = list(&deep, "missions").iter();
            all.find(|m| m["id"] == id).unwrap()["remaining"].clone()
        };
        assert!(left(weak.id).as_u64() < left(strong).as_u64());
        assert_eq!(deep["world"]["goal"]["back"], left(strong));
    }

    #[test]
    fn a_changed_offer_cannot_borrow_the_staged_squad() {
        let mut s = company(8);
        let deep = press(&mut s, "Text:d");
        let row = deep["world"]["goal"]["row"].clone();
        let chosen = muster(&mut s, &row, 1);
        let marks = s.deep.session.warband_marks;
        s.deep
            .session
            .available_missions
            .remove(row.as_u64().unwrap() as usize);
        let changed = press(&mut s, "Other");
        assert_eq!(changed["detail"]["name"], chosen["detail"]["name"]);
        assert_eq!(changed["detail"]["changed"], true);
        assert_eq!(changed["detail"]["affordable"], false);
        assert!(list(&changed, "suggest").is_empty());
        let after = press(&mut s, "Enter");
        assert_eq!(after["mode"], "Deploy");
        assert!(s.deep.session.active_missions.is_empty());
        assert_eq!(s.deep.session.warband_marks, marks);
    }

    #[test]
    fn a_scouts_bonus_and_expertise_follow_the_squad_to_launch() {
        let mut s = company(8);
        let row = s
            .deep
            .session
            .available_missions
            .iter()
            .position(|m| m.mission_type == MissionType::Breakthrough)
            .unwrap();
        let order = &mut s.deep.session.available_missions[row];
        order.recommended_archetype = Some(MercArchetype::Scout);
        let offer = order.clone();
        let merc = s.deep.session.roster.values_mut().next().unwrap();
        merc.archetype = MercArchetype::Scout;
        merc.level = 1;
        merc.power = offer.min_squad_power * 2;
        merc.expertise = 100;
        let id = merc.id;
        let forecast = deep::squad_forecast(&offer, &[id], &s.deep.session, &s.deep.persistent);
        assert!(forecast.has_recommended_class && forecast.overpowered);
        assert!(forecast.duration_secs < deep::offer_duration_secs(&offer, &s.deep.persistent));
        press(&mut s, "Text:d");
        point(&mut s, DEPLOY, &json!(row));
        press(&mut s, "Enter");
        let picked = press(&mut s, "SpaceBar");
        let detail = &picked["detail"];
        assert_eq!(detail["power"], forecast.power);
        assert_eq!(detail["duration"], forecast.duration_secs);
        let (low, high) = forecast.marks;
        assert!(detail["lines"]
            .to_string()
            .contains(&format!("{low}–{high}")));
        let sent = press(&mut s, "Enter");
        let m = &s.deep.session.active_missions[0];
        assert_eq!(
            (m.ends_at - m.started_at).as_secs() as u64,
            forecast.duration_secs
        );
        assert_eq!(strength(&s.deep, m), forecast.power);
        assert_eq!(
            list(&sent, "missions")[0]["forecast"],
            texts::forecast_text(offer.mission_type, &forecast)
        );
    }

    #[test]
    fn an_order_says_how_long_it_really_takes() {
        let mut s = company(4);
        s.deep.session.warband_marks = 0;
        // Quest offers a run for nothing to a company that has nothing.
        let row = 0;
        let order = &mut s.deep.session.available_missions[row];
        order.mission_type = MissionType::SupplyRun;
        order.marks_cost = 0;
        order.duration_secs = 3000;
        let deep = press(&mut s, "Text:d");
        let said = list(&deep, "orders")[row]["duration"].as_u64().unwrap();
        assert_eq!(said, deep::missions::FREE_SUPPLY_RUN_MIN_DURATION_SECS);
        launch(&mut s, &json!(row), 1);
        let sent = &s.deep.session.active_missions[0];
        assert_eq!((sent.ends_at - sent.started_at).as_secs() as u64, said);
    }

    #[test]
    fn a_squad_that_comes_home_counts_as_a_whole() {
        let mut s = company(8);
        let mut home: Vec<_> = s.deep.session.roster.keys().copied().collect();
        home.sort_unstable();
        s.deep.session.roster.retain(|id, _| home[..4].contains(id));
        let deep = press(&mut s, "Text:d");
        let order = list(&deep, "orders").iter().find(|o| o["safe"] == true);
        launch(&mut s, &order.unwrap()["row"], 4);
        let deep = press(&mut s, "Other");
        let all: u64 = list(&deep, "mercs")
            .iter()
            .map(|m| m["power"].as_u64().unwrap())
            .sum();
        let goal = &deep["world"]["goal"];
        // Two of them would do. The other two come along on the same hoist.
        assert!(all > 2 * goal["need"].as_u64().unwrap());
        let row = goal["row"].as_u64().unwrap() as usize;
        let offer = &s.deep.session.available_missions[row];
        let expected = deep::squad_forecast(offer, &home[..4], &s.deep.session, &s.deep.persistent);
        assert_eq!(goal["later"], expected.power);
        assert!(goal["wait"].as_u64() > Some(0));
    }

    #[test]
    fn a_recruit_is_measured_against_a_beginner() {
        let mut s = company(9);
        press(&mut s, "Text:d");
        let deep = press(&mut s, &format!("QuestPick:tabs:0,{RECRUIT}"));
        let mut compared = 0;
        for recruit in list(&deep, "recruits").clone() {
            let shown = point(&mut s, RECRUIT, &recruit["row"]);
            let class = recruit["archetype"].as_str().unwrap();
            let said = shown["detail"]["lines"].as_array().unwrap();
            let value = |label: &str| {
                let line = said.iter().find(|l| l["label"] == label);
                line.map(|l| l["value"].as_str().unwrap().to_owned())
            };
            let Some(name) = value(&format!("Your best {class}")) else {
                assert!(value("Role").is_some());
                continue;
            };
            let old = s.deep.session.roster.values().find(|m| m.name == name);
            let old = old.unwrap();
            assert_eq!(old.archetype.display_name(), class);
            let power = recruit["power"].as_u64().unwrap();
            assert_eq!(
                value("Power"),
                Some(format!("{power} against {}", old.power))
            );
            compared += 1;
        }
        assert!(compared > 1);
    }

    #[test]
    fn a_layer_is_cleared_or_sealed_and_a_safe_job_asks_for_nobody() {
        let mut s = company(5);
        s.deep.persistent.layer_record_mut(5).familiarity = 20;
        let deep = press(&mut s, "Text:d");
        let rows = deep["rows"].as_array().unwrap().clone();
        let badges: Vec<_> = rows.iter().map(|r| r["badge"].as_str().unwrap()).collect();
        assert_eq!(
            badges,
            ["Cleared", "Cleared", "Cleared", "Cleared", "Sealed"]
        );
        for row in 0..rows.len() {
            let shown = press(&mut s, &format!("QuestPick:crew:{row},0"));
            let said = shown["detail"].to_string();
            assert!(!said.contains("Controlled"), "{said}");
            let lines = shown["detail"]["lines"].as_array().unwrap();
            for line in lines {
                let value = line["value"].as_str().unwrap();
                match line["label"].as_str().unwrap() {
                    "Supply Run" => assert!(value.starts_with("Any squad"), "{value}"),
                    "Recon" | "Expedition" | "Breakthrough" => {
                        assert!(value.contains(" power "), "{value}")
                    }
                    _ => {}
                }
            }
        }
    }

    #[test]
    fn the_chronicle_counts_the_days_from_the_discovery() {
        use quest::achievements::AchievementId;
        let mut s = company(12);
        let empty = press(&mut s, "Text:d")["world"]["chronicle"].take();
        assert_eq!(
            (&empty["since"], &empty["gatewayDay"]),
            (&json!(0), &json!(0))
        );
        let names: Vec<_> = empty["cores"].as_array().unwrap().iter().collect();
        assert_eq!(names.len(), 6);
        let noon = 1_800_000_000;
        for (id, days) in [
            (AchievementId::TheDeepDiscovered, 0),
            (AchievementId::PowerCoreI, 3),
            (AchievementId::GatewayOpened, 58),
        ] {
            let found = quest::achievements::UnlockedAchievement {
                unlocked_at: noon + days * 86_400,
                character_name: None,
            };
            s.achievements.unlocked.insert(id, found);
        }
        s.achievements.total_deep_missions_completed = 214;
        let told = press(&mut s, "Other")["world"]["chronicle"].take();
        assert_eq!(told["since"], noon);
        assert_eq!(told["cores"][0]["name"], "Red Fault");
        assert_eq!(told["cores"][0]["day"], 4, "the first day is day one");
        assert_eq!(told["cores"][5]["day"], 0, "nobody has been there yet");
        assert_eq!(
            (&told["gatewayDay"], &told["squads"]),
            (&json!(59), &json!(214))
        );
    }

    #[test]
    fn a_full_shaft_is_explained_in_the_words_of_the_header() {
        let mut s = company(12);
        press(&mut s, "Text:d");
        while press(&mut s, "Other")["active"] != press(&mut s, "Other")["capacity"] {
            launch(&mut s, &json!(0), 1);
        }
        point(&mut s, DEPLOY, &json!(0));
        let told = press(&mut s, "Enter");
        assert_eq!(told["mode"], "Deploy");
        let flash = told["flash"].as_str().unwrap();
        assert!(flash.starts_with("Every squad is out"), "{flash}");
    }
}
