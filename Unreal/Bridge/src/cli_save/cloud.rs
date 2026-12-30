//! One file that Steam carries between a player's computers.
//!
//! Steam copies whole files before the game starts and after it closes. Keep
//! the live folder out of its reach. A save is several files, and a sync that
//! stopped between two of them would mix the progress of two computers. Here
//! every roster goes into one file, which is always either old or new.
//!
//! The marker in the live folder names the last file that this computer wrote
//! or opened. Any other file came from another computer, or is the player's
//! answer when Steam asked which of two versions to keep. The folder that was
//! here then moves to Backups whole, and the new one takes its place. Nothing
//! is ever merged.
use super::{
    shared_name,
    storage::{Folder, Staging},
    writable::{checksum, pending, protect_terminal, read_marker, remember, Writable},
    writes, FILE_LIMIT, FOLDER_LIMIT,
};
use crate::{
    accounts::{valid_id, CHOICE},
    figures::{Figures, FILE as FIGURES, LIMIT},
};
use quest::{
    core::{clock::UtcTime, constants::SAVE_FILE_VERSION},
    loom::types::LOOM_SAVE_VERSION,
};
use serde_json::{json, Value};
use std::{
    collections::BTreeMap,
    ffi::{OsStr, OsString},
    fs, io,
    path::{Path, PathBuf},
    time::{Duration, Instant},
};

pub(crate) const PACK: &str = "heroes.json";
const MARKER: &str = ".steam-cloud";
const FORMAT: u64 = 1;
const KEEP: usize = 20;
const RETRY: Duration = Duration::from_secs(5);

const NEWER: &str =
    "Your heroes were last saved by a newer Quest. Update the game in Steam, then open it again.";
const UNREADABLE: &str = "Could not open the heroes that Steam brought here. Check free space and folder permissions, then open the game again.";
pub(crate) const DAMAGED: &str =
    "Steam’s copy of your heroes is damaged. These are the heroes from this computer.";
pub(crate) const UNSENT: &str =
    "Saved on this computer, but not for Steam. Trying again every few seconds.";

/// The path below the live folder, with a slash on every system, and the text.
type Files = BTreeMap<String, String>;

pub(crate) struct Cloud {
    base: PathBuf,
    folder: PathBuf,
    backups: PathBuf,
    // The count of writes that Steam's file holds. None if it needs a new one.
    sent: Option<u64>,
    failed: Option<(Instant, u64)>,
}

pub(crate) enum Arrival {
    /// This computer already had the latest heroes.
    Nothing,
    Damaged,
    /// Another version is open. The path is a roster left in Backups with
    /// progress that the new version does not have.
    Opened(Option<PathBuf>),
}

/// The Quest revision that these rules come from. A file from the same one
/// cannot hold anything that this build would drop.
fn revision() -> &'static str {
    include_str!("../../upstream.lock")
        .lines()
        .find_map(|line| line.strip_prefix("revision "))
        .unwrap_or_default()
}

fn encode(files: &Files) -> Vec<u8> {
    json!({"format":FORMAT, "quest":revision(), "files":files})
        .to_string()
        .into_bytes()
}

/// Steam's file is input from outside. Accept only names that a live folder has.
fn allowed(path: &str) -> bool {
    let name = match path.split_once('/') {
        Some((roster, name)) if valid_id(roster) => name,
        Some(_) => return false,
        None if path == CHOICE => return true,
        None => path,
    };
    if name == FIGURES {
        return true;
    }
    !name.starts_with('.')
        && !name.contains(['/', '\\', ':'])
        && !name.chars().any(char::is_control)
        && Path::new(name)
            .extension()
            .is_some_and(|ext| ext.eq_ignore_ascii_case("json"))
}

/// The files and the revision that wrote them. None if the file is damaged.
fn decode(bytes: &[u8]) -> Result<Option<(Files, String)>, String> {
    let Ok(pack) = serde_json::from_slice::<Value>(bytes) else {
        return Ok(None);
    };
    match pack["format"].as_u64() {
        Some(FORMAT) => (),
        Some(newer) if newer > FORMAT => return Err(NEWER.into()),
        _ => return Ok(None),
    }
    let files: Option<Files> = pack["files"].as_object().and_then(|files| {
        files
            .iter()
            .map(|(path, text)| Some((path.clone(), text.as_str()?.to_owned())))
            .collect()
    });
    Ok(files
        .filter(|files| files.keys().all(|path| allowed(path)))
        .map(|mut files| {
            // Too long to be ours. It costs a look, never the heroes.
            files.retain(|path, text| !path.ends_with(FIGURES) || text.len() as u64 <= LIMIT);
            let writer = pack["quest"].as_str().unwrap_or_default().to_owned();
            (files, writer)
        }))
}

