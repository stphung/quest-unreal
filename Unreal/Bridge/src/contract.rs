//! Hold every rendered frame to the written contract with Unreal.
//!
//! The frame is untyped JSON on both sides, so a renamed or retyped field
//! compiles everywhere and only shows up as an empty label. Each test that
//! renders a frame checks it against `frame.contract`. The C++ readers are
//! checked against the same file by Tools/contract.py.
//!
//! One line per field, in the form `path  type`.
//!   `name?`       absent from some frames, so C++ must use a Try accessor
//!   `rows[]`      every element, `rows[2]` one position of a fixed row
//!   `[6]`, `list` a row of exactly six values, or a collection of any length
//!   `board<Go>`   fields of the variant whose `kind` is Go
//!   int, long     fits in int32 or not, `number` can have a fraction
//!   "Win"|"Loss"  the only words sent, see contract/words.rs
mod stages;
mod words;

use serde_json::Value;
use std::{
    collections::{BTreeMap, BTreeSet},
    fmt::Write as _,
    fs::File,
    io::{Read, Write},
    path::{Path, PathBuf},
    sync::{LazyLock, Mutex},
};

/// Objects with one shape per `kind`. Merging them would mark every field
/// optional and hide the difference between a chess board and a snake.
const VARIANTS: [&str; 1] = ["panel.board"];
/// Longer arrays are grids. Listing each position would only add noise.
const LONGEST_ROW: usize = 12;

#[derive(Clone, Copy, Debug, PartialEq, PartialOrd)]
enum Number {
    Int,
    Long,
    Real,
}

#[derive(Clone, Debug, Default, PartialEq)]
struct Shape {
    null: bool,
    boolean: bool,
    text: bool,
    /// The only text sent, for a field that Unreal compares with fixed words.
    words: BTreeSet<String>,
    number: Option<Number>,
    object: Option<Fields>,
    variants: BTreeMap<String, Fields>,
    array: Option<Array>,
}

#[derive(Clone, Debug, Default, PartialEq)]
struct Fields(BTreeMap<String, Field>);

#[derive(Clone, Debug, PartialEq)]
struct Field {
    optional: bool,
    shape: Shape,
}

#[derive(Clone, Debug, PartialEq)]
enum Array {
    Row(Vec<Shape>),
    Any(Option<usize>, Box<Shape>),
}

fn width(n: &serde_json::Number) -> Number {
    match (n.as_i64(), n.is_f64()) {
        (_, true) => Number::Real,
        (Some(i), _) if i32::try_from(i).is_ok() => Number::Int,
        _ => Number::Long,
    }
}

impl Shape {
    fn of(value: &Value, path: &str) -> Self {
        let mut shape = Self::default();
        match value {
            Value::Null => shape.null = true,
            Value::Bool(_) => shape.boolean = true,
            Value::String(word) => match words::of(path) {
                Some(words) => {
                    assert!(
                        words.contains(&word.as_str()),
                        "`{path}` sent \"{word}\", which Bridge/src/contract/words.rs does not list. \
                         Add it there and to each C++ comparison that should know it."
                    );
                    shape.words = words.into_iter().map(str::to_owned).collect();
                }
                None => shape.text = true,
            },
            Value::Number(n) => shape.number = Some(width(n)),
            Value::Object(map) => {
                let fields = Fields(
                    map.iter()
                        .map(|(key, value)| {
                            let path = match path {
                                "" => key.clone(),
                                _ => format!("{path}.{key}"),
                            };
                            let shape = Self::of(value, &path);
                            let optional = false;
                            (key.clone(), Field { optional, shape })
                        })
                        .collect(),
                );
                match map.get("kind") {
                    Some(Value::String(kind)) if VARIANTS.contains(&path) => {
                        shape.variants.insert(kind.clone(), fields);
                    }
                    _ => shape.object = Some(fields),
                }
            }
            Value::Array(items) => {
                let each = format!("{path}[]");
                let read = |(i, item): (usize, &Value)| {
                    let place = format!("{path}[{i}]");
                    let known = item.is_string() && words::of(&place).is_some();
                    Self::of(item, if known { &place } else { &each })
                };
                let items: Vec<_> = items.iter().enumerate().map(read).collect();
                shape.array = Some(if items.len() <= LONGEST_ROW {
                    Array::Row(items)
                } else {
                    let len = Some(items.len());
                    Array::Any(len, Box::new(Self::union(items)))
                });
            }
        }
        shape
    }

