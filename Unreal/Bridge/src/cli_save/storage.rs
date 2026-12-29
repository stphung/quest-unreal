//! Directory-relative I/O. Never follow a save link or expose partially
//! copied files to the account selector. The rules are here. The two halves
//! of `sys` hold only the calls that macOS and Windows spell differently.
#[cfg_attr(unix, path = "storage/unix.rs")]
#[cfg_attr(windows, path = "storage/windows.rs")]
mod sys;
use std::{
    ffi::{OsStr, OsString},
    fs::{self, File},
    io::{self, Read, Write},
    path::{Path, PathBuf},
    time::SystemTime,
};
use sys::Dir;

pub(super) type Identity = (u64, u64);

/// What the system says about one entry, without following a link.
struct Facts {
    id: Identity,
    len: u64,
    times: (i64, i64, i64, i64),
    // An ordinary file with no other name.
    single: bool,
    folder: bool,
    private: bool,
}

/// Only this player can read or change it.
pub(super) fn private(path: &Path) -> bool {
    sys::look(path).is_ok_and(|entry| entry.private)
}

#[cfg(test)]
pub(super) fn identity(path: &Path) -> Identity {
    sys::look(path).unwrap().id
}

fn component(name: &OsStr) -> io::Result<()> {
    if Path::new(name).file_name() != Some(name) {
        return Err(io::ErrorKind::InvalidInput.into());
    }
    Ok(())
}

#[derive(PartialEq, Eq, Debug)]
pub(super) struct Stamp {
    pub id: Identity,
    pub len: u64,
    times: (i64, i64, i64, i64),
}
pub(super) type Record = (Identity, u64, (i64, i64), (i64, i64));
impl Stamp {
    pub fn record(&self) -> Record {
        let (ms, mn, cs, cn) = self.times;
        (self.id, self.len, (ms, mn), (cs, cn))
    }
    // Publishing via rename changes ctime, never inode, length or mtime.
    pub fn installed(&self, expected: Record) -> bool {
        let (id, len, mtime, _) = self.record();
        (id, len, mtime) == (expected.0, expected.1, expected.2)
    }
}

fn stamp(entry: Facts) -> io::Result<Stamp> {
    if !entry.single {
        return Err(io::ErrorKind::InvalidData.into());
    }
    Ok(Stamp {
        id: entry.id,
        len: entry.len,
        times: entry.times,
    })
}

fn stamp_at(path: &Path) -> io::Result<Stamp> {
    stamp(sys::look(path)?)
}

fn stamp_of(file: &File) -> io::Result<Stamp> {
    stamp(sys::facts(file)?)
}

pub(super) struct Folder {
    pub path: PathBuf,
    dir: Dir,
    pub id: Identity,
}

impl Folder {
    pub fn open(path: &Path) -> Result<Self, String> {
        // Check every component before canonicalizing. A trailing slash on
        // a symlink can otherwise make lstat report the target as a folder.
        // macOS reserves a few aliases at the root of its system volume.
        let absolute = std::path::absolute(path).map_err(|_| "Cannot resolve this save folder.")?;
        let path: PathBuf = absolute.components().collect();
        for parent in path.ancestors().skip(1) {
            if cfg!(target_os = "macos")
                && ["/var", "/tmp", "/etc"]
                    .iter()
                    .any(|p| parent == Path::new(p))
            {
                continue;
            }
            if !sys::look(parent).is_ok_and(|entry| entry.folder) {
                return Err("Choose a save location without linked folders.".into());
            }
        }
        let original = sys::look(&path)
            .map_err(|e| super::import_error(&e, "Cannot find this save folder."))?;
        if !original.folder {
            return Err("Choose a real save folder, without links.".into());
        }
        let path = path
            .canonicalize()
            .map_err(|_| "Cannot resolve this save folder.")?;
        let dir = Dir::open(&path)
            .map_err(|e| super::import_error(&e, "Cannot access this save folder."))?;
        if dir.facts().map(|entry| entry.id).ok() != Some(original.id) {
            return Err("Save folder changed. Preview it again.".into());
        }
        Ok(Self {
            path,
            dir,
            id: original.id,
        })
    }

