//! One outstanding local save per locked account. A private marker appears
//! atomically after every output has been sealed, before the first rename.
//! It records identities and file stamps, never another copy of a save.
//! Without this marker no directory is ever considered for recovery.
use super::{validation, Folder, Staging, Stamp, Writable, CHANGED, FAILED};
use crate::cli_save::{
    import_error, shared_name,
    storage::{private, Identity, Record},
    FILE_LIMIT, FOLDER_LIMIT, SHARED,
};
use std::{collections::BTreeSet, fs, io, path::Path};

pub(in crate::cli_save) const MARKER: &str = ".quest-pending-v1";
const LIMIT: u64 = 1024 * 1024;
const CONFLICT: &str =
    "Interrupted save conflicts with account files. Restore a backup or switch with Tab.";

// Output name, original stamp, sealed stamp, checksum of the sealed bytes.
type Target = (String, Option<Record>, Record, u64);
type Removal = (String, Record);
type Plan = (
    Identity,
    Identity,
    String,
    BTreeSet<Record>,
    Vec<Target>,
    Option<Removal>,
);

pub(in crate::cli_save) fn pending(root: &Folder) -> bool {
    !matches!(fs::symlink_metadata(root.path.join(MARKER)), Err(e) if e.kind() == io::ErrorKind::NotFound)
}

// Stable FNV-1a check for accidental edits preserving length and mtime.
// File identities, permissions and exclusive moves are checked separately.
pub(in crate::cli_save) fn checksum(data: &[u8]) -> u64 {
    data.iter().fold(0xcbf29ce484222325, |h, b| {
        (h ^ u64::from(*b)).wrapping_mul(0x100000001b3)
    })
}

fn hero_name(name: &str) -> bool {
    name.strip_suffix(".json").is_some_and(|stem| {
        !stem.is_empty() && quest::character::manager::sanitize_name(stem) == stem
    }) && shared_name(name.as_ref()).is_none()
}

fn valid_batch(outputs: &[Target], remove: Option<&Removal>) -> bool {
    let Some((hero, prior, _, _)) = outputs.first() else {
        return false;
    };
    if !hero_name(hero) {
        return false;
    }
    if let Some((old, _)) = remove {
        return outputs.len() == 1
            && prior.is_none()
            && old != hero
            && hero_name(&old.to_lowercase());
    }
    // The original serializer always writes achievements, followed by a
    // subset of the discovered systems in the same canonical order.
    let mut allowed = SHARED.iter();
    outputs.get(1).is_some_and(|t| t.0 == SHARED[0].0)
        && outputs[1..]
            .iter()
            .all(|t| allowed.any(|(name, _)| t.0 == *name))
}

pub(super) fn publish(
    account: &Writable,
    scratch: &Folder,
    stage: &mut Staging<'_>,
    outputs: &[Target],
    remove: Option<&Removal>,
) -> Result<(), String> {
    // One rename or unlink is already atomic.
    let marker = if outputs.len() + usize::from(remove.is_some()) > 1 {
        if !valid_batch(outputs, remove) {
            return Err(FAILED.into());
        }
        let name = scratch
            .path
            .file_name()
            .and_then(|n| n.to_str())
            .ok_or(FAILED)?;
        let before: BTreeSet<_> = account.files.values().map(Stamp::record).collect();
        let data =
            serde_json::to_vec(&(account.folder.id, scratch.id, name, before, outputs, remove))
                .map_err(|_| FAILED)?;
        if data.len() as u64 > LIMIT {
            return Err(FAILED.into());
        }
        Some(stage.arm(MARKER, &data).map_err(|_| FAILED)?)
    } else {
        None
    };
    install(
        &account.folder,
        scratch,
        stage,
        outputs,
        remove,
        marker.as_ref(),
    )
}

fn install(
    root: &Folder,
    scratch: &Folder,
    stage: &mut Staging<'_>,
    outputs: &[Target],
    remove: Option<&Removal>,
    marker: Option<&Stamp>,
) -> Result<(), String> {
    #[cfg(test)]
    cut_point()?;
    for (name, prior, sealed, _) in outputs {
        if !root.unchanged()
            || !scratch.unchanged()
            || entry(root, name)? != *prior
            || entry(scratch, name)? != Some(*sealed)
        {
            return Err(CHANGED.into());
        }
        stage.install(name, prior.is_some()).map_err(|_| FAILED)?;
        #[cfg(test)]
        cut_point()?;
    }
    if let Some((name, prior)) = remove {
        if !root.unchanged() || entry(root, name)? != Some(*prior) {
            return Err(CHANGED.into());
        }
        root.remove_file(name.as_ref()).map_err(|_| FAILED)?;
        #[cfg(test)]
        cut_point()?;
    }
    if let Some(marker) = marker {
        stage.retire(MARKER, marker).map_err(|_| FAILED)?;
    }
    Ok(())
}

fn entry(dir: &Folder, name: &str) -> Result<Option<Record>, &'static str> {
    Ok(dir
        .entry(name.as_ref())
        .map_err(|e| import_error(&e, CONFLICT))?
        .as_ref()
        .map(Stamp::record))
}

// Verification is read-only. Only an account opened for writing may resume
// the stage. An importer sees the same transaction through a private overlay.
pub(in crate::cli_save) struct Verified {
    pub scratch: Folder,
    pub marker: Stamp,
    pub outputs: Vec<Target>,
    pub moved: usize,
    pub remove: Option<Removal>,
}

