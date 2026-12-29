//! Quest's manager now takes a directory lock before opening a roster.
//! Unreal already owns that lock during validation and publishes staged
//! saves with its own rollback record. Neither operation may start a second
//! transaction or replay a terminal journal through unchecked paths.
use crate::quest_core::save_file as stock;
use std::{
    cell::RefCell,
    fs::{self, File},
    io,
    path::{Path, PathBuf},
};
pub use stock::{
    load_json_or_default, recover as recover_terminal_save, remove_leftovers, save_json,
    write_save_file, TEMP_IGNORE_RULE,
};

pub const JOURNAL: &str = ".quest-save-rollback";

thread_local! {
    static LOCKED: RefCell<Option<PathBuf>> = const { RefCell::new(None) };
    static STAGED: RefCell<Option<PathBuf>> = const { RefCell::new(None) };
}

fn scoped<T>(
    key: &'static std::thread::LocalKey<RefCell<Option<PathBuf>>>,
    dir: &Path,
    run: impl FnOnce() -> T,
) -> T {
    struct Restore(
        &'static std::thread::LocalKey<RefCell<Option<PathBuf>>>,
        Option<PathBuf>,
    );
    impl Drop for Restore {
        fn drop(&mut self) {
            self.0.set(self.1.take());
        }
    }
    let _restore = Restore(key, key.replace(Some(dir.to_owned())));
    run()
}

pub(crate) fn staged<T>(dir: &Path, run: impl FnOnce() -> T) -> T {
    scoped(&STAGED, dir, run)
}

pub fn with_locked_account<T>(dir: &Path, run: impl FnOnce() -> io::Result<T>) -> io::Result<T> {
    check_complete(dir)?;
    scoped(&LOCKED, dir, run)
}

pub fn check_complete(dir: &Path) -> io::Result<()> {
    match fs::symlink_metadata(dir.join(JOURNAL)) {
        Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(()),
        Err(e) => Err(e),
        Ok(_) => Err(io::Error::other("unfinished Quest save")),
    }
}

pub fn complete_save(dir: &Path) -> io::Result<File> {
    #[cfg(not(windows))]
    if !LOCKED.with_borrow(|path| path.as_deref() == Some(dir)) {
        return stock::complete_save(dir);
    }
    check_complete(dir)?;
    let mut options = File::options();
    #[cfg(windows)]
    {
        // Windows requires FILE_FLAG_BACKUP_SEMANTICS for directory handles.
        use std::os::windows::fs::OpenOptionsExt;
        options.custom_flags(0x02000000);
    }
    options.read(true).open(dir)
}

pub fn recover(dir: &Path) -> io::Result<()> {
    complete_save(dir).map(drop)
}

pub fn save_group(
    dir: &Path,
    hero: String,
    discovered: [bool; 4],
    write: impl FnOnce() -> io::Result<()>,
) -> io::Result<()> {
    if STAGED.with_borrow(|path| path.as_deref() == Some(dir)) {
        check_complete(dir)?;
        return write();
    }
    #[cfg(not(windows))]
    return stock::save_group(dir, hero, discovered, write);
    #[cfg(windows)]
    {
        // Outside Writable::change only isolated fixtures and debug snapshots
        // use this serializer. Quest's Unix directory lock cannot run here.
        let _ = (hero, discovered);
        check_complete(dir)?;
        write()
    }
}
