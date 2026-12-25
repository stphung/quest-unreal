#!/usr/bin/env python3
"""Prove that the playtest tools work, and that the checks on a release really catch them.

A search for something that is never there always passes. So this builds the one
library that has the tools and shows that both searches refuse it.
"""
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import bridge
import release

library = bridge.build(playtest=True)
q = bridge.load(path=library)
for option in [name for name in os.environ if name.startswith('QUEST_')]:
    del os.environ[option]


def play(folder, *commands, **options):
    """Open a disposable account, send some commands and return the last frame."""
    os.environ.update(QUEST_UNREAL_SAVE='1', QUEST_DIR=str(folder / 'Saved/QuestProfiles'),
                      QUEST_CLI_DIR=str(folder / 'terminal'), **options)
    session = q.quest_start()
    for name in options:
        del os.environ[name]
    assert session, 'The disposable account did not open'
    try:
        for command in commands:
            frame = json.loads(q.quest_input(session, command.encode(), 0))
        return frame
    finally:
        q.quest_stop(session)


with TemporaryDirectory() as tmp:
    jump = ('Debug:Toggle', 'Debug:Do:jump.zone:12', 'Debug:Open')
    frame = play(Path(tmp) / 'on', *jump, QUEST_DEBUG='1')
    assert frame['zoneId'] == 12 and frame['debug']['open'], 'The tools did not jump to zone 12'
    frame = play(Path(tmp) / 'off', *jump)
    assert frame['zoneId'] == 1 and frame['debug'] is None, 'The tools opened without QUEST_DEBUG'
    frame = play(Path(tmp) / 'personal', *jump, QUEST_DEBUG='1', QUEST_PERSONAL_SAVE='1')
    assert frame['zoneId'] == 1 and frame['debug'] is None, 'The tools opened on personal heroes'
print('The tools open only on heroes made for testing.')

result = subprocess.run([sys.executable, '-B', str(bridge.ROOT / 'Tools/check_session.py'), '--library', str(library)],
                        text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
assert result.returncode and 'contains the playtest tools' in result.stdout, result.stdout
with TemporaryDirectory() as tmp:
    # A local build also names this computer's folders, which is refused first.
    data = library.read_bytes()
    for folder in (release.REPO, Path.home()):
        data = data.replace(str(folder).encode(), b'')
    (Path(tmp) / library.name).write_bytes(data)
    try:
        release.check_privacy(Path(tmp))
    except release.Problem as problem:
        assert 'the playtest tools' in str(problem), problem
    else:
        raise AssertionError('A package with the playtest tools passed')
print('A library with the tools is refused in a release.')
