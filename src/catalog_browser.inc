R"CAT('use strict';
const $ = id => document.getElementById(id);
const make = (tag, text) => {
    const node = document.createElement(tag);
    if (text !== undefined) node.textContent = text;
    return node;
};
const routeCoverage = catalogRoutes.length > 0;
const evidenceKeys = ['observed', 'verified', 'partlyVerified', 'conflicting'];
function evidence(records) {
    const counts = Object.fromEntries(evidenceKeys.map(key =>
        [key, records.reduce((sum, record) => sum + (record?.[key] || 0), 0)]));
    counts.status = counts.conflicting ? 'conflict' : counts.verified ? 'verified' :
        counts.partlyVerified ? 'partly verified' : counts.observed ? 'observed' : 'not observed';
    return counts;
}
const itemFacts = name => catalogRoutes.map(route => Object.hasOwn(route.items, name) ? route.items[name] : null);
const objectFacts = name => catalogRoutes.map(route => Object.hasOwn(route.objects, name) ? route.objects[name] : null);
const observedLinks = catalogRoutes.flatMap(route => route.links.filter(link => link.observed));
const routeCues = catalogRoutes.flatMap(route => route.cues);
const routeEvents = catalogRoutes.flatMap(route => route.events);
const conflicts = catalogRoutes.flatMap(route => route.conflicts);
const entries = [];
const objectNames = new Set(catalog.objects.map(object => object.name));
const assetCounts = new Map();
function objectOwner(name) {
    let end = name.lastIndexOf('/');
    while (end >= 0) {
        const path = name.slice(0, end);
        if (objectNames.has(path)) return path;
        end = path.lastIndexOf('/');
    }
}
for (const [type, records] of [['Items', catalog.items], ['Objects', catalog.objects], ['Views', catalog.views]]) {
    records.forEach(record => {
        const owner = type === 'Items' ? objectOwner(record.name) : undefined;
        if (owner) assetCounts.set(owner, (assetCounts.get(owner) || 0) + 1);
        const status = !routeCoverage ? undefined : type === 'Objects' ?
            evidence(objectFacts(record.name).map(object => object?.counts)).status :
            type === 'Items' && record.frames ?
                evidence(itemFacts(record.name).map(item => item?.look?.counts)).status : undefined;
        entries.push({type, record, owner, status, path: type + '/' + record.name, search:
            (type + '/' + record.name + ' ' + (record.legacy || '')).toLowerCase()});
    });
}
const names = new Map(entries.map(entry => [entry.record.name, entry]));
for (const type of ['Objects', 'Items', 'Views'])
    $('group').append(new Option(type, type + '/'));