    fn union(items: Vec<Shape>) -> Self {
        let mut all = Self::default();
        items.into_iter().for_each(|item| all.join(item));
        all
    }

    fn join(&mut self, other: Shape) {
        self.null |= other.null;
        self.boolean |= other.boolean;
        self.text |= other.text;
        self.words.extend(other.words);
        self.number = match (self.number, other.number) {
            (Some(a), Some(b)) => Some(if a < b { b } else { a }),
            (a, b) => a.or(b),
        };
        for (kind, fields) in other.variants {
            match self.variants.get_mut(&kind) {
                Some(known) => known.join(fields),
                None => drop(self.variants.insert(kind, fields)),
            }
        }
        self.object = match (self.object.take(), other.object) {
            (Some(mut a), Some(b)) => {
                a.join(b);
                Some(a)
            }
            (a, b) => a.or(b),
        };
        self.array = match (self.array.take(), other.array) {
            (Some(a), Some(b)) => Some(a.join(b)),
            (a, b) => a.or(b),
        };
    }

    fn kinds(&self) -> [bool; 5] {
        [
            self.boolean,
            self.text || !self.words.is_empty(),
            self.number.is_some(),
            self.object.is_some() || !self.variants.is_empty(),
            self.array.is_some(),
        ]
    }

    /// The same question as "does joining this change anything", without
    /// building a second tree for each of the thousands of frames in a run.
    fn admits(&self, value: &Value) -> bool {
        match value {
            Value::Null => self.null,
            Value::Bool(_) => self.boolean,
            Value::String(word) => self.text || self.words.contains(word),
            Value::Number(n) => self.number.is_some_and(|known| width(n) <= known),
            Value::Object(map) => {
                let kind = map.get("kind").and_then(Value::as_str);
                let variant = kind.and_then(|kind| self.variants.get(kind));
                variant.or(self.object.as_ref()).is_some_and(|fields| {
                    // Once every key is known, equal sizes prove that no
                    // required field is missing. Check omissions on shorter maps.
                    let known = &fields.0;
                    map.len() <= known.len()
                        && map.iter().all(|(key, value)| {
                            known
                                .get(key)
                                .is_some_and(|field| field.shape.admits(value))
                        })
                        && (map.len() == known.len()
                            || known
                                .iter()
                                .all(|(key, field)| field.optional || map.contains_key(key)))
                })
            }
            Value::Array(items) => match &self.array {
                Some(Array::Row(row)) => {
                    row.len() == items.len() && row.iter().zip(items).all(|(s, v)| s.admits(v))
                }
                Some(Array::Any(len, each)) => {
                    len.is_none_or(|len| len == items.len()) && items.iter().all(|v| each.admits(v))
                }
                None => false,
            },
        }
    }

    fn describe(&self) -> String {
        let mut names = Vec::new();
        if self.object.is_some() || !self.variants.is_empty() {
            names.push("object".to_owned());
        }
        names.extend(self.array.as_ref().map(|array| match array.exact() {
            Some(len) => format!("[{len}]"),
            None => "list".to_owned(),
        }));
        for (present, name) in [(self.text, "string"), (self.boolean, "bool")] {
            if present {
                names.push(name.to_owned());
            }
        }
        names.extend(self.words.iter().map(|word| format!("\"{word}\"")));
        names.extend(self.number.map(|number| {
            match number {
                Number::Int => "int",
                Number::Long => "long",
                Number::Real => "number",
            }
            .to_owned()
        }));
        if self.null {
            names.push("null".to_owned());
        }
        if names.is_empty() {
            // An array that has been empty in every frame so far.
            names.push("unseen".to_owned());
        }
        names.join("|")
    }