    // macOS and Windows commonly use case-insensitive paths. Check directory identities
    // as well as canonical paths for parent/child overlap.
    pub fn overlaps(&self, other: &Self) -> bool {
        let contains = |dir: &Self, child: &Self| {
            child.path.starts_with(&dir.path)
                || child
                    .path
                    .ancestors()
                    .any(|a| sys::look(a).is_ok_and(|entry| entry.id == dir.id))
        };
        contains(self, other) || contains(other, self)
    }

    pub fn unchanged(&self) -> bool {
        sys::look(&self.path).is_ok_and(|entry| entry.folder && entry.id == self.id)
    }

    pub fn names(&self) -> Result<Vec<OsString>, String> {
        self.json_names(false)
    }

    // The original selector sees dot-prefixed .json files too. Check every
    // path it could read before handing it an existing local account.
    pub fn profile_files(&self) -> Result<std::collections::BTreeMap<OsString, Stamp>, String> {
        self.json_names(true)?
            .into_iter()
            .map(|name| {
                let m = stamp_at(&self.path.join(&name)).map_err(|e| {
                    super::import_error(&e, "This account contains linked or unreadable files.")
                        .to_owned()
                })?;
                Ok((name, m))
            })
            .collect()
    }

    // Quest's rollback journal can accompany a partially replaced account.
    // Only terminal Quest can restore it. Never open it or follow a link.
    pub fn check_cli_save(&self) -> Result<(), String> {
        quest::core::save_file::check_complete(&self.path)
            .map_err(|e| super::import_error(&e, super::CLI_INTERRUPTED).into())
    }

    // A source may be read-only. Never create the Windows writer's lock
    // file there. Check for a writer before and after reading instead.
    pub fn check_reader(&self) -> Result<(), String> {
        self.dir
            .check_reader()
            .map_err(|e| super::import_error(&e, super::BUSY).to_owned())?;
        self.check_cli_save()
    }

    pub fn try_writer(&self) -> Result<Self, String> {
        let mut held = Self::open(&self.path)?;
        if held.id != self.id || !held.dir.try_lock() {
            return Err(super::BUSY.into());
        }
        held.check_cli_save()?;
        Ok(held)
    }

    pub fn lock(&self) -> Result<Self, String> {
        let mut held = Self::open(&self.path)?;
        let busy = "This account is being updated. Reopen it with Tab.";
        if self.id != held.id {
            return Err(busy.into());
        }
        // Another save holds the lock for milliseconds. So does a program that is
        // just starting, such as a browser, because it inherits the descriptor.
        // A refusal can stop saving, so wait for those. On a busy computer the
        // holder may not get another turn for a few tenths of a second.
        let start = std::time::Instant::now();
        loop {
            // Closing held releases the lock, even on an early exit.
            if held.dir.try_lock() {
                held.check_cli_save()?;
                return Ok(held);
            }
            if start.elapsed() > std::time::Duration::from_secs(1) {
                return Err(busy.into());
            }
            std::thread::sleep(std::time::Duration::from_millis(4));
        }
    }

    pub fn child(&self, name: &OsStr) -> Result<Self, String> {
        let why = "Could not create the local profiles folder.";
        self.dir.make_dir(name).map_err(|_| why)?;
        Self::open(&self.path.join(name))
    }

    pub fn remove_file(&self, name: &OsStr) -> io::Result<()> {
        self.dir.remove_file(name)
    }

    /// Only an empty folder.
    pub fn remove_dir(&self, name: &OsStr) -> io::Result<()> {
        self.dir.remove_dir(name)
    }

    /// Move a whole folder. Fails if anything already has the new name.
    pub fn move_to(&self, name: &OsStr, to: &Self, new: &OsStr) -> io::Result<()> {
        self.dir.move_new(name, &to.dir, new)?;
        self.dir.sync();
        to.dir.sync();
        Ok(())
    }

    pub(super) fn json_names(&self, profile: bool) -> Result<Vec<OsString>, String> {
        let mut names = Vec::new();
        let error = "Cannot list the CLI save folder.";
        for entry in fs::read_dir(&self.path).map_err(|e| super::import_error(&e, error))? {
            let name = entry.map_err(|_| error)?.file_name();
            if (!profile && name.as_encoded_bytes().first() == Some(&b'.'))
                || !Path::new(&name)
                    .extension()
                    .is_some_and(|s| s.eq_ignore_ascii_case("json"))
            {
                continue;
            }
            if !profile && names.len() >= 1024 {
                return Err("Too many JSON files. Choose a single hero file.".into());
            }
            names.push(name);
        }
        names.sort();
        Ok(names)
    }

