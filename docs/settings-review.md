# Settings and touch review

- Touch pause rows have separate hit boxes and padding inside the panel. Pre2 uses its original 26-pixel height and 8-pixel gap as a fallback. The layout raises the minimum to 7 mm when it has a physical pixel density.
- Mixed lists align all labels left and their values or shortcuts right. Lists of actions alone remain centered. The Vlak resume row displays Tab as a shortcut.
- The movable touch toolbar has an outline again. Reset uses the action color. Scroll indicators use filled arrowheads and can be tapped.
- The outline painter draws rounded cards and selections with a softer border. Canvas8 draws the same roles with square edges.
- A floating stick shows a faint ring and directional arrows at its home position. The hint disappears after three gestures that produce movement. The existing floating and fixed stick choices stay in place.
- Overkill and Vlak use the shared menu directly, with SDL adapters for their binding pages. Dave uses the shared menu for Options. UGH uses it for Settings, Sound and Controls on Canvas8.
- UGH reduces its Canvas8 design area when the window is smaller, keeping bitmap text legible at 320 by 200. Its regular-size headings keep the larger font.
- Pre2's edit session stores corner-relative anchors in the engine's TouchLayout draft. Pre2 still owns its settings fields, the stick activation zone and the game's interpretation of the controls.
