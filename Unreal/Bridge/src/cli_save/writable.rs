//! Protect live Unreal accounts as carefully as the incoming CLI snapshot.
//! Only look at disk on account access or an actual save, never per frame.
#[path = "recovery.rs"]
pub(super) mod recovery;
pub(super) use recovery::{checksum, pending};
#[cfg(test)]
pub(super) use recovery::{cut_after, fail_after};

use super::{
    shared_name,
    storage::{Folder, Record, Staging, Stamp},
    validation,
};
use quest::{
    character::manager::CharacterManager,
    core::{paths::with_staged_save_dir, save_file::with_locked_account},
};
use std::{
    collections::BTreeMap,
    ffi::OsString,
    fs, io,
    path::{Path, PathBuf},
};

const CHANGED: &str = "Hero or shared files changed. Reopen the account with Tab before saving.";
const FAILED: &str = "Could not save. Check free space and permissions before reopening with Tab.";
const UNSAFE: &str =
    "Unreal profiles overlap terminal Quest saves. Keep Saved/QuestProfiles outside the terminal save folder.";

fn configured(key: &str) -> Option<PathBuf> {
    std::env::var_os(key)
        .filter(|p| !p.is_empty())
        .map(PathBuf::from)
}

fn default_cli() -> Option<PathBuf> {
    std::env::home_dir().map(|home| home.join(".quest"))
}

pub(crate) fn configured_source() -> PathBuf {
    configured("QUEST_IMPORT_SOURCE")
        .or_else(|| configured("QUEST_CLI_DIR"))
        .or_else(|| configured("QUEST_TERMINAL_ROOT"))
        .or_else(default_cli)
        .unwrap_or_default()
}

// Keep the existing part canonical even if a configured root has moved or has
// never been created. A missing suffix must not escape via a parent component.
fn existing_prefix(path: &Path) -> Result<(&Path, &Path), String> {
    let mut existing = path;
    while matches!(fs::symlink_metadata(existing), Err(e) if e.kind()==io::ErrorKind::NotFound) {
        existing = existing.parent().ok_or(UNSAFE)?;
    }
    let suffix = path.strip_prefix(existing).map_err(|_| UNSAFE)?;
    if suffix
        .components()
        .any(|c| !matches!(c, std::path::Component::Normal(_)))
    {
        return Err(UNSAFE.into());
    }
    Ok((existing, suffix))
}

// Review paths can change, but the real CLI locations stay protected even
// when the launcher is explicitly pointed at a different file. Check again
// before publishing a copy, recovering an account or making a live save.
pub(super) fn protect_terminal(destination: &Path) -> Result<(), String> {
    if destination.iter().any(|p| p.eq_ignore_ascii_case(".quest")) {
        return Err(UNSAFE.into());
    }
    for root in [
        default_cli(),
        configured("QUEST_TERMINAL_ROOT"),
        configured("QUEST_CLI_DIR"),
    ]
    .into_iter()
    .flatten()
    .collect::<std::collections::BTreeSet<_>>()
    {
        let full = std::path::absolute(root).map_err(|_| UNSAFE)?;
        let (existing, suffix) = existing_prefix(&full)?;
        let root = existing
            .canonicalize()
            .map_err(|_| {
                "Cannot verify the terminal save path. Check its location and permissions."
            })?
            .join(suffix);
        if destination.starts_with(&root) || root.starts_with(destination) {
            return Err(UNSAFE.into());
        }
    }
    Ok(())
}

// A loose hero export may be in a broad folder such as the user's home.
// Only that file and its shared siblings are read. The writable tree must
// have its own existing project directory strictly below that folder.
pub(super) fn separate_project(destination: &Path, source: &Path) -> bool {
    destination.ends_with("Saved/QuestProfiles")
        && destination.ancestors().nth(2).is_some_and(|project| {
            project != source && project.starts_with(source) && project.is_dir()
        })
}