/// Fields that Quest wrote into every hero and account until it stopped
/// keeping them. A save from before still names them. Quest reads past them
/// and writes the file again without them, so they are no sign of a newer Quest.
const DROPPED: [&str; 8] = [
    "vessel_launched",
    "vessel_arrived",
    "last_crossing_complete",
    "vessel_transition_played",
    "total_souls_delivered",
    "souls_lost_lifetime",
    "waypoints_docked_mask",
    "pilgrims_hailed_mask",
];

/// Every name and list in the save is still there after Quest writes it again.
fn covers(before: &Value, after: &Value) -> bool {
    match (before, after) {
        (Value::Object(old), Value::Object(new)) => old.iter().all(|(key, value)| {
            // Quest migrates these legacy fields when reading a save.
            let renamed = (key == "attack_timer" && new.contains_key("player_attack_timer"))
                || (key == "missions_remaining" && new.contains_key("recover_at"));
            let dropped = DROPPED.contains(&key.as_str());
            value.is_null()
                || renamed
                || dropped
                || new.get(key).is_some_and(|now| covers(value, now))
        }),
        (Value::Array(old), Value::Array(new)) if old.len() == new.len() => {
            old.iter().zip(new).all(|(old, new)| covers(old, new))
        }
        _ => true,
    }
}

/// Whether this build can save the file again without dropping any of it.
/// A newer Quest adds fields, and this one would forget them in silence.
fn understood(path: &str, text: &str) -> bool {
    let Ok(mut before) = serde_json::from_str::<Value>(text) else {
        return true; // Damaged. The roster already shows that on both computers.
    };
    macro_rules! again {
        ($kind:ty) => {
            serde_json::from_str::<$kind>(text)
                .ok()
                .and_then(|value| serde_json::to_value(value).ok())
                .is_some_and(|after| covers(&before, &after))
        };
    }
    let name = path.rsplit('/').next().unwrap_or(path);
    match shared_name(name.as_ref()).map(|(file, _)| file) {
        Some("achievements.json") => again!(quest::Achievements),
        Some("haven.json") => again!(quest::Haven),
        Some("enhancement.json") => again!(quest::EnhancementProgress),
        Some("deep.json") => {
            if !super::validation::safe_dates(&before) {
                return false;
            }
            // Old rosters came from a HashMap. Quest now writes them in ID
            // order. Compare each mercenary's status with their own.
            if let Some(roster) = before
                .pointer_mut("/prestige/roster")
                .and_then(Value::as_array_mut)
            {
                roster.sort_by_key(|merc| merc["id"].as_u64());
            }
            again!(quest::deep::DeepState)
        }
        Some("loom.json") => match before["persistent"]["version"].as_u64() {
            Some(version) if version >= u64::from(LOOM_SAVE_VERSION) => {
                version == u64::from(LOOM_SAVE_VERSION) && again!(quest::loom::LoomState)
            }
            _ => true, // Quest starts these over, wherever they open.
        },
        _ => match before["version"].as_u64() {
            Some(version) if version >= u64::from(SAVE_FILE_VERSION) => {
                let current = version == u64::from(SAVE_FILE_VERSION);
                if let Some(save) = before.as_object_mut() {
                    save.remove("version"); // Written by the file, not by the hero.
                }
                current && again!(quest::GameState)
            }
            _ => true, // From before Steam, and not saved again since.
        },
    }
}

fn has_heroes(files: &Files) -> bool {
    files
        .keys()
        .any(|path| path != CHOICE && !path.ends_with(FIGURES))
}

/// Play time by hero, and the roster that has it.
fn played(files: &Files) -> BTreeMap<String, (u64, &str)> {
    let mut heroes = BTreeMap::new();
    for (path, text) in files {
        let Ok(save) = serde_json::from_str::<Value>(text) else {
            continue;
        };
        if let (Some(id), Some(time)) = (
            save["character_id"].as_str(),
            save["play_time_seconds"].as_u64(),
        ) {
            let roster = path.split_once('/').map_or("", |(roster, _)| roster);
            let best = heroes.entry(id.to_owned()).or_insert((time, roster));
            if time > best.0 {
                *best = (time, roster);
            }
        }
    }
    heroes
}

