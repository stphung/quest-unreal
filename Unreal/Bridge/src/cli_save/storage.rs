//! Directory-relative I/O. Never follow a save link or expose partially
//! copied files to the account selector. Unreal currently runs on macOS.
use std::{
    ffi::{CString, OsStr, OsString},
    fs::{self, File, Metadata, OpenOptions},
    io::{self, Read, Write},
    os::{
        fd::{AsRawFd, FromRawFd},
        unix::{
            ffi::OsStrExt,
            fs::{MetadataExt, OpenOptionsExt},
        },
    },
    path::{Component, Path, PathBuf},
};

pub(super) type Identity = (u64, u64);
fn identity(m: &Metadata) -> Identity {
    (m.dev(), m.ino())
}

fn component(name: &OsStr) -> io::Result<CString> {
    if Path::new(name).file_name() != Some(name) {
        return Err(io::ErrorKind::InvalidInput.into());
    }
    CString::new(name.as_bytes()).map_err(|_| io::ErrorKind::InvalidInput.into())
}

fn open_at(dir: &File, name: &OsStr, flags: i32) -> io::Result<File> {
    let c = component(name)?;
    // SAFETY: dir is open throughout the call, c is NUL-terminated, and
    // 0600 is the creation mode (passed as a promoted integer for openat).
    let fd = unsafe {
        libc::openat(
            dir.as_raw_fd(),
            c.as_ptr(),
            flags | libc::O_CLOEXEC | libc::O_NOFOLLOW | libc::O_NONBLOCK,
            0o600 as libc::c_int,
        )
    };
    if fd < 0 {
        return Err(io::Error::last_os_error());
    }
    // SAFETY: openat returned an owned, valid file descriptor.
    Ok(unsafe { File::from_raw_fd(fd) })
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

fn stamp(meta: &Metadata) -> io::Result<Stamp> {
    if !meta.is_file() || meta.nlink() != 1 {
        return Err(io::ErrorKind::InvalidData.into());
    }
    Ok(Stamp {
        id: identity(meta),
        len: meta.len(),
        times: (
            meta.mtime(),
            meta.mtime_nsec(),
            meta.ctime(),
            meta.ctime_nsec(),
        ),
    })
}

// Used both for publishing whole imports and adding new profile files.
// Existing entries, including links, must never be replaced by a new name.
fn move_new(src: &File, from: &CString, dst: &File, to: &CString) -> io::Result<()> {
    // SAFETY: each directory stays open and both names are single components.
    #[cfg(target_os = "macos")]
    let status = unsafe {
        libc::renameatx_np(
            src.as_raw_fd(),
            from.as_ptr(),
            dst.as_raw_fd(),
            to.as_ptr(),
            libc::RENAME_EXCL,
        )
    };
    #[cfg(target_os = "linux")]
    let status = unsafe {
        libc::renameat2(
            src.as_raw_fd(),
            from.as_ptr(),
            dst.as_raw_fd(),
            to.as_ptr(),
            libc::RENAME_NOREPLACE,
        )
    };
    #[cfg(not(any(target_os = "linux", target_os = "macos")))]
    let status = -1;
    if status != 0 {
        return Err(io::Error::last_os_error());
    }
    Ok(())
}

pub(super) struct Folder {
    pub path: PathBuf,
    fd: File,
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
            if !fs::symlink_metadata(parent).is_ok_and(|meta| meta.is_dir()) {
                return Err("Choose a save location without linked folders.".into());
            }
        }
        let original = fs::symlink_metadata(&path).map_err(|_| "Cannot find this save folder.")?;
        if !original.is_dir() {
            return Err("Choose a real save folder, without links.".into());
        }
        let path = path
            .canonicalize()
            .map_err(|_| "Cannot resolve this save folder.")?;
        let mut fd = OpenOptions::new()
            .read(true)
            .custom_flags(libc::O_DIRECTORY | libc::O_NOFOLLOW)
            .open("/")
            .map_err(|_| "Cannot access the file system.")?;
        for part in path.components() {
            if let Component::Normal(c) = part {
                fd = open_at(&fd, c, libc::O_RDONLY | libc::O_DIRECTORY)
                    .map_err(|_| "Cannot access this save folder.")?;
            }
        }
        let id = identity(&original);
        if fd.metadata().map(|m| identity(&m)).ok() != Some(id) {
            return Err("Save folder changed. Preview it again.".into());
        }
        Ok(Self { path, fd, id })
    }

    // macOS commonly uses case-insensitive paths. Check directory identities
    // as well as canonical paths for parent/child overlap.
    pub fn overlaps(&self, other: &Self) -> bool {
        let contains = |dir: &Self, child: &Self| {
            child.path.starts_with(&dir.path)
                || child
                    .path
                    .ancestors()
                    .any(|a| fs::metadata(a).is_ok_and(|meta| identity(&meta) == dir.id))
        };
        contains(self, other) || contains(other, self)
    }

    pub fn unchanged(&self) -> bool {
        fs::symlink_metadata(&self.path)
            .is_ok_and(|meta| meta.is_dir() && identity(&meta) == self.id)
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
                let m = fs::symlink_metadata(self.path.join(&name))
                    .and_then(|m| stamp(&m))
                    .map_err(|_| "This account contains linked or unreadable files.".to_owned())?;
                Ok((name, m))
            })
            .collect()
    }

    pub fn lock(&self) -> Result<Self, String> {
        let held = Self::open(&self.path)?;
        let busy = "This account is being updated. Reopen it with Tab.";
        if self.id != held.id {
            return Err(busy.into());
        }
        // Another save holds the lock for milliseconds. So does a program that is
        // just starting, such as a browser, because it inherits the descriptor.
        // A refusal stops saving for the rest of the session, so wait for those.
        for _ in 0..50 {
            // SAFETY: held owns this independent descriptor until the transaction
            // completes. Closing it releases the advisory lock even on early exit.
            if unsafe { libc::flock(held.fd.as_raw_fd(), libc::LOCK_EX | libc::LOCK_NB) } == 0 {
                return Ok(held);
            }
            std::thread::sleep(std::time::Duration::from_millis(4));
        }
        Err(busy.into())
    }

    pub fn child(&self, name: &OsStr) -> Result<Self, String> {
        let why = "Could not create the local profiles folder.";
        let c = component(name).map_err(|_| why)?;
        // SAFETY: the parent is pinned, the new name is one component.
        if unsafe { libc::mkdirat(self.fd.as_raw_fd(), c.as_ptr(), 0o700) } != 0 {
            return Err(why.into());
        }
        Self::open(&self.path.join(name))
    }

    pub fn remove_file(&self, name: &OsStr) -> io::Result<()> {
        let name = component(name)?;
        // SAFETY: remove only the checked component of the pinned account.
        if unsafe { libc::unlinkat(self.fd.as_raw_fd(), name.as_ptr(), 0) } != 0 {
            return Err(io::Error::last_os_error());
        }
        Ok(())
    }

    pub(super) fn json_names(&self, profile: bool) -> Result<Vec<OsString>, String> {
        let mut names = Vec::new();
        let error = "Cannot list the CLI save folder.";
        for entry in fs::read_dir(&self.path).map_err(|_| error)? {
            let name = entry.map_err(|_| error)?.file_name();
            if (!profile && name.as_bytes().first() == Some(&b'.'))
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
        // Inspect before opening to avoid devices. openat rechecks links
        // at open time, O_NONBLOCK also prevents blocking on a swapped FIFO.
        component(name)?;
        let before = stamp(&fs::symlink_metadata(self.path.join(name))?)?;
        if before.len > limit {
            return Err(io::ErrorKind::FileTooLarge.into());
        }
        let mut f = open_at(&self.fd, name, libc::O_RDONLY)?;
        if before != stamp(&f.metadata()?)? {
            return Err(io::ErrorKind::InvalidData.into());
        }
        let mut data = Vec::with_capacity(before.len as usize);
        Read::by_ref(&mut f)
            .take(before.len + 1)
            .read_to_end(&mut data)?;
        if data.len() as u64 != before.len || before != stamp(&f.metadata()?)? {
            return Err(io::ErrorKind::InvalidData.into());
        }
        Ok((before, data))
    }

    pub fn entry(&self, name: &OsStr) -> io::Result<Option<Stamp>> {
        component(name)?;
        match fs::symlink_metadata(self.path.join(name)) {
            Ok(meta) => stamp(&meta).map(Some),
            Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(None),
            Err(e) => Err(e),
        }
    }

    pub fn verify(&self, name: &OsStr, expected: &Stamp) -> bool {
        fs::symlink_metadata(self.path.join(name))
            .and_then(|m| stamp(&m))
            .is_ok_and(|m| m == *expected)
    }
}