pub(super) fn check_selection(destination: &Path, source: &Path) -> Result<(), String> {
    // Missing exports go to the picker, where a replacement can be chosen.
    let Ok(selected) = source.canonicalize() else {
        return Ok(());
    };
    let folder = if selected.is_file() {
        let folder = selected.parent().ok_or(UNSAFE)?;
        if separate_project(destination, folder) {
            return Ok(());
        }
        folder
    } else {
        selected.as_path()
    };
    if folder.starts_with(destination) || destination.starts_with(folder) {
        return Err(
            "Choose a separate export file or a save folder outside Unreal profiles.".into(),
        );
    }
    Ok(())
}

// Do not create even an empty directory under an original save location.
pub(crate) fn prepare_root(path: &Path, source: &Path) -> Result<(), String> {
    let full = std::path::absolute(path).map_err(|_| UNSAFE)?;
    let (existing, suffix) = existing_prefix(&full)?;
    let mut parent = Folder::open(existing)?;
    let destination = parent.path.join(suffix);
    protect_terminal(&destination)?;
    check_selection(&destination, source)?;
    for name in suffix {
        parent = parent.child(name)?;
    }
    Ok(())
}

pub(crate) fn read_marker(dir: &Path, name: &str) -> io::Result<String> {
    read_note(dir, name, MARKER)
}

pub(crate) fn remember(dir: &Path, name: &str, id: &str) -> Result<(), String> {
    write_note(dir, name, id, MARKER)
}

const MARKER: u64 = 64;

/// A small file of our own beside the saves. Quest never reads it.
pub(crate) fn read_note(dir: &Path, name: &str, limit: u64) -> io::Result<String> {
    let root = Folder::open(dir).map_err(io::Error::other)?;
    let (_, bytes) = root.read(name.as_ref(), limit)?;
    String::from_utf8(bytes).map_err(|e| io::Error::new(io::ErrorKind::InvalidData, e))
}

pub(crate) fn write_note(dir: &Path, name: &str, text: &str, limit: u64) -> Result<(), String> {
    let root = Folder::open(dir)?;
    protect_terminal(&root.path)?;
    let _lock = root.lock()?;
    let existing = match root.read(name.as_ref(), limit) {
        Ok((stamp, _)) => Some(stamp),
        Err(e) if e.kind() == io::ErrorKind::NotFound => None,
        Err(_) => return Err(CHANGED.into()),
    };
    let mut stage = Staging::new(&root).map_err(|_| FAILED)?;
    stage.write(name, text.as_bytes()).map_err(|_| FAILED)?;
    if !root.unchanged()
        || existing
            .as_ref()
            .is_some_and(|stamp| !root.verify(name.as_ref(), stamp))
    {
        return Err(CHANGED.into());
    }
    stage
        .install(name, existing.is_some())
        .map_err(|_| FAILED)?;
    super::wrote();
    Ok(())
}

/// A lobby hint for an inactive account. Never start a character manager,
/// replay a pending write or load shared progress just to draw this list.
pub(crate) fn peek_heroes(path: &Path) -> Result<Vec<serde_json::Value>, String> {
    let folder = Folder::open(path)?;
    protect_terminal(&folder.path)?;
    let _lock = folder.lock()?;
    if recovery::pending(&folder) {
        return Err(CHANGED.into());
    }
    let files = folder.profile_files()?;
    let mut heroes = vec![];
    for (name, stamp) in &files {
        if shared_name(name).is_some() {
            continue;
        }
        let (actual, bytes) = folder.read(name, super::FILE_LIMIT).map_err(|_| CHANGED)?;
        if actual != *stamp {
            return Err(CHANGED.into());
        }
        if let Some(hero) = validation::hero(&bytes)? {
            heroes.push((hero.saved, hero.summary));
        }
    }
    if !folder.unchanged() || files != folder.profile_files()? {
        return Err(CHANGED.into());
    }
    heroes.sort_by_key(|(saved, _)| std::cmp::Reverse(*saved));
    Ok(heroes.into_iter().map(|(_, summary)| summary).collect())
}

pub(crate) struct Writable {
    location: PathBuf,
    folder: Folder,
    files: BTreeMap<OsString, Stamp>,
    // Reuse the shared validation pass. Keep the warning until Quest has
    // actually saved a current Loom, even across unrelated hero edits.
    pub(crate) loom_notice: Option<&'static str>,
    // What a save that stopped part way was writing.
    unfinished: Vec<(String, Record)>,
}

