//! What people tell when they come up from a supply run, and how a squad is
//! getting on while it is still below.
//!
//! Quest has one sentence for each layer. A company hears it a dozen times
//! before it can pay for the next seal, so other days bring other stories.
use quest::deep::{Infrastructure, LayerTier, MissionType};

/// Each quarter of the time that a squad is away has news of its own. None of it
/// promises an ending, because Quest rolls that when they come up. `turn` is the
/// number of the mission, so the next squad has other things to tell. A squad
/// that is too weak knows it long before it is back.
pub(super) fn news(
    job: MissionType,
    progress: f64,
    squad: &[&str],
    weak: bool,
    turn: u64,
) -> String {
    let days = match job {
        // Nobody holds the lamp for somebody who went alone.
        MissionType::SupplyRun if squad.len() == 1 => STORES_ALONE,
        MissionType::Recon if squad.len() == 1 => MAP_ALONE,
        MissionType::Expedition if squad.len() == 1 => HUNT_BY_ONE,
        MissionType::Breakthrough if squad.len() == 1 => SEAL_BY_ONE,
        MissionType::GatewayExpedition if squad.len() == 1 => GATE_BY_ONE,
        MissionType::Breakthrough if weak => FEEBLE_SEAL,
        MissionType::Breakthrough => SEAL,
        MissionType::GatewayExpedition if weak => FEEBLE_GATE,
        MissionType::GatewayExpedition => GATE,
        MissionType::Expedition if weak => FEEBLE_HUNT,
        MissionType::Expedition => HUNT,
        MissionType::Recon => MAP,
        MissionType::SupplyRun => STORES,
        MissionType::Construction(Infrastructure::Bridge) => SPAN,
        MissionType::Construction(_) => HOUSE,
    };
    quarter(&days[turn as usize % days.len()], progress, squad, turn)
}

/// The last seal has words of its own, whoever stands there.
pub(super) fn news_of_the_last(progress: f64, squad: &[&str], turn: u64) -> String {
    quarter(&LAST_SEAL, progress, squad, turn)
}

fn quarter(told: &[&str; 4], progress: f64, squad: &[&str], turn: u64) -> String {
    fill(told[((progress * 4.) as usize).min(3)], squad, turn)
}

/// Why a squad came back with nothing, and how they are.
pub(super) fn setback(
    job: MissionType,
    turn: u64,
    squad: &[&str],
    hurt: &[&str],
    weak: bool,
) -> String {
    let tales = match job {
        MissionType::Breakthrough if weak => SEAL_MOCKED,
        MissionType::Breakthrough => SEAL_HELD,
        MissionType::GatewayExpedition => GATE_HELD,
        MissionType::Recon => MAP_LOST,
        _ if squad.len() == 1 => HUNT_ALONE,
        _ => HUNT_LOST,
    };
    format!("{} {}", pick(tales, turn, squad), state(squad, hurt))
}

/// What a squad tells that found something, but not all of it. Quest has only
/// the words of the order for that.
pub(super) fn halfway(
    job: MissionType,
    turn: u64,
    squad: &[&str],
    hurt: &[&str],
) -> Option<String> {
    let tales = match job {
        MissionType::Expedition if squad.len() == 1 => HUNT_PART_ALONE,
        MissionType::Expedition => HUNT_PART,
        MissionType::Recon if squad.len() == 1 => return None,
        MissionType::Recon => MAP_PART,
        _ => return None,
    };
    let tale = pick(tales, turn, squad);
    Some(format!("{tale} {}", state(squad, hurt)))
}

/// What a squad tells that found all of it. Now and then Quest's own words will do.
pub(super) fn triumph(job: MissionType, turn: u64, squad: &[&str]) -> Option<String> {
    let tales = match job {
        MissionType::Expedition if squad.len() == 1 => HUNT_WON_ALONE,
        MissionType::Expedition => HUNT_WON,
        _ => return None,
    };
    let told = tales.get(turn as usize % (tales.len() + 1))?;
    Some(fill(told, squad, turn))
}

