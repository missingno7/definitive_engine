# Settings feature union

| Feature | SDL options and touch editor | Canvas8 settings in Pre2 and Aladdin | Shared behavior |
|---|---|---|---|
| Pages and pause | Tabs or a single list, a safe-area grid, and a back button | Title-specific tabs and pause items, with availability based on the session or device | Clients supply the available pages and actions. One cursor and one set of hit boxes drive both outputs. |
| Disabled rows | Skip disabled rows and draw a muted label | Unavailable values display a reason. The selected row can still explain why it is unavailable. | Separate ability to focus from ability to edit. Show the reason and refuse changes. |
| Help line | Footer shortcuts and reserved-input feedback | Selected-row help in Pre2 and state-dependent hints in Aladdin | Support a selected-row explanation and a navigation hint. |
| Binding slots | Two slots per action, clear and reset per device | Two slots in Pre2 and a single slot for each Aladdin binding | A row may show one or two slots. The game supplies labels and the persisted binding values. |
| Capture | Wait until input, cancel, or clear | Pre2 has a six-second capture with a countdown. Aladdin keeps waiting after rejection. | Use the existing capture state with a duration and the title's rejection policy. |
| Conflicts | Assignments swap and reserved inputs can be refused | Pre2 swaps and requires a menu button. Aladdin allows multiple actions on one input. | Keep these assignment policies and reserve a way back to the menu. |
| Scroll indicators | Keyboard and wheel scroll, with visible rows following focus | Up and down indicators. Touch can scroll a list. | Use one viewport and show when rows continue above or below it. |
| Controller hints | Tab change via shoulders and common button positions | Pre2 describes the current Xbox, PlayStation, or Nintendo labels. | Display the active navigation hints and accept the corresponding controller commands. |
| Unavailable save | Warning footer | Warning footer, alongside row help where there is room | Display the save warning independently of the current selection. |
| Touch opacity and mirroring | Global opacity and mirrored box layout, optionally swapping a directional pair | Global opacity, left-handed circle layout, fixed or floating stick, and conditional Look | Keep opacity, mirroring, stick and availability policies and their saved values. |
| Touch control reset | Layout reset, hide, resize, and apply or cancel | Layout reset, selected or all sizes, hidden controls, and apply or cancel | Preserve the layout reset and support resetting the selected control without discarding other edits. |
| Moving panel and collisions | Toolbar stays in the safe area. Boxes cannot overlap. | The panel can move and gives way while dragging. Circles slide around their neighbors, and resizing can push nearby controls apart. | Preserve gesture ownership, panel movement and shape-aware geometry. Keep navigation controls available. |
| Output | Outline text at output resolution | 8x8 bitmap text, or drawing commands when the scalable font is enabled | Emit UiDraw from the same model. Keep font rasterization and scaling in the two backends. |

Pre2's settings, bindings and touch settings files keep their current field names and values. Aladdin continues to read the controller groups at their original sampling points. The overlay has no role in resolving a game's logical inputs.

Pre2, Aladdin and Vlak use `def::Menu` for settings and pause. It emits `UiDraw` and uses the same row bounds for drawing and hit testing. `Canvas8` rasterizes those commands with the bitmap font. The SDL overlay rasterizes them with the outline font.

The SDL touch editor and Pre2 share the toolbar drawing, button hit tests and panel movement. The engine layout accepts rectangular and round hit targets. Pre2 still projects and edits its corner-relative arrangement in its own draft, including the floating stick and conditional Look control.

The existing SDL options and touch editor interfaces remain available to Dave and Overkill. UGH uses the existing Canvas8 row primitive.
