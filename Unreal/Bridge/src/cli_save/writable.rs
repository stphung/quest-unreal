//! Protect live Unreal accounts as carefully as the incoming CLI snapshot.
//! Only look at disk on account access or an actual save, never per frame.
#[path = "recovery.rs"]
mod recovery;
#[cfg(test)]
pub(super) use recovery::cut_after;

use super::{
    shared_name,
    storage::{Folder, Staging, Stamp},
    validation,
};
use quest::{character::manager::CharacterManager, core::paths::with_save_dir};
use std::{
    collections::BTreeMap,
    ffi::OsString,
    fs, io,
    path::{Path, PathBuf},
};

const CHANGED: &str = "Hero or shared files changed. Reopen the account with Tab before saving.";
const FAILED: &str = "Could not save. Check free space and permissions before reopening with Tab.";
const UNSAFE: &str = "Choose a separate Unreal profiles folder outside the CLI saves.";

pub(crate) fn configured_source() -> PathBuf {
    std::env::var_os("QUEST_CLI_DIR")
        .filter(|x| !x.is_empty())
        .map(PathBuf::from)
        .or_else(|| std::env::home_dir().map(|h| h.join(".quest")))
        .unwrap_or_default()
}

// Do not create even an empty directory under an original save location.
// Resolve only existing parent folders, before creating the missing suffix.
pub(crate) fn prepare_root(path: &Path, source: &Path) -> Result<(), String> {
    let full = std::path::absolute(path).map_err(|_| UNSAFE)?;
    let mut existing = full.as_path();
    while matches!(fs::symlink_metadata(existing), Err(e) if e.kind()==io::ErrorKind::NotFound) {
        existing = existing.parent().ok_or(UNSAFE)?;
    }
    let mut parent = Folder::open(existing)?;
    let suffix = full.strip_prefix(existing).map_err(|_| UNSAFE)?;
    let destination = parent.path.join(suffix);
    if destination.iter().any(|p| p.eq_ignore_ascii_case(".quest")) {
        return Err(UNSAFE.into());
    }
    let default = std::env::home_dir().map(|h| h.join(".quest"));
    for root in [Some(source), default.as_deref()]
        .into_iter()
        .flatten()
        .filter(|p| !p.as_os_str().is_empty())
    {
        // Resolve an alias to the normal CLI directory too. Only compare its
        // location here. No hero, shared data or link target file is opened.
        let root = root
            .canonicalize()
            .or_else(|_| std::path::absolute(root))
            .map_err(|_| UNSAFE)?;
        // A selected hero also imports the shared saves beside it. Check
        // that same directory boundary before creating any profile folders,
        // just as Snapshot::publish does when the copy is confirmed.
        let root = if root.is_file() {
            root.parent().ok_or(UNSAFE)?
        } else {
            root.as_path()
        };
        if destination.starts_with(root) || root.starts_with(&destination) {
            return Err(UNSAFE.into());
        }
    }
    for name in suffix {
        parent = parent.child(name)?;
    }
    Ok(())
}

pub(crate) fn read_marker(dir: &Path, name: &str) -> io::Result<String> {
    let root = Folder::open(dir).map_err(io::Error::other)?;
    let (_, bytes) = root.read(name.as_ref(), 64)?;
    String::from_utf8(bytes).map_err(|e| io::Error::new(io::ErrorKind::InvalidData, e))
}

pub(crate) fn remember(dir: &Path, name: &str, id: &str) -> Result<(), String> {
    let root = Folder::open(dir)?;
    let _lock = root.lock()?;
    let existing = match root.read(name.as_ref(), 64) {
        Ok((stamp, _)) => Some(stamp),
        Err(e) if e.kind() == io::ErrorKind::NotFound => None,
        Err(_) => return Err(CHANGED.into()),
    };
    let mut stage = Staging::new(&root).map_err(|_| FAILED)?;
    stage.write(name, id.as_bytes()).map_err(|_| FAILED)?;
    if !root.unchanged()
        || existing
            .as_ref()
            .is_some_and(|stamp| !root.verify(name.as_ref(), stamp))
    {
        return Err(CHANGED.into());
    }
    stage
        .install(name, existing.is_some())
        .map_err(|_| FAILED.into())
}

pub(crate) struct Writable {
    location: PathBuf,
    folder: Folder,
    files: BTreeMap<OsString, Stamp>,
    // Reuse the shared validation pass. Keep the warning until Quest has
    // actually saved a current Loom, even across unrelated hero edits.
    pub(crate) loom_notice: Option<&'static str>,
}

impl Writable {
    pub(crate) fn open(path: &Path) -> Result<Self, String> {
        let folder = Folder::open(path)?;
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
        let manager = CharacterManager::with_dir(folder.path.clone()).map_err(|_| CHANGED)?;
        for hero in manager.list_characters().map_err(|_| CHANGED)? {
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
        };
        account.check()?;
        Ok(account)
    }

    pub(crate) fn heroes(&self) -> Result<Vec<quest::character::manager::CharacterInfo>, String> {
        CharacterManager::with_dir(self.folder.path.clone())
            .and_then(|manager| manager.list_characters())
            .map_err(|_| CHANGED.to_owned())
    }

    pub(crate) fn check(&self) -> Result<(), String> {
        if Folder::open(&self.location)?.id != self.folder.id
            || recovery::pending(&self.folder)
            || self.folder.profile_files()? != self.files
        {
            return Err(CHANGED.into());
        }
        Ok(())
    }

    pub(crate) fn name_taken(&self, file: &str) -> bool {
        shared_name(file.as_ref()).is_some()
            || !matches!(fs::symlink_metadata(self.folder.path.join(file)),Err(e) if e.kind()==io::ErrorKind::NotFound)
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
        if !with_save_dir(&stage.path, || apply(&manager)) {
            return Ok(false);
        }

        let scratch = Folder::open(&stage.path)?;
        let mut loom_notice = self.loom_notice;
        let mut prepared = Vec::with_capacity(outputs.len());
        for name in outputs {
            // save_files intentionally ignores I/O errors. Verify all outputs
            // first, including the account files, before publishing any.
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
        recovery::publish(self, &scratch, &mut stage, &prepared, remove.as_ref())?;
        self.files = self.folder.profile_files()?;
        self.loom_notice = loom_notice;
        Ok(true)
    }
}
