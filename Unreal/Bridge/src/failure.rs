//! Carry a reason across the ABI. A null pointer alone made a refused save, a
//! missing library and a crashed rule look the same in the Unreal log.
use std::{
    cell::RefCell,
    ffi::{c_char, CString},
    panic::{catch_unwind, AssertUnwindSafe},
};

thread_local! {
    static REASON: RefCell<CString> = RefCell::default();
}

pub(crate) fn set(reason: &str) {
    let reason = CString::new(reason.replace('\0', " ")).unwrap_or_default();
    REASON.set(reason);
}

/// Keep a more specific reason if there is one.
pub(crate) fn set_if_unknown(reason: &str) {
    if REASON.with_borrow(|known| known.is_empty()) {
        set(reason);
    }
}

pub(crate) fn text() -> *const c_char {
    REASON.with_borrow(|reason| reason.as_ptr())
}

/// Remember where a panic happened. Only the hook knows the location, and
/// Rust prints it to stderr, which the Unreal log does not record.
pub(crate) fn watch() {
    #[cfg(not(test))]
    {
        static ONCE: std::sync::Once = std::sync::Once::new();
        ONCE.call_once(|| {
            let print = std::panic::take_hook();
            std::panic::set_hook(Box::new(move |info| {
                set(&info.to_string());
                print(info);
            }));
        });
    }
}

/// The caller must stop using whatever `call` was changing if this is None.
pub(crate) fn catch<T>(call: impl FnOnce() -> T) -> Option<T> {
    set("");
    match catch_unwind(AssertUnwindSafe(call)) {
        Ok(value) => Some(value),
        Err(cause) => {
            let text = cause.downcast_ref::<String>().map(String::as_str);
            let text = text.or(cause.downcast_ref::<&str>().copied());
            set_if_unknown(text.unwrap_or("The Rust library stopped without a reason."));
            None
        }
    }
}

#[cfg(test)]
mod tests {
    use crate::{guarded, quest_error, quest_step, quest_stop, Session};
    use std::ffi::CStr;

    fn reason() -> String {
        let text = unsafe { CStr::from_ptr(quest_error()) };
        text.to_str().unwrap().to_owned()
    }

    #[test]
    fn a_panic_returns_no_frame_and_never_saves_the_broken_state() {
        let root = std::env::temp_dir().join(format!("quest-panic-{}", std::process::id()));
        let saves = root.join("Saved/QuestProfiles");
        std::fs::create_dir_all(&saves).unwrap();
        let mut session = Session::new();
        session.ui.profiles.files = Some(crate::cli_save::Writable::open(&saves).unwrap());
        assert!(!guarded(&mut session, |s| s.with_files(Session::save)).is_null());
        assert_eq!(session.ui.profiles.save_warning, "");
        let hero = saves.join("rowan.json");
        let before = std::fs::read(&hero).expect("an ordinary save works first");

        assert!(guarded(&mut session, |s| {
            s.state.character_level = 40;
            panic!("rule broke halfway");
        })
        .is_null());
        assert_eq!(reason(), "rule broke halfway");
        let session = Box::into_raw(Box::new(session));
        // Each later call is refused too, including the final save.
        assert!(unsafe { quest_step(session) }.is_null());
        assert_eq!(reason(), "rule broke halfway");
        unsafe { quest_stop(session) };
        assert_eq!(std::fs::read(&hero).unwrap(), before);
        std::fs::remove_dir_all(&root).unwrap();
    }
}
