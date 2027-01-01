R"CAT(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Game catalog</title>
<style>
:root{color-scheme:dark;--base:#132127;--pane:#192c33;--line:#3a5258;--accent:#a9e3ce;--muted:#a9c2c7;font:16px system-ui}
*{box-sizing:border-box}body{margin:0;background:var(--base);color:#e2eeed}header{padding:1rem 1.4rem;border-bottom:1px solid var(--line);display:flex;align-items:baseline;gap:1.5rem;flex-wrap:wrap}
h1,h2,h3,p{margin:0}h1{font-size:1.45rem;color:var(--accent)}h2{font-size:1.25rem;overflow-wrap:anywhere}
small,.muted{color:var(--muted)}main{display:grid;grid-template-columns:minmax(18rem,28%) minmax(0,1fr);height:calc(100dvh - 65px)}
nav,section{min-width:0;min-height:0}nav{background:var(--pane);border-right:1px solid var(--line);display:flex;flex-direction:column}
#tools{display:grid;gap:.45rem;padding:.8rem}#tools>div{display:flex;gap:.45rem}input,select,button{font:inherit;background:#203941;color:inherit;border:1px solid var(--line);border-radius:.3rem;min-height:44px;padding:.4rem .65rem}
input{width:100%;margin:0}select{max-width:100%}button{cursor:pointer}button:hover,button:focus-visible{color:var(--accent);border-color:var(--accent)}button[disabled]{opacity:.45}
#list{overflow:auto;flex:1;min-height:4rem;position:relative}#rows{position:absolute;inset:0 0 auto}#rows button{height:48px;width:100%;border-radius:0;text-align:left;border-width:0 0 1px;display:block;text-overflow:ellipsis;overflow:hidden;white-space:nowrap}#rows button[aria-current]{background:#31534f}
section{padding:1.25rem;overflow:auto;background:var(--base)}section>*+*{margin-top:.9rem}
#visual{background:repeating-conic-gradient(#102027 0% 25%,#182c32 0% 50%) 0 0/24px 24px;border:1px solid var(--line);min-height:9rem;display:grid;place-items:center;padding:1rem}
#visual:empty{display:none}img,canvas{image-rendering:pixelated;max-width:100%;max-height:58vh;object-fit:contain}
#relations{overflow-wrap:anywhere}#relations p{margin:.5rem 0}#relations button{margin:.15rem}audio{max-width:100%}
table{width:100%;border-collapse:collapse;margin:.65rem 0}th,td{text-align:left;vertical-align:top;padding:.45rem;border-bottom:1px solid var(--line)}
td small,td span{display:block}td span{font-size:.875rem}th{color:var(--accent)}
@media(max-width:680px){header{padding:.75rem;gap:.3rem}main{display:flex;flex-direction:column;height:auto}
nav{height:43dvh;min-height:14rem;border-bottom:1px solid var(--line)}section{padding:.8rem}#visual{min-height:7rem}
img,canvas{max-height:29vh}}
</style>
<header><h1 id="game">Game catalog</h1><small>This export contains original game art and sound. Keep it private.</small></header>
<main><nav aria-label="Catalog"><div id="tools">
<input id="search" type="search" placeholder="Search the catalog" aria-label="Search">
<div><select id="group" aria-label="Collection"><option value="">All collections</option></select>
<select id="filter" aria-label="Show"><option value="">All entries</option><option value="numbered">Numbered</option><option value="equal">Equal pictures</option><option value="empty">Transparent</option><option value="not observed">Not observed</option><option value="observed">Observed</option><option value="partly verified">Partly verified</option><option value="verified">Verified</option><option value="conflict">Conflict</option></select></div>
<div><button id="up" type="button">Up</button><small id="count" aria-live="polite"></small></div>
</div><div id="list"><div id="space"></div><div id="rows"></div></div></nav>
<section aria-label="Selected entry"><h2 id="title">Select an entry</h2><p id="info" class="muted"></p><div id="visual"></div>
<div id="controls"></div><div id="relations"></div></section></main>
<script src="catalog.js"></script><script src="catalog-routes.js"></script><script src="catalog-browser.js"></script></html>)CAT"
