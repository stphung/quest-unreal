'use strict';
// Local scripts work over file:// without publishing the playtest or starting a server.
const el = id => document.getElementById(id);
const make = (tag, cls = '', label = '') => {
    const n = document.createElement(tag);
    if (cls) n.className = cls;
    if (label) n.textContent = label;
    return n;
};
function button(cls, title, action) {
    const b = make('button', cls, title);
    b.type = 'button';
    b.onclick = action;
    return b;
}
const one = id => data.items.find(item => item.id === id);
const player = el('view');
let data, version, pending, waiting = false;
let area = '', query = '', filmFilter = '', updateFilter = '';
const panels = ['progress','films','bestiary','tests','updates'];
const issueURL = 'https://github.com/stphung/quest-unreal/issues/';
function issueLink(n) {
    const link = make('a','link','GitHub issue #' + n + ' ↗');
    link.target = '_blank';
    link.rel = 'noopener noreferrer';
    link.href = issueURL + n;
    return link;
}

function date(iso) {
    return new Date(iso).toLocaleString(undefined, { month:'short', day:'numeric', hour:'numeric', minute:'2-digit' });
}
function picture(name, alt = '') {
    const p = make('img');
    p.src = 'Progress/Images/' + name + '.jpg';
    p.alt = alt;
    p.loading = 'lazy';
    return p;
}
function proof(id) {
    const [poster, clip, time, title, length] = data.covers[id] || [id];
    return { poster, clip, time, title, length };
}
function kind(clip) {
    if (data.animatics?.[clip]?.production) return 'Act I cinematic';
    if (data.animatics?.[clip]) return 'Animatic with sound';
    if (clip && (clip.startsWith('Form-') || clip.startsWith('Act-I-Combat') || clip === 'MaceClearance' || /^(?:Armory-Solo|(?:Hero|Enemy|Spell)Forms)/.test(clip))) return 'Animation study';
    if (clip === 'HD-Comparison') return 'Synchronized Unreal comparison';
    if (clip === 'Rowan-Turntable') return 'Blender model study';
    if (clip === 'HD-Field' || clip === 'HD-Pond' || clip === 'Then-Field') return 'Unreal replay of recorded Quest events';
    if (clip && /^(?:HD-|Then-|Remaster-Body)/.test(clip)) return 'Unreal animation study';
    if (clip === 'Act-I-Challenges') return 'Recorded challenge wins';
    if (clip === 'Act-I-Journeys') return 'Travel highlights';
    if (clip && clip.startsWith('Live-')) return 'Live Unreal playtest';
    return 'Recorded game session';
}
function showStill(id, title, caption = '') {
    el('viewTitle').textContent = title;
    const img = picture(proof(id).poster, title);
    img.loading = 'eager';
    el('inside').replaceChildren(img);
    if (caption) el('inside').append(make('p','mediaNote',caption));
    if (!player.open) player.showModal();
}
function openClip(id, chapter = null) {
    const {poster, clip, title: original, time: start} = proof(id);
    const animatic = data.animatics?.[clip];
    const fps = animatic?.fps || 30;
    const title = chapter ? chapter.name : original;
    const time = chapter ? chapter.frame / fps : start;
    const video = make('video');
    const media = el('inside');
    video.controls = true;
    video.playsInline = true;
    video.muted = !animatic;
    if (animatic) video.style.aspectRatio = '2 / 1';
    video.preload = 'metadata';
    const still = data.victories[chapter?.id]?.proof || id;
    video.poster = 'Progress/Images/' + (still === id ? poster : proof(still).poster) + '.jpg';
    const url = 'Progress/Clips/' + clip + '.mp4';
    const controls = make('div','mediaBar');
    const mark = make('output');
    mark.setAttribute('aria-live','off');
    const step = delta => {
        if (video.readyState < 1) return;
        video.pause();
        const last = Math.round(video.duration * fps) - 1;
        const frame = Math.floor(video.currentTime * fps + .0001);
        video.currentTime = Math.max(0, Math.min(frame + delta, last)) / fps;
    };
    const prev = button('', '‹', () => step(-1));
    const next = button('', '›', () => step(1));
    prev.setAttribute('aria-label','Previous frame');
    next.setAttribute('aria-label','Next frame');
    controls.append(prev, mark, next);
    for (const [rate,label] of [[.25,'¼×'],[.5,'½×'],[1,'1×'],[2,'2×']]) {
        const b = button('', label, () => { video.playbackRate = rate });
        b.dataset.rate = String(rate);
        b.setAttribute('aria-pressed',String(rate === 1));
        controls.append(b);
    }
    video.onratechange = () => {
        controls.querySelectorAll('[data-rate]').forEach(b => {
            b.setAttribute('aria-pressed', String(+b.dataset.rate === video.playbackRate));
        });
    };
    if (chapter) {
        // Pause at the selected finish. The playback bar can still
        // be moved to any other point in the complete reel.
        const end = time + 4.5;
        let stop = true;
        const boundary = () => {
            if (!player.open || !media.contains(video)) return;
            if (stop && !video.paused && video.currentTime >= end - 1 / fps) {
                video.pause();
                stop = false;
                video.currentTime = end - 1 / fps;
            }
            if (video.currentTime < end - .1) stop = true;
            if (!video.paused) requestAnimationFrame(boundary);
        };
        video.addEventListener('playing', () => requestAnimationFrame(boundary));
        video.addEventListener('seeking', () => {
            stop = video.currentTime >= time && video.currentTime < end - .04;
        });
    }
    if (time || chapter) controls.append(button('', 'Replay moment', () => {
        video.currentTime = time;
        video.play().catch(()=>{});
    }));
    const moments = clip === 'Act-I-Challenges'
        ? data.trials.map(x=>[x.frame,x.name]) : data.chapters?.[clip];
    let jumpList;
    if (moments?.length) {
        jumpList = make('select','chapterList');
        jumpList.setAttribute('aria-label','Jump to a moment');
        for (const [frame, name] of moments) {
            const sec = Math.floor(frame / fps);
            const when = Math.floor(sec / 60) + ':' + String(sec % 60).padStart(2,'0');
            const item = make('option','',when+'    '+name);
            item.value = String(frame);
            jumpList.append(item);
        }
        jumpList.onchange = () => {
            if (!video.readyState) return;
            video.currentTime = +jumpList.value / fps;
            video.play().catch(()=>{});
        };
        controls.append(jumpList);
    }
    const win = Object.values(data.victories).find(x => x.proof===id && x.reward);
    if (win) {
        const seek = (label, position, freeze = false) => {
            const jump = button('', label, () => {
                video.currentTime = position;
                if (freeze) video.pause();
                else video.play().catch(()=>{});
            });
            jump.dataset.seek = position;
            controls.append(jump);
        };
        seek('Last moves', win.finish);
        seek('Reward', win.claim, true);
    }
    const file = make('a','link','Open original ↗');
    file.target = '_blank';
    file.rel = 'noopener';
    file.href = url;
    controls.append(file);
    const caption = clip.startsWith('Live-Departure') ? 'Journey opens the film, skips, then plays again to the end. The middle of the replay is omitted in this capture.'
        : clip.startsWith('Live-') ? 'Scripted keyboard input through Unreal. The video preserves the timing of the captured frames.'
        : clip === 'Act-I-Challenges' ? 'Victories played through the Rust game and shown in Unreal.'
        : clip.startsWith('Armory-Solo') ? 'Two attacks per outfit in a solo rehearsal. The game controls the timing during play.'
        : clip === 'HD-Comparison' ? 'Before on the left, remastered on the right. Three seconds of sword practice, then the same recorded fight.'
        : clip === 'Rowan-Turntable' ? 'The sculpt and the painted head turn together in Blender.'
        : clip === 'HD-SwordAngles' ? 'Two simultaneous views with trails hidden, then the side cut at quarter speed.'
        : kind(clip) === 'Unreal animation study' || kind(clip) === 'Animation study' ? 'Posed in Unreal to compare movement across weapons and enemy families.'
        : 'Unreal renders the recorded Quest states at 30 frames per second.';
    const note = make('p','mediaNote', animatic?.production
        ? 'Act I cinematic · ' + fps + ' fps · Stereo with on-screen dialogue. The movie plays in Unreal and returns to Journey.'
        : animatic ? 'Archived animatic · ' + fps + ' fps · Timing and music study for the Act I finale.'
        : kind(clip) + ' · ' + caption + ' Silent video.');
    el('viewTitle').textContent = title;
    const actor = Object.values(data.bestiary || {}).find(x=>x.proof===id);
    media.replaceChildren(video);
    if (actor) media.append(formPlayer(video,actor));
    media.append(controls,note);
    if (!player.open) player.showModal();
    // Start scored films directly from the viewer's click for browsers
    // that block sound if the request comes from a later metadata event.
    video.onloadedmetadata = () => {
        video.currentTime = time;
        if (!animatic) video.play().catch(()=>{});
    };
    video.ontimeupdate = video.onseeked = () => {
        if (jumpList) {
            const at = video.currentTime * fps + .001;
            let i = 0;
            while (i + 1 < moments.length && moments[i+1][0] <= at) i++;
            if (document.activeElement !== jumpList) jumpList.selectedIndex = i;
            el('viewTitle').textContent = moments[i][1];
        }
        mark.textContent = 'Frame ' + (1 + Math.min(Math.round(video.duration * fps) - 1,
            Math.floor(video.currentTime * fps + .0001)));
    };
    video.onerror = () => {
        if (!media.contains(video)) return;
        const help = data.snapshot
            ? 'Extract the entire report before opening Progress.html. This browser could not play the movie.'
            : 'Open the complete local archive or extract the offline report to view recordings.';
        showStill(still, title, help + (still === id ? ' Showing the cover image.' : ' Showing the same game during its live test.'));
    };
    video.src = url;
    if (animatic) video.play().catch(()=>{});
}
function poster(id, eager = false) {
    const f = proof(id);
    const b = button('poster', '', () => openClip(id));
    b.setAttribute('aria-label','Play ' + f.title);
    const play = make('span','play');
    play.append(make('i','','▶'),make('span','',f.title),make('small','',f.length));
    const p = picture(f.poster);
    if (eager) p.loading = 'eager';
    b.append(p,play);
    return b;
}
function productionLink() {
    const link = make('a','link','Film, comparisons & Unreal playback →');
    link.href = 'Progress/Departure.html';
    return link;
}
function remasterLink(item = 'remaster') {
    const target = {equipment:'armory', hero:'traveler', strike:'combat', enemies:'world', visuals:'world', boards:'challenges', quality:'checks', boss:'opponents', journal:'armory', travel:'fishing', pond:'fishing', combat:'field'}[item];
    const label = {
        equipment:'Compare the fittings', hero:'Inspect Rowan', strike:'Watch the four attacks',
        enemies:'Explore the field guide', visuals:'Explore all zones', boards:'View the current boards',
        quality:'Compare frame times', boss:'Inspect enemy weapons', journal:'View equipment close-ups',
        travel:'Watch the return', pond:'Watch the trip', combat:'Compare the encounter'
    };
    const link = make('a','link',(label[item] || 'Compare before and after') + ' →');
    link.href = 'Progress/Reforged.html' + (target ? '#' + target : '');
    return link;
}
function highlight() {
    const f = data.focus;
    const notes = make('div','feature');
    if (!hasMedia) {
        notes.append(make('div','eyebrow','Act I   ·   Source checkout'),
            make('h1','','Review notes and playtests'),
            make('p','','Read the milestone notes and test results here. Screenshots and videos are in the separate full review archive. The game build uses the original art sources and runs without the archive.'));
        const how = make('a','link','Recreate a review scene →');
        how.href = 'PLAYTEST.md#recreate-the-remaster-review';
        const board = make('a','link','Open storyboard →');
        board.href = 'Progress/Storyboard.html';
        notes.append(how,productionLink(),board);
        el('lead').classList.add('notesOnly');
        el('lead').replaceChildren(notes);
        return;
    }
    const label = make('div','eyebrow', f.label || 'Latest review');
    notes.append(label, make('h1','',f.title), make('p','',f.body));
    if (f.next) {
        const next = make('div','next');
        next.append(make('strong','','What to review'), f.next);
        notes.append(next);
    }
    if (f.id === 'departure') notes.append(productionLink());
    if (f.id === 'remaster') notes.append(remasterLink());
    if (one(f.id)?.issue) notes.append(issueLink(one(f.id).issue));
    el('lead').replaceChildren(poster(f.media,true),notes);
}
function emptyArt() {
    const n = make('span','blank');
    n.setAttribute('aria-hidden','true');
    n.innerHTML = '<svg viewBox="0 0 32 32" fill="none" stroke="currentColor" stroke-width="1.5"><path d="M5 8l11-5 11 5v17l-11 4-11-4ZM5 8l11 5 11-5M16 13v16"/></svg>';
    return n;
}
function entry(item,open) {
    const row = make('details','row');
    row.dataset.item = item.id;
    row.open = open;
    const s = make('summary');
    const words = make('span');
    words.append(make('span','itemtitle',item.name),make('span','desc',item.summary));
    const show = hasMedia && item.media && proof(item.media);
    const thumb = show ? picture(show.poster) : emptyArt();
    const format = show?.clip ? 'Recording' : show ? 'Screenshot' : 'Notes';
    s.append(thumb,words,make('span','format',format),make('span','chev'));
    const body = make('div','body');
    body.append(make('p','',item.evidence));
    if (item.issue) body.append(issueLink(item.issue));
    if (show) {
        const actions = make('div','actions');
        if (show.clip) {
            actions.append(button('small',data.animatics?.[show.clip]?.production ? '▶  Play film' : data.animatics?.[show.clip] ? '▶  Play animatic' : '▶  Play recording',()=>openClip(item.media)),
                make('span','desc',kind(show.clip)));
        } else {
            actions.append(button('small','View screenshot',()=>showStill(item.media,item.name,item.summary)));
        }
        if (item.extra) actions.append(button('link', item.extra[1], () => showStill(item.extra[0],item.name)));
        if (['forms','enemies','boss'].includes(item.id)) {
            const guide = make('a','link','See Bestiary →');
            guide.href='#bestiary';
            actions.append(guide);
        }
        if (item.id === 'play') {
            for (const [title, repo] of [
                ['Unreal project', 'quest-unreal'],
                ['Quest rules', 'quest'],
                ['Build checks', 'quest-unreal/actions/workflows/act-i.yml'],
            ]) {
                const link = make('a','link',title + ' ↗');
                link.href = 'https://github.com/stphung/' + repo;
                link.target = '_blank';
                link.rel = 'noopener noreferrer';
                actions.append(link);
            }
        }
        if (item.id === 'departure') actions.append(productionLink());
        if (['remaster','equipment','hero','strike','enemies','visuals','boards','quality','boss','journal','travel','pond','combat'].includes(item.id))
            actions.append(remasterLink(item.id));
        if (item.id === 'import') {
            const plan = make('a','link','Options for existing players →');
            plan.href = 'Progress/Continuing.html';
            actions.append(plan);
        }
        body.append(actions);
    }
    row.append(s,body);
    return row;
}
function chooseArea(name) {
    area = name;
    listWork();
}
function listWork() {
    const focused = document.activeElement;
    const parent = focused?.parentElement;
    const index = parent === el('areas')
        ? [...parent.children].indexOf(focused) : -1;
    const saved = new Set([...el('entries').querySelectorAll('details[open]')].map(r=>r.dataset.item));
    const found = data.items.filter(r => !query || [r.name,r.area,r.summary,r.evidence,r.issue ? '#' + r.issue : '']
        .join(' ').toLowerCase().includes(query));
    const take = found.filter(i => !area || i.area === area);
    el('areas').replaceChildren();
    el('choose').replaceChildren();
    for (const name of ['',...data.areas]) {
        const count = found.filter(i => !name || i.area===name).length;
        const title = name || 'All areas';
        const b = button('',title,()=>chooseArea(name));
        b.setAttribute('aria-pressed',String(area===name));
        b.append(make('small','',String(count)));
        el('areas').append(b);
        el('choose').add(new Option(title,name,false,area===name));
    }
    if (index >= 0) parent.children[index]?.focus({preventScroll:true});
    el('summary').textContent = take.length+' of '+data.items.length+' items';
    el('entries').replaceChildren();
    for (const section of data.areas) {
        const rows = take.filter(i=>i.area===section);
        if (!rows.length) continue;
        el('entries').append(make('h3','groupLabel',section));
        for (const item of rows) el('entries').append(entry(item,saved.has(item.id)));
    }
    if (!take.length) {
        const blank = make('div','empty');
        blank.append(make('p','','No matching evidence.'),button('small','Reset filters',clear));
        el('entries').append(blank);
    }
}
function clear() {
    area = query = el('find').value = '';
    listWork();
}