    fn lines(&self, path: &str, out: &mut Vec<(String, String)>) {
        let named = |fields: &Fields, path: &str, out: &mut Vec<_>| {
            for (key, field) in &fields.0 {
                let child = match path {
                    "" => key.clone(),
                    _ => format!("{path}.{key}"),
                };
                let mark = if field.optional { "?" } else { "" };
                out.push((format!("{child}{mark}"), field.shape.describe()));
                field.shape.lines(&child, out);
            }
        };
        if let Some(fields) = &self.object {
            named(fields, path, out);
        }
        for (kind, fields) in &self.variants {
            named(fields, &format!("{path}<{kind}>"), out);
        }
        match &self.array {
            Some(Array::Row(row)) if mixed(row) => {
                for (i, item) in row.iter().enumerate() {
                    let child = format!("{path}[{i}]");
                    out.push((child.clone(), item.describe()));
                    item.lines(&child, out);
                }
            }
            Some(array) => {
                let each = array.clone().each();
                let child = format!("{path}[]");
                out.push((child.clone(), each.describe()));
                each.lines(&child, out);
            }
            None => (),
        }
    }

    fn text(&self) -> String {
        let mut lines = Vec::new();
        self.lines("", &mut lines);
        lines.iter().fold(String::new(), |mut text, (path, kind)| {
            writeln!(text, "{path}  {kind}").unwrap();
            text
        })
    }

    fn parse(text: &str) -> Self {
        let mut root = Self {
            object: Some(Fields::default()),
            ..Self::default()
        };
        for line in text
            .lines()
            .filter(|l| !l.is_empty() && !l.starts_with('#'))
        {
            let (path, kind) = line
                .split_once("  ")
                .unwrap_or_else(|| panic!("Unreadable contract line: {line}"));
            let optional = path.ends_with('?');
            let mut shape = &mut root;
            for step in steps(path.trim_end_matches('?')) {
                shape = match step {
                    Step::Field(kind, name) => {
                        let fields = match kind {
                            Some(kind) => shape.variants.entry(kind).or_default(),
                            None => shape.object.get_or_insert_default(),
                        };
                        let shape = Self::default();
                        let field = fields.0.entry(name).or_insert(Field { optional, shape });
                        &mut field.shape
                    }
                    Step::Each => match shape.array.as_mut().expect("array before its items") {
                        Array::Any(_, each) => each,
                        array => {
                            let Array::Row(row) = &*array else {
                                unreachable!()
                            };
                            *array = Array::Any(Some(row.len()), Box::default());
                            let Array::Any(_, each) = array else {
                                unreachable!()
                            };
                            each
                        }
                    },
                    Step::At(i) => match shape.array.as_mut() {
                        Some(Array::Row(row)) => &mut row[i],
                        _ => panic!("Mixed positions in contract line: {line}"),
                    },
                };
            }
            for name in kind.split('|') {
                match name {
                    "null" => shape.null = true,
                    "bool" => shape.boolean = true,
                    "string" => shape.text = true,
                    "int" => shape.number = Some(Number::Int),
                    "long" => shape.number = Some(Number::Long),
                    "number" => shape.number = Some(Number::Real),
                    "object" if VARIANTS.contains(&path.trim_end_matches('?')) => (),
                    "object" => drop(shape.object.get_or_insert_default()),
                    "unseen" => (),
                    "list" => shape.array = Some(Array::Any(None, Box::default())),
                    word if word.starts_with('"') => {
                        shape.words.insert(word.trim_matches('"').to_owned());
                    }
                    fixed => {
                        let len: usize = fixed
                            .strip_prefix('[')
                            .and_then(|s| s.strip_suffix(']')?.parse().ok())
                            .unwrap_or_else(|| panic!("Unknown type in contract line: {line}"));
                        shape.array = Some(if len > LONGEST_ROW {
                            Array::Any(Some(len), Box::default())
                        } else {
                            Array::Row(vec![Shape::default(); len])
                        });
                    }
                }
            }
        }
        root
    }
}

impl Fields {
    fn join(&mut self, other: Fields) {
        for (key, field) in &mut self.0 {
            field.optional |= !other.0.contains_key(key);
        }
        for (key, field) in other.0 {
            match self.0.get_mut(&key) {
                Some(known) => {
                    known.optional |= field.optional;
                    known.shape.join(field.shape);
                }
                None => {
                    let optional = true;
                    self.0.insert(key, Field { optional, ..field });
                }
            }
        }
    }
}

/// Different kinds at different positions make a row that C++ must index.
fn mixed(row: &[Shape]) -> bool {
    let mut kinds = row.iter().map(Shape::kinds).filter(|k| k.contains(&true));
    let first = kinds.next();
    kinds.any(|k| Some(k) != first)
}