fn pick(tales: &[&str], turn: u64, squad: &[&str]) -> String {
    fill(tales[turn as usize % tales.len()], squad, turn)
}

fn state(squad: &[&str], hurt: &[&str]) -> String {
    match (hurt, squad.len()) {
        ([], 1) => "Tired, but in one piece.".into(),
        ([], _) => "Nobody is hurt.".into(),
        ([one], 1) => format!("{one} is hurt and needs rest."),
        ([one], 2) => format!("{one} is hurt and could not have come up alone."),
        ([one], _) => format!("{one} is hurt and leaned on the others all the way up."),
        ([one, two], _) => format!("{one} and {two} are hurt."),
        (many, n) if many.len() == n => "All of them are hurt.".into(),
        (many, _) => format!("{} of them are hurt.", ["Three", "Four"][many.len() - 3]),
    }
}

fn given<'a>(squad: &[&'a str], turn: u64) -> &'a str {
    let one = squad.get(turn as usize % squad.len().max(1));
    one.unwrap_or(&"Somebody")
}

/// Puts a name into a line. Most lines are about three people or more. A pair has
/// no others, only the other one, who has a name as well.
fn fill(line: &str, squad: &[&str], turn: u64) -> String {
    let who = given(squad, turn);
    let line = line.replace("{who}", who);
    if !(2..4).contains(&squad.len()) {
        return line;
    }
    if squad.len() == 3 {
        return line.replace("Two carry, one", "One carries, one");
    }
    let other = given(squad, turn + 1);
    PAIR.iter().fold(line, |line, (many, one)| {
        line.replace(many, &one.replace("{other}", other))
    })
}

const PAIR: [(&str, &str); 7] = [
    ("Two carry, one looks out, and", "{other} carries, and"),
    ("They all strike", "They both strike"),
    ("The others hold", "{other} holds"),
    ("The others count", "{other} counts"),
    ("The others heard", "{other} heard"),
    ("the others pace", "{other} paces"),
    ("the others", "{other}"),
];

