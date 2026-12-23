"""Smoke-test the actual C ABI and isolated save/resume path on macOS."""
import ctypes as c
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
q = c.CDLL(str(ROOT / 'Bridge/target/debug/libquest_bridge.dylib'))
q.quest_start.restype = c.c_void_p
q.quest_step.argtypes = [c.c_void_p]
q.quest_step.restype = c.c_char_p
q.quest_input.argtypes = [c.c_void_p, c.c_char_p, c.c_uint64]
q.quest_input.restype = c.c_char_p
q.quest_stop.argtypes = [c.c_void_p]
q.quest_stop.restype = None


# Never let editor review settings point a probe at a personal CLI folder.
for option in ('QUEST_IMPORT_REVIEW', 'QUEST_IMPORT_SOURCE', 'QUEST_TERMINAL_ROOT'):
    os.environ.pop(option, None)


def send(handle, key):
    return json.loads(q.quest_input(handle, key.encode(), 0))


with TemporaryDirectory() as tmp:
    os.environ.pop('QUEST_ACT2', None)
    os.environ.pop('QUEST_UNREAL_ROSTER', None)
    os.environ['QUEST_UNREAL_SAVE'] = '1'
    os.environ['QUEST_CLI_DIR'] = str(Path(tmp) / 'terminal')
    os.environ['QUEST_DIR'] = tmp
    assert not q.quest_start(), 'An unrelated save folder must be rejected'
    save = Path(tmp) / 'Saved/QuestProfiles'
    os.environ['QUEST_DIR'] = str(save)
    session = q.quest_start()
    assert session
    try:
        start = json.loads(q.quest_step(session))
        assert start['zoneId'] == 1 and start['subId'] == 1
        for command in ('H', 'S', 'G', 'D', 'U', 'L', 'P', 'T', 'V'):
            assert send(session, command)['panel'] is None, command
        awards = send(session, 'A')['panel']['achievements']
        assert awards['entries'] and not awards['lobby'] and not awards['titlesOpen']
        assert send(session, 'Escape')['panel'] is None
        for _ in range(480):
            state = json.loads(q.quest_step(session))
            if state['panel']:
                send(session, 'Enter')
        state = send(session, '')
    finally:
        q.quest_stop(session)
    assert any(save.glob('*.json'))
    session = q.quest_start()
    assert session
    try:
        loaded = send(session, '')
        for name in ('hero', 'level', 'xp', 'equipment', 'stats', 'zoneId', 'subId', 'prestige'):
            assert loaded[name] == state[name], name
    finally:
        q.quest_stop(session)
    print('Isolated save, input and resume passed.')

