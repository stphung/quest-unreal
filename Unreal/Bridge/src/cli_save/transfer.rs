//! A failed save is never a source of hero or shared payloads. Its identity
//! can still tell us which of this player's dated backups to offer.
use super::{
    cloud, inspect, recovery, shared_name, validation, writable, Folder, Identity, Snapshot, Stamp,
    FILE_LIMIT,
};
use std::{
    collections::{BTreeMap, HashSet},
    ffi::OsString,
    fs,
    path::{Path, PathBuf},
};

// A lost marker can leave the charged hero in place with the grant
// still in scratch. Never adopt, export or erase that ambiguous state.
// Empty scratch after retirement is harmless.
pub(super) fn check_scratch(root: &Folder) -> Result<(), String> {
    let conflict = |e: std::io::Error| super::import_error(&e, super::CONFLICT);
    for entry in fs::read_dir(&root.path).map_err(conflict)? {
        let entry = entry.map_err(conflict)?;
        if entry
            .file_name()
            .to_str()
            .and_then(|s| s.strip_prefix(".quest-save-"))
            .is_some_and(|id| id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit()))
        {
            let stage = Folder::open(&entry.path()).map_err(|_| super::CONFLICT)?;
            if fs::read_dir(&stage.path)
                .map_err(conflict)?
                .next()
                .is_some()
            {
                return Err(super::CONFLICT.into());
            }
        }
    }
    Ok(())
}

type Files = BTreeMap<OsString, Stamp>;

#[derive(PartialEq, Eq)]
pub(crate) struct Pending {
    directory: PathBuf,
    id: Identity,
    marker: Stamp,
    files: Files,
    stages: BTreeMap<OsString, (Identity, Files)>,
}

impl Pending {
    // While waiting for changes, check only metadata. Never deserialize the
    // same invalid transaction on every tick or follow a path from it.
    pub(crate) fn at(path: &Path) -> Option<Self> {
        let directory = if path.is_file() { path.parent()? } else { path };
        let root = Folder::open(directory).ok()?;
        let marker = root.entry(recovery::MARKER.as_ref()).ok()??;
        let mut stages = BTreeMap::new();
        for item in fs::read_dir(&root.path).ok()? {
            let item = item.ok()?;
            let name = item.file_name();
            if name.as_encoded_bytes().starts_with(b".quest-save-") {
                if stages.len() >= 16 {
                    return None;
                }
                let stage = Folder::open(&item.path()).ok()?;
                stages.insert(name, (stage.id, stage.profile_files().ok()?));
            }
        }
        Some(Self {
            marker,
            files: root.profile_files().ok()?,
            id: root.id,
            directory: root.path,
            stages,
        })
    }
}

#[derive(PartialEq, Eq)]
pub(super) struct Backup {
    pending: Pending,
    pub date: String,
}

impl Backup {
    pub fn unchanged(&self) -> bool {
        Pending::at(&self.pending.directory).as_ref() == Some(&self.pending)
    }
}

pub(super) fn backup(source: &Path, destination: &Path) -> Option<Snapshot> {
    let pending = Pending::at(source)?;
    let root = Folder::open(&pending.directory).ok()?;
    root.check_reader().ok()?;
    let mut profiles = root.path.as_path();
    let mut roster = Path::new("");
    if crate::accounts::valid_id(profiles.file_name()?.to_str()?) {
        roster = Path::new(profiles.file_name()?);
        profiles = profiles.parent()?;
    }
    if !profiles.ends_with("Saved/QuestProfiles") {
        return None;
    }
    let player = profiles.parent()?.parent()?;
    let backups = Folder::open(&player.join("Backups")).ok()?;
    let chosen = source.is_file().then(|| source.file_name()).flatten();
    let mut ids = HashSet::new();
    let mut shared = HashSet::new();
    for name in pending.files.keys() {
        if shared_name(name).is_some() {
            shared.insert(name.clone());
        } else if chosen.is_none_or(|hero| hero == name) {
            let (_, bytes) = root.read(name, FILE_LIMIT).ok()?;
            let hero = validation::hero(&bytes).ok()??;
            if !ids.insert(hero.id) || ids.len() > 3 {
                return None;
            }
        }
    }
    if ids.is_empty() {
        return None;
    }
    // Use only the same roster inside an existing Quest backup. Never join
    // files across dates, fill gaps from the live account or match by name.
    for name in cloud::backup_names(&backups).into_iter().rev().take(20) {
        let mut path = backups.path.join(&name).join(roster);
        if let Some(file) = chosen {
            path.push(file);
        }
        if writable::check_selection(destination, &path).is_err() {
            continue;
        }
        let Ok(mut snapshot) = inspect(&path) else {
            continue;
        };
        if snapshot.marker.is_some()
            || snapshot.hero_ids != ids
            || snapshot.warning_count() != 0
            || !shared
                .iter()
                .all(|file| snapshot.files.iter().any(|f| !f.hero && f.source == *file))
        {
            continue;
        }
        let backup = Backup {
            pending,
            date: name[..19].replace('.', ":"),
        };
        if !backup.unchanged() {
            return None;
        }
        snapshot.backup = Some(Box::new(backup));
        return Some(snapshot);
    }
    None
}
