//! Copy CLI progress into an independent, newly created Unreal account.
//!
//! Inspection is read-only and never sets Quest's save directory, starts a
//! session, or invokes the CLI's "create on open" manager on the source.
//! Only confirmed, verified copies are visible to the profile selector.
//! The sole transformation is a disclosed name conflict in a legacy save.
mod cloud;
mod legacy;
mod storage;
#[cfg(test)]
mod tests;
mod transfer;
pub(crate) use transfer::Pending;
mod validation;
mod writable;
pub(crate) use cloud::{terminal_folder, Arrival, Cloud, DAMAGED, UNSENT};
pub(crate) use writable::{
    configured_source, peek_heroes, prepare_root, read_marker, read_note, remember, write_note,
    Writable,
};

use crate::figures::{self, Figures};
use quest::character::manager::CharacterManager;
use serde_json::{json, Value};
use std::{
    cell::Cell,
    collections::HashSet,
    ffi::{OsStr, OsString},
    fs, io,
    path::{Path, PathBuf},
    time::{SystemTime, UNIX_EPOCH},
};
use storage::{Folder, Identity, Staging, Stamp};
use writable::recovery;

const SHARED: [(&str, &str); 5] = [
    ("achievements.json", "Achievements"),
    ("haven.json", "Haven"),
    ("enhancement.json", "Soulforge"),
    ("deep.json", "The Deep"),
    ("loom.json", "Loom of Worlds"),
];
// Limits apply to input files, never to saved progression.
const FILE_LIMIT: u64 = 16 * 1024 * 1024;
const FOLDER_LIMIT: u64 = 64 * 1024 * 1024;
pub(crate) const CHANGED: &str = "CLI saves changed. Close Quest and preview them again.";
pub(crate) const BUSY: &str =
    "Save busy. Close the other game, then press R to retry or Esc to go back.";
const DENIED: &str =
    "Access denied. Check folder permissions, then press R to retry or Esc to go back.";
const FULL: &str = "Not enough space. Free some storage, then press R to retry or Esc to go back.";
pub(crate) const CONFLICT: &str =
    "Interrupted save. Recovery files are missing or conflict. Press R to retry or Esc to go back.";
const CLI_INTERRUPTED: &str =
    "Interrupted CLI save. Reopen terminal Quest to recover, then close it and press R to retry.";

fn import_error<'a>(e: &io::Error, fallback: &'a str) -> &'a str {
    #[cfg(windows)]
    if matches!(e.raw_os_error(), Some(32 | 33)) {
        return BUSY;
    }
    match e.kind() {
        io::ErrorKind::WouldBlock | io::ErrorKind::ResourceBusy => BUSY,
        io::ErrorKind::Interrupted => CHANGED,
        io::ErrorKind::StorageFull | io::ErrorKind::QuotaExceeded => FULL,
        io::ErrorKind::PermissionDenied | io::ErrorKind::ReadOnlyFilesystem => DENIED,
        _ => fallback,
    }
}

const FAILED: &str = "Could not create a private Unreal copy. Check free space and permissions.";
const VERIFY: &str = "The new copy failed verification. No account was imported.";

// Every change to a live account counts here, so that Steam's copy can't miss
// one. A session stays on one thread.
thread_local! {
    static WRITES: Cell<u64> = const { Cell::new(0) };
}

fn writes() -> u64 {
    WRITES.get()
}

fn wrote() {
    WRITES.set(WRITES.get() + 1);
}

#[derive(PartialEq, Eq)]
struct Save {
    source: OsString,
    destination: String,
    stamp: Stamp,
    // Quest bounds the catch-up time of an older Loom by its file time.
    modified: Option<SystemTime>,
    // Keep the original bytes in the confirmation comparison, even
    // when the user has agreed to a proposed name in the new copy.
    bytes: Vec<u8>,
    renamed: Option<Vec<u8>>,
    hero: bool,
}

impl Save {
    fn payload(&self) -> &[u8] {
        self.renamed.as_deref().unwrap_or(&self.bytes)
    }
}