pub(in crate::cli_save) fn verify(
    root: &Folder,
    importing: bool,
) -> Result<Option<Verified>, String> {
    if !pending(root) {
        return Ok(None);
    }
    let own_root = |p: &Path| p.file_name().is_some_and(|v| v == "QuestProfiles");
    let own_copy = root.path.parent().is_some_and(own_root)
        && root
            .path
            .file_name()
            .and_then(|n| n.to_str())
            .and_then(|s| s.strip_prefix("import-"))
            .is_some_and(|s| {
                !s.is_empty() && s.len() <= 39 && s.bytes().all(|b| b.is_ascii_digit())
            });
    if !own_root(&root.path) && !own_copy {
        return Err(CONFLICT.into());
    }
    let (marker, bytes) = root
        .read(MARKER.as_ref(), LIMIT)
        .map_err(|e| import_error(&e, CONFLICT))?;
    let (account, directory, name, before, outputs, mut remove): Plan =
        serde_json::from_slice(&bytes).map_err(|_| CONFLICT)?;
    if !private(&root.path.join(MARKER))
        || account != root.id
        || !valid_batch(&outputs, remove.as_ref())
        || !name
            .strip_prefix(".quest-save-")
            .is_some_and(|s| s.len() == 32 && s.bytes().all(|b| b.is_ascii_hexdigit()))
    {
        return Err(CONFLICT.into());
    }
    let scratch = Folder::open(&root.path.join(&name)).map_err(|e| match e.as_str() {
        crate::cli_save::BUSY | crate::cli_save::DENIED => e,
        _ => CONFLICT.into(),
    })?;
    if directory != scratch.id || !private(&scratch.path) {
        return Err(CONFLICT.into());
    }

    let current = root.profile_files()?;
    let mut reconstructed: BTreeSet<_> = current.values().map(Stamp::record).collect();
    let mut remaining = FOLDER_LIMIT;
    let mut moved = 0;
    let mut hero_id = None;
    for (index, (path, prior, sealed, sum)) in outputs.iter().enumerate() {
        if importing {
            if sealed.1 > remaining.min(FILE_LIMIT) {
                return Err(CONFLICT.into());
            }
            remaining -= sealed.1;
        }
        // An interruption can leave only a prefix installed. Reconstruct the
        // pre-save account from that prefix, including unrelated heroes.
        let source = match entry(&scratch, path)? {
            Some(stamp) if stamp == *sealed && entry(root, path)? == *prior => &scratch,
            None if moved == index => root,
            _ => return Err(CONFLICT.into()),
        };
        let (stamp, data) = source
            .read(path.as_ref(), sealed.1)
            .map_err(|e| import_error(&e, CONFLICT))?;
        if !private(&source.path.join(path)) || !stamp.installed(*sealed) || checksum(&data) != *sum
        {
            return Err(CONFLICT.into());
        }
        if source.id == root.id {
            if !reconstructed.remove(&stamp.record())
                || prior.is_some_and(|old| !reconstructed.insert(old))
            {
                return Err(CONFLICT.into());
            }
            moved += 1;
        }
        if let Some((shared, _)) = shared_name(path.as_ref()) {
            validation::shared(shared, &data).map_err(|_| CONFLICT)?;
        } else {
            let hero = validation::hero(&data)
                .map_err(|_| CONFLICT)?
                .ok_or(CONFLICT)?;
            if hero.filename != *path {
                return Err(CONFLICT.into());
            }
            hero_id = Some(hero.id);
        }
    }
    if let Some((path, prior)) = &remove {
        match entry(root, path)? {
            Some(stamp) if stamp == *prior => {
                if importing && prior.1 > FILE_LIMIT {
                    return Err(CONFLICT.into());
                }
                let (stamp, data) = root
                    .read(path.as_ref(), prior.1)
                    .map_err(|e| import_error(&e, CONFLICT))?;
                let old = validation::hero(&data)
                    .map_err(|_| CONFLICT)?
                    .ok_or(CONFLICT)?;
                if !root.verify(old.filename.as_ref(), &stamp) || Some(old.id) != hero_id {
                    return Err(CONFLICT.into());
                }
            }
            None if moved == outputs.len() && reconstructed.insert(*prior) => remove = None,
            _ => return Err(CONFLICT.into()),
        }
    }
    let count = fs::read_dir(&scratch.path)
        .map_err(|e| import_error(&e, CONFLICT))?
        .count();
    if count != outputs.len() - moved
        || before != reconstructed
        || current != root.profile_files()?
        || !root.verify(MARKER.as_ref(), &marker)
    {
        return Err(CONFLICT.into());
    }
    Ok(Some(Verified {
        scratch,
        marker,
        outputs,
        moved,
        remove,
    }))
}

pub(super) fn finish_pending(root: &Folder) -> Result<(), String> {
    let Some(Verified {
        scratch,
        marker,
        outputs,
        moved,
        remove,
    }) = verify(root, false)?
    else {
        return Ok(());
    };
    let mut stage = Staging::resume(root, &scratch).map_err(|_| CONFLICT)?;
    install(
        root,
        &scratch,
        &mut stage,
        &outputs[moved..],
        remove.as_ref(),
        Some(&marker),
    )
}

// Stop after this many writes, either by ending the process or by failing once.
#[cfg(test)]
thread_local! {
    static CUT: std::cell::Cell<Option<(usize, bool)>> = const { std::cell::Cell::new(None) };
}
#[cfg(test)]
pub(crate) fn cut_after(writes: usize) {
    CUT.set(Some((writes, true)));
}
#[cfg(test)]
pub(crate) fn fail_after(writes: usize) {
    CUT.set(Some((writes, false)));
}
#[cfg(test)]
fn cut_point() -> Result<(), String> {
    match CUT.get() {
        Some((0, true)) => std::process::exit(73),
        Some((0, false)) => {
            CUT.set(None);
            return Err(FAILED.into());
        }
        Some((left, end)) => CUT.set(Some((left - 1, end))),
        None => (),
    }
    Ok(())
}
