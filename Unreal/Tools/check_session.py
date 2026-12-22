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


def send(handle, key):
    return json.loads(q.quest_input(handle, key.encode(), 0))


with TemporaryDirectory() as tmp:
    os.environ.pop('QUEST_ACT2', None)
    os.environ.pop('QUEST_UNREAL_ROSTER', None)
    os.environ['QUEST_UNREAL_SAVE'] = '1'
    os.environ['QUEST_DIR'] = tmp
    assert not q.quest_start(), 'An unrelated save folder must be rejected'
    save = Path(tmp) / 'Saved/QuestProfiles'
    os.environ['QUEST_DIR'] = str(save)
    session = q.quest_start()
    assert session
    try:
        start = json.loads(q.quest_step(session))
        assert start['zoneId'] == 1 and start['subId'] == 1
        assert send(session, 'A')['panel']['runs']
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
        assert shots['Titles']['panel']['runs']
        assert len(names(press('Escape','Escape'))) == 2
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
        previous = names(press('T'))
        assert not (save/'.git').exists()
        index = previous.index(hero)
        restored = press(*(['Down'] * index), 'Enter')
        assert restored['hero'] == hero
        snap = press('')
        q.quest_stop(session)
        session = q.quest_start()
        previous = names(step(1))
        restored = press(*(['Down'] * previous.index(hero)), 'Enter')
        for k in ('hero','xp','level','prestige','equipment','zoneId','subId'):
            assert snap[k]==restored[k], k
    finally:
        q.quest_stop(session)
    print('Roster, confirmed deletion, account browser and local save/resume passed.')
    if os.environ.get('QUEST_CAPTURE_FIXTURES'):
        target = ROOT / 'Saved/ArtReview/Profiles.json'
        target.parent.mkdir(exist_ok=True,parents=True)
        target.write_text(json.dumps(shots))