    pub fn read(&self, name: &OsStr, limit: u64) -> io::Result<(Stamp, Vec<u8>)> {
        // Inspect before opening to avoid devices. Then compare the open file,
        // in case a link or another file took its place.
        component(name)?;
        let before = stamp_at(&self.path.join(name))?;
        if before.len > limit {
            return Err(io::ErrorKind::FileTooLarge.into());
        }
        let mut f = self.dir.read(name)?;
        if before != stamp_of(&f)? {
            return Err(io::ErrorKind::Interrupted.into());
        }
        let mut data = Vec::with_capacity(before.len as usize);
        Read::by_ref(&mut f)
            .take(before.len + 1)
            .read_to_end(&mut data)?;
        if data.len() as u64 != before.len || before != stamp_of(&f)? {
            return Err(io::ErrorKind::Interrupted.into());
        }
        Ok((before, data))
    }

    pub fn entry(&self, name: &OsStr) -> io::Result<Option<Stamp>> {
        component(name)?;
        match sys::look(&self.path.join(name)) {
            Ok(entry) => stamp(entry).map(Some),
            Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(None),
            Err(e) => Err(e),
        }
    }

    pub fn verify(&self, name: &OsStr, expected: &Stamp) -> bool {
        stamp_at(&self.path.join(name)).is_ok_and(|m| m == *expected)
    }

    pub fn modified(&self, name: &OsStr, expected: &Stamp) -> io::Result<SystemTime> {
        let file = self.dir.read(name)?;
        let time = file.metadata()?.modified()?;
        if stamp_of(&file)? != *expected {
            return Err(io::ErrorKind::Interrupted.into());
        }
        Ok(time)
    }
}

pub(super) struct Staging<'a> {
    root: &'a Folder,
    directory: Dir,
    pub path: PathBuf,
    name: OsString,
    files: Vec<OsString>,
    published: bool,
}

impl<'a> Staging<'a> {
    pub fn new(root: &'a Folder) -> io::Result<Self> {
        Self::create(root, ".quest-copy-")
    }

    pub fn for_save(root: &'a Folder) -> io::Result<Self> {
        Self::create(root, ".quest-save-")
    }

    fn create(root: &'a Folder, prefix: &str) -> io::Result<Self> {
        let name = OsString::from(format!("{prefix}{:032x}", rand::random::<u128>()));
        root.dir.make_dir(&name)?;
        let directory = root.dir.subdir(&name).inspect_err(|_| {
            // Only remove the freshly created empty directory.
            let _ = root.dir.remove_dir(&name);
        })?;
        Ok(Self {
            root,
            directory,
            path: root.path.join(&name),
            name,
            files: vec![],
            published: false,
        })
    }

    /// An interrupted save owns the stage until its marker is retired.
    /// Never adopt import or account-selection scratch directories.
    pub fn resume(root: &'a Folder, scratch: &Folder) -> io::Result<Self> {
        let name = scratch
            .path
            .file_name()
            .ok_or(io::ErrorKind::InvalidInput)?;
        if scratch.path.parent() != Some(root.path.as_path()) || !scratch.unchanged() {
            return Err(io::ErrorKind::InvalidData.into());
        }
        Ok(Self {
            root,
            directory: scratch.dir.again()?,
            path: scratch.path.clone(),
            name: name.to_owned(),
            files: vec![],
            published: true,
        })
    }

    pub fn arm(&mut self, marker: &str, data: &[u8]) -> io::Result<Stamp> {
        self.write(marker, data)?;
        let created = stamp_of(&self.directory.read(marker.as_ref())?)?;
        self.directory.sync();
        self.install(marker, false)?;
        self.published = true; // Drop must retain the remaining outputs on error.
        self.root.dir.sync();
        self.root
            .entry(marker.as_ref())?
            .filter(|s| s.installed(created.record()))
            .ok_or_else(|| io::ErrorKind::InvalidData.into())
    }

