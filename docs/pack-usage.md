# Pack coverage from recorded routes

The reports use 1× generated packs. Each row gives the item's name, kind and
counts for requests, draws and play starts. The accompanying unseen lists are
the rows with zero requests. A video comparison can sample only some published
frames. A zero in its report also covers items that appeared between its cuts.

| Game | Routes | Never requested | Where to find the full item lists in the worktree |
| --- | --- | ---: | --- |
| Overkill | Six-planet episode readback and the front route through name entry. | 967 / 2,581 | `overkill/build-sound-mingw/*-pack-usage.tsv` |
| Dave | Full VGA DOS campaign. | 1,088 / 1,356 | `dave/build-sound/campaign-pack-usage.tsv` |
| UGH | Desktop smoke and all 16 recorded DOS presenter cases. The desktop run also mixes audio. | 391 / 680 | `ugh/build/work-sound/opening-pack-usage.tsv` and `presenter-usage-validated/**/presenter-pack-usage.tsv` |

The combined name lists are in `engine/build-sound-mingw/pack-usage`.

## What the zeroes establish

| Game | Group | Cause and evidence |
| --- | --- | --- |
| Overkill | Other projectile forms, optional ship upgrades and effects, planet objects and tiles outside observed cuts | Route coverage. The episode uses one purchase and equipment history, and its comparisons sample flight pictures. The weapon and departure tests exercise other histories. |
| Overkill | Instruction and order pages, chooser choices, remaining text cells and cockpit states | Route coverage. The recorded front route goes through flight, game over and name entry. It does not navigate every instruction page, chooser state, pause overlay or register page. |
| Overkill | Title collage pieces | Missing binding repaired. Each copied reveal cell now carries the declared logo parts and its own clip. The front route draws the first round and skips the ten pieces of the later rounds. |
| Overkill | Optional terrain forms | Pack coverage. Edrax region and structure slots need authored rules that match the current grid. One generated structure and region exercise the feature. They do not give every optional slot a rule. |
| Dave | CGA and EGA assets | Route coverage. The DOS campaign tape and its checks use VGA. Pack names retain a separate prefix for each display mode. |
| Dave | VGA help, panel and remaining font, tile and HUD entries, and the death cue | Route coverage. The campaign drives the levels and victory. It does not run every modal page, death and text entry. |
| Dave | Speaker bank entries named `sound/unused*` and `vga/hud/reserved` | Unused by the original rules. They remain visible as admitted bank records in the export. |
| UGH | Unvisited cave tiles and actor cels | Route coverage. The cave tile declarations are drawn from IDs referenced in the admitted maps. The presenter cases select a subset of caves and cuts. |
| UGH | Sound cues absent from the desktop route | Route coverage. The desktop route checks start, play, death and scores. The DOS presenter records verify pixels and do not send samples through the host mix. |
| UGH | Attract and reveal sprites | Missing binding repaired. The indexed publication carries the ordered demo draws and reveal widths. The reveal route recorded 33 requests and 25 visible draws for `picture/sprite-214`. |
| UGH | Tiles and panel art during level opening | Missing binding repaired. The opening now uses the same pack lookup and indexed compositor as gameplay. The gameplay presenter test rechecked nine opening pictures. |

The bank inventories contain records that the checked routes cannot classify.
An unused atlas number is different from a valid object that was absent from
the input tape. The lists leave those names visible for comparison with the
original callers.
