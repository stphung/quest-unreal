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