impl Writable {
    pub(crate) fn open(path: &Path) -> Result<Self, String> {
        let folder = Folder::open(path)?;
        protect_terminal(&folder.path)?;
        let _lock = folder.lock()?;
        recovery::finish_pending(&folder)?;
        // Check all links before the stock selector attempts any path reads.
        let files = folder.profile_files()?;
        let mut loom_notice = None;
        for name in files.keys() {
            if let Some((canonical, label)) = shared_name(name) {
                let why = format!(
                    "Cannot load shared {label} progress. Restore a backup or switch with Tab."
                );
                if !folder.verify(canonical.as_ref(), &files[name]) {
                    return Err(why);
                }
                let (_, bytes) = folder.read(name, u64::MAX).map_err(|_| why.clone())?;
                let notice = validation::shared(canonical, &bytes).map_err(|_| why)?;
                if canonical == "loom.json" {
                    loom_notice = notice;
                }
            }
        }
        // The directory is already locked here. The stock manager would
        // otherwise wait for this same lock on both open and list.
        let heroes = with_locked_account(&folder.path, || {
            CharacterManager::with_dir(folder.path.clone()).and_then(|m| m.list_characters())
        })
        .map_err(|_| CHANGED)?;
        for hero in heroes {
            // Corrupt slots keep the CLI's exact-name deletion flow. Playable
            // files must own their sanitized destination, never a sibling's.
            if hero.is_corrupted {
                continue;
            }
            let (stamp, bytes) = folder
                .read(hero.filename.as_ref(), u64::MAX)
                .map_err(|_| CHANGED)?;
            let target = validation::hero(&bytes)?.ok_or(CHANGED)?.filename;
            if !folder.verify(target.as_ref(), &stamp) {
                return Err("A hero filename conflicts with its save name. Import a separate backup with Tab.".into());
            }
        }
        let account = Self {
            location: path.to_owned(),
            folder,
            files,
            loom_notice,
            unfinished: vec![],
        };
        account.check()?;
        Ok(account)
    }

    pub(crate) fn heroes(&self) -> Result<Vec<quest::character::manager::CharacterInfo>, String> {
        self.check()?;
        CharacterManager::with_dir(self.folder.path.clone())
            .and_then(|manager| manager.list_characters())
            .map_err(|_| CHANGED.to_owned())
    }

    pub(crate) fn check(&self) -> Result<(), String> {
        protect_terminal(&self.folder.path)?;
        self.folder.check_cli_save()?;
        if Folder::open(&self.location)?.id != self.folder.id
            || recovery::pending(&self.folder)
            || self.folder.profile_files()? != self.files
        {
            return Err(CHANGED.into());
        }
        Ok(())
    }

    /// A save that stopped between two files looks like someone else's change
    /// until it is finished. Accept the result only if every new file is ours.
    fn finish(&mut self) -> Result<(), String> {
        if self.unfinished.is_empty() {
            return Ok(());
        }
        let _lock = self.folder.lock()?;
        recovery::finish_pending(&self.folder)?;
        let files = self.folder.profile_files()?;
        let ours = files.iter().all(|(name, stamp)| {
            self.files.get(name) == Some(stamp)
                || self
                    .unfinished
                    .iter()
                    .any(|(file, sealed)| name == file.as_str() && stamp.installed(*sealed))
        });
        if ours && self.files.keys().all(|name| files.contains_key(name)) {
            self.files = files;
        }
        self.unfinished.clear();
        Ok(())
    }

    /// Why this session can't save here any more. None if only the write failed.
    pub(crate) fn lost(&self) -> Option<String> {
        if self.unfinished.is_empty() {
            self.check().err()
        } else {
            None
        }
    }

    pub(crate) fn path(&self) -> &Path {
        &self.location
    }

    pub(crate) fn name_taken(&self, file: &str) -> bool {
        shared_name(file.as_ref()).is_some()
            || !matches!(fs::symlink_metadata(self.folder.path.join(file)),Err(e) if e.kind()==io::ErrorKind::NotFound)
    }

