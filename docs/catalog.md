# Asset catalog and route evidence

## Browse your export

Run the game's [pack export](packs.md) and open `index.html` in the export. Search for item or object names. Entries can show decoded media, clips, states, choices, tables, captures and evidence from recorded routes. The export contains original media. Keep it local.

## Describe what the game publishes

The browser reads the declarations alongside the pack media. Add a `CatalogTable` for useful decoded tables. Its cells are text and an exact object or item name can link to its entry. Build the descriptions from the game's existing tables or enums where possible. The runtime can use packs with only the `PackItem` entries.

Give an object one type. Color, orientation and cels can be looks of that type. A look can name a pack item, describe a timed `CatalogClip` with ordered parts, choose an index from `CatalogChoices` or count pictures emitted by the game as `CatalogGenerated`. A named state can specify an expected look. Keep mechanisms and their authored connections in the game.

## Attach a recorded route

Link `def::catalog_audit` in the route test and include [catalog_audit.hpp](../include/definitive/catalog_audit.hpp). Construct a `CatalogAudit` for the catalog. Call `route(name)` at each route start. Give `observe` the same `SceneSnapshot` that the renderer receives, with a span of `CatalogInstance` records keyed by visual identity. Use the native cel and phase for the check even if a replacement interpolates between cels. Supply explicit ordered parts when the test uses a different coordinate basis. Use `partial` for an ordered subset and `late_look` when the state changes before its picture does. The latter still checks the published picture.

Pass starts from the game's sound event stream. Capture the origin at the start, including when the source leaves in the same step. An audit can queue a cue before the next scene observation. Use `capture` to attach a stand-in picture from published objects and text when useful.

Set `DEF_CATALOG_REPORT` to a JSON path and call `finish(def::catalog_report_path())`. Use its result in the test. The report names conflicts with their first route, epoch and publication. A type change during one instance's life is a conflict. A count of nearby replacements within the same publication is diagnostic. Set `DEF_CATALOG_ROUTES` to the report paths, joined by semicolons, when exporting the browser.

The item list distinguishes catalog references, scene appearances, pack lookups and cue starts. A lookup can fall back to the original. An unseen item can belong to a route the test never visits or to a bank slot with no caller. Check the original callers before treating a gap as a missing binding. For a standalone lookup count use `PackUsage` in [pack.hpp](../include/definitive/pack.hpp).

Keep the route's [original comparisons](verification.md) for state, picture and PCM. Catalog evidence answers whether the published items agree with their declarations.