pub(super) struct Staging<'a> {
    root: &'a Folder,
    directory: File,
    pub path: PathBuf,
    name: CString,
    files: Vec<CString>,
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
        let name = format!("{prefix}{:032x}", rand::random::<u128>());
        let c = component(name.as_ref())?;
        // SAFETY: the parent descriptor and NUL-terminated single component
        // remain valid throughout the exclusive directory creation.
        if unsafe { libc::mkdirat(root.fd.as_raw_fd(), c.as_ptr(), 0o700) } != 0 {
            return Err(io::Error::last_os_error());
        }
        let directory = match open_at(&root.fd, name.as_ref(), libc::O_DIRECTORY | libc::O_RDONLY) {
            Ok(d) => d,
            Err(e) => {
                // SAFETY: only remove the freshly created empty directory.
                unsafe {
                    libc::unlinkat(root.fd.as_raw_fd(), c.as_ptr(), libc::AT_REMOVEDIR);
                }
                return Err(e);
            }
        };
        Ok(Self {
            root,
            directory,
            path: root.path.join(name),
            name: c,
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
            directory: scratch.fd.try_clone()?,
            path: scratch.path.clone(),
            name: component(name)?,
            files: vec![],
            published: true,
        })
    }

    pub fn arm(&mut self, marker: &str, data: &[u8]) -> io::Result<Stamp> {
        self.write(marker, data)?;
        let created =
            stamp(&open_at(&self.directory, marker.as_ref(), libc::O_RDONLY)?.metadata()?)?;
        let _ = self.directory.sync_all();
        self.install(marker, false)?;
        self.published = true; // Drop must retain the remaining outputs on error.
        let _ = self.root.fd.sync_all();
        self.root
            .entry(marker.as_ref())?
            .filter(|s| s.installed(created.record()))
            .ok_or_else(|| io::ErrorKind::InvalidData.into())
    }

    pub fn retire(&mut self, marker: &str, expected: &Stamp) -> io::Result<()> {
        let _ = self.directory.sync_all();
        let _ = self.root.fd.sync_all();
        if !self.root.unchanged() || !self.root.verify(marker.as_ref(), expected) {
            return Err(io::ErrorKind::InvalidData.into());
        }
        self.root.remove_file(marker.as_ref())?;
        let _ = self.root.fd.sync_all();
        self.published = false; // Only the empty directory remains.
        self.files.clear();
        Ok(())
    }

    pub fn write(&mut self, name: &str, data: &[u8]) -> io::Result<()> {
        let mut f = open_at(
            &self.directory,
            name.as_ref(),
            libc::O_CREAT | libc::O_EXCL | libc::O_WRONLY,
        )?;
        self.files.push(component(name.as_ref())?);
        f.write_all(data)?;
        f.sync_all()?;
        let meta = f.metadata()?;
        if meta.len() != data.len() as u64 || meta.mode() & 0o077 != 0 || meta.nlink() != 1 {
            return Err(io::ErrorKind::InvalidData.into());
        }
        Ok(())
    }

    // Quest writes through its own serializers into this random, private
    // directory. Register expected outputs for cleanup before invoking them.
    pub fn expect(&mut self, name: &str) -> io::Result<()> {
        let c = component(name.as_ref())?;
        if !self.files.contains(&c) {
            self.files.push(c);
        }
        Ok(())
    }

    pub fn seal(&self, name: &str) -> io::Result<()> {
        use std::os::unix::fs::PermissionsExt;
        let f = open_at(&self.directory, name.as_ref(), libc::O_RDONLY)?;
        let output = stamp(&f.metadata()?)?;
        if output.len == 0
            || !self.root.unchanged()
            || identity(&fs::symlink_metadata(&self.path)?) != identity(&self.directory.metadata()?)
        {
            return Err(io::ErrorKind::InvalidData.into());
        }
        f.set_permissions(fs::Permissions::from_mode(0o600))?;
        f.sync_all()
    }

    pub fn install(&self, name: &str, replace: bool) -> io::Result<()> {
        let c = component(name.as_ref())?;
        if !replace {
            return move_new(&self.directory, &c, &self.root.fd, &c);
        }
        // SAFETY: both names are the same checked component in pinned folders.
        // rename replaces the directory entry, never writing through a link.
        if unsafe {
            libc::renameat(
                self.directory.as_raw_fd(),
                c.as_ptr(),
                self.root.fd.as_raw_fd(),
                c.as_ptr(),
            )
        } != 0
        {
            return Err(io::Error::last_os_error());
        }
        Ok(())
    }

    pub fn finish(mut self, name: &str) -> io::Result<()> {
        let to = component(name.as_ref())?;
        let meta = self.directory.metadata()?;
        if !self.root.unchanged()
            || meta.mode() & 0o077 != 0
            || identity(&fs::symlink_metadata(&self.path)?) != identity(&meta)
        {
            return Err(io::ErrorKind::InvalidData.into());
        }
        move_new(&self.root.fd, &self.name, &self.root.fd, &to)?;
        self.published = true;
        // A directory sync is not supported on all filesystems. The atomic
        // rename already committed, so do not invite another import on error.
        let _ = self.root.fd.sync_all();
        Ok(())
    }
}
impl Drop for Staging<'_> {
    fn drop(&mut self) {
        if self.published {
            return;
        }
        // SAFETY: only unlink files that this staging guard created, relative
        // to its own directory. Never recursively remove unrecognized entries.
        for name in &self.files {
            unsafe {
                libc::unlinkat(self.directory.as_raw_fd(), name.as_ptr(), 0);
            }
        }
        if self.directory.metadata().is_ok_and(|m| {
            fs::symlink_metadata(&self.path).is_ok_and(|n| identity(&m) == identity(&n))
        }) {
            unsafe {
                libc::unlinkat(
                    self.root.fd.as_raw_fd(),
                    self.name.as_ptr(),
                    libc::AT_REMOVEDIR,
                );
            }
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
    let next = account
        .lock()
        .expect("a save waits for a holder that lets go");
    brief.join().unwrap();
    let start = Instant::now();
    assert!(account.lock().is_err());
    assert!(start.elapsed() < Duration::from_secs(2));
    drop(next);
    fs::remove_dir_all(&path).unwrap();
}