# Use the same ABI as the normal launcher. Only the temporary directory is
# touched. No fixture characters here.
with TemporaryDirectory() as tmp:
    os.environ['QUEST_UNREAL_ROSTER'] = '1'
    cli = Path(tmp) / 'terminal'
    os.environ['QUEST_CLI_DIR'] = str(cli)
    save = Path(tmp) / 'Saved/QuestProfiles'
    os.environ['QUEST_DIR'] = str(save)
    shots = {}
    session = q.quest_start()
    assert session

    def press(*commands):
        for command in commands:
            frame = send(session, command)
        return frame

    def enter(name):
        return press(*('Text:' + letter for letter in name))

    def slot(frame):
        return frame['panel']['lobby']

    def names(frame):
        return [entry['name'] for entry in slot(frame)['heroes']]

    def step(count):
        for _ in range(count):
            frame = json.loads(q.quest_step(session))
        return frame

    def home():
        f = press('Escape')
        if 'lobby' not in f['panel']:
            f = press('Enter')
        return f

    try:
        assert names(step(5)) == []
        assert not (save / 'rowan.json').exists()
        # Import is available even before the mandatory first hero exists.
        picker = press('Tab')['panel']['accounts']
        assert picker['import'] and not picker['enabled'] and picker['warning']
        assert not press('Enter')['panel']['accounts']['confirm']
        assert slot(press('Escape'))['page'] == 'create' and not cli.exists()
        assert slot(press('Enter'))['page'] == 'create'

        shots['Create'] = enter('Rowan')
        assert names(press('Enter')) == ['Rowan']
        press('N')
        enter('ROWAN')
        assert slot(press('Enter'))['warning']
        press('Escape', 'Down', 'Enter')
        enter('Iris')
        assert sorted(names(press('Enter'))) == ['Iris', 'Rowan']
        shots['Roster'] = step(1)
        assert slot(press('R'))['page'] == 'rename'
        enter('Wren')
        assert 'Wren' in names(press('Enter'))
        press('N')
        enter('Oak')
        f = press('Enter')
        assert len(names(f)) == 3 and not slot(f)['canCreate']
        assert slot(press('N'))['page'] == 'heroes'
        remove = names(f)[0]
        press('D')
        enter('wrong name')
        assert slot(press('Enter'))['page'] == 'delete'
        press('Escape', 'D')
        enter(remove)
        assert len(names(press('Enter'))) == 2
        shots['Achievements'] = press('A')
        shots['Titles'] = press('T')
        awards = shots['Achievements']['panel']['achievements']
        assert awards['entries'] and awards['lobby'] and not awards['titlesOpen']
        titles = shots['Titles']['panel']['achievements']
        assert titles['titlesOpen'] and isinstance(titles['titles'], list)
        assert len(names(press('Escape','Escape'))) == 2
        # The startup browser remembers its category independently of gameplay.
        assert press('A', 'Right')['panel']['achievements']['category'] == 1
        assert press('Escape', 'A')['panel']['achievements']['category'] == 1
        press('Escape')
        first = press('Enter')
        hero = first['hero']
        for _ in range(500):
            f = step(1)
            if f['panel']:
                press('Enter')
        shots['Field'] = press('')
        assert press('T')['panel'] is None
        selection = home()
        assert hero in names(selection)
        roster = press('T')
        assert not (save/'.git').exists()
        offset = names(roster).index(hero) - slot(roster)['cursor']
        restored = press(*(['Down' if offset > 0 else 'Up'] * abs(offset)), 'Enter')
        assert restored['hero'] == hero
        snap = press('')
        q.quest_stop(session)
        session = q.quest_start()
        previous = names(step(1))
        restored = press(*(['Down'] * previous.index(hero)), 'Enter')
        for k in ('hero','xp','level','prestige','equipment','zoneId','subId'):
            assert snap[k]==restored[k], k

        # Select a renamed export and approve it using the same messages as UE.
        home()
        original = {p.name: p.read_bytes() for p in save.glob('*.json')}
        cli.mkdir()
        exported = cli / 'my hero.json'
        exported.write_bytes(original[hero.lower()+'.json'])
        (cli / 'achievements.json').write_bytes(original['achievements.json'])
        source = {p.name: (p.read_bytes(), p.stat().st_mtime_ns) for p in cli.iterdir()}
        shots['PartialImport'] = press('Tab', 'QuestImport:' + str(exported))
        review = shots['PartialImport']['panel']['accounts']
        assert review['enabled'] and not review['confirm']
        assert [h['name'] for h in review['details']['heroes']] == [hero]
        assert review['details']['shared'] == ['Achievements']
        assert review['details']['missing'] == ['Haven', 'Soulforge', 'The Deep', 'Loom of Worlds']
        assert press('Enter')['panel']['accounts']['confirm']
        assert not press('Escape')['panel']['accounts']['confirm']
        assert not list(save.glob('import-*'))
        copy = press('Enter', 'Enter')
        assert names(copy) == [hero] and slot(copy)['account'].startswith('CLI copy')
        assert press('Enter')['hero'] == hero
        home()
        assert sorted(names(press('Tab','Down','Enter'))) == sorted(previous)
        assert {p.name: p.read_bytes() for p in save.glob('*.json')} == original
        assert {p.name: (p.read_bytes(), p.stat().st_mtime_ns) for p in cli.iterdir()} == source
    finally:
        q.quest_stop(session)
    print('Roster, deletion, titles, save/resume, CLI import and return to local heroes passed.')
    if os.environ.get('QUEST_CAPTURE_FIXTURES'):
        target = ROOT / 'Saved/ArtReview/Profiles.json'
        target.parent.mkdir(exist_ok=True,parents=True)
        target.write_text(json.dumps(shots))