impl Array {
    /// Tests hold many collections at one size, such as a crew of three.
    /// Only a row of plain values has a length that readers may rely on.
    fn exact(&self) -> Option<usize> {
        match self {
            Array::Row(row) if mixed(row) => Some(row.len()),
            Array::Row(row) => Some(row.len()).filter(|n| *n > 1),
            Array::Any(len, _) => *len,
        }
        .filter(|_| match self {
            Array::Row(row) if mixed(row) => true,
            array => {
                let [.., object, inner] = array.clone().each().kinds();
                !object && !inner
            }
        })
    }

    fn join(self, other: Array) -> Self {
        let len = |array: &Array| match array {
            Array::Row(row) => Some(row.len()),
            Array::Any(len, _) => *len,
        };
        let same = len(&self).filter(|n| Some(*n) == len(&other));
        match (self, other) {
            (Array::Row(mut a), Array::Row(b)) if same.is_some() => {
                a.iter_mut().zip(b).for_each(|(a, b)| a.join(b));
                Array::Row(a)
            }
            (a, b) => {
                let mut each = a.each();
                each.join(b.each());
                Array::Any(same, Box::new(each))
            }
        }
    }
    fn each(self) -> Shape {
        match self {
            Array::Row(row) => Shape::union(row),
            Array::Any(_, each) => *each,
        }
    }
}

enum Step {
    Field(Option<String>, String),
    Each,
    At(usize),
}

fn steps(path: &str) -> Vec<Step> {
    let mut steps = Vec::new();
    let mut kind = None;
    let mut rest = path;
    while !rest.is_empty() {
        if let Some(tail) = rest.strip_prefix('<') {
            let (name, tail) = tail.split_once('>').expect("closed variant");
            kind = Some(name.to_owned());
            rest = tail;
        } else if let Some(tail) = rest.strip_prefix('[') {
            let (index, tail) = tail.split_once(']').expect("closed index");
            steps.push(match index {
                "" => Step::Each,
                i => Step::At(i.parse().expect("numeric index")),
            });
            rest = tail;
        } else {
            rest = rest.strip_prefix('.').unwrap_or(rest);
            let end = rest.find(['.', '[', '<']).unwrap_or(rest.len());
            steps.push(Step::Field(kind.take(), rest[..end].to_owned()));
            rest = &rest[end..];
        }
    }
    steps
}

const HEADER: &str = "\
# Every field the Rust bridge sends to Unreal. Notation: Bridge/src/contract.rs.
# A test that renders anything else fails. After an intended change to a frame:
#   python3 -B Unreal/Tools/contract.py accept
# then review the diff of this file and update the C++ readers it names.
";

const ACCEPT: &str = "If the change is intended, run \
    `python3 -B Unreal/Tools/contract.py accept` and update the C++ readers it names.";

static WRITTEN: LazyLock<Shape> = LazyLock::new(|| Shape::parse(crate::FRAME_CONTRACT));
/// The last known shape and states, to pass most frames without opening a file.
static LEARNED: Mutex<Option<(Shape, BTreeSet<String>)>> = Mutex::new(None);

/// The fixed words a frame sends, each with its place. C++ picks what to draw
/// by these, so two frames of one shape can be two different screens.
fn states(value: &Value, path: &str, found: &mut BTreeSet<String>) {
    match value {
        Value::String(word) if words::of(path).is_some() => {
            found.insert(format!("{path} {word}"));
        }
        Value::Object(map) => {
            for (key, value) in map {
                states(
                    value,
                    format!("{path}.{key}").trim_start_matches('.'),
                    found,
                );
            }
        }
        Value::Array(items) => {
            for (i, item) in items.iter().enumerate() {
                let place = format!("{path}[{i}]");
                let known = item.is_string() && words::of(&place).is_some();
                states(
                    item,
                    &if known { place } else { format!("{path}[]") },
                    found,
                );
            }
        }
        _ => {}
    }
}

/// Called from `Session::render` in every test build.
pub(crate) fn observe(frame: &Value) {
    if let Some(file) = std::env::var_os("QUEST_LEARN_CONTRACT") {
        let mut found = BTreeSet::new();
        states(frame, "", &mut found);
        let mut known = LEARNED.lock().unwrap_or_else(|e| e.into_inner());
        if !known
            .as_ref()
            .is_some_and(|(shape, drawn)| shape.admits(frame) && found.is_subset(drawn))
        {
            *known = Some(learn(&PathBuf::from(file), frame, found).unwrap());
        }
    } else {
        assert!(WRITTEN.admits(frame), "{}", difference(&WRITTEN, frame));
    }
}

