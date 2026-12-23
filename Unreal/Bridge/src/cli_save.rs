//! Copy CLI progress into an independent, newly created Unreal account.
//!
//! Inspection is read-only and never sets Quest's save directory, starts a
//! session, or invokes the CLI's "create on open" manager on the source.
//! Only confirmed, byte-for-byte copies are visible to the profile selector.
mod storage;
#[cfg(test)]
mod tests;
mod validation;
mod writable;
pub(crate) use writable::{configured_source, prepare_root, read_marker, remember, Writable};

use quest::character::manager::CharacterManager;
use serde_json::{json, Value};
use std::{
    collections::HashSet,
    ffi::{OsStr, OsString},
    fs, io,
    path::{Path, PathBuf},
    time::{SystemTime, UNIX_EPOCH},
};
use storage::{Folder, Identity, Staging, Stamp};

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
const LOOM_HERO: &str = "The hero Loom conflicts with shared progress. In a separate copy, select Loom on the CLI roster and press R to choose an unused name. Renaming resets offline time.";
const CHANGED: &str = "CLI saves changed. Close Quest and preview them again.";
const FAILED: &str = "Could not create a private Unreal copy. Check free space and permissions.";
const VERIFY: &str = "The new copy failed verification. No account was imported.";

#[derive(PartialEq, Eq)]
struct Save {
    source: OsString,
    destination: String,
    stamp: Stamp,
    bytes: Vec<u8>,
    hero: bool,
}

#[derive(PartialEq, Eq)]
pub(crate) struct Snapshot {
    origin: PathBuf,
    directory: PathBuf,
    folder_id: Identity,
    single_file: bool,
    files: Vec<Save>,
    summary: Value,
}

fn shared_name(name: &OsStr) -> Option<(&'static str, &'static str)> {
    SHARED
        .into_iter()
        .find(|(filename, _)| name.eq_ignore_ascii_case(*filename))
}

// The CLI historically allowed a hero called Loom before the account
// discovered that system. Diagnose a real character, never a damaged Loom
// object, and leave both the source and its offline timestamp untouched.
fn loom_hero(bytes: &[u8]) -> bool {
    serde_json::from_slice::<quest::GameState>(bytes)
        .is_ok_and(|s| quest::character::manager::sanitize_name(&s.character_name) == "loom")
}

fn candidates(folder: &Folder, chosen: Option<&OsStr>) -> Result<Vec<OsString>, String> {
    let Some(hero) = chosen else {
        return folder.names();
    };
    if shared_name(hero).is_some()
        || !Path::new(hero)
            .extension()
            .is_some_and(|ext| ext.eq_ignore_ascii_case("json"))
    {
        if hero.eq_ignore_ascii_case("loom.json")
            && folder
                .read(hero, FILE_LIMIT)
                .is_ok_and(|(_, bytes)| loom_hero(&bytes))
        {
            return Err(LOOM_HERO.into());
        }
        return Err("Choose a hero JSON file or the full CLI save folder.".into());
    }
    // A single-file selection is deliberately narrow. Don't open other
    // heroes or unrelated JSON files alongside an exported character.
    let mut names = vec![hero.to_owned()];
    for (name, label) in SHARED {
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
    let meta =
        fs::symlink_metadata(&origin).map_err(|_| "Cannot find CLI saves at this location.")?;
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
    let mut files = Vec::new();
    let mut destinations = HashSet::new();
    let mut ids = HashSet::new();
    let mut heroes = Vec::new();
    let mut shared = Vec::new();
    let mut warnings = Vec::new();
    let mut remaining = FOLDER_LIMIT;
    let names = candidates(&folder, chosen)?;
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
    for name in names {
        let (stamp, bytes) =
            folder
                .read(&name, FILE_LIMIT.min(remaining))
                .map_err(|err| match err.kind() {
                    io::ErrorKind::FileTooLarge => {
                        "Save data is too large. Choose a single hero file.".to_owned()
                    }
                    _ => format!(
                        "Cannot safely read {}. Close Quest and check for links.",
                        safe_label(&name)
                    ),
                })?;
        remaining -= stamp.len;
        let (destination, hero) = if let Some((filename, label)) = shared_name(&name) {
            // Original shared loaders fall back to empty progress on bad
            // JSON. Detect that here instead of silently accepting data loss.
            if let Some(notice) = validation::shared(filename, &bytes).map_err(|why| {
                if filename == "loom.json" && loom_hero(&bytes) {
                    LOOM_HERO.to_owned()
                } else {
                    format!("Cannot import {label}. {why}")
                }
            })? {
                // A reset affects the whole account. Put it before skipped
                // exports even when the preview has room for only two lines.
                warnings.insert(0, notice.to_owned());
            }
            shared.push(label);
            (filename.to_owned(), false)
        } else {
            match validation::hero(&bytes) {
                Ok(Some(hero)) => {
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
                    // A standalone export can have a different filename.
                    let why = if loom_hero(&bytes) { LOOM_HERO } else { why };
                    if chosen.is_some() {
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
        files.push(Save {
            source: name,
            destination,
            stamp,
            bytes,
            hero,
        });
    }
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
    if !folder.unchanged() || !files.iter().all(|f| folder.verify(&f.source, &f.stamp)) {
        return Err(CHANGED.into());
    }
    Ok(Snapshot {
        single_file: chosen.is_some(),
        origin,
        directory: folder.path,
        folder_id: folder.id,
        files,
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
    inspect(source)
}

impl Snapshot {
    pub(crate) fn shared_only(&self) -> bool {
        self.files.iter().all(|file| !file.hero)
    }

    pub(crate) fn warning_count(&self) -> usize {
        self.summary["warnings"].as_array().map_or(0, Vec::len)
    }

    pub(crate) fn preview(&self) -> Value {
        self.summary.clone()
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
        if inspect(&self.origin).as_ref() != Ok(self) {
            return Err(CHANGED.into());
        }
        let mut stage = Staging::new(&root).map_err(|_| FAILED)?;
        for file in &self.files {
            stage
                .write(&file.destination, &file.bytes)
                .map_err(|_| FAILED)?;
        }
        let copied = Folder::open(&stage.path).map_err(|_| VERIFY)?;
        let manager = CharacterManager::with_dir(stage.path.clone()).map_err(|_| VERIFY)?;
        for file in &self.files {
            let (_, bytes) = copied
                .read(file.destination.as_ref(), FILE_LIMIT)
                .map_err(|_| VERIFY)?;
            if bytes != file.bytes {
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
        if !source.unchanged()
            || !self
                .files
                .iter()
                .all(|f| source.verify(&f.source, &f.stamp))
        {
            return Err(CHANGED.into());
        }
        let ticks = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map_err(|_| FAILED)?
            .as_nanos();
        let name = format!("import-{ticks}");
        writable::protect_terminal(&root.path)?;
        stage.finish(&name).map_err(|_| FAILED)?;
        Ok(name)
    }
}
