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
        let mut names = Vec::new();
        let error = "Cannot list the CLI save folder.";
        for entry in fs::read_dir(&self.path).map_err(|_| error)? {
            let name = entry.map_err(|_| error)?.file_name();
            if name.as_bytes().first() == Some(&b'.')
                || !Path::new(&name)
                    .extension()
                    .is_some_and(|s| s.eq_ignore_ascii_case("json"))
            {
                continue;
            }
            if names.len() >= 1024 {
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
        let name = format!(".quest-copy-{:032x}", rand::random::<u128>());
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

    pub fn finish(mut self, name: &str) -> io::Result<()> {
        let to = component(name.as_ref())?;
        let fd = self.root.fd.as_raw_fd();
        let meta = self.directory.metadata()?;
        if !self.root.unchanged()
            || meta.mode() & 0o077 != 0
            || identity(&fs::symlink_metadata(&self.path)?) != identity(&meta)
        {
            return Err(io::ErrorKind::InvalidData.into());
        }
        // SAFETY: both names are checked NUL-terminated components below
        // the same pinned root. Never replace even an empty existing folder.
        #[cfg(target_os = "macos")]
        let status = unsafe {
            libc::renameatx_np(fd, self.name.as_ptr(), fd, to.as_ptr(), libc::RENAME_EXCL)
        };
        #[cfg(target_os = "linux")]
        let status = unsafe {
            libc::renameat2(
                fd,
                self.name.as_ptr(),
                fd,
                to.as_ptr(),
                libc::RENAME_NOREPLACE,
            )
        };
        #[cfg(not(any(target_os = "linux", target_os = "macos")))]
        let status = -1;
        if status != 0 {
            return Err(io::Error::last_os_error());
        }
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