function heading(id, label, text) {
    const block = make('div','sectionTitle');
    block.append(make('h1','',label),make('p','',text));
    el('panel-'+id).replaceChildren(block);
}
function topicsFor(container, filter, change, all, cssClass) {
    const filters = make('div','topics '+cssClass);
    filters.setAttribute('role','group');
    filters.setAttribute('aria-label','Filter '+all.toLowerCase());
    const topics = new Map([['',container.children.length]]);
    for (const row of container.children) {
        const tag = row.dataset.topic;
        topics.set(tag, (topics.get(tag)||0)+1);
    }
    function select(topic) {
        change(topic);
        for (const b of filters.children) b.setAttribute('aria-pressed', String(b.dataset.topic === topic));
        for (const card of container.children) card.hidden = !!topic && card.dataset.topic !== topic;
    }
    for (const [topic,count] of topics) {
        const b = button('', topic || all, ()=>select(topic));
        b.append(make('span','',String(count)));
        b.dataset.topic = topic;
        filters.append(b);
    }
    select(topics.has(filter) ? filter : '');
    return filters;
}
// The filtered result also defines the previous and next buttons in the
// player. Keep the controls mounted while new batches arrive on disk.
let formRole = '', formQuery = '', formList = [], formVersion = '';
const roleNames = {'':'All samples', 'Zone guardian':'Zone guardians', 'Other boss':'Other bosses', 'Field':'Field', 'Dungeon':'Dungeon'};
const roleKeys = Object.keys(roleNames);
function showForms() {
    if (el('panel-bestiary').hidden || !data) return;
    const entries = Object.values(data.bestiary || {});
    const key = JSON.stringify([entries, data.formCount, formQuery, formRole]);
    if (key === formVersion) return;
    formVersion = key;
    const sorted = entries.sort((a,b) => roleKeys.indexOf(a.role)-roleKeys.indexOf(b.role)
        || a.zone-b.zone || a.sub-b.sub || a.name.localeCompare(b.name));
    const terms = formQuery.toLowerCase().trim().split(/\s+/);
    const matched = sorted.filter(x => {
        const text = [x.name,x.region,x.place,x.role,'zone',x.zone,...x.aliases].join(' ').toLowerCase();
        return terms.every(q=>/^\d+$/.test(q) ? +q === x.zone : text.includes(q));
    });
    formList = matched.filter(x=>!formRole || x.role===formRole);
    const filters = el('formRoles');
    const active = filters.contains(document.activeElement) && document.activeElement;
    filters.replaceChildren();
    for (const [role,label] of Object.entries(roleNames)) {
        const n = matched.filter(x=>!role || x.role===role).length;
        if (role && !entries.some(x=>x.role===role)) continue;
        const b = button('',label,()=>{formRole=role;showForms()});
        b.setAttribute('aria-pressed',String(formRole===role));
        b.dataset.role = role;
        b.append(make('span','',String(n)));
        filters.append(b);
        if (active && active.dataset.role===role) b.focus({preventScroll:true});
    }
    el('formCount').textContent = entries.length+' selected attacks';
    const grid = el('forms');
    const current = document.activeElement?.closest('[data-form]')?.dataset.form;
    grid.replaceChildren();
    if (!formList.length) {
        const blank = make('div','empty');
        blank.append(make('p','','No filmed forms match.'),
            button('small','Show all',()=>{formQuery=el('formFind').value='';formRole='';showForms()}));
        grid.append(blank);
        return;
    }
    for (const row of formList) {
        const card = button('creature','',()=>openClip(row.proof));
        card.dataset.form = row.proof;
        card.setAttribute('aria-label','Watch '+row.name+' in '+row.region);
        const frame = make('span','frame');
        const icon = make('i','','▶');
        icon.setAttribute('aria-hidden','true');
        frame.append(picture(proof(row.proof).poster),icon);
        const info = make('span','formInfo');
        info.append(make('span','eyebrow',row.role+'  /  Zone '+row.zone),
            make('strong','',row.name),make('span','desc',row.region+(row.place===row.region ? '' : '  ·  '+row.place)));
        card.append(frame,info);
        grid.append(card);
        if (current===row.proof) card.focus({preventScroll:true});
    }
}
el('formFind').oninput = e => {formQuery=e.target.value;showForms()};
function formPlayer(video, row) {
    const band = make('div','castNav');
    const index = formList.findIndex(x=>x.proof===row.proof);
    const controls = make('div','castActions');
    const go = (offset) => {
        const rate = video.playbackRate;
        const loop = video.loop;
        const dest = formList[(index + offset + formList.length) % formList.length];
        video.pause();
        video.onerror = null;
        video.removeAttribute('src');
        video.load();
        openClip(dest.proof);
        const next = el('inside').querySelector('video');
        if (next) {
            next.loop = loop;
            next.playbackRate = rate;
            el('loopStudy').setAttribute('aria-pressed',String(loop));
            el(offset>0 ? 'nextActor':'prevActor').focus({preventScroll:true});
        }
    };
    video.loop = !window.matchMedia('(prefers-reduced-motion: reduce)').matches;
    const loop = button('outline','Repeat',()=>{
        video.loop = !video.loop;
        loop.setAttribute('aria-pressed',String(video.loop));
        if (video.loop && video.ended) video.play().catch(()=>{});
    });
    loop.id='loopStudy';
    loop.setAttribute('aria-pressed',String(video.loop));
    controls.append(loop);
    if (index>=0 && formList.length>1 && !el('panel-bestiary').hidden) {
        const prev = button('outline','‹  Previous',()=>go(-1));
        const next = button('outline','Next  ›',()=>go(1));
        prev.id='prevActor';next.id='nextActor';
        controls.append(prev,make('span','desc',(index+1)+' / '+formList.length),next);
    } else {
        const link = make('a','link','See Bestiary →');
        link.href='#bestiary';
        link.onclick=()=>player.close();
        controls.append(link);
    }
    const desc=make('div');
    desc.append(make('div','eyebrow',row.role+'  /  Zone '+row.zone), make('p','',row.region+(row.place===row.region?'':' · '+row.place)));
    band.append(desc,controls);
    if (row.aliases.length) {
        const names = make('details','also');
        names.append(make('summary','','Also used for '+row.aliases.length+' other '+(row.aliases.length===1?'encounter':'encounters')),
                     make('p','',row.aliases.join(' · ')));
        band.append(names);
    }
    return band;
}

