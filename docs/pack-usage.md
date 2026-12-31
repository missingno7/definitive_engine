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
| Dave | VGA help, panel, font, tile and HUD entries, and the death cue | The campaign drives the levels and victory. The caller audit below distinguishes items missed by the route from unused entries. |
| Dave | Speaker bank entries named `sound/unused*` and `vga/hud/reserved` | Unused by the original rules. They remain visible as admitted bank records in the export. |
| UGH | Unvisited cave tiles and actor cels | Route coverage. The cave tile declarations are drawn from IDs referenced in the admitted maps. The presenter cases select a subset of caves and cuts. |
| UGH | Sound cues absent from the desktop route | Route coverage. The desktop route checks start, play, death and scores. The DOS presenter records verify pixels and do not send samples through the host mix. |
| UGH | Attract and reveal sprites | Missing binding repaired. The indexed publication carries the ordered demo draws and reveal widths. The reveal route recorded 33 requests and 25 visible draws for `picture/sprite-214`. |
| UGH | Tiles and panel art during level opening | Missing binding repaired. The opening now uses the same pack lookup and indexed compositor as gameplay. The gameplay presenter test rechecked nine opening pictures. |

## Original callers for the unseen entries

This compares the previous route lists with the read-only reconstructions.

| Entries | Original use |
| --- | --- |
| Dave speaker bank | The original call sites in `port/game/{items,level,player,score,transitions,world}.c` pass positive cue IDs 1–12. `player.c` uses cue 3 for death. The other bank records have no play call. Stop, pause, resume and wait are separate control requests. |
| Dave status record 7 | `port/game/score.c` draws only status indices 0–6. The eighth record is admitted by the presenter table in `port/present/present.c` and has no status draw caller. |
| Dave slope fills | The original loader finds slope-up-fill, tile 23, three times in map 3 and once in map 8. Slope-down-fill, tile 24, is absent from the ten maps, animated ranges and scripted tile draws. |
| Dave help and control pictures | `port/game/lifecycle.c::show_help_page` selects the six illustrated poses. `draw_panel` selects the 13 control pictures according to device availability. The three video modes use separate art for these same calls. |
| Dave font normal and inverse | `port/present/present.c::present_char` reads one 128-glyph font. Inverse variants are selected by the XOR state. Only the title, a level exit and the ending set that state. `present_window` draws cells 1–8, the blinking prompt uses 9–12, and joystick calibration uses 15–22. Normal text also comes from `ui_text.c`, `g_scan_ascii` and high-score entry. |
| UGH rotor for taxi 2 | `native/compose_frame.c` selects the second rotor cycle using the active player index and the authored `cycle_start` and `cycle_end` arrays. The one-player route uses the first cycle. |
| UGH bird warning and flight, dinosaur, tree reward | `native/hazards.c` produces `HA_WARNING`, `HA_FLIGHT`, `HA_DINO` and `HA_REWARD`. `native/compose_enemies.c` maps them through `game_object_enemy_effect` and repeats the flying cue until the stop handler. The original tree reward caller also appears as `ReleaseTreeReward` in `native/bridge/hazards_bridge.c`. |
| UGH quick fare and stone landing | `native/compose_actors.c` starts the fare cue when delivery spawns the bonus and the stone cue when it lands. In `tools/gameplay_data.py`, the fare and tree call the same original effect at `3274`, and the stone uses `3632`. |
| UGH unseen cave tiles | Their IDs occur in original maps. The original map drawer advances 16 columns of pixels and 12 rows of pixels per cell and indexes the tile directly. See `ugh_recon/docs/data.md`, GAME `013B:4172`. |
| UGH unseen font glyphs | GAME `013B:077C`, also `native/menus.c::menus_text_step`, uses sprite `567 + character`. Bytes 142, 153 and 154 select glyphs 91–93. A byte 13 is a line break and cannot select glyph 13 through this caller. The HUD has a separate small-digit range at 204–213. |

For Dave, the stock normal-font codes are 1–12, 15–22, 32–91, 93, 97–119,
121 and 124. The inverse-font codes are 32, 33, 39–41, 44–46, 48–57, 63,
66–70, 72–80, 82–84, 89, 97, 99–112 and 114–122. The other slots have no
stock text caller in that variant. This scope includes the keys emitted by
the original input and scan-name tables and excludes externally edited scores.

For UGH, `metadata/object-identities.json` identifies 141 of the 278 unseen
`picture/sprite-*` cels through original animation lists and falling item
descriptors. The 28 original motion scripts identify 74 more. The script
walk uses the instruction boundaries and sprite words used by `demo_core.c`,
so header positions and repeat counts cannot masquerade as sprite IDs.
Of the remaining records:

- 176–177 are the two-player status borders. 179–180 and 191–195 are
  carried-passenger icons. 185–189 and 196–202 are HUD destinations. The
  original passenger types supply kinds 1–4 and the platforms supply
  destinations 1–6. Zero clears the field. HUD destination 203 would
  require destination 7, which the original data does not supply.
- 208, 210–212 are the HUD digits 4 and 6–8. 224–229 are the second taxi's
  cels. 269 and 271–273 are passenger destination bubbles produced by
  `native/passenger_delivery.c::passenger_delivery_apply`.
- 13, 110, 130, 150–152, 154–155 and 166–172 are terrain records absent from
  the decoded maps. 263, 429–437 and 479–480 have no stock caller in the
  original sprite draw sites and their animation, script or HUD inputs.

The UGH font audit decodes the original menu, credits, introduction, password
and initial score data with the original text control and remap rules. Of the
48 unseen font slots, 39 and 92 occur in authored text, 55 can be entered,
and 56, 74, 88 and 90 have both callers. The other 41 have no stock caller.
Slots 91 and 93 are supported by the remap for two accents absent from the
stock strings. The original save loader can display bytes from edited scores.

The per-item outputs are `dave-original-callers.tsv` and
`ugh-original-callers.tsv` in `engine/build-sound-mingw/pack-usage`. In the prior
unseen lists, 764 Dave items and 322 UGH items have a stock caller. The other
324 Dave items and 69 UGH items have no stock caller in this audit.
