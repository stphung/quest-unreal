//! The same operations on Windows, which has no calls relative to a folder in
//! its public API. Callers compare identities around each step instead. During
//! a save the lock file is open inside the account, and Windows refuses to
//! rename or replace a folder while a file inside it is open.
use super::{component, Facts};
use std::{
    ffi::OsStr,
    fs::{self, File, OpenOptions},
    io,
    mem::{size_of, zeroed},
    os::windows::{ffi::OsStrExt, fs::OpenOptionsExt, io::AsRawHandle},
    path::{Path, PathBuf},
    time::Duration,
};
use windows_sys::Win32::{
    Foundation::{
        ERROR_ACCESS_DENIED, ERROR_LOCK_VIOLATION, ERROR_SHARING_VIOLATION, GENERIC_READ,
        GENERIC_WRITE,
    },
    Storage::FileSystem::{
        FileAttributeTagInfo, FileBasicInfo, FileIdInfo, FileStandardInfo,
        GetFileInformationByHandleEx, MoveFileExW, FILE_ATTRIBUTE_DIRECTORY,
        FILE_ATTRIBUTE_REPARSE_POINT, FILE_ATTRIBUTE_TAG_INFO, FILE_BASIC_INFO,
        FILE_FLAG_BACKUP_SEMANTICS, FILE_FLAG_DELETE_ON_CLOSE, FILE_FLAG_OPEN_REPARSE_POINT,
        FILE_ID_INFO, FILE_INFO_BY_HANDLE_CLASS, FILE_READ_ATTRIBUTES, FILE_STANDARD_INFO,
    },
};

const LOCK: &str = ".quest-lock";
// Another name for a different entry, such as a symbolic link or a junction.
// Compressed and deduplicated files have a tag too, without this bit.
const NAME_SURROGATE: u32 = 0x2000_0000;

fn query<T>(file: &File, class: FILE_INFO_BY_HANDLE_CLASS) -> io::Result<T> {
    // SAFETY: each T below is the plain struct that Windows fills for its class.
    unsafe {
        let mut info: T = zeroed();
        let size = size_of::<T>() as u32;
        if GetFileInformationByHandleEx(file.as_raw_handle(), class, (&raw mut info).cast(), size)
            == 0
        {
            return Err(io::Error::last_os_error());
        }
        Ok(info)
    }
}

pub fn facts(file: &File) -> io::Result<Facts> {
    let id: FILE_ID_INFO = query(file, FileIdInfo)?;
    let basic: FILE_BASIC_INFO = query(file, FileBasicInfo)?;
    let size: FILE_STANDARD_INFO = query(file, FileStandardInfo)?;
    let tag: FILE_ATTRIBUTE_TAG_INFO = query(file, FileAttributeTagInfo)?;
    let link = tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
        && tag.ReparseTag & NAME_SURROGATE != 0;
    let folder = tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY != 0;
    // NTFS uses only the low half.
    let whole = u128::from_le_bytes(id.FileId.Identifier);
    Ok(Facts {
        id: (id.VolumeSerialNumber ^ (whole >> 64) as u64, whole as u64),
        len: size.EndOfFile as u64,
        // Creation, not ChangeTime. A backup that only clears the archive flag
        // moves ChangeTime, and would look like somebody else's save.
        times: (basic.LastWriteTime, 0, basic.CreationTime, 0),
        single: !link && !folder && size.NumberOfLinks == 1,
        folder: !link && folder,
        // The profile folder grants access to this player alone, and new files inherit that.
        private: true,
    })
}

fn open(path: &Path, access: u32) -> io::Result<File> {
    // The standard library already shares reading, writing and deletion.
    OpenOptions::new()
        .access_mode(access)
        .custom_flags(FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS)
        .open(path)
}

/// Describe the entry itself, never what a link points to.
pub fn look(path: &Path) -> io::Result<Facts> {
    facts(&open(path, FILE_READ_ATTRIBUTES)?)
}

// A virus scanner or indexer can hold a new file for a moment.
fn patiently<T>(mut attempt: impl FnMut() -> io::Result<T>) -> io::Result<T> {
    for _ in 0..25 {
        match attempt() {
            Err(e) if held(&e) => std::thread::sleep(Duration::from_millis(8)),
            result => return result,
        }
    }
    attempt()
}