#[derive(PartialEq, Eq)]
pub(crate) struct Snapshot {
    origin: PathBuf,
    directory: PathBuf,
    folder_id: Identity,
    single_file: bool,
    marker: Option<Stamp>,
    backup: Option<Box<transfer::Backup>>,
    library: Option<(Identity, HashSet<OsString>)>,
    files: Vec<Save>,
    hero_ids: HashSet<String>,
    // Only a folder of this game has them, such as a backup.
    figures: Option<String>,
    summary: Value,
}

pub(crate) fn shared_name(name: &OsStr) -> Option<(&'static str, &'static str)> {
    SHARED
        .into_iter()
        .find(|(filename, _)| name.eq_ignore_ascii_case(*filename))
}

fn candidates(folder: &Folder, chosen: Option<&OsStr>) -> Result<Vec<OsString>, String> {
    let Some(hero) = chosen else {
        return folder.names();
    };
    if !Path::new(hero)
        .extension()
        .is_some_and(|ext| ext.eq_ignore_ascii_case("json"))
        || (shared_name(hero).is_some()
            && !folder
                .read(hero, FILE_LIMIT)
                .is_ok_and(|(_, bytes)| legacy::Alias::identify(hero, &bytes).is_some()))
    {
        return Err("Choose a hero JSON file or the full CLI save folder.".into());
    }
    // A single-file selection is deliberately narrow. Don't open other
    // heroes or unrelated JSON files alongside an exported character.
    let mut names = vec![hero.to_owned()];
    for (name, label) in SHARED {
        if hero.eq_ignore_ascii_case(name) {
            continue;
        }
        match fs::symlink_metadata(folder.path.join(name)) {
            Ok(_) => names.push(OsString::from(name)),
            Err(e) if e.kind() == io::ErrorKind::NotFound => {}
            Err(_) => return Err(format!("Cannot check shared {label} progress.")),
        }
    }
    Ok(names)
}

fn safe_label(name: &OsStr) -> String {
    name.to_string_lossy()
        .chars()
        .take(40)
        .map(|c| {
            if c.is_alphanumeric() || "._- ".contains(c) {
                c
            } else {
                '?'
            }
        })
        .collect()
}