    /// The lobby may still have achievements from a debug run. Give Quest
    /// the saved account to edit, even when no hero has been selected.
    pub(crate) fn save_selected_title(
        &mut self,
        title: Option<quest::AchievementId>,
    ) -> Result<bool, String> {
        let file = "achievements.json";
        self.update(None, &[file.into()], |_, folder, stage| {
            match folder.read(file.as_ref(), u64::MAX) {
                Ok((_, bytes)) => stage.write(file, &bytes).map_err(|_| FAILED)?,
                Err(e) if e.kind() == io::ErrorKind::NotFound => (),
                Err(_) => return Err(CHANGED.into()),
            }
            Ok(quest::achievements::save_selected_title(title).is_ok())
        })
    }

    /// Run the stock serializer or character editor on a private scratch copy.
    /// Existing files stay untouched on a validation failure, cancelled form
    /// or short write. Only complete files are renamed into the live account.
    pub(crate) fn change(
        &mut self,
        old: Option<&str>,
        outputs: &[String],
        apply: impl FnOnce(&CharacterManager) -> bool,
    ) -> Result<bool, String> {
        self.update(old, outputs, |manager, _, _| Ok(apply(manager)))
    }

    fn update(
        &mut self,
        old: Option<&str>,
        outputs: &[String],
        apply: impl FnOnce(&CharacterManager, &Folder, &mut Staging<'_>) -> Result<bool, String>,
    ) -> Result<bool, String> {
        self.finish()?;
        self.check()?;
        let mut stage = Staging::for_save(&self.folder).map_err(|_| FAILED)?;
        if let Some(input) = old {
            if !input.ends_with(".json") || shared_name(input.as_ref()).is_some() {
                return Err("Cannot delete or rename shared progress.".into());
            }
            let (_, bytes) = self
                .folder
                .read(input.as_ref(), u64::MAX)
                .map_err(|_| CHANGED)?;
            stage.write(input, &bytes).map_err(|_| FAILED)?;
        }
        for name in outputs {
            stage.expect(name).map_err(|_| FAILED)?;
        }
        let manager = CharacterManager::with_dir(stage.path.clone()).map_err(|_| FAILED)?;
        if !with_staged_save_dir(manager.save_dir(), || {
            apply(&manager, &self.folder, &mut stage)
        })? {
            return Ok(false);
        }

        let scratch = Folder::open(&stage.path)?;
        let mut loom_notice = self.loom_notice;
        let mut prepared = Vec::with_capacity(outputs.len());
        for name in outputs {
            // Verify every output, including the account files, before publishing any.
            stage.seal(name).map_err(|_| FAILED)?;
            let (sealed, bytes) = scratch.read(name.as_ref(), u64::MAX).map_err(|_| FAILED)?;
            let prior = self.folder.entry(name.as_ref()).map_err(|_| CHANGED)?;
            prepared.push((
                name.clone(),
                prior.as_ref().map(Stamp::record),
                sealed.record(),
                recovery::checksum(&bytes),
            ));
            if let Some((file, _)) = shared_name(name.as_ref()) {
                let notice = validation::shared(file, &bytes).map_err(|_| FAILED)?;
                if file == "loom.json" {
                    loom_notice = notice;
                }
            } else {
                manager.load_character(name).map_err(|_| FAILED)?;
            }
        }
        let _lock = self.folder.lock()?;
        self.check()?;
        // Same-filename renames (including case-only changes) replace a
        // single file. Do not subsequently remove that same directory entry.
        let remove = if let Some(input) = old {
            let prior = self
                .folder
                .entry(input.as_ref())
                .map_err(|_| CHANGED)?
                .ok_or(CHANGED)?
                .record();
            (!prepared
                .iter()
                .any(|(_, existing, _, _)| *existing == Some(prior)))
            .then(|| (input.to_owned(), prior))
        } else {
            None
        };
        self.unfinished = prepared
            .iter()
            .map(|(name, _, sealed, _)| (name.clone(), *sealed))
            .collect();
        recovery::publish(self, &scratch, &mut stage, &prepared, remove.as_ref())?;
        self.files = self.folder.profile_files()?;
        self.unfinished.clear();
        self.loom_notice = loom_notice;
        super::wrote();
        Ok(true)
    }
}