/// `contract.py` names a new file, and the run describes its frames from
/// nothing. Starting over is what makes a renamed field disappear instead of
/// lingering as an optional one that C++ still appears to read. Several tests
/// run themselves again as a child process, so merge through the locked file.
fn learn(
    path: &Path,
    frame: &Value,
    found: BTreeSet<String>,
) -> std::io::Result<(Shape, BTreeSet<String>)> {
    let mut open = File::options();
    open.read(true).append(true).create(true);
    // Windows does not let a file that is open only for appending be emptied.
    let mut file = File::options()
        .read(true)
        .write(true)
        .create(true)
        .truncate(false)
        .open(path)?;
    file.lock()?;
    let mut text = String::new();
    file.read_to_string(&mut text)?;
    let mut list = open.open(path.with_extension("states"))?;
    let mut drawn = String::new();
    list.read_to_string(&mut drawn)?;
    let mut drawn: BTreeSet<_> = drawn.lines().map(str::to_owned).collect();

    let mut shape = Shape::of(frame, "");
    let mut admitted = false;
    if !text.is_empty() {
        let mut known = Shape::parse(&text);
        admitted = known.admits(frame);
        if !admitted {
            known.join(shape);
        }
        shape = known;
    }
    if !admitted {
        file.set_len(0)?;
        std::io::Seek::rewind(&mut file)?;
        write!(file, "{HEADER}{}", shape.text())?;
    }
    if !admitted || !found.is_subset(&drawn) {
        // One frame for each shape and state. Unreal replays them through its
        // real readers, so a new screen is drawn even if its fields are not new.
        let mut frames = open.open(path.with_extension("jsonl"))?;
        writeln!(frames, "{frame}")?;
        for state in found.difference(&drawn) {
            writeln!(list, "{state}")?;
        }
        drawn.extend(found);
    }
    Ok((shape, drawn))
}