/// The live folder's rosters: the local one, then each imported copy.
fn rosters(base: &Path) -> Result<Vec<(String, PathBuf)>, String> {
    let mut found = vec![(String::new(), base.to_owned())];
    for entry in fs::read_dir(base).map_err(|_| UNREADABLE)? {
        let entry = entry.map_err(|_| UNREADABLE)?;
        let name = entry.file_name().to_string_lossy().into_owned();
        if valid_id(&name) && entry.file_type().map_err(|_| UNREADABLE)?.is_dir() {
            found.push((format!("{name}/"), entry.path()));
        }
    }
    Ok(found)
}

pub(super) fn gather(base: &Path) -> Result<Files, String> {
    let mut files = Files::new();
    for (prefix, path) in rosters(base)? {
        let folder = Folder::open(&path)?;
        let _lock = folder.lock()?;
        if pending(&folder) || super::transfer::check_scratch(&folder).is_err() {
            return Err(UNREADABLE.into());
        }
        for name in folder.names()? {
            let path = format!("{prefix}{}", name.to_string_lossy());
            if name.to_str().is_none() || !allowed(&path) {
                continue;
            }
            let (_, bytes) = folder.read(&name, FILE_LIMIT).map_err(|_| UNREADABLE)?;
            // Only a damaged save has bytes that are not text.
            files.insert(path, String::from_utf8_lossy(&bytes).into_owned());
        }
        // A look that cannot be read must not keep the heroes from Steam.
        if let Some(looks) = Figures::whole(&path) {
            files.insert(format!("{prefix}{FIGURES}"), looks);
        }
    }
    if let Ok(choice) = read_marker(base, CHOICE) {
        files.insert(CHOICE.into(), choice);
    }
    Ok(files)
}

/// Write a live folder under a private name. `finish` shows it whole or not at all.
fn unpack<'a>(
    parent: &'a Folder,
    files: &Files,
    marker: Option<&str>,
) -> Result<Staging<'a>, String> {
    fn fill<'a>(root: &'a Folder, files: &[(&str, &str)]) -> io::Result<Staging<'a>> {
        let mut stage = Staging::new(root)?;
        for (name, text) in files {
            stage.write(name, text.as_bytes())?;
        }
        Ok(stage)
    }
    let mut folders: BTreeMap<&str, Vec<(&str, &str)>> = BTreeMap::from([("", vec![])]);
    for (path, text) in files {
        let (roster, name) = path.split_once('/').unwrap_or(("", path));
        folders.entry(roster).or_default().push((name, text));
    }
    let mut own = folders.remove("").unwrap_or_default();
    own.extend(marker.map(|sum| (MARKER, sum)));
    let stage = fill(parent, &own).map_err(|_| UNREADABLE)?;
    let inside = Folder::open(&stage.path)?;
    for (roster, files) in folders {
        fill(&inside, &files)
            .and_then(|copy| copy.finish(roster))
            .map_err(|_| UNREADABLE)?;
    }
    drop(inside);
    if gather(&stage.path)? != *files {
        return Err(UNREADABLE.into());
    }
    Ok(stage)
}

/// Remove a folder that this game made. Leave all of it if anything inside is
/// not ours, so that a player's own file is never lost with an old backup.
fn discard(parent: &Folder, name: &OsStr) {
    fn scratch(name: &str) -> bool {
        [".quest-copy-", ".quest-save-"].iter().any(|prefix| {
            name.strip_prefix(prefix)
                .is_some_and(|id| id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit()))
        })
    }
    fn ours(folder: &Path) -> bool {
        fs::read_dir(folder).is_ok_and(|mut entries| {
            entries.all(|entry| {
                entry.is_ok_and(|entry| {
                    let name = entry.file_name().to_string_lossy().into_owned();
                    match entry.file_type() {
                        Ok(kind) if kind.is_dir() => {
                            (valid_id(&name) || scratch(&name)) && ours(&entry.path())
                        }
                        Ok(kind) if kind.is_file() => {
                            allowed(&name)
                                || [MARKER, ".quest-pending-v1", ".DS_Store"]
                                    .contains(&name.as_str())
                        }
                        _ => false,
                    }
                })
            })
        })
    }
    fn remove(parent: &Folder, name: &OsStr) -> io::Result<()> {
        let path = parent.path.join(name);
        let folder = Folder::open(&path).map_err(io::Error::other)?;
        for entry in fs::read_dir(&path)? {
            let entry = entry?;
            if entry.file_type()?.is_dir() {
                remove(&folder, &entry.file_name())?;
            } else {
                folder.remove_file(&entry.file_name())?;
            }
        }
        drop(folder);
        parent.remove_dir(name)
    }
    if ours(&parent.path.join(name)) {
        let _ = remove(parent, name);
    }
}