fn held(error: &io::Error) -> bool {
    error.raw_os_error().is_some_and(|code| {
        [
            ERROR_ACCESS_DENIED,
            ERROR_SHARING_VIOLATION,
            ERROR_LOCK_VIOLATION,
        ]
        .contains(&(code as u32))
    })
}

pub struct Dir {
    file: File,
    path: PathBuf,
    lock: Option<File>,
}

impl Dir {
    /// The caller has checked that no parent is a link.
    pub fn open(path: &Path) -> io::Result<Self> {
        let file = open(path, GENERIC_READ)?;
        if !facts(&file)?.folder {
            return Err(io::ErrorKind::NotADirectory.into());
        }
        Ok(Self {
            file,
            path: path.to_owned(),
            lock: None,
        })
    }

    fn at(&self, name: &OsStr) -> io::Result<PathBuf> {
        component(name)?;
        Ok(self.path.join(name))
    }

    pub fn facts(&self) -> io::Result<Facts> {
        facts(&self.file)
    }

    pub fn subdir(&self, name: &OsStr) -> io::Result<Self> {
        Self::open(&self.at(name)?)
    }

    pub fn read(&self, name: &OsStr) -> io::Result<File> {
        open(&self.at(name)?, GENERIC_READ)
    }

    pub fn create(&self, name: &OsStr) -> io::Result<File> {
        OpenOptions::new()
            .write(true)
            .create_new(true)
            .open(self.at(name)?)
    }

    /// Put a finished file on the disk. Only a writer may ask for that here.
    pub fn seal(&self, name: &OsStr) -> io::Result<()> {
        let path = self.at(name)?;
        patiently(|| open(&path, GENERIC_READ | GENERIC_WRITE))?.sync_all()
    }

    pub fn make_dir(&self, name: &OsStr) -> io::Result<()> {
        fs::create_dir(self.at(name)?)
    }

    pub fn remove_file(&self, name: &OsStr) -> io::Result<()> {
        let path = self.at(name)?;
        patiently(|| fs::remove_file(&path))
    }

    pub fn remove_dir(&self, name: &OsStr) -> io::Result<()> {
        let path = self.at(name)?;
        patiently(|| fs::remove_dir(&path))
    }

    /// Replaces the directory entry, never writing through a link.
    pub fn replace(&self, name: &OsStr, to: &Self) -> io::Result<()> {
        let (from, new) = (self.at(name)?, to.at(name)?);
        patiently(|| fs::rename(&from, &new))
    }

    /// Fails if anything, including a link, already has the new name.
    pub fn move_new(&self, name: &OsStr, to: &Self, new: &OsStr) -> io::Result<()> {
        let wide =
            |path: PathBuf| -> Vec<u16> { path.as_os_str().encode_wide().chain([0]).collect() };
        let (from, new) = (wide(self.at(name)?), wide(to.at(new)?));
        patiently(|| {
            // SAFETY: both paths end in NUL. No flag allows a replacement.
            if unsafe { MoveFileExW(from.as_ptr(), new.as_ptr(), 0) } == 0 {
                return Err(io::Error::last_os_error());
            }
            Ok(())
        })
    }

    pub fn check_reader(&self) -> io::Result<()> {
        match look(&self.path.join(LOCK)) {
            Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(()),
            Err(e) => Err(e),
            Ok(_) => Err(io::ErrorKind::WouldBlock.into()),
        }
    }

    /// Held until this value is dropped. Windows removes the file even if the
    /// game ends without a chance to clean up.
    pub fn try_lock(&mut self) -> bool {
        self.lock = OpenOptions::new()
            .write(true)
            .create(true)
            .truncate(false)
            .share_mode(0)
            .custom_flags(FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_OPEN_REPARSE_POINT)
            .open(self.path.join(LOCK))
            .ok();
        self.lock.is_some()
    }

    /// NTFS journals its folders. Only a file can be flushed by itself.
    pub fn sync(&self) {}

    pub fn again(&self) -> io::Result<Self> {
        Ok(Self {
            file: self.file.try_clone()?,
            path: self.path.clone(),
            lock: None,
        })
    }
}