const rows = $('rows'), list = $('list'), search = $('search'), filter = $('filter');
const images = new Map(), pendingObjects = new Map();
let prefix = '', assetOwner, matches = [], selected, drawToken = 0;
const rowHeight = 48;
$('game').textContent = catalog.game + ' catalog';
const leaf = path => path.slice(path.lastIndexOf('/') + 1);
function refresh() {
    const query = search.value.toLowerCase().trim();
    const flags = filter.value;
    const folders = new Set();
    matches = [];
    for (const entry of entries) {
        if (entry.owner !== assetOwner) continue;
        if (!entry.path.startsWith(prefix) || (query && !entry.search.includes(query)) ||
            (flags && flags !== entry.status && !entry.record[flags])) continue;
        const tail = entry.path.slice(prefix.length), i = tail.indexOf('/');
        if (query || flags || i === -1) matches.push(entry);
        else folders.add(prefix + tail.slice(0, i + 1));
    }
    matches = [...Array.from(folders).sort().map(folder => ({folder})), ...matches];
    list.scrollTop = 0;
    $('space').style.height = matches.length * rowHeight + 'px';
    $('count').textContent = (prefix || 'Catalog') + ' · ' + matches.length.toLocaleString();
    $('up').disabled = !prefix;
    visible();
    performance.mark('catalog-search-ready');
}
function visible() {
    const first = Math.floor(list.scrollTop / rowHeight);
    const last = first + Math.ceil(list.clientHeight / rowHeight) + 1;
    rows.style.transform = 'translateY(' + first * rowHeight + 'px)';
    rows.replaceChildren(...matches.slice(first, last).map(entry => {
        const label = entry.type === 'Objects' && !entry.folder ? contextualName(entry.record.name) : entry.record?.name;
        const button = make('button', entry.folder ? '▸ ' + leaf(entry.folder.slice(0, -1)) : label);
        if (!entry.folder) button.title = entry.record.name;
        if (entry === selected) button.setAttribute('aria-current', 'true');
        button.onclick = () => {
            if (entry.folder) { prefix = entry.folder; refresh(); }
            else select(entry);
        };
        return button;
    }));
}
function link(name) {
    const button = make('button', name);
    const target = names.get(name);
    button.disabled = !target;
    button.onclick = () => select(target);
    return button;
}
function showImage(file) {
    const image = make('img');
    image.alt = '';
    image.src = file;
    $('visual').append(image);
}
function contextualName(name, look) {
    const qualifier = /^(primary|alternate|land|water)$/;
    const path = name.split('/');
    if (look) {
        if (!qualifier.test(look)) return look;
        if (qualifier.test(path.at(-1))) path.pop();
        path.push(look);
    }
    if (path.length < 2 || !qualifier.test(path.at(-1))) return look || name;
    const count = /^(one|two|three)$/.test(path.at(-2)) ? 3 : 2;
    return path.slice(-count).join(' ').replaceAll('-', ' ');
}
function canvas() {
    const node = make('canvas');
    node.setAttribute('aria-label', 'Current animation frame');
    $('visual').replaceChildren(node);
    return node;
}
function bitmap(item) {
    if (!images.has(item.file)) {
        const image = make('img');
        image.src = item.file;
        images.set(item.file, image);
    }
    return images.get(item.file);
}
function play(frames, token, loop = true, stepMs = 100, anchors = []) {
    if (!frames.length) return;
    const node = canvas(), ctx = node.getContext('2d');
    const duration = frames.reduce((sum, frame) => sum + frame[0], 0);
    const start = performance.now();
    function frame(now) {
        if (token !== drawToken) return;
        const elapsed = Math.floor((now - start) / stepMs);
        let step = loop ? elapsed % duration : Math.min(duration - 1, elapsed);
        let parts = [];
        for (const [steps, pose] of frames) {
            if (step < steps) { parts = pose; break; }
            step -= steps;
        }
        let loX = 0, loY = 0, hiX = 1, hiY = 1;
        for (const [id, x, y] of parts) {
            const item = catalog.items[id];
            loX = Math.min(loX, x); loY = Math.min(loY, y);
            hiX = Math.max(hiX, x + item.width); hiY = Math.max(hiY, y + item.height);
        }
        for (const [, x, y] of anchors) {
            loX = Math.min(loX, x - 2); loY = Math.min(loY, y - 2);
            hiX = Math.max(hiX, x + 3); hiY = Math.max(hiY, y + 3);
        }
        node.width = hiX - loX; node.height = hiY - loY;
        node.style.width = Math.min(640, 3 * node.width) + 'px';
        ctx.imageSmoothingEnabled = false;
        for (const [id, x, y, flip, spriteFrame = 0] of parts) {
            const item = catalog.items[id], image = bitmap(item);
            if (!image.complete || !image.naturalWidth) continue;
            const w = image.naturalWidth / item.frames;
            ctx.save();
            ctx.translate(x - loX + (flip ? item.width : 0), y - loY);
            ctx.scale(flip ? -1 : 1, 1);
            ctx.drawImage(image, spriteFrame * w, 0, w, image.naturalHeight, 0, 0, item.width, item.height);
            ctx.restore();
        }
        ctx.fillStyle = '#ffdc8b';
        for (const [, x, y] of anchors) {
            ctx.fillRect(x - loX - 2, y - loY, 5, 1);
            ctx.fillRect(x - loX, y - loY - 2, 1, 5);
        }
        requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
}
)CAT"
R"CAT(function renderObject(object) {
    if (selected.record.name !== object.name) return;
    $('info').textContent = object.source + ' definition · ' + object.looks.length + ' looks';
    const controls = $('controls'), relations = $('relations');
    const assets = assetCounts.get(object.name);
    if (assets) {
        const button = make('button', 'Browse ' + assets.toLocaleString() + ' assets');
        button.onclick = () => {
            assetOwner = object.name;
            prefix = 'Items/' + object.name + '/';
            search.value = ''; filter.value = ''; refresh();
        };
        relations.append(button);
    }
    let choose = () => {};
    const hasFile = item => item?.file && item.frames && !item.empty;
    const painted = ([id]) => hasFile(catalog.items[id]);
    const clipHasArt = look => look?.frames?.some(frame => frame[1].some(painted));
    const pictures = look => clipHasArt(look) || look.choices?.some(painted) ||
        look.clips?.some(([, name]) => clipHasArt(object.looks.find(candidate => candidate.name === name))) ||
        look.slots?.some(slot => slot[3].some(painted));
    const facts = objectFacts(object.name);
    const lookFacts = name => facts.map(object => object?.looks?.[name]);
    const lookCounts = name => evidence(lookFacts(name).map(look => look?.counts));
    const observed = observedLinks.filter(link => link.source === object.name || link.target === object.name);
    const observedPicture = observed.filter(link => link.verb === 'shows item' && link.source === object.name)
        .map(link => [names.get(link.target)?.record, link.observed])
        .filter(([item]) => hasFile(item)).sort((a, b) => b[1] - a[1])[0]?.[0];
    if (routeCoverage) $('info').append(' · ' + evidence(facts.map(object => object?.counts)).status);
    const declaredItem = object.states.map(state => names.get(state.item)?.record).find(hasFile);
    if (object.looks.length) {
        const picker = make('select');
        picker.setAttribute('aria-label', 'Look');
        for (const [i, look] of object.looks.entries())
            picker.append(new Option(contextualName(object.name, look.name) + ' · ' + look.form +
                (routeCoverage ? ' · ' + lookCounts(look.name).status : ''), i));
        const show = () => {
            const look = object.looks[picker.value], token = ++drawToken;
            $('visual').replaceChildren();
            while (controls.children.length > 1) controls.lastChild.remove();
            if (look.form === 'clip') play(look.frames, token, look.loop, 100, object.anchors);
            if (look.form === 'driven') {
                const slider = make('input');
                const choices = look.clips || look.choices;
                slider.type = 'range'; slider.min = 0; slider.max = choices.length - 1;
                const clips = look.clips?.map(([, name]) => object.looks.find(candidate => candidate.name === name));
                const seen = clips?.findIndex(clip => clip && lookCounts(clip.name).observed && clipHasArt(clip)) ?? -1;
                const paintedChoice = clips ? clips.findIndex(clipHasArt) : look.choices.findIndex(painted);
                slider.value = Math.max(0, seen >= 0 ? seen : paintedChoice);
                slider.setAttribute('aria-label', look.driver);
                controls.append(make('p', look.driver + ' · ' + look.range.join(' to ')), slider);
                slider.oninput = () => {
                    if (look.clips) {
                        const clip = object.looks.find(candidate => candidate.name === choices[slider.value][1]);
                        play(clip.frames, ++drawToken, clip.loop, 100, object.anchors);
                    } else play([[1, [choices[slider.value]]]], ++drawToken, true, 100, object.anchors);
                };
                slider.oninput();
            }
            if (look.form === 'composed') play([[1, look.slots.flatMap(([name, x, y, choices]) =>
                choices.slice(0, 1).map(([id, dx, dy, flip]) => [id, x + dx, y + dy, flip]))]],
                token, true, 100, object.anchors);
            if (look.form === 'generated')
                $('visual').append(make('p', 'Generated · ' + look.parameters.map(p => p[0]).join(', ')));
        };
        choose = name => {
            const index = object.looks.findIndex(look => look.name === name);
            if (index >= 0) { picker.value = index; show(); }
        };
        const seen = object.looks.findIndex(look => lookCounts(look.name).observed && pictures(look));
        const picture = seen >= 0 ? seen : object.looks.findIndex(pictures);
        if (picture >= 0) picker.value = picture;
        controls.append(picker); picker.onchange = show; show();
    }
    if (!object.looks.some(pictures)) {
        const item = observedPicture || declaredItem;
        if (item) {
            $('visual').replaceChildren();
            if (item.frames > 1)
                play(Array.from({length: item.frames}, (_, i) => [1, [[catalog.items.indexOf(item), 0, 0, 0, i]]]),
                    ++drawToken, true, (item.periodMs || 800) / item.frames);
            else showImage(item.file);
            $('info').append(observedPicture ? ' · Observed item' : ' · Declared item');
        } else $('info').append(' · No picture look declared or observed');
    }
    if (object.states.length) {
        const table = make('table'), head = make('tr'), body = make('tbody');
        for (const title of ['State', 'Follows', 'Parameters']) head.append(make('th', title));
        const header = make('thead'); header.append(head); table.append(header, body);
        table.setAttribute('aria-label', 'Object states');
        for (const state of object.states) {
            const row = make('tr'), label = make('td'), values = make('td');
            if (state.look) {
                const button = make('button', state.name);
                button.onclick = () => choose(state.look);
                label.append(button);
            } else if (state.item) {
                const button = link(state.item); button.textContent = state.name;
                label.append(button);
            } else label.append(state.name);
            label.append(make('small', state.source));
            for (const [key, value] of state.parameters || []) {
                if (key === 'sound cue' && state.cue) {
                    const button = link(state.cue); button.textContent = 'Cue ' + value;
                    values.append(button);
                } else values.append(make('span', key + ' ' + value));
            }
            if (routeCoverage) label.append(' · ' + evidence(facts.map(object => object?.states?.[state.name])).status);
            row.append(label, make('td', state.next || ''), values); body.append(row);
        }
        relations.append(table);
    }
    for (const [name, x, y] of object.anchors) relations.append(make('p', 'Anchor · ' + name + ' · ' + x + ', ' + y));
    for (const [name, source] of object.effects || []) relations.append(make('p', 'Effect · ' + name + ' · ' + source));
    if (object.program?.length) {
        const program = make('details');
        program.append(make('summary', 'Authored program sites · ' + object.program.length));
        for (const [site, pose] of object.program) {
            const button = make('button', site + ' · ' + pose);
            button.onclick = () => names.has(pose) ? select(names.get(pose)) : choose(pose);
            program.append(button);
        }
        relations.append(program);
    }
    const parts = new Set();
    for (const look of object.looks) {
        const choices = look.frames ? look.frames.flatMap(frame => frame[1]) :
            look.choices || (look.slots ? look.slots.flatMap(slot => slot[3]) : []);
        for (const part of choices) parts.add(catalog.items[part[0]].name);
    }
    if (parts.size) relations.append(make('h3', 'Uses'));
    for (const name of parts) relations.append(link(name));
    for (const [verb, target, source] of object.relations) {
        const p = make('p', verb + ' · ' + source + ' ');
        p.append(link(target)); relations.append(p);
    }
    if (routeCoverage) {
        for (const look of object.looks) showEvidence(relations, look.name, lookFacts(look.name));
        const implicit = new Set(facts.flatMap(object => Object.keys(object?.itemLooks || {})));
        for (const name of implicit)
            showEvidence(relations, name, facts.map(object => object?.itemLooks?.[name]));
    }
    const records = new Map((catalog.records || []).map(([id, name, owner]) => [id, {name, owner}]));
    for (const [from, verb, to] of catalog.controls || []) {
        const source = records.get(from), target = records.get(to);
        if (source.owner !== object.name && target.owner !== object.name) continue;
        const p = make('p', source.name + ' ' + verb + ' ' + target.name + ' · ');
        p.append(link(source.owner === object.name ? target.owner : source.owner));
        relations.append(p);
    }
    for (const fact of observed) {
        const p = make('p', fact.verb + ' · ' + fact.observed + ' ');
        p.append(link(fact.source === object.name ? fact.target : fact.source));
        relations.append(p);
    }
    for (const event of routeEvents.filter(event => event.object === object.name))
        relations.append(make('p', [event.kind, event.detail, event.count].filter(Boolean).join(' · ')));
    for (const cue of routeCues.filter(cue => cue.kind === 'object' && cue.source === object.name))
        relations.append(make('p', 'Cue · ' + cue.item + ' · ' + cue.count));
    for (const conflict of conflicts.filter(conflict => conflict.object === object.name)) {
        const {route, epoch, publication} = conflict.first;
        relations.append(make('p', 'Conflict · ' + conflict.look + ' · ' + route + ' · epoch ' + epoch +
            ' · publication ' + publication + ' · expected ' + conflict.expected.description +
            ' · actual ' + conflict.actual.description));
    }
}
function showEvidence(parent, name, records) {
    const label = counts => counts.status + ' · ' + counts.observed + ' observed, ' + counts.verified +
        ' verified, ' + counts.partlyVerified + ' partly verified, ' + counts.conflicting + ' conflicting';
    const detail = make('details');
    detail.append(make('summary', name + ' · ' + label(evidence(records.map(look => look?.counts)))));
    const frames = Math.max(0, ...records.map(look => look?.frames?.length || 0));
    for (let frame = 0; frame < frames; ++frame)
        detail.append(make('p', 'Frame ' + frame + ' · ' + label(evidence(records.map(look => look?.frames[frame])))));
    for (const [key, title] of [['selectors', 'Selectors'], ['directions', 'Directions']]) {
        const values = [...new Set(records.flatMap(look => look?.[key] || []))];
        if (values.length) detail.append(make('p', title + ' · ' + values.join(', ')));
    }
    const parameters = new Set(records.flatMap(look => Object.keys(look?.parameters || {})));
    for (const name of parameters)
        detail.append(make('p', name + ' · ' + label(evidence(records.map(look => look?.parameters?.[name])))));
    parent.append(detail);
}
function catalogObject(object) {
    pendingObjects.set(object.name, object);
    renderObject(object);
}
function select(entry) {
    selected = entry; visible();
    const item = entry.record, token = ++drawToken;
    $('title').textContent = entry.type === 'Objects' ? contextualName(item.name) : item.name;
    $('title').title = item.name;
    $('info').textContent = '';
    $('visual').replaceChildren(); $('controls').replaceChildren(); $('relations').replaceChildren();
    if (entry.type === 'Objects') {
        if (pendingObjects.has(item.name)) renderObject(pendingObjects.get(item.name));
        else { const script = make('script'); script.src = item.file; document.head.append(script); }
    } else if (entry.type === 'Views') {
        showImage(item.file);
    } else {
        $('info').textContent = [item.kind, item.width ? item.width + ' × ' + item.height : '', item.legacy,
            item.where, item.empty && 'Transparent', item.numbered && 'Numbered']
            .filter(Boolean).join(' · ');
        if (item.kind === 'sound' || item.kind === 'music') {
            const audio = make('audio'); audio.src = item.file; audio.controls = true; audio.preload = 'none';
            $('visual').append(audio);
        } else if (item.frames > 1) {
            play(Array.from({length: item.frames}, (_, i) => [1, [[catalog.items.indexOf(item), 0, 0, 0, i]]]),
                token, true, (item.periodMs || 800) / item.frames);
        } else if (item.file) showImage(item.file);
        if (item.view) showImage(item.view);
        if (item.equal) { $('relations').append(make('p', 'Equal picture'), link(item.equal)); }
        if (item.usedBy?.length) {
            $('relations').append(make('h3', 'Used by'));
            for (const name of item.usedBy) $('relations').append(link(name));
        }
        const facts = itemFacts(item.name);
        const usage = ['shown', 'requested', 'drawn', 'played'].map(key =>
            key + ' ' + facts.reduce((sum, item) => sum + (item?.[key] || 0), 0));
        const known = item.referenced ? ['Referenced by the description'] : [];
        if (routeCoverage) known.push(...usage);
        if (known.length) $('relations').append(make('p', known.join(' · ')));
        if (routeCoverage && item.frames) showEvidence($('relations'), 'Item look', facts.map(item => item?.look));
        for (const cue of routeCues.filter(cue => cue.item === item.name)) {
            const first = cue.first;
            const origin = first ? ' · first at (' + first.x + ', ' + first.y + ')' : '';
            $('relations').append(make('p', 'Cue · ' + cue.source + ' · ' + cue.count + origin));
        }
    }
}
$('up').onclick = () => {
    prefix = prefix.slice(0, -1).replace(/[^/]+$/, '');
    if (assetOwner && !prefix.startsWith('Items/' + assetOwner + '/')) assetOwner = undefined;
    refresh();
};
$('group').onchange = e => { assetOwner = undefined; prefix = e.target.value; refresh(); };
search.oninput = filter.onchange = refresh;
list.onscroll = visible;
new ResizeObserver(visible).observe(list);
refresh();
if (catalog.objects.length) select(names.get(catalog.objects[0].name));
performance.mark('catalog-ready');
)CAT"