type Days = &'static [[&'static str; 4]];
const SEAL: Days = &[
    [
        "They are at the seal. Whatever keeps it knows that they are here.",
        "The first crack runs across the stone. {who} put a hand on it, and it was warm.",
        "The guardian gives ground. Light stands in the joints of the seal.",
        "The stones sit loose in the shaft. The guardian has not given up, and neither has {who}.",
    ],
    [
        "They have tied their lamps to the root and drawn their weapons.",
        "{who} has found the stone that carries the others. They all strike there now.",
        "Dust falls down past the seal. It falls for a very long time.",
        "Nobody shouts any more. They only breathe and strike.",
    ],
    [
        "The guardian waited in front of the seal, as if somebody had told it the hour.",
        "One stone has turned by the width of a finger. {who} saw it first.",
        "The guardian fights with its back to the seal now.",
        "The whole floor hums. {who} says that the root is pushing from below.",
    ],
];
// Nobody can promise how it ends, so these fit one person and five, strong or weak.
const LAST_SEAL: [&str; 4] = [
    "The last seal. Its guardian is older than the tree, and it has been waiting for exactly this.",
    "{who} struck the stone, and the sound went all the way up the root. The lamps in the camp shook.",
    "It is very quiet between two blows. {who} can hear the sea of the Void come in and go out.",
    "Something knocks under the stones. It is not the guardian, and it is getting faster.",
];
const FEEBLE_SEAL: Days = &[
    [
        "They are at the seal. Nobody says out loud how big the guardian is.",
        "There is no crack so far. {who} has changed hands twice.",
        "The guardian holds its ground, and they hold theirs behind the hoist.",
        "The seal has not moved. {who} is counting the steps back to the hoist.",
    ],
    [
        "The guardian looked up once and lay down again.",
        "They strike, and the seal answers with a sound like a closed door.",
        "{who} has a new plan. It is the third one.",
        "The stones are as tight as on the first hour. Their arms are not.",
    ],
];
const GATE: Days = &[[
    "They are at the Gateway. It has not moved yet.",
    "The ring has begun to hum. {who} says that it knows them.",
    "There are stars in the stone now, and they are not ours.",
    "Wind comes out of the ring. It smells of rain.",
]];
const FEEBLE_GATE: Days = &[[
    "They are at the Gateway. It is much larger than they thought.",
    "They walk around the ring and find no lock, only more ring.",
    "{who} heard a hum. The others heard nothing.",
    "The ring is as cold as before. They warm their hands at the lamp.",
]];
const HUNT: Days = &[
    [
        "They have left the light of the hoist behind them.",
        "They found what lives here. It had found them first.",
        "{who} holds the lamp. The others hold everything else back.",
        "The packs are full. Something still stands between them and the way home.",
    ],
    [
        "They went in with full lamps, and {who} chalks a mark on every corner.",
        "Something big has slept here, and not long ago. The ground is still warm.",
        "It circles them. {who} turns with it, and nobody lets go of the packs.",
        "They are fighting their way back along the chalk marks.",
    ],
];
const FEEBLE_HUNT: Days = &[
    [
        "They have gone in. {who} did not look back.",
        "What lives here has found them. It is bigger than they are.",
        "{who} holds the lamp high. For now that keeps it away.",
        "They are looking for the way back. Something else is looking for them.",
    ],
    [
        "{who} asked twice whether this is the right door. It is.",
        "They heard it before they saw it. They would have liked it the other way round.",
        "They hide, and then they run, and then they hide again.",
        "The hoist cannot be far. {who} can hear the chain.",
    ],
];
const MAP: Days = &[
    [
        "They have paper, chalk and a long rope. {who} carries the ink.",
        "{who} draws the walls while the others pace them out.",
        "Half of the map is ink by now. The rest is still a guess.",
        "The last corner is on the map. They check it twice.",
    ],
    [
        "They begin at the hoist and keep one hand on the wall.",
        "There is a room that is not where it should be. They draw it anyway.",
        "{who} has crossed out a whole corridor. It was a shadow.",
        "Only the names are missing. They argue about every one.",
    ],
];
const STORES: Days = &[
    [
        "They are on their way to the stores, with empty packs.",
        "The first crates stand beside the shaft.",
        "{who} has found a second store behind the first.",
        "They carry the last of it to the hoist.",
    ],
    [
        "{who} goes ahead with the lamp. The others count the doors.",
        "They have made a chain, and the crates go from hand to hand.",
        "They sit on what they have found and eat some of it.",
        "Everything is tied down. {who} pulls every knot once more.",
    ],
    [
        "They left the hoist singing. {who} does not know the words and sings anyway.",
        "The lid sits tight. {who} looks for something to lift it with.",
        "They sort the good from the spoiled. Most of it is good.",
        "The packs are heavier than they looked. The hoist is not far.",
    ],
    [
        "Two carry, one looks out, and {who} has the list.",
        "Every shelf on the left is bare. They start on the right.",
        "{who} has tried on a hat from the third crate. It stays on.",
        "One more load, and then one more after that.",
    ],
];
const STORES_ALONE: Days = &[
    [
        "{who} went down with an empty pack and a full lamp.",
        "The first crate stands beside the shaft. {who} lifts one end to try.",
        "There is a second store behind the first. {who} whistles to hear how deep it goes.",
        "The last crate is on its way to the hoist, one step at a time.",
    ],
    [
        "{who} counts the doors out loud. It helps against the quiet.",
        "Crate by crate, there and back again.",
        "{who} sits on a barrel and eats an apple from up here.",
        "Everything is tied down. {who} pulls every knot once more.",
    ],
    [
        "{who} hung a lamp at the hoist, so that there is something to walk back to.",
        "The lid sits tight. {who} looks for something to lift it with.",
        "The good goes on the left and the spoiled on the right. The left is winning.",
        "The pack is heavier than it looked. The hoist is not far.",
    ],
];
const MAP_ALONE: Days = &[[
    "{who} has paper, chalk and a long rope.",
    "{who} paces out the walls, stops, and draws what the feet have counted.",
    "Half of the map is ink by now. The rest is still a guess.",
    "The last corner is on the map. {who} checks it twice.",
]];
const HUNT_BY_ONE: Days = &[[
    "{who} went in alone, with the lamp in one hand.",
    "Something has noticed the light. {who} has noticed it, too.",
    "{who} stands with the back to a wall, and the wall is a good friend.",
    "{who} is looking for the way back, quietly.",
]];
const SEAL_BY_ONE: Days = &[[
    "{who} stands at the seal alone. The guardian looks past them for the rest.",
    "{who} strikes, and the seal answers with a sound like a closed door.",
    "The guardian has sat down. It seems to have time.",
    "{who} is counting the steps back to the hoist.",
]];
const GATE_BY_ONE: Days = &[[
    "{who} is at the Gateway. It is much larger from below.",
    "{who} walked around the ring and found no lock, only more ring.",
    "There was a hum, or there was not. Nobody else is there to ask.",
    "The ring is as cold as before. {who} keeps both hands on the lamp.",
]];
const SPAN: Days = &[[
    "They stand at the edge and drop a stone. Nobody hears it land.",
    "The first rope is across. {who} went over on it.",
    "Half of the planks lie. {who} jumps the other half.",
    "Only the lanterns are missing.",
]];
const HOUSE: Days = &[[
    "They have marked the corners with rope. {who} moved one of them twice.",
    "The ground is level, and the first beams stand.",
    "The frame is up. {who} walks on it as if it were a street.",
    "Only the small things are missing, and those take the longest.",
]];

