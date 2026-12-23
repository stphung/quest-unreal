"""Record unmodified snapshots and consecutive tick sequences from the Quest bridge."""
import ctypes as c
import json
import os
from pathlib import Path

root=Path(__file__).resolve().parents[1]
out=root/'Saved'/'ArtReview'
out.mkdir(exist_ok=True, parents=True)
# Never open an editor roster, CLI export or personal save while recording.
for key in ('QUEST_UNREAL_SAVE', 'QUEST_UNREAL_ROSTER', 'QUEST_IMPORT_SOURCE',
            'QUEST_IMPORT_REVIEW', 'QUEST_ACT2'):
    os.environ.pop(key, None)
profile = 'release' if os.environ.get('QUEST_BRIDGE_RELEASE') == '1' else 'debug'
q=c.CDLL(str(root/'Bridge'/'target'/profile/'libquest_bridge.dylib'))
q.quest_start.restype=c.c_void_p
q.quest_step.argtypes=[c.c_void_p]
q.quest_step.restype=c.c_char_p
q.quest_input.argtypes=[c.c_void_p,c.c_char_p,c.c_uint64]
q.quest_input.restype=c.c_char_p
q.quest_stop.argtypes=[c.c_void_p]

# A short buffer retains the real combat beats leading up to each discovery.
from collections import deque
import sys
if '--encounters' in sys.argv:
    from routes import encounters
    encounters(q, out)
    sys.exit(0)
if '--outing' in sys.argv:
    from routes import outing
    outing(q, out)
    sys.exit(0)
if '--routes' in sys.argv:
    from routes import record
    record(q, out)
    sys.exit(0)
if '--journey' in sys.argv:
    todo=set(['Pond','Return','Entrance','Escape','Trail','Room','Handoff'])
    def scene(f):
        if f['fish']:return 'pond'
        if f['dungeon']:return 'vault'
        return (f['zoneId'],f['subId'])
    def room(f):
        if f['dungeon']:
            return f['dungeon']['player']
    for attempt in range(8):
        h=q.quest_start()
        recent=deque(maxlen=9)
        active={}
        try:
            for tick in range(35000):
                f=json.loads(q.quest_step(h))
                if recent and len(recent)==recent.maxlen:
                    a,b=scene(recent[-1]),scene(f)
                    key=('Room' if a==b=='vault' and room(recent[-1])!=room(f) else None) if a==b else (
                        'Pond' if b=='pond' else 'Entrance' if b=='vault' else 'Return' if a=='pond' else
                        'Escape' if a=='vault' else 'Trail')
                    if key is None and a==b and isinstance(a,tuple) and recent[-1]['enemy'] and f['encounter']!=recent[-1]['encounter']:
                        key='Handoff'
                    if key in todo and key not in active:
                        active[key]=list(recent)
                for key in list(active):
                    active[key].append(f)
                    if len(active[key]) >= (70 if key == 'Handoff' else 72):
                        seq=active.pop(key)
                        if any(s['panel'] for s in seq) and attempt<2: continue
                        (out/(key+'.json')).write_text(json.dumps(dict(enumerate(seq))))
                        todo.remove(key)
                        print(key,seq[0]['place'],seq[-1]['place'],flush=True)
                if not todo:break
                if f['panel']:q.quest_input(h,b'Enter',0)
                recent.append(f)
        finally:
            q.quest_stop(h)
        if not todo:break
    sys.exit(0 if not todo else f'Missing travel captures: {todo}')
frames={}
def keep(name,f):
    if name in frames: return
    frames[name]=f
    print(name,f['place'],f['level'],f['activity'],f['enemy'],flush=True)
    (out/'Act.json').write_text(json.dumps(frames))

for attempt in range(10):
    h=q.quest_start()
    motion=[]
    try:
        for tick in range(24000):
            f=json.loads(q.quest_step(h))
            if not tick:
                keep('Meadow',f)
                keep('Achievements',json.loads(q.quest_input(h,b'A',0)))
                q.quest_input(h,b'Escape',0)
            if len(motion)<58:
                motion.append(f)
                if len(motion)==58 and (attempt==0 or motion[0]['enemy'].endswith(('Hare','Boar','Rabbit'))):
                    (out/'Motion.json').write_text(json.dumps(dict(enumerate(motion))))
            if f['panel']:
                q.quest_input(h,b'Enter',0)
                continue
            if '[Tab]' in f['actions'] and 'Challenges' not in frames:
                keep('Challenges',json.loads(q.quest_input(h,b'Tab',0)))
                q.quest_input(h,b'Escape',0)
            if '[P]' in f['actions'] and 'Prestige' not in frames:
                keep('Prestige',json.loads(q.quest_input(h,b'P',0)))
                q.quest_input(h,b'Escape',0)
            if f['fish']:
                if f['fish']['phase']=='Waiting' and not f['notice']:keep('Fishing',f)
                if f['fish']['phase']=='Reeling' and f['fish']['caught']:keep('Reeling',f)
            elif f['dungeon']:
                if f['enemy'] and f['dungeon']['cleared']>=2:keep('Dungeon',f)
                if f['enemy'] and f['dungeon']['room']=='Boss':keep('DungeonBoss',f)
            elif f['enemy'] and f['life']==f['maxLife']:
                keep(('Boss' if f['boss'] else 'Scene')+str(f['zoneId'])+'_'+str(f['subId']),f)
            if all(key in frames for key in ['Fishing','Reeling','Dungeon','Challenges','Prestige','Scene2_1']):break
    finally:
        q.quest_stop(h)
    if 'Scene2_1' in frames and 'Dungeon' in frames and 'Reeling' in frames:break