pub(crate) fn inspect(source: &Path) -> Result<Snapshot, String> {
    if source.as_os_str().is_empty() {
        return Err("Choose a CLI save folder or hero JSON file.".into());
    }
    let origin =
        std::path::absolute(source).map_err(|_| "Cannot resolve the CLI save location.")?;
    let meta = fs::symlink_metadata(&origin)
        .map_err(|e| import_error(&e, "Cannot find CLI saves at this location."))?;
    let (directory, chosen) = if meta.is_dir() {
        (origin.as_path(), None)
    } else if meta.is_file() {
        (
            origin.parent().ok_or("Choose a hero JSON file.")?,
            Some(origin.file_name().ok_or("Choose a hero JSON file.")?),
        )
    } else {
        return Err("Choose a regular save file or folder without links.".into());
    };
    let folder = Folder::open(directory)?;
    // Never expose a partial private stage through the file chooser.
    if folder.path.iter().any(|part| {
        let part = part.to_string_lossy().to_ascii_lowercase();
        [".quest-save-", ".quest-copy-"].iter().any(|prefix| {
            part.strip_prefix(prefix)
                .is_some_and(|id| id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit()))
        })
    }) {
        return Err(CONFLICT.into());
    }
    folder.check_reader()?;
    let recovery = recovery::verify(&folder, true).map_err(|reason| match reason.as_str() {
        BUSY | DENIED | FULL | CHANGED => reason,
        _ => CONFLICT.to_owned(),
    })?;
    if recovery.is_none() {
        transfer::check_scratch(&folder)?;
    }
    // Resolve a pending rename by identity, including selection of the old
    // file. The verifier already checked both names belong to one hero.
    if let Some(name) = chosen.filter(|_| recovery.is_some()) {
        // A differently cased path on APFS/NTFS must not bypass the staged
        // replacement (or the removal of the previous name).
        if !folder.names()?.iter().any(|stored| stored == name) || shared_name(name).is_some() {
            return Err(CONFLICT.into());
        }
    }
    let chosen = chosen.map(|name| match &recovery {
        Some(batch)
            if batch
                .remove
                .as_ref()
                .is_some_and(|(old, _)| name == OsStr::new(old)) =>
        {
            OsStr::new(&batch.outputs[0].0)
        }
        _ => name,
    });
    let mut files = Vec::new();
    let mut destinations = HashSet::new();
    let mut ids = HashSet::new();
    let mut heroes = Vec::new();
    let mut shared = Vec::new();
    let mut warnings = Vec::new();
    let mut remaining = FOLDER_LIMIT;
    let visible = candidates(&folder, chosen)?;
    let mut names = visible.clone();
    if let Some(batch) = &recovery {
        if let Some((old, _)) = &batch.remove {
            names.retain(|name| name != OsStr::new(old));
        }
        for (name, ..) in &batch.outputs {
            let path = OsString::from(name);
            if (chosen.is_none() || shared_name(&path).is_some()) && !names.contains(&path) {
                names.push(path);
            }
        }
        names.sort();
    }
    let source_for = |name: &OsStr| {
        if let Some(batch) = &recovery {
            if batch.outputs[batch.moved..]
                .iter()
                .any(|t| OsStr::new(&t.0) == name)
            {
                return &batch.scratch;
            }
        }
        &folder
    };
    // The CLI can delete the last hero without deleting account progress.
    // Only an explicitly account-only folder qualifies. A rejected hero,
    // unrecognized JSON or empty folder must never be treated as a fresh roster.
    let shared_only = chosen.is_none()
        && !names.is_empty()
        && names.iter().all(|name| shared_name(name).is_some())
        // The terminal roster also considers dot-prefixed JSON. Ignore its
        // known private settings by name only, never open hidden files.
        && folder.json_names(true)?.iter().all(|name| {
            name == OsStr::new(".cloud.json") || shared_name(name).is_some()
        });
    let mut pending = Vec::new();
    for name in names {
        let (stamp, bytes) = source_for(&name)
            .read(&name, FILE_LIMIT.min(remaining))
            .map_err(|err| match err.kind() {
                io::ErrorKind::FileTooLarge => {
                    "Save data is too large. Choose a single hero file.".to_owned()
                }
                _ => import_error(
                    &err,
                    &format!(
                        "Cannot safely read {}. Close Quest and check for links.",
                        safe_label(&name)
                    ),
                )
                .to_owned(),
            })?;
        if let Some(batch) = &recovery {
            if let Some((_, _, sealed, sum)) =
                batch.outputs.iter().find(|t| name == OsStr::new(&t.0))
            {
                if !stamp.installed(*sealed) || recovery::checksum(&bytes) != *sum {
                    return Err(CONFLICT.into());
                }
            }
        }
        remaining -= stamp.len;
        let alias = legacy::Alias::identify(&name, &bytes);
        pending.push((name, stamp, bytes, alias));
    }
    // Resolve any old system-name collisions only after other characters
    // have claimed their original names, regardless of directory order.
    pending.sort_by_key(|entry| entry.3.is_some());
    for (name, stamp, bytes, alias) in pending {
        let renamed = alias
            .as_ref()
            .map(|a| a.copy(&bytes, &destinations))
            .transpose()?;
        let (destination, hero) = if let Some((filename, label)) =
            shared_name(&name).filter(|_| alias.is_none())
        {
            // Original shared loaders fall back to empty progress on bad
            // JSON. Detect that here instead of silently accepting data loss.
            if let Some(notice) = validation::shared(filename, &bytes)
                .map_err(|why| format!("Cannot import {label}. {why}"))?
            {
                // A reset affects the whole account. Put it before skipped
                // exports even when the preview has room for only two lines.
                warnings.insert(0, notice.to_owned());
            }
            shared.push(label);
            (filename.to_owned(), false)
        } else {
            match validation::hero(renamed.as_deref().unwrap_or(&bytes)) {
                Ok(Some(mut hero)) => {
                    if let Some(alias) = &alias {
                        if chosen.is_some_and(|file| file != name.as_os_str()) {
                            // Selecting one JSON should never import a
                            // sibling hero that only looks like shared data.
                            warnings.push(format!(
                                "{} is a separate hero. Choose the whole folder to include them.",
                                alias.old
                            ));
                            continue;
                        }
                        hero.summary["sourceName"] = json!(alias.old);
                    }
                    if !ids.insert(hero.id) {
                        return Err("Duplicate hero IDs. Choose one hero file to import.".into());
                    }
                    if heroes.len() >= 3 {
                        return Err(
                            "More than three heroes found. Choose a single hero file.".into()
                        );
                    }
                    heroes.push((hero.saved, hero.summary));
                    (hero.filename, true)
                }
                Ok(None) if chosen.is_none() => continue, // e.g. CLI configuration or Act II account data
                Ok(None) => return Err("Choose an Act I hero JSON file.".into()),
                Err(why) => {
                    // A damaged file in a shared slot must still block a
                    // folder import, even when it looks like an old hero.
                    if chosen.is_some() || shared_name(&name).is_some() {
                        return Err(why.to_owned());
                    }
                    warnings.push(format!("Skipped {}. {why}", safe_label(&name)));
                    continue;
                }
            }
        };
        if !destinations.insert(destination.clone()) {
            return Err("Conflicting save names. Choose a single hero file.".into());
        }
        let modified = if destination == "loom.json" {
            Some(
                source_for(&name)
                    .modified(&name, &stamp)
                    .map_err(|_| CHANGED)?,
            )
        } else {
            None
        };
        files.push(Save {
            source: name,
            destination,
            stamp,
            modified,
            bytes,
            renamed,
            hero,
        });
    }
    let shared_only = shared_only && heroes.is_empty();
    if heroes.is_empty() && !shared_only {
        return Err(warnings
            .into_iter()
            .next()
            .unwrap_or_else(|| "No playable Act I heroes found in this folder.".into()));
    }
    heroes.sort_by_key(|(time, _)| std::cmp::Reverse(*time));
    let heroes: Vec<_> = heroes.into_iter().map(|(_, v)| v).collect();
    shared.sort_by_key(|label| SHARED.iter().position(|(_, l)| label == l));
    let missing: Vec<_> = SHARED
        .iter()
        .map(|(_, name)| *name)
        .filter(|name| !shared.contains(name))
        .collect();
    let figures = Figures::copy_for(&folder.path, &ids);
    folder.check_reader()?;
    if !folder.unchanged()
        || candidates(&folder, chosen)? != visible
        || !files
            .iter()
            .all(|f| source_for(&f.source).verify(&f.source, &f.stamp))
        || match &recovery {
            Some(batch) => {
                !batch.scratch.unchanged()
                    || !folder.verify(recovery::MARKER.as_ref(), &batch.marker)
            }
            None => recovery::pending(&folder),
        }
    {
        return Err(CHANGED.into());
    }
    Ok(Snapshot {
        single_file: chosen.is_some(),
        backup: None,
        library: None,
        marker: recovery.map(|batch| batch.marker),
        figures,
        origin,
        directory: folder.path,
        folder_id: folder.id,
        files,
        hero_ids: ids,
        summary: json!({"heroes":heroes,"shared":shared,"sharedOnly":shared_only,
            "missing":missing,"warnings":warnings}),
    })
}