const SEAL_HELD: &[&str] = &[
    "The light went out of the joints, and the stones sat down again. {who} heard them lock.",
    "They had it open by the width of a hand. Then the guardian leaned on it.",
    "One stone fell, and another one slid into its place. The guardian is still there.",
];
const SEAL_MOCKED: &[&str] = &[
    "The seal took every blow and kept every stone.",
    "The guardian hardly had to stand up for this. {who} says that it yawned.",
    "{who} struck until the haft broke. There is a scratch in the seal now, a small one.",
];
const GATE_HELD: &[&str] = &[
    "The ring stayed dark. {who} spoke to it to the very end.",
    "There was one spark in the stone, and then there was none.",
];
const MAP_LOST: &[&str] = &[
    "The ink ran, and half of the map ran with it.",
    "Two of the rooms on the map are the same room. {who} tore it up.",
];
const HUNT_LOST: &[&str] = &[
    "They were driven from room to room until the only way left was up.",
    "They had to leave the packs behind. {who} kept the lamp alight, and so they found the hoist.",
    "It stood in the only door. They waited longer than it did, but the oil ran out first.",
    "They took the wrong stairs, and the right ones were not alone any more.",
    "Every door that {who} opened had another one behind it. Behind the last one it was waiting.",
    "Something had wiped out the chalk marks. {who} found the way out by the draft.",
    "They saw what they had come for across a pit, and it saw them.",
];
const HUNT_PART: &[&str] = &[
    "They had filled two packs when {who} heard it come back.",
    "They took what lay in the open and left what lay behind the door. {who} says that the door was breathing.",
    "Half of the haul went over the edge. The other half is here.",
    "It let them in, and it did not want to let them out. They paid their way with a full pack.",
    "They found the room, and it was as good as they had hoped. They had to share it.",
    "{who} held the door while the others carried. It was long enough for one trip.",
    "Somebody had been there first and had not taken everything. They did not stay to ask who.",
];
const HUNT_PART_ALONE: &[&str] = &[
    "{who} came back with one full pack and one sleeve.",
    "There was more than one pair of hands could carry, and more than one pair of eyes in the dark.",
    "{who} took what was next to the door. The rest was next to something else.",
    "It slept for as long as it takes to fill half a pack.",
    "{who} threw the lamp one way and ran the other. Most of the haul came along.",
];
const HUNT_WON: &[&str] = &[
    "It was asleep. They filled every pack, and {who} walked out last, backwards.",
    "They drove it into a corner that it did not know about. {who} did.",
    "{who} found the room behind the room. Nobody had been there since the walls were built.",
    "It came at them twice. The second time it was slower, and then the packs were theirs.",
    "They came for one chest and found the cart that belonged to it.",
    "{who} hung a lamp on its horn. After that nobody could miss it.",
];
const HUNT_WON_ALONE: &[&str] = &[
    "{who} went in with one pack and came out with two. Nobody knows whose the second one is.",
    "It never heard {who}. The chest is a good deal lighter now.",
    "{who} waited until it went to drink. It drinks for a long time.",
];
const MAP_PART: &[&str] = &[
    "{who} drew every room up to the water. What lies behind it is a guess.",
    "The map is right, except for the corner where they had to run.",
    "They counted the doors twice and got two numbers. Both are on the map.",
];
const HUNT_ALONE: &[&str] = &[
    "{who} came to the first bend and heard how many of them there were.",
    "There was nobody to hold the lamp. {who} fought with one hand and came back with both.",
    "{who} sat under a stair for half of the night, and it went by twice.",
    "The first door was a trap. {who} knows that about the second one too, now.",
    "{who} got as far as the smell.",
    "There were footprints in the dust, and {who} was standing in one of them.",
    "{who} dropped the pack to run faster. It worked.",
];

