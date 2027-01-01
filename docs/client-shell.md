# Client shell

The host polls devices, owns the window and advances the game at its declared
input cut. Reuse `def::sdl::Runtime` on the owner thread and close devices before
SDL teardown. The game supplies its subsystem mask, pause reasons and resume
policy. An independent replay keeps its original input and capture boundaries.

Vlak advances to each input timestamp. Prehistorik 2 keeps ordered input edges
and its console check through `options.txt`. Aladdin keeps controller-group
polling, replay admission, debug speed and single step. Host settings and
release handling preserve each of these schedules.

## Settings and touch

`Menu` supplies row focus, hit tests and `UiDraw` output. Canvas8 and the SDL
overlay paint the same roles. Mixed rows put labels on the left and values on
the right. Action-only lists can be centered. Keep disabled values readable
and show their reason separately from the save warning. Tap the scroll
indicators or use the normal navigation input.

Bindings may have one or two slots. Keep each game's rejection, swap, capture
timeout and escape policy. Prehistorik 2 requires a menu binding and swaps
conflicts. Aladdin allows several controller-group actions on one input.

Touch controls keep their game's geometry and availability. The toolbar
stays usable while controls move. Preserve separate hit boxes, padded rows,
reset and apply or cancel. Use the physical minimum of 7 mm where density is
available. The floating stick hint clears after three movement gestures.
Prehistorik 2 stores corner-relative anchors and retains its own circle
collision and activation policies.

## Compatibility

Load platform defaults, then the saved settings, then current-run overrides.
An edit saves only that field. Preserve recognized legacy values and unknown
members. Older or newer files retain the existing fallback and keep-file
rules. Prehistorik 2 imports its original sparse settings and reads
`progress.json` beside its selected settings file. Aladdin keeps the user
directory override and disables settings persistence for headless and pack
commands. Asset admission and the exit code remain game responsibilities.

The games' settings fixtures check serialized bytes, their menu probes check
pixels, and their native replays check input cuts. Keep the tests when moving
a host service. See [startup and controls](startup-and-controls.md) for path
precedence and [responsibilities](RESPONSIBILITIES.md) for the engine boundary.

Empires keeps its dotted storage keys, original payloads and import order.
Rayman's C entry point preserves the SDL initialization error and stops the
presenter thread before teardown. Its native log bridge calls `RunLog`.
Pack commands retain the game's validation and exit codes. Aladdin reports
multiple checked layers together. Empires keeps tape and first-start setup
in its launcher.
