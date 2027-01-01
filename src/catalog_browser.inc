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
const routeCues = catalogRoutes.flatMap(route => route.cues);
const sceneFacts = catalogRoutes.flatMap(route => route.scene);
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
for (const [type, records] of [['Items', catalog.items], ['Objects', catalog.objects], ['Views', catalog.views], ['Tables', catalog.tables]]) {
    records.forEach(record => {
        const owner = type === 'Items' ? objectOwner(record.name) : undefined;
        if (owner) assetCounts.set(owner, (assetCounts.get(owner) || 0) + 1);
        const status = routeCoverage && type === 'Objects' ?
            evidence(objectFacts(record.name).map(object => object?.counts)).status : undefined;
        entries.push({type, record, owner, status, path: type + '/' + record.name, search:
            (type + '/' + record.name + ' ' + (record.legacy || '')).toLowerCase()});
    });
}
const names = new Map(entries.filter(entry => entry.type === 'Objects' || entry.type === 'Items').map(entry => [entry.record.name, entry]));
for (const type of ['Objects', 'Items', 'Views'])
    $('group').append(new Option(type, type + '/'));
if (catalog.tables.length) $('group').append(new Option('Tables', 'Tables/'));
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
        const label = entry.record?.name;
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
function play(frames, token, loop = true, stepMs = 100) {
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
        requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
}
)CAT"
R"CAT(function renderObject(object) {
    if (selected.record.name !== object.name) return;
    $('info').textContent = object.looks.length + ' looks';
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
    const pictures = look => clipHasArt(look) || look.choices?.some(painted);
    const facts = objectFacts(object.name);
    const lookFacts = name => facts.map(object => object?.looks?.[name]);
    const lookCounts = name => evidence(lookFacts(name).map(look => look?.counts));
    if (routeCoverage) $('info').append(' · ' + evidence(facts.map(object => object?.counts)).status);
    const declaredItem = object.states.map(state => names.get(state.item)?.record).find(hasFile);
    if (object.looks.length) {
        const picker = make('select');
        picker.setAttribute('aria-label', 'Look');
        for (const [i, look] of object.looks.entries())
            picker.append(new Option(look.name + ' · ' + look.form +
                (routeCoverage ? ' · ' + lookCounts(look.name).status : ''), i));
        const show = () => {
            const look = object.looks[picker.value], token = ++drawToken;
            $('visual').replaceChildren();
            while (controls.children.length > 1) controls.lastChild.remove();
            if (look.form === 'clip') play(look.frames, token, look.loop);
            if (look.form === 'choices') {
                const slider = make('input');
                slider.type = 'range'; slider.min = 0; slider.max = look.choices.length - 1;
                slider.value = Math.max(0, look.choices.findIndex(painted));
                slider.setAttribute('aria-label', 'Choice');
                controls.append(slider);
                slider.oninput = () => play([[1, [look.choices[slider.value]]]], ++drawToken);
                slider.oninput();
            }
            if (look.form === 'generated') $('visual').append(make('p', 'Drawn by the game'));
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
        const item = declaredItem;
        if (item) {
            $('visual').replaceChildren();
            if (item.frames > 1)
                play(Array.from({length: item.frames}, (_, i) => [1, [[catalog.items.indexOf(item), 0, 0, 0, i]]]),
                    ++drawToken, true, (item.periodMs || 800) / item.frames);
            else showImage(item.file);
        } else $('info').append(' · No picture look');
    }
    if (object.states.length) {
        const table = make('table'), head = make('tr'), body = make('tbody');
        head.append(make('th', 'State'));
        const header = make('thead'); header.append(head); table.append(header, body);
        table.setAttribute('aria-label', 'Object states');
        for (const state of object.states) {
            const row = make('tr'), label = make('td');
            if (state.look) {
                const button = make('button', state.name);
                button.onclick = () => choose(state.look);
                label.append(button);
            } else if (state.item) {
                const button = link(state.item); button.textContent = state.name;
                label.append(button);
            } else label.append(state.name);
            if (routeCoverage) label.append(' · ' + evidence(facts.map(object => object?.states?.[state.name])).status);
            row.append(label); body.append(row);
        }
        relations.append(table);
    }
    const parts = new Set();
    for (const look of object.looks) {
        const choices = look.frames ? look.frames.flatMap(frame => frame[1]) :
            look.choices || [];
        for (const part of choices) parts.add(catalog.items[part[0]].name);
    }
    if (parts.size) relations.append(make('h3', 'Uses'));
    for (const name of parts) relations.append(link(name));
    if (routeCoverage) {
        const restarts = facts.reduce((sum, record) => sum + (record?.nearbyRestarts || 0), 0);
        relations.append(make('p', restarts + ' nearby restarts'));
        const looks = new Set([...object.looks.map(look => look.name),
            ...facts.flatMap(record => Object.keys(record?.looks || {}))]);
        for (const look of looks) showEvidence(relations, look, lookFacts(look));
    }
    for (const fact of sceneFacts.filter(fact => fact.object === object.name))
        relations.append(make('p', [fact.kind, fact.value, fact.count].join(' · ')));
    for (const cue of routeCues.filter(cue => cue.kind === 'object' && cue.source === object.name))
        relations.append(make('p', 'Cue · ' + cue.item + ' · ' + cue.count));
    for (const conflict of conflicts.filter(conflict => conflict.object === object.name)) {
        const {route, epoch, publication} = conflict.first;
        relations.append(make('p', 'Conflict · ' + conflict.look + ' · ' + route + ' · epoch ' + epoch +
            ' · publication ' + publication + ' · expected ' + conflict.expected +
            ' · actual ' + conflict.actual));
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
    parent.append(detail);
}
function catalogObject(object) {
    pendingObjects.set(object.name, object);
    renderObject(object);
}
function select(entry) {
    selected = entry; visible();
    const item = entry.record, token = ++drawToken;
    $('title').textContent = item.name;
    $('title').title = item.name;
    $('info').textContent = '';
    $('visual').replaceChildren(); $('controls').replaceChildren(); $('relations').replaceChildren();
    if (entry.type === 'Objects') {
        if (pendingObjects.has(item.name)) renderObject(pendingObjects.get(item.name));
        else { const script = make('script'); script.src = item.file; document.head.append(script); }
    } else if (entry.type === 'Tables') {
        const table = make('table'), head = make('thead'), body = make('tbody'), header = make('tr');
        for (const title of item.columns) header.append(make('th', title));
        head.append(header); table.append(head, body);
        for (const values of item.rows) {
            const row = make('tr');
            for (const value of values) {
                const cell = make('td');
                const target = names.get(value);
                if (target?.type === 'Objects' || target?.type === 'Items') cell.append(link(value));
                else cell.textContent = value;
                row.append(cell);
            }
            body.append(row);
        }
        $('visual').append(table);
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
        const usage = ['shown', 'requested', 'played'].map(key =>
            key + ' ' + facts.reduce((sum, item) => sum + (item?.[key] || 0), 0));
        const known = item.referenced ? ['Referenced by the description'] : [];
        if (routeCoverage) known.push(...usage);
        if (known.length) $('relations').append(make('p', known.join(' · ')));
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