/// The story of one run. `None` is a day for Quest's own sentence.
pub(super) fn tale(tier: LayerTier, run: u64, squad: &[&str]) -> Option<String> {
    let tales = match tier {
        LayerTier::Shallows => SHALLOWS,
        LayerTier::Warrens => WARRENS,
        LayerTier::Hollows => HOLLOWS,
        LayerTier::SunkenReach => REACH,
        LayerTier::Abyss => ABYSS,
        LayerTier::Void => VOID,
    };
    let day = run as usize % (tales.len() + 1);
    let told = tales.get(day.checked_sub(1)?)?;
    if squad.is_empty() {
        return None;
    }
    Some(fill(told, squad, run / tales.len() as u64))
}

const SHALLOWS: &[&str] = &[
    "Eleven barrels behind a false wall. Ten were empty. The eleventh made up for it.",
    "{who} found the quartermaster's ledger. It says everything was handed in. It was not.",
    "Somebody had stacked the crates by size. Nobody has lived there for ages.",
    "Lamp oil, rope and a box of left boots. {who} is still looking for the right ones.",
    "The old kitchen still smells of smoke. They came back with the good pots.",
    "A short day. {who} knew the way, and nobody asked how.",
    "The bunks were made. They took the blankets and left the beds as they were.",
];
const WARRENS: &[&str] = &[
    "The roots had grown around the crates. {who} cut for an hour and said sorry to every one.",
    "Mushrooms as big as shields. Two kinds are food. They know now which two.",
    "A camp with five cups on the table, all of them washed.",
    "{who} followed a string through nine rooms. It ended at a very good axe.",
    "The path they took last week was closed. The roots had left another one open.",
    "Seed bags, dry as on the first day. Something down there takes care of them.",
    "Something knocked back when {who} knocked on the wall. They left it a loaf.",
];
const HOLLOWS: &[&str] = &[
    "They worked by the light of the stones and saved a whole can of oil.",
    "{who} dropped a hook into the black water and it came back clean and sharp.",
    "Shells as big as carts. The best stores were inside, out of the wet.",
    "Whoever hummed down there heard the whole hall hum along. {who} hummed all day.",
    "The water stood lower than last time. There were steps under it, and crates on the steps.",
    "Blue dust on every boot. It still glows in front of the tents.",
    "{who} counted the pillars twice. There was one more on the way back.",
];
const REACH: &[&str] = &[
    "The jars were sealed with wax. The grain in them is older than the kingdom, and it bakes well.",
    "One of the drowned statues holds out its hand. {who} put a coin in it, for luck.",
    "A door stood open that had been shut all week. Behind it lay forty yards of good chain.",
    "They heard bells under the floor and packed faster.",
    "{who} went in up to the neck for a box of candles. All of them burn.",
    "The tide marks go up to the ceiling. The stores hang above them, on hooks.",
    "Fish in the font, and silver under the fish. They left the fish.",
];
const ABYSS: &[&str] = &[
    "Nobody heard the crates break. Nobody heard anything until they were back at the hoist.",
    "Something large went past the windows. {who} waved.",
    "The way back was half as long. They measured it, and it was.",
    "{who} called out and the answer came before the question. It gave good directions.",
    "Lanterns in every window, and nobody home. They took the oil and left a note.",
    "The shelves were full of things that had been lost up here. One of them was a kettle of ours.",
    "They ran a rope from the hoist to the door. On the way back it had one knot too many.",
];
const VOID: &[&str] = &[
    "The crates weighed nothing until they reached the hoist. Then they weighed a lot.",
    "{who} saw our fire down there, very small, with all of us around it.",
    "No floor for the last part. They walked on, and it held as long as they talked.",
    "They filled a sack with light. It is still full this morning.",
    "It was yesterday down there. {who} met nobody, and is glad about that.",
    "Every star they passed was a lamp that somebody had left on.",
    "The root is warm down there. {who} leaned against it and did not want to leave.",
];

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeSet;

    #[test]
    fn two_runs_after_each_other_never_bring_the_same_story() {
        for tier in [1, 4, 8, 13, 19, 26].map(LayerTier::from_layer) {
            let told = |run| tale(tier, run, &["Odda", "Nils"]);
            let all: Vec<_> = (0..80).map(told).collect();
            assert!(all.windows(2).all(|two| two[0] != two[1]));
            assert!(all.contains(&None), "Quest's own sentence has its day");
            assert!(all.iter().collect::<BTreeSet<_>>().len() > 7);
            for one in all.into_iter().flatten() {
                assert!(!one.contains(['{', '}']), "{one}");
                assert!(one.len() <= 100, "{one}");
            }
        }
        assert_eq!(tale(LayerTier::Void, 1, &[]), None);
    }

    const JOBS: [MissionType; 8] = [
        MissionType::SupplyRun,
        MissionType::Recon,
        MissionType::Expedition,
        MissionType::Breakthrough,
        MissionType::GatewayExpedition,
        MissionType::Construction(Infrastructure::Outpost),
        MissionType::Construction(Infrastructure::Bridge),
        MissionType::Construction(Infrastructure::SupplyCache),
    ];
    const SQUAD: [&str; 4] = ["Odda", "Nils", "Yrsa", "Edric"];

    fn reads_well(line: &str) {
        assert!(!line.contains(['{', '}']), "{line}");
        assert!(line.ends_with('.'), "{line}");
    }

    #[test]
    fn every_quarter_of_a_mission_brings_news() {
        for (job, weak, turn) in JOBS
            .into_iter()
            .flat_map(|job| (0..12).map(move |i| (job, i % 2 == 1, i / 2)))
        {
            let told = |part| news(job, part, &SQUAD, weak, turn);
            let all = [told(0.), told(0.3), told(0.5), told(0.99)];
            assert!(all.windows(2).all(|two| two[0] != two[1]));
            assert_eq!(told(1.), all[3], "the last one waits for the hoist");
            for one in &all {
                reads_well(one);
                assert!(one.len() <= 100, "{one}");
            }
        }
        assert!(news(MissionType::Breakthrough, 0.3, &[], false, 0).contains("Somebody"));
    }

    #[test]
    fn the_last_seal_has_words_of_its_own() {
        for part in [0., 0.3, 0.5, 0.99] {
            let last = news_of_the_last(part, &SQUAD, 3);
            reads_well(&last);
            assert!(last.len() <= 100, "{last}");
            assert!((0..6)
                .all(|turn| news(MissionType::Breakthrough, part, &SQUAD, false, turn) != last));
        }
    }

    #[test]
    fn whoever_went_alone_has_nobody_beside_them() {
        for (job, turn) in JOBS
            .into_iter()
            .flat_map(|job| (0..12).map(move |i| (job, i)))
        {
            for (part, weak) in [0., 0.3, 0.5, 0.99]
                .into_iter()
                .zip([true, false, true, false])
            {
                let one = news(job, part, &SQUAD[..1], weak, turn);
                reads_well(&one);
                assert!(one.len() <= 100, "{one}");
                let company = [
                    "others",
                    "each other",
                    "hand to hand",
                    "They all",
                    "Two carry",
                ];
                assert!(!company.iter().any(|word| one.contains(word)), "{one}");
            }
        }
    }

    #[test]
    fn a_pair_has_no_others_and_three_cannot_be_four() {
        for hands in [2, 3] {
            let squad = &SQUAD[..hands];
            for (job, turn) in JOBS.iter().flat_map(|job| (0..12).map(move |i| (*job, i))) {
                let mut told: Vec<_> = [0., 0.3, 0.5, 0.99]
                    .into_iter()
                    .flat_map(|part| [true, false].map(|weak| news(job, part, squad, weak, turn)))
                    .collect();
                told.push(setback(job, turn, squad, &squad[..1], false));
                told.extend(halfway(job, turn, squad, &squad[..1]));
                told.extend(triumph(job, turn, squad));
                for one in &told {
                    reads_well(one);
                    let crowd = ["others", "They all", "Two carry"];
                    assert!(hands > 2 || !crowd.iter().any(|w| one.contains(w)), "{one}");
                    assert!(!one.contains("Two carry, one"), "{one}");
                }
            }
        }
    }

    #[test]
    fn the_next_squad_at_a_seal_has_other_things_to_tell() {
        for weak in [false, true] {
            let told = |turn| news(MissionType::Breakthrough, 0.6, &SQUAD, weak, turn);
            assert_ne!(told(4), told(5));
        }
    }

    #[test]
    fn a_haul_has_words_of_its_own_and_not_those_of_the_order() {
        let hunt = MissionType::Expedition;
        for hands in 1..=SQUAD.len() {
            let squad = &SQUAD[..hands];
            let part = |turn| halfway(hunt, turn, squad, &[]).unwrap();
            let whole = |turn| triumph(hunt, turn, squad);
            for turn in 0..12 {
                assert_ne!(part(turn), part(turn + 1));
                assert_ne!(whole(turn), whole(turn + 1));
                for told in whole(turn).into_iter().chain([part(turn)]) {
                    reads_well(&told);
                    assert!(told.len() <= 170, "{told}");
                    let company = ["the others", "They ", "they "];
                    assert!(
                        hands > 1 || !company.iter().any(|w| told.contains(w)),
                        "{told}"
                    );
                }
            }
            assert!((0..12).any(|turn| whole(turn).is_none()), "Quest's day");
        }
        let hurt = halfway(MissionType::Recon, 0, &SQUAD, &SQUAD[..1]).unwrap();
        assert!(hurt.contains("Odda is hurt"), "{hurt}");
        assert_eq!(halfway(MissionType::SupplyRun, 0, &SQUAD, &[]), None);
    }

    #[test]
    fn a_failure_tells_what_went_wrong_and_who_is_hurt() {
        let mut heard = BTreeSet::new();
        for job in &JOBS[1..5] {
            for turn in 0..12 {
                for hands in 1..=SQUAD.len() {
                    for hurt in 0..=hands {
                        let squad = &SQUAD[..hands];
                        let told = setback(*job, turn, squad, &squad[..hurt], turn % 2 == 1);
                        reads_well(&told);
                        assert!(told.len() <= 170, "{told}");
                        assert_eq!(told.contains("hurt"), hurt > 0 || hands > 1, "{told}");
                        assert!(hands > 1 || !told.contains(" the others"), "{told}");
                        heard.insert(told);
                    }
                }
            }
        }
        assert!(heard.len() > 60);
        let two = setback(MissionType::Recon, 0, &SQUAD, &SQUAD[..2], false);
        assert!(two.ends_with("Odda and Nils are hurt."), "{two}");
    }
}