/// `2026-12-24 18.30.05`, in the player's own time. The order is the age.
fn is_backup(name: &str) -> bool {
    name.len() >= 19
        && name.bytes().take(19).enumerate().all(|(i, b)| match i {
            4 | 7 => b == b'-',
            10 => b == b' ',
            13 | 16 => b == b'.',
            _ => b.is_ascii_digit(),
        })
}

pub(super) fn backup_names(folder: &Folder) -> Vec<String> {
    let mut names: Vec<_> = fs::read_dir(&folder.path)
        .into_iter()
        .flatten()
        .flatten()
        .filter(|entry| entry.file_type().is_ok_and(|kind| kind.is_dir()))
        .filter_map(|entry| entry.file_name().into_string().ok())
        .filter(|name| is_backup(name))
        .collect();
    names.sort();
    names
}

fn new_backup(folder: &Folder) -> String {
    let now = UtcTime::now().format_local("%Y-%m-%d %H.%M.%S");
    let taken = backup_names(folder);
    (1..)
        .map(|n| match n {
            1 => now.clone(),
            n => format!("{now} {n:02}"),
        })
        .find(|name| !taken.contains(name))
        .unwrap_or(now)
}

fn open_or_make(path: &Path) -> Result<Folder, String> {
    protect_terminal(path)?;
    let (Some(parent), Some(name)) = (path.parent(), path.file_name()) else {
        return Err(UNREADABLE.into());
    };
    if fs::symlink_metadata(path).is_err() {
        return Folder::open(parent)?.child(name);
    }
    Folder::open(path)
}

impl Cloud {
    /// `Cloud` and `Backups` sit beside the player's `Saved`.
    pub(crate) fn beside(base: &Path) -> Option<Self> {
        let player = base.ancestors().nth(2)?;
        Some(Self {
            base: base.to_owned(),
            folder: player.join("Cloud"),
            backups: player.join("Backups"),
            sent: None,
            failed: None,
        })
    }

    /// Open what Steam brought, before the game opens any account.
    pub(crate) fn arrive(&mut self) -> Result<Arrival, String> {
        let saved = Folder::open(self.base.parent().ok_or(UNREADABLE)?)?;
        let backups = open_or_make(&self.backups)?;
        let cloud = open_or_make(&self.folder)?;
        for entry in fs::read_dir(&saved.path).into_iter().flatten().flatten() {
            if entry
                .file_name()
                .as_encoded_bytes()
                .starts_with(b".quest-copy-")
            {
                discard(&saved, &entry.file_name());
            }
        }
        for (_, path) in rosters(&self.base)? {
            // Finish a save that was cut off, so that what moves or leaves is
            // whole. The roster explains any other problem when it opens.
            let _ = Writable::open(&path);
        }
        let arrival = self.replace(&saved, &backups, &cloud)?;
        self.keep_daily(&backups);
        let names = backup_names(&backups);
        for name in &names[..names.len().saturating_sub(KEEP)] {
            discard(&backups, name.as_ref());
        }
        Ok(arrival)
    }