fn difference(written: &Shape, frame: &Value) -> String {
    let before = written.text();
    let mut wider = written.clone();
    wider.join(Shape::of(frame, ""));
    let after = wider.text();
    let known: BTreeSet<_> = before.lines().collect();
    let next: BTreeSet<_> = after.lines().collect();
    let mut text = String::from(
        "This frame breaks Unreal/Bridge/frame.contract, which the C++ readers rely on.\n",
    );
    for line in known.difference(&next) {
        writeln!(text, "  - {line}").unwrap();
    }
    for line in next.difference(&known) {
        writeln!(text, "  + {line}").unwrap();
    }
    text + ACCEPT
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn shape(frames: &[Value]) -> Shape {
        let mut all = Shape::of(&frames[0], "");
        for frame in &frames[1..] {
            all.join(Shape::of(frame, ""));
        }
        Shape::parse(&all.text())
    }

    #[test]
    fn the_file_is_written_the_way_it_reads() {
        assert_eq!(format!("{HEADER}{}", WRITTEN.text()), crate::FRAME_CONTRACT);
    }

    /// Quest once added a phase to the Soulforge that had no new field. Nothing
    /// kept a frame of it, so no check drew that screen in Unreal.
    #[test]
    fn a_new_state_is_kept_even_if_its_shape_is_known() {
        let dir = std::env::temp_dir().join(format!("quest-learn-{:032x}", rand::random::<u128>()));
        std::fs::create_dir(&dir).unwrap();
        let path = dir.join("frame.contract");
        let forge = |phase: &str| json!({"panel": {"forge": {"phase": phase}}});
        for phase in ["Menu", "Cancelled", "Menu", "Cancelled"] {
            let frame = forge(phase);
            let mut found = BTreeSet::new();
            states(&frame, "", &mut found);
            assert_eq!(found, [format!("panel.forge.phase {phase}")].into());
            learn(&path, &frame, found).unwrap();
        }
        let kept = std::fs::read_to_string(path.with_extension("jsonl")).unwrap();
        std::fs::remove_dir_all(&dir).unwrap();
        let kept: Vec<Value> = kept
            .lines()
            .map(|line| serde_json::from_str(line).unwrap())
            .collect();
        assert_eq!(kept, [forge("Menu"), forge("Cancelled")]);
    }

    #[test]
    fn the_words_in_the_file_match_their_lists() {
        for line in WRITTEN.text().lines() {
            let (path, kind) = line.split_once("  ").unwrap();
            let variant = path.split_once('<').and_then(|(before, rest)| {
                let (_, after) = rest.split_once('>')?;
                Some(format!("{before}{after}"))
            });
            let path = variant.as_deref().unwrap_or(path).trim_end_matches('?');
            let listed = words::of(path).unwrap_or_default();
            let listed: BTreeSet<_> = listed.iter().map(|word| format!("\"{word}\"")).collect();
            let written = kind.split('|').filter(|name| name.starts_with('"'));
            let written: BTreeSet<_> = written.map(str::to_owned).collect();
            assert_eq!(listed, written, "{path}. {ACCEPT}");
        }
    }

    #[test]
    fn a_word_outside_its_list_is_refused() {
        let frame = |word: &str| json!({"activity": word});
        assert!(shape(&[frame("Fishing")]).admits(&frame("Recovering")));
        assert!(!shape(&[frame("Fishing")]).admits(&frame("Napping")));
        let refused = std::panic::catch_unwind(|| shape(&[frame("Napping")])).unwrap_err();
        let reason = refused.downcast_ref::<String>().unwrap();
        assert!(reason.contains("`activity` sent \"Napping\""), "{reason}");
    }

    #[test]
    fn a_renamed_retyped_missing_or_widened_field_is_refused() {
        let good = json!({"hp": 5, "name": "Rowan", "fish": null, "row": ["a", 1]});
        let contract = shape(std::slice::from_ref(&good));
        assert!(contract.admits(&good));
        for (bad, named) in [
            (
                json!({"health": 5, "name": "Rowan", "fish": null, "row": ["a", 1]}),
                "+ health?  int",
            ),
            (
                json!({"hp": "5", "name": "Rowan", "fish": null, "row": ["a", 1]}),
                "+ hp  string|int",
            ),
            (
                json!({"name": "Rowan", "fish": null, "row": ["a", 1]}),
                "+ hp?  int",
            ),
            (
                json!({"hp": 5_000_000_000_u64, "name": "Rowan", "fish": null, "row": ["a", 1]}),
                "+ hp  long",
            ),
            (
                json!({"hp": 5, "name": null, "fish": null, "row": ["a", 1]}),
                "+ name  string|null",
            ),
            (
                json!({"hp": 5, "name": "Rowan", "fish": null, "row": [1, "a"]}),
                "+ row[]  string|int",
            ),
            (
                json!({"hp": 5, "name": "Rowan", "fish": null, "row": ["a"]}),
                "+ row  list",
            ),
        ] {
            assert!(!contract.admits(&bad), "{bad}");
            let message = difference(&contract, &bad);
            assert!(message.contains(named), "{message}");
        }
    }

    #[test]
    fn optional_fields_do_not_hide_missing_or_substituted_keys() {
        let shape = shape(&[json!({"hp": 1}), json!({"hp": 2, "food": 3})]);
        assert!(shape.admits(&json!({"hp": 4})));
        assert!(shape.admits(&json!({"hp": 4, "food": 2})));
        assert!(!shape.admits(&json!({"food": 2})));
        assert!(!shape.admits(&json!({"hp": 3, "bread": 2})));
    }

    #[test]
    fn boards_keep_one_shape_per_kind() {
        let board = |view: Value| json!({"panel": {"board": view}});
        let contract = shape(&[
            board(json!({"kind": "Go", "stones": [1, 2]})),
            board(json!({"kind": "Snake", "body": [[1, 2], [3, 4], [5, 6]]})),
            board(json!({"kind": "Snake", "body": []})),
        ]);
        assert!(contract.text().contains("panel.board<Go>.stones  [2]\n"));
        assert!(contract.text().contains("panel.board<Snake>.body[]  [2]\n"));
        assert!(contract.admits(&board(json!({"kind": "Snake", "body": [[7, 8]]}))));
        assert!(!contract.admits(&board(json!({"kind": "Go", "body": [[7, 8]]}))));
        assert!(!contract.admits(&board(json!({"kind": "Chess", "stones": [1, 2]}))));
    }
}