    pub fn retire(&mut self, marker: &str, expected: &Stamp) -> io::Result<()> {
        self.directory.sync();
        self.root.dir.sync();
        if !self.root.unchanged() || !self.root.verify(marker.as_ref(), expected) {
            return Err(io::ErrorKind::InvalidData.into());
        }
        self.root.remove_file(marker.as_ref())?;
        self.root.dir.sync();
        self.published = false; // Only the empty directory remains.
        self.files.clear();
        Ok(())
    }

    pub fn write(&mut self, name: &str, data: &[u8]) -> io::Result<()> {
        self.write_at(name, data, None)
    }

    pub fn write_at(
        &mut self,
        name: &str,
        data: &[u8],
        modified: Option<SystemTime>,
    ) -> io::Result<()> {
        let mut f = self.directory.create(name.as_ref())?;
        self.expect(name)?;
        #[cfg(test)]
        if let Some(kind) = super::tests::FAIL_WRITE.take() {
            return Err(kind.into());
        }
        f.write_all(data)?;
        if let Some(time) = modified {
            f.set_modified(time)?;
        }
        f.sync_all()?;
        let made = sys::facts(&f)?;
        if made.len != data.len() as u64 || !made.private || !made.single {
            return Err(io::ErrorKind::InvalidData.into());
        }
        Ok(())
    }

    // Quest writes through its own serializers into this random, private
    // directory. Register expected outputs for cleanup before invoking them.
    pub fn expect(&mut self, name: &str) -> io::Result<()> {
        component(name.as_ref())?;
        let name = OsString::from(name);
        if !self.files.contains(&name) {
            self.files.push(name);
        }
        Ok(())
    }

    // The folder at the stage's path is still the one this guard created.
    fn in_place(&self) -> io::Result<bool> {
        Ok(sys::look(&self.path)?.id == self.directory.facts()?.id)
    }

    pub fn seal(&self, name: &str) -> io::Result<()> {
        let output = stamp_of(&self.directory.read(name.as_ref())?)?;
        if output.len == 0 || !self.root.unchanged() || !self.in_place()? {
            return Err(io::ErrorKind::InvalidData.into());
        }
        self.directory.seal(name.as_ref())
    }

    pub fn install(&self, name: &str, replace: bool) -> io::Result<()> {
        self.install_in(name, self.root, replace)
    }

    pub fn install_in(&self, name: &str, to: &Folder, replace: bool) -> io::Result<()> {
        let name = name.as_ref();
        if replace {
            self.directory.replace(name, &to.dir)
        } else {
            self.directory.move_new(name, &to.dir, name)
        }
    }

    pub fn finish(mut self, name: &str) -> io::Result<()> {
        if !self.root.unchanged() || !self.directory.facts()?.private || !self.in_place()? {
            return Err(io::ErrorKind::InvalidData.into());
        }
        let root = &self.root.dir;
        root.move_new(&self.name, root, name.as_ref())?;
        self.published = true;
        // A directory sync is not supported on all filesystems. The atomic
        // rename already committed, so do not invite another import on error.
        root.sync();
        Ok(())
    }
}
impl Drop for Staging<'_> {
    fn drop(&mut self) {
        if self.published {
            return;
        }
        // Only unlink files that this staging guard created, relative to its
        // own directory. Never recursively remove unrecognized entries.
        for name in &self.files {
            let _ = self.directory.remove_file(name);
        }
        if self.in_place().unwrap_or(false) {
            let _ = self.root.dir.remove_dir(&self.name);
        }
    }
}

#[test]
fn a_lock_outlasts_a_brief_holder_and_refuses_a_lasting_one() {
    use std::time::{Duration, Instant};
    let path = std::env::temp_dir().join(format!("quest-lock-{}", std::process::id()));
    fs::create_dir_all(&path).unwrap();
    let account = Folder::open(&path).unwrap();
    let held = account.lock().unwrap();
    let brief = std::thread::spawn(move || {
        std::thread::sleep(Duration::from_millis(30));
        drop(held);
    });
    let start = Instant::now();
    let next = account
        .lock()
        .expect("a save waits for a holder that lets go");
    println!("waited {} ms", start.elapsed().as_millis());
    brief.join().unwrap();
    let start = Instant::now();
    assert!(account.lock().is_err());
    assert!(start.elapsed() < Duration::from_secs(2));
    drop(next);
    fs::remove_dir_all(&path).unwrap();
}
