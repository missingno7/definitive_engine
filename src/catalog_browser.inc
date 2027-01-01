R"CAT('use strict';
const $ = id => document.getElementById(id);
const make = (tag, text) => {
    const node = document.createElement(tag);
    if (text !== undefined) node.textContent = text;
    return node;
};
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
        entries.push({type, record, owner, path: type + '/' + record.name, search:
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
            (flags && !entry.record[flags])) continue;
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
        const button = make('button', entry.folder ? '▸ ' + leaf(entry.folder.slice(0, -1)) : entry.record.name);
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
            loX = Math.min(loX, x - item.pivot[0]); loY = Math.min(loY, y - item.pivot[1]);
            hiX = Math.max(hiX, x - item.pivot[0] + item.width); hiY = Math.max(hiY, y - item.pivot[1] + item.height);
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
            ctx.translate(x - item.pivot[0] - loX + (flip ? item.width : 0), y - item.pivot[1] - loY);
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
function renderObject(object) {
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
    if (object.looks.length) {
        const picker = make('select');
        picker.setAttribute('aria-label', 'Look');
        for (const [i, look] of object.looks.entries())
            picker.append(new Option(look.name + ' · ' + look.form + (look.seen === false ? ' · never drawn' : ''), i));
        const show = () => {
            const look = object.looks[picker.value], token = ++drawToken;
            $('visual').replaceChildren();
            while (controls.children.length > 1) controls.lastChild.remove();
            if (look.form === 'clip') play(look.frames, token, look.loop, 100, object.anchors);
            if (look.form === 'driven') {
                const slider = make('input');
                const choices = look.clips || look.choices;
                slider.type = 'range'; slider.min = 0; slider.max = choices.length - 1;
                slider.value = 0; slider.setAttribute('aria-label', look.driver);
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
            if (look.seen === false) controls.append(make('p', 'Never drawn on the supplied routes'));
        };
        choose = name => {
            const index = object.looks.findIndex(look => look.name === name);
            if (index >= 0) { picker.value = index; show(); }
        };
        const seen = object.looks.findIndex(look => look.seen === true);
        if (seen >= 0) picker.value = seen;
        controls.append(picker); picker.onchange = show; show();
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
            row.append(label, make('td', state.next || ''), values); body.append(row);
        }
        relations.append(table);
    }
    for (const [name, x, y] of object.anchors) relations.append(make('p', 'Anchor · ' + name + ' · ' + x + ', ' + y));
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
    const observed = catalog.observed.filter(([label]) => label.includes(object.name));
    if (observed.length) relations.append(make('h3', 'Observed on routes'));
    for (const [label, count] of observed) {
        const arrow = label.lastIndexOf(' -> ');
        const target = label.slice(arrow + 4);
        const p = make('p', (arrow >= 0 && names.has(target) ? label.slice(0, arrow) : label) + ' · ' + count);
        if (arrow >= 0 && names.has(target)) p.append(' ', link(target));
        relations.append(p);
    }
}
function catalogObject(object) {
    pendingObjects.set(object.name, object);
    renderObject(object);
}
function select(entry) {
    selected = entry; visible();
    const item = entry.record, token = ++drawToken;
    $('title').textContent = item.name;
    $('info').textContent = '';
    $('visual').replaceChildren(); $('controls').replaceChildren(); $('relations').replaceChildren();
    if (entry.type === 'Objects') {
        if (pendingObjects.has(item.name)) renderObject(pendingObjects.get(item.name));
        else { const script = make('script'); script.src = item.file; document.head.append(script); }
    } else if (entry.type === 'Views') {
        showImage(item.file);
    } else {
        $('info').textContent = [item.kind, item.width ? item.width + ' × ' + item.height : '', item.legacy,
            item.where, item.empty && 'Transparent', item.numbered && 'Numbered', item.unused && 'Unused in definitions']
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
        for (const [label, count] of catalog.observed)
            if (label.endsWith(' -> ' + item.name)) $('relations').append(make('p', label + ' · observed ' + count));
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