// Reject a folder overlap before scanning its contents. Recheck the frozen
// selection on confirmation even if the source was selected in the UI.
pub(crate) fn inspect_for(source: &Path, root: &Path) -> Result<Snapshot, String> {
    let destination = Folder::open(root)?;
    writable::protect_terminal(&destination.path)?;
    writable::check_selection(&destination.path, source)?;
    let mut snapshot = match inspect(source) {
        Err(e) if e == CONFLICT => transfer::backup(source, &destination.path).ok_or(e),
        result => result,
    }?;
    snapshot.library = Some(collections(&destination)?);
    Ok(snapshot)
}

// A second window may have completed this import while we were waiting.
// Require another review with updated duplicate information in that case.
fn collections(root: &Folder) -> Result<(Identity, HashSet<OsString>), String> {
    let mut ids = HashSet::new();
    for item in fs::read_dir(&root.path).map_err(|e| import_error(&e, FAILED))? {
        let name = item.map_err(|e| import_error(&e, FAILED))?.file_name();
        if name.to_str().is_some_and(crate::accounts::valid_id) {
            ids.insert(name);
        }
    }
    Ok((root.id, ids))
}

impl Snapshot {
    // Identity survives a rename, prestige or further play. Keep IDs private
    // to the picker. They must never appear in the rendered frame or logs.
    pub(crate) fn contains_hero(&self, id: &str) -> bool {
        self.hero_ids.contains(id)
    }