    fn replace(
        &mut self,
        saved: &Folder,
        backups: &Folder,
        cloud: &Folder,
    ) -> Result<Arrival, String> {
        let bytes = match cloud.read(PACK.as_ref(), FOLDER_LIMIT) {
            Ok((_, bytes)) => bytes,
            Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(Arrival::Nothing),
            Err(_) => return Err(UNREADABLE.into()),
        };
        let Some((files, writer)) = decode(&bytes)? else {
            // Keep the evidence until this computer has progress to write.
            self.sent = Some(writes());
            return Ok(Arrival::Damaged);
        };
        if writer != revision() && !files.iter().all(|(path, text)| understood(path, text)) {
            return Err(NEWER.into());
        }
        let sum = format!("{:016x}", checksum(&bytes));
        let same = read_marker(&self.base, MARKER).is_ok_and(|known| known == sum);
        // An interrupted roster that nothing could finish still moves whole.
        let live = gather(&self.base);
        if live.as_ref() == Ok(&files) {
            if !same {
                remember(&self.base, MARKER, &sum)?;
            }
            self.sent = Some(writes());
            return Ok(Arrival::Nothing);
        }
        if same {
            // The game closed after a save and before Steam's copy of it.
            return Ok(Arrival::Nothing);
        }
        let stage = unpack(saved, &files, Some(&sum))?;
        let name = self.base.file_name().ok_or(UNREADABLE)?;
        let backup = new_backup(backups);
        let live = live.unwrap_or_default();
        saved
            .move_to(name, backups, backup.as_ref())
            .map_err(|_| UNREADABLE)?;
        if stage.finish(&name.to_string_lossy()).is_err() {
            let _ = backups.move_to(backup.as_ref(), saved, name);
            return Err(UNREADABLE.into());
        }
        if !has_heroes(&live) {
            discard(backups, backup.as_ref());
        }
        self.sent = Some(writes());
        let now = played(&files);
        let behind = played(&live)
            .into_iter()
            .find(|(id, (time, _))| now.get(id).is_none_or(|(new, _)| new < time))
            .map(|(_, (_, roster))| backups.path.join(&backup).join(roster));
        Ok(Arrival::Opened(behind))
    }

    // One a day, as it was before today's first game. A failure here must not
    // stop anyone from playing.
    fn keep_daily(&self, backups: &Folder) {
        let today = UtcTime::now().format_local("%Y-%m-%d ");
        if backup_names(backups)
            .iter()
            .any(|name| name.starts_with(&today))
        {
            return;
        }
        if let Ok(files) = gather(&self.base) {
            if has_heroes(&files) {
                let _ = unpack(backups, &files, None).map(|copy| copy.finish(&new_backup(backups)));
            }
        }
    }

    /// Call after anything that may have saved. Costs nothing if nothing did.
    pub(crate) fn send(&mut self) {
        let writes = writes();
        if self.sent == Some(writes)
            || self
                .failed
                .is_some_and(|(at, count)| count == writes && at.elapsed() < RETRY)
        {
            return;
        }
        match self.write() {
            Ok(()) => {
                self.failed = None;
                // The marker is a write too.
                self.sent = Some(super::writes());
            }
            Err(_) => self.failed = Some((Instant::now(), writes)),
        }
    }

    fn write(&self) -> Result<(), String> {
        let files = gather(&self.base)?;
        let cloud = open_or_make(&self.folder)?;
        let known = cloud
            .entry(PACK.as_ref())
            .map_err(|_| UNREADABLE)?
            .is_some();
        // A new computer has nothing to say. An empty file would compete with
        // the real one that Steam has not brought yet.
        if !known && !has_heroes(&files) {
            return Ok(());
        }
        let bytes = encode(&files);
        let saved = Folder::open(self.base.parent().ok_or(UNREADABLE)?)?;
        let mut stage = Staging::new(&saved).map_err(|_| UNSENT)?;
        stage.write(PACK, &bytes).map_err(|_| UNSENT)?;
        stage.install_in(PACK, &cloud, known).map_err(|_| UNSENT)?;
        // Last. A game that stops here finds the same heroes on both sides.
        remember(&self.base, MARKER, &format!("{:016x}", checksum(&bytes)))
    }

    #[cfg(test)]
    pub(crate) fn wait(&mut self, time: Duration) {
        self.failed = self.failed.map(|(at, writes)| (at - time, writes));
    }

    pub(crate) fn unsent(&self) -> bool {
        self.failed.is_some()
    }
}

/// The folder that a player means when they point at their home folder, or at
/// anything else with the terminal's hidden folder in it.
pub(crate) fn terminal_folder(chosen: PathBuf) -> PathBuf {
    let inside = chosen.join(OsString::from(".quest"));
    // Choosing a collection always means that collection, even when it
    // contains another .quest. Only use the home-folder shortcut otherwise.
    if inside.is_dir()
        && Folder::open(&chosen).is_ok_and(|folder| {
            !pending(&folder) && folder.names().is_ok_and(|names| names.is_empty())
        })
    {
        inside
    } else {
        chosen
    }
}

#[cfg(test)]
#[path = "cloud_tests.rs"]
mod tests;