function extraPages() {
    if (hasMedia) {
        heading('films','Videos','Choose Cinematics for scored previews of the Act I finale. Playtest recordings are silent. Use the chapter list, change playback speed or step through a move frame by frame.');
        const movies = make('div','filmGrid');
        for (const [id,category,desc] of data.videos) {
            const card = make('article','film');
            const text = make('div','filmText');
            const tag = kind(proof(id).clip);
            const topic = id.startsWith('victory-') ? 'Live matches' : category === 'Challenges' ? 'Final moves' : category;
            card.dataset.topic = topic;
            card.dataset.film = id;
            text.append(make('div','eyebrow',category+' · '+tag),make('p','',desc));
            card.append(poster(id),text);
            movies.append(card);
        }
        const filters = topicsFor(movies, filmFilter, x=>filmFilter=x, 'All videos', 'filmFilters');
        el('panel-films').append(filters,movies);
    }
    heading('tests','Playtest results','These are observed results from isolated tests. The complete progression run used an accelerated clock. The running game uses the original Quest timing.');
    const grid = make('div','metricGrid');
    for (const [number, name, detail, id] of data.checks) {
        const card = make('article','metric');
        card.append(make('b','',number),make('h3','',name),make('p','',detail),
            button('link',one(id).name+'  →',()=>jump(id)));
        grid.append(card);
    }
    el('panel-tests').append(grid);
    const trials = make('div','score');
    trials.append(make('h2','','Challenge coverage'),
        make('p','', 'These earlier victories document the rewards and the difficulty played. Final moves replay Rust matches in Unreal. Live wins used keyboard input in the game. The art review shows the current boards.'));
    const table = make('table');
    const title = table.createTHead().insertRow();
    for (const s of ['Challenge','Final moves','Live win in Unreal']) title.append(make('th','',s));
    const list = table.createTBody();
    for (const game of data.trials) {
        const row = list.insertRow();
        const name = make('th','',game.name);
        name.scope = 'row';
        row.append(name);
        const film = button('link','▶  Finish',()=>openClip('all',game));
        film.setAttribute('aria-label','Play final moves in '+game.name);
        row.insertCell().append(hasMedia ? film : make('span','desc','Recorded'));
        const result = row.insertCell();
        const win = data.victories[game.id];
        if (!win) result.append(make('span','desc','Pending'));
        else if (!hasMedia) result.append(make('span','desc',win.tier));
        else {
            const proofButton = button('link', (data.covers[win.proof] ? '▶  ' : '✓  ')+win.tier, () => {
                if (data.covers[win.proof]) openClip(win.proof);
                else showStill(win.proof, game.name, 'Live win · '+win.tier);
            });
            proofButton.setAttribute('aria-label','View live win in '+game.name);
            result.append(proofButton);
        }
    }
    trials.append(table);
    if (hasMedia) trials.append(remasterLink('boards'));
    el('panel-tests').append(trials);
    heading('updates','Development updates','Newest first. Open a feature for evidence and related GitHub issues.');
    const history = make('div','history');
    for(const [stamp, title, desc, id, media] of data.updates) {
        const item = one(id);
        const row = make('article','change');
        row.dataset.topic = item.area;
        row.dataset.revision = stamp+' '+title;
        const time = make('time','',date(stamp));
        time.dateTime = stamp;
        const copy = make('div');
        copy.append(make('h3','',title),make('p','',desc),button('link',item.name+'  →',()=>jump(id)));
        row.append(time,copy);
        const evidence = media === undefined ? item.media : media;
        if (hasMedia && evidence) {
            const f = proof(evidence);
            const art = button('proof','',()=>f.clip ? openClip(evidence) : showStill(evidence,title));
            art.setAttribute('aria-label',(f.clip?'Play ':'View ')+title);
            art.append(picture(f.poster));
            if (f.clip) art.append(make('span','','▶'));
            row.append(art);
        }
        history.append(row);
    }
    el('panel-updates').append(topicsFor(history, updateFilter, x=>updateFilter=x, 'All updates', 'updateFilters'),history);
}
function jump(id) {
    const dest = '#item-'+id;
    if (location.hash === dest) route();
    else location.hash = dest;
}
function route() {
    if (!data) return;
    const section = location.hash === '#videos' ? 'films' : location.hash.slice(1);
    const needsMedia = section === 'films' || section === 'bestiary';
    const page = panels.includes(section) && (hasMedia || !needsMedia) ? section : 'progress';
    if (player.open) player.close();
    for (const id of panels) {
        el('panel-'+id).hidden = page!==id;
        const link = document.querySelector('nav a[href="#'+id+'"]');
        if (page===id) link.setAttribute('aria-current','page');
        else link.removeAttribute('aria-current');
    }
    showForms();
    document.title = 'Quest · Act I ' + (page==='films' ? 'videos' : page);
    if (section.startsWith('item-') && one(section.slice(5))) {
        clear();
        const row = document.querySelector('[data-item="'+section.slice(5)+'"]');
        row.open = true;
        row.querySelector('summary').focus({preventScroll:true});
        row.scrollIntoView({block:'center'});
    } else window.scrollTo(0,0);
    if (section === 'controls') el('playGuide').click();
}
function receiveQuestStatus(next) {
    const signature = JSON.stringify(next);
    if (signature === version) return;
    if (player.open) {
        pending = next;
        return;
    }
    const first = !data;
    const anchor = !first && [...document.querySelectorAll('.row, .film, .change, .creature')].find(n=>{
        const r = n.getBoundingClientRect();
        return r.bottom>0 && r.top<innerHeight && scrollY>0;
    });
    const top = anchor && anchor.getBoundingClientRect().top;
    data = next;
    version = signature;
    if (!data.areas.includes(area)) area = '';
    el('date').textContent = 'Updated '+date(data.updated);
    highlight();
    listWork();
    extraPages();
    if (first) route();
    else showForms();
    if (!first && anchor) {
        const row = anchor.dataset.form ? document.querySelector('[data-form="'+anchor.dataset.form+'"]') : anchor.dataset.revision
            ? [...document.querySelectorAll('.change')].find(n=>n.dataset.revision===anchor.dataset.revision)
            : document.querySelector(anchor.dataset.film ? '[data-film="'+anchor.dataset.film+'"]' : '[data-item="'+anchor.dataset.item+'"]');
        if (row) window.scrollBy(0,row.getBoundingClientRect().top-top);
    }
}
function refresh() {
    if (waiting || data?.snapshot || !cover.complete) return;
    waiting = true;
    const tag = document.createElement('script');
    el('reload').setAttribute('aria-busy','true');
    tag.src = 'Progress/status.js?revision='+Date.now();
    const done = () => {
        waiting = false;
        el('reload').removeAttribute('aria-busy');
        tag.remove();
    };
    tag.onload = () => {
        el('hint').textContent = data?.snapshot
            ? 'Offline snapshot. The report in your Unreal project tracks new milestones.'
            : 'Checks for updates every 30 seconds while visible.';
        if (data?.snapshot) {
            el('reload').hidden = true;
            el('date').textContent = 'Snapshot · '+date(data.updated);
            el('library').hidden = !data.hasChapters;
        }
        if (!data) el('date').textContent = 'Waiting for report data';
        done();
    };
    tag.onerror = () => {
        el('hint').textContent = 'Keep the Progress folder next to Progress.html. Reload to try again.';
        if (!data) el('date').textContent = 'Report data unavailable';
        done();
    };
    document.head.append(tag);
}
el('close').onclick = () => player.close();
player.addEventListener('click',e=>{
    if (e.target !== player || !e.detail) return;
    const r = player.getBoundingClientRect();
    if (e.clientX<r.left || e.clientX>r.right || e.clientY<r.top || e.clientY>r.bottom) player.close();
});
player.addEventListener('close',()=>{
    const v = player.querySelector('video');
    if (v) { v.pause(); v.onerror=null; v.removeAttribute('src'); v.load() }
    el('inside').replaceChildren();
    if (pending) {
        receiveQuestStatus(pending);
        pending = null;
    }
});
document.addEventListener('keydown',e=>{
    if (!player.open || e.altKey || e.ctrlKey || e.metaKey || !player.querySelector('video')) return;
    if (e.key===',' || e.key==='.') {
        document.querySelector('.mediaBar button[aria-label="'+(e.key===','?'Previous':'Next')+' frame"]').click();
        e.preventDefault();
    }
});
el('playGuide').onclick = ()=>{
    el('viewTitle').textContent = data?.snapshot ? 'Playing the separate Quest project' : 'Play Quest on this Mac';
    const text = make('div','guide');
    const intro = data?.snapshot
        ? '<p>This copy contains the progress report and recordings only. To play, open the Unreal folder in the separate Quest project and double-click '
        : '<p>In the same Unreal folder as this report, double-click ';
    text.innerHTML = intro + '<strong>Play Quest.command</strong>. The playtest requires Unreal Engine 5.9, Xcode with Metal, Blender 5.3.1, Python and Rust. The first launch builds the artwork and can take a while.</p>'+
        '<h3>Start or continue</h3><p>Type a hero name and press Enter twice. If you already have a hero, press <strong>Tab</strong> to compare rosters. From an imported roster, press <strong>L</strong> then <strong>Enter</strong> to open Local heroes.</p>'+
        '<p>To copy a terminal save, close terminal Quest. Press <strong>Tab</strong> then <strong>I</strong> from the roster or first name screen. Review and confirm. Once the copy is ready, <strong>Enter</strong> opens it and <strong>Esc</strong> stays on your current roster. If Quest recognizes the hero, review the existing save before using <strong>C</strong> to create another copy.</p>'+
        '<p>Finish a cast or active challenge before importing. Quest keeps fishing progress and an active dungeon, but resets the cast and challenge board.</p>'+
        '<h3>In the field</h3><p>Quest explores and battles automatically. <strong>J</strong> opens Journey, <strong>C</strong> opens Character and <strong>A</strong> opens Achievements. <strong>Tab</strong> opens available challenges. <strong>F2</strong> hides the HUD.</p>'+
        '<p>After Quest clears every launch requirement, open <strong>J</strong> for Journey and press <strong>F</strong> to watch the installed film. <strong>Esc</strong> returns to Journey.</p>'+
        '<p>If a Power Core raises your rank while a prestige or equipment prompt is open, press <strong>Esc</strong>. Confirming before you qualify can log an extra generation in The Deep.</p>'+
        '<p>The original terminal files stay separate. Keep a backup of <strong>Saved/QuestProfiles</strong> before clearing generated Unreal files.</p>';
    el('inside').replaceChildren(text);
    player.showModal();
};
el('reload').onclick = refresh;
el('choose').onchange = e=>chooseArea(e.target.value);
el('find').oninput = e=>{ query = e.target.value.trim().toLowerCase(); listWork() };
window.addEventListener('hashchange',route);
document.querySelectorAll('a[href="#progress"]').forEach(a => {
    a.addEventListener('click',()=>{ if (location.hash === '#progress') window.scrollTo(0,0) });
});
window.addEventListener('focus',refresh);
document.addEventListener('visibilitychange',()=>{ if (!document.hidden) refresh() });
setInterval(()=>{ if (!document.hidden) refresh() },30000);
// The archive includes the full collection. Source checkouts carry notes,
// test results and replay inputs and can be read offline without media.
let hasMedia = false;
const cover = new Image();
cover.onload = cover.onerror = () => {
    hasMedia = cover.naturalWidth > 0;
    for (const id of ['films','bestiary']) {
        document.querySelector('nav a[href="#'+id+'"]').hidden = !hasMedia;
    }
    if (hasMedia) {
        const chapters = new Image();
        chapters.onload = () => { if (!data?.snapshot) el('library').hidden = false };
        chapters.src = 'Progress/Clips/MoonlitBay-CarpAndPerch.png';
    }
    refresh();
};
cover.src = 'Progress/Images/HD-Serpent.jpg';