    pub(crate) fn shared_only(&self) -> bool {
        self.files.iter().all(|file| !file.hero)
    }

    pub(crate) fn warning_count(&self) -> usize {
        self.summary["warnings"].as_array().map_or(0, Vec::len)
    }

    pub(crate) fn preview(&self) -> Value {
        self.summary.clone()
    }

    pub(crate) fn notice(&self) -> String {
        if let Some(backup) = &self.backup {
            format!("Interrupted save. Backup from {}. Later gains and purchases may be missing. Confirm to copy this backup.", backup.date)
        } else if self.marker.is_some() && self.warning_count() == 0 {
            "Recovered the interrupted save for this preview. The original stays unchanged.".into()
        } else {
            String::new()
        }
    }

    fn recheck(&self) -> Result<(), String> {
        if self.backup.as_ref().is_some_and(|b| !b.unchanged()) {
            return Err(CHANGED.into());
        }
        match inspect(&self.origin) {
            Ok(current)
                if current.files == self.files
                    && current.folder_id == self.folder_id
                    && current.marker == self.marker
                    && current.figures == self.figures
                    && current.summary == self.summary =>
            {
                Ok(())
            }
            Err(e)
                if matches!(
                    e.as_str(),
                    BUSY | DENIED | FULL | CONFLICT | CLI_INTERRUPTED
                ) =>
            {
                Err(e)
            }
            _ => Err(CHANGED.into()),
        }
    }

    pub(crate) fn publish(&self, root: &Path) -> Result<String, String> {
        let source = Folder::open(&self.directory)?;
        let root = Folder::open(root)?;
        if source.id != self.folder_id {
            return Err(CHANGED.into());
        }
        writable::protect_terminal(&root.path)?;
        if source.overlaps(&root)
            && !(self.single_file && writable::separate_project(&root.path, &source.path))
        {
            return Err("Choose CLI saves outside the Unreal profiles folder.".into());
        }
        // Confirm the same files, raw bytes and identities that were shown.
        // This also catches shared files created or removed since preview.
        self.recheck()?;
        let mut stage = Staging::new(&root).map_err(|e| import_error(&e, FAILED))?;
        for file in &self.files {
            stage
                .write_at(&file.destination, file.payload(), file.modified)
                .map_err(|e| import_error(&e, FAILED))?;
        }
        if let Some(text) = &self.figures {
            stage
                .write(figures::FILE, text.as_bytes())
                .map_err(|e| import_error(&e, FAILED))?;
        }
        let copied = Folder::open(&stage.path).map_err(|_| VERIFY)?;
        let manager = CharacterManager::with_dir(stage.path.clone()).map_err(|_| VERIFY)?;
        for file in &self.files {
            let (_, bytes) = copied
                .read(file.destination.as_ref(), FILE_LIMIT)
                .map_err(|_| VERIFY)?;
            if bytes != file.payload() {
                return Err(VERIFY.into());
            }
            if file.hero {
                // Exercise the production loader against the private copy.
                // Saving here would replace the offline timestamp.
                manager
                    .load_character(&file.destination)
                    .map_err(|_| VERIFY)?;
            }
        }
        self.recheck()?;
        let ticks = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map_err(|_| FAILED)?
            .as_nanos();
        let name = format!("import-{ticks}");
        writable::protect_terminal(&root.path)?;
        let _writer = if let Some(expected) = &self.library {
            let writer = root.try_writer()?;
            if collections(&writer)? != *expected {
                return Err("Accounts changed. Press R to refresh before copying.".into());
            }
            Some(writer)
        } else {
            None
        };
        stage.finish(&name).map_err(|e| import_error(&e, FAILED))?;
        wrote();
        Ok(name)
    }
}
