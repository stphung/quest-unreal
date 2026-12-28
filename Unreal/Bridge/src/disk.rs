//! What the save tests ask of the system, on macOS and on Windows.
use std::{fs, path::Path};

/// A folder that only this user can open. Windows inherits that from the parent.
pub fn private_dir(path: &Path) {
    fs::create_dir(path).unwrap();
    #[cfg(unix)]
    allow_writes(path, true);
}

#[track_caller]
pub fn assert_mode(path: &Path, expected: u32) {
    #[cfg(unix)]
    {
        use std::os::unix::fs::MetadataExt;
        assert_eq!(fs::metadata(path).unwrap().mode() & 0o777, expected);
    }
    #[cfg(windows)]
    let _ = (fs::metadata(path).unwrap(), expected);
}

pub fn symlink(target: impl AsRef<Path>, link: impl AsRef<Path>) -> std::io::Result<()> {
    #[cfg(unix)]
    return std::os::unix::fs::symlink(target, link);
    #[cfg(windows)]
    {
        use std::os::windows::fs::{symlink_dir, symlink_file};
        if target.as_ref().is_dir() {
            symlink_dir(target, link)
        } else {
            symlink_file(target, link)
        }
    }
}

/// Remove a link to a folder. Windows treats it as a folder itself.
pub fn unlink_dir(link: &Path) {
    #[cfg(unix)]
    fs::remove_file(link).unwrap();
    #[cfg(windows)]
    fs::remove_dir(link).unwrap();
}

/// Block an existing file's replacement until the caller releases it.
pub fn block_replacement(path: &Path) -> impl FnOnce() {
    #[cfg(unix)]
    {
        let folder = path.parent().unwrap().to_owned();
        allow_writes(&folder, false);
        move || allow_writes(&folder, true)
    }
    #[cfg(windows)]
    {
        use std::os::windows::fs::OpenOptionsExt;
        use windows_sys::Win32::Storage::FileSystem::FILE_SHARE_READ;

        // Readers can still inspect the old copy, but a rename needs delete sharing.
        let held = fs::OpenOptions::new()
            .read(true)
            .share_mode(FILE_SHARE_READ)
            .open(path)
            .unwrap();
        move || drop(held)
    }
}

/// Prevent or permit creating new files and folders here.
pub fn allow_writes(root: &Path, allowed: bool) {
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        let mode = if allowed { 0o700 } else { 0o500 };
        fs::set_permissions(root, fs::Permissions::from_mode(mode)).unwrap();
    }
    #[cfg(windows)]
    {
        // Deny creation for Everyone. A replacement can still be a rename from elsewhere.
        let rule: &[&str] = if allowed {
            &["/remove:d", "*S-1-1-0"]
        } else {
            &["/deny", "*S-1-1-0:(WD,AD)"]
        };
        let done = std::process::Command::new("icacls")
            .arg(root)
            .args(rule)
            .output();
        assert!(done.unwrap().status.success());
    }
}
