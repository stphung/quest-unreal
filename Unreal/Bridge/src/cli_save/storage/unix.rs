//! Pinned folders on macOS and Linux. Every name is opened, renamed or removed
//! relative to a descriptor, so a swapped folder can never redirect a write.
use super::{Facts, Identity};
use std::{
    ffi::{CString, OsStr},
    fs::{self, File, Metadata, OpenOptions, Permissions},
    io,
    os::{
        fd::{AsRawFd, FromRawFd},
        unix::{
            ffi::OsStrExt,
            fs::{MetadataExt, OpenOptionsExt, PermissionsExt},
        },
    },
    path::{Component, Path},
};

fn describe(m: &Metadata) -> Facts {
    let id: Identity = (m.dev(), m.ino());
    Facts {
        id,
        len: m.len(),
        times: (m.mtime(), m.mtime_nsec(), m.ctime(), m.ctime_nsec()),
        single: m.is_file() && m.nlink() == 1,
        folder: m.is_dir(),
        // SAFETY: geteuid takes no arguments and cannot fail.
        private: m.uid() == unsafe { libc::geteuid() } && m.mode() & 0o077 == 0,
    }
}

/// Describe the entry itself, never what a link points to.
pub fn look(path: &Path) -> io::Result<Facts> {
    fs::symlink_metadata(path).map(|m| describe(&m))
}

pub fn facts(file: &File) -> io::Result<Facts> {
    file.metadata().map(|m| describe(&m))
}

fn component(name: &OsStr) -> io::Result<CString> {
    super::component(name)?;
    CString::new(name.as_bytes()).map_err(|_| io::ErrorKind::InvalidInput.into())
}

fn done(status: i32) -> io::Result<()> {
    if status != 0 {
        return Err(io::Error::last_os_error());
    }
    Ok(())
}

pub struct Dir(File);

impl Dir {
    /// The caller has checked that no parent is a link.
    pub fn open(path: &Path) -> io::Result<Self> {
        let mut dir = Self(
            OpenOptions::new()
                .read(true)
                .custom_flags(libc::O_DIRECTORY | libc::O_NOFOLLOW)
                .open("/")?,
        );
        for part in path.components() {
            if let Component::Normal(name) = part {
                dir = dir.subdir(name)?;
            }
        }
        Ok(dir)
    }

    fn open_at(&self, name: &OsStr, flags: i32) -> io::Result<File> {
        let c = component(name)?;
        // SAFETY: self is open throughout the call, c is NUL-terminated, and
        // 0600 is the creation mode (passed as a promoted integer for openat).
        // O_NONBLOCK prevents blocking on a swapped FIFO.
        let fd = unsafe {
            libc::openat(
                self.0.as_raw_fd(),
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

    pub fn facts(&self) -> io::Result<Facts> {
        facts(&self.0)
    }

    pub fn subdir(&self, name: &OsStr) -> io::Result<Self> {
        self.open_at(name, libc::O_RDONLY | libc::O_DIRECTORY)
            .map(Self)
    }

    pub fn read(&self, name: &OsStr) -> io::Result<File> {
        self.open_at(name, libc::O_RDONLY)
    }

    pub fn create(&self, name: &OsStr) -> io::Result<File> {
        self.open_at(name, libc::O_CREAT | libc::O_EXCL | libc::O_WRONLY)
    }

    /// Make a finished file private and put it on the disk.
    pub fn seal(&self, name: &OsStr) -> io::Result<()> {
        let file = self.read(name)?;
        file.set_permissions(Permissions::from_mode(0o600))?;
        file.sync_all()
    }

    pub fn make_dir(&self, name: &OsStr) -> io::Result<()> {
        let c = component(name)?;
        // SAFETY: the parent is pinned, the new name is one component.
        done(unsafe { libc::mkdirat(self.0.as_raw_fd(), c.as_ptr(), 0o700) })
    }

    fn unlink(&self, name: &OsStr, flags: i32) -> io::Result<()> {
        let c = component(name)?;
        // SAFETY: remove only the checked component of the pinned folder.
        done(unsafe { libc::unlinkat(self.0.as_raw_fd(), c.as_ptr(), flags) })
    }

    pub fn remove_file(&self, name: &OsStr) -> io::Result<()> {
        self.unlink(name, 0)
    }

    pub fn remove_dir(&self, name: &OsStr) -> io::Result<()> {
        self.unlink(name, libc::AT_REMOVEDIR)
    }

    /// Replaces the directory entry, never writing through a link.
    pub fn replace(&self, name: &OsStr, to: &Self) -> io::Result<()> {
        let c = component(name)?;
        // SAFETY: both names are the same checked component in pinned folders.
        done(unsafe {
            libc::renameat(self.0.as_raw_fd(), c.as_ptr(), to.0.as_raw_fd(), c.as_ptr())
        })
    }

    /// Fails if anything, including a link, already has the new name.
    pub fn move_new(&self, name: &OsStr, to: &Self, new: &OsStr) -> io::Result<()> {
        let (from, new) = (component(name)?, component(new)?);
        // SAFETY: each directory stays open and both names are single components.
        #[cfg(target_os = "macos")]
        return done(unsafe {
            libc::renameatx_np(
                self.0.as_raw_fd(),
                from.as_ptr(),
                to.0.as_raw_fd(),
                new.as_ptr(),
                libc::RENAME_EXCL,
            )
        });
        #[cfg(target_os = "linux")]
        return done(unsafe {
            libc::renameat2(
                self.0.as_raw_fd(),
                from.as_ptr(),
                to.0.as_raw_fd(),
                new.as_ptr(),
                libc::RENAME_NOREPLACE,
            )
        });
        #[cfg(not(any(target_os = "linux", target_os = "macos")))]
        Err(io::ErrorKind::Unsupported.into())
    }

    /// Held until this value is dropped, even on an early exit.
    pub fn check_reader(&self) -> io::Result<()> {
        // SAFETY: this descriptor lives for the entire inspection.
        done(unsafe { libc::flock(self.0.as_raw_fd(), libc::LOCK_SH | libc::LOCK_NB) })
    }

    pub fn try_lock(&mut self) -> bool {
        // SAFETY: self owns this independent descriptor.
        unsafe { libc::flock(self.0.as_raw_fd(), libc::LOCK_EX | libc::LOCK_NB) == 0 }
    }

    /// Not every filesystem supports this for a folder.
    pub fn sync(&self) {
        let _ = self.0.sync_all();
    }

    pub fn again(&self) -> io::Result<Self> {
        self.0.try_clone().map(Self)
    }
}
