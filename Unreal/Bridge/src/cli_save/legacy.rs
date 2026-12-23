//! Some older terminal versions let a hero occupy a filename that is
//! now used by a shared system. An import can keep the character and all
//! timing and progression fields by changing just the name in the new copy.
use super::{shared_name, SHARED};
use quest::character::manager::sanitize_name;
use serde_json::value::RawValue;
use std::{
    collections::{BTreeMap, HashSet},
    ffi::OsStr,
    ops::Range,
};

pub(super) struct Alias {
    pub old: String,
    token: Range<usize>,
}

impl Alias {
    /// An arbitrary damaged account file must still block the import.
    /// Require a real character whose name matches the conflicting stem.
    pub fn identify(source: &OsStr, bytes: &[u8]) -> Option<Self> {
        let record: BTreeMap<String, &RawValue> = serde_json::from_slice(bytes).ok()?;
        let value = record.get("character_name")?.get();
        let old: String = serde_json::from_str(value).ok()?;
        let stem = SHARED
            .iter()
            .find(|(file, _)| {
                file.strip_suffix(".json")
                    .is_some_and(|name| old.eq_ignore_ascii_case(name))
            })?
            .0;
        if shared_name(source).is_some_and(|(file, _)| file != stem) {
            return None;
        }
        // Parse before editing too, so a duplicate key cannot be hidden
        // by collecting the top-level raw values into a map.
        serde_json::from_slice::<quest::GameState>(bytes).ok()?;
        let start = (value.as_ptr() as usize).checked_sub(bytes.as_ptr() as usize)?;
        let token = start..start.checked_add(value.len())?;
        (bytes.get(token.clone())? == value.as_bytes()).then_some(Self { old, token })
    }

    /// All ordinary names have already been reserved. The next free
    /// suffix is deterministic, including when an existing "Deep 2" sorts
    /// after "deep.json". Never call rename_character on the original or
    /// during staging, since it rewrites the timestamp for offline gains.
    pub fn copy(&self, bytes: &[u8], used: &HashSet<String>) -> Result<Vec<u8>, String> {
        let name = (2..=2 + used.len())
            .map(|n| format!("{} {n}", self.old))
            .find(|name| !used.contains(&format!("{}.json", sanitize_name(name))))
            .ok_or("Cannot assign a separate hero filename.")?;
        let name = serde_json::to_vec(&name).map_err(|_| "Cannot prepare the imported name.")?;
        let mut result = bytes.to_vec();
        result.splice(self.token.clone(), name);
        Ok(result)
    }
}
