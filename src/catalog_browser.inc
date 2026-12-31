R"CAT('use strict';
const $ = id => document.getElementById(id);
const make = (tag, text) => {
    const node = document.createElement(tag);
    if (text !== undefined) node.textContent = text;
    return node;
};
const entries = [];
for (const [type, records] of [['Objects', catalog.objects], ['Items', catalog.items], ['Views', catalog.views]])
    records.forEach(record => entries.push({type, record, path: type + '/' + record.name, search:
        (type + '/' + record.name + ' ' + (record.legacy || '')).toLowerCase()}));
const names = new Map(entries.map(entry => [entry.record.name, entry]));
for (const type of ['Objects', 'Items', 'Views'])
    $('group').append(new Option(type, type + '/'));
const rows = $('rows'), list = $('list'), search = $('search'), filter = $('filter');
const images = new Map(), pendingObjects = new Map();
let prefix = '', matches = [], selected, drawToken = 0;
const rowHeight = 48;
$('game').textContent = catalog.game + ' catalog';
const leaf = path => path.slice(path.lastIndexOf('/') + 1);
function refresh() {
    const query = search.value.toLowerCase().trim();
    const flags = filter.value;
    const folders = new Set();
    matches = [];
    for (const entry of entries) {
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
            loX = Math.min(loX, x - item.pivot[0]); loY = Math.min(loY, y - item.pivot[1]);
            hiX = Math.max(hiX, x - item.pivot[0] + item.width); hiY = Math.max(hiY, y - item.pivot[1] + item.height);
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
        requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
}
function renderObject(object) {
    if (selected.record.name !== object.name) return;
    $('info').textContent = object.source + ' definition · ' + object.looks.length + ' looks';
    const controls = $('controls'), relations = $('relations');
    if (object.looks.length) {
        const picker = make('select');
        picker.setAttribute('aria-label', 'Look');
        for (const [i, look] of object.looks.entries())
            picker.append(new Option(look.name + ' · ' + look.form + (look.seen === false ? ' · never drawn' : ''), i));
        const show = () => {
            const look = object.looks[picker.value], token = ++drawToken;
            $('visual').replaceChildren();
            while (controls.children.length > 1) controls.lastChild.remove();
            if (look.form === 'clip') play(look.frames, token, look.loop);
            if (look.form === 'driven') {
                const slider = make('input');
                slider.type = 'range'; slider.min = 0; slider.max = look.choices.length - 1;
                slider.value = 0; slider.setAttribute('aria-label', look.driver);
                controls.append(make('p', look.driver + ' · ' + look.range.join(' to ')), slider);
                slider.oninput = () => play([[1, [look.choices[slider.value]]]], ++drawToken);
                slider.oninput();
            }
            if (look.form === 'composed') play([[1, look.slots.flatMap(([name, x, y, choices]) =>
                choices.slice(0, 1).map(([id, dx, dy, flip]) => [id, x + dx, y + dy, flip]))]], token);
            if (look.form === 'generated')
                $('visual').append(make('p', 'Generated · ' + look.parameters.map(p => p[0]).join(', ')));
            if (look.seen === false) controls.append(make('p', 'Never drawn on the supplied routes'));
        };
        controls.append(picker); picker.onchange = show; show();
    }
    for (const state of object.states) {
        const p = make('p', 'State · ' + state.name + ' · ' + state.source);
        if (state.look) p.append(' · ' + state.look);
        if (state.item) p.append(' ', link(state.item));
        if (state.next) p.append(' → ' + state.next);
        if (state.parameters?.length) p.append(' · ' + state.parameters.map(([k, v]) => k + ' ' + v).join(', '));
        relations.append(p);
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
    for (const [label, count] of observed) relations.append(make('p', label + ' · ' + count));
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
$('up').onclick = () => { prefix = prefix.slice(0, -1).replace(/[^/]+$/, ''); refresh(); };
$('group').onchange = e => { prefix = e.target.value; refresh(); };
search.oninput = filter.onchange = refresh;
list.onscroll = visible;
new ResizeObserver(visible).observe(list);
refresh();
if (catalog.objects.length) select(names.get(catalog.objects[0].name));
performance.mark('catalog-ready');
)CAT"
