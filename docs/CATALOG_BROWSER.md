# The content of a game, said once

Export a game catalog with its usual `--export-pack` command. The directory
contains a manifest, the private browser and the original media. Keep the
export local. Set `DEF_CATALOG_ROUTES` to the route JSON paths, separated by
semicolons, to attach their evidence to that export.

The browser shows objects, states, looks, frames, items, cues and authored
links. Search by published name. An ordinary image supplies its own look.
Use an authored clip when the tables supply ordered frames. Driven looks
select a picture or clip by a published value. Compositions retain named
slots and their anchors. Generated looks expose the parameters the game can
check.

A route records an observation even when the pose conflicts. An unseen
state or look is not observed. Generated looks record observations and list
any verified parameters. A complete
match verifies the pose. An ordered subset can be partly verified. A conflict
takes precedence over successful verification and shows the first place that
disagreed. Keep selector, direction and frame observations available alongside
those counts. The item page separates description references, published
pictures and runtime requests, draws and plays.

The cue list groups starts by item, kind and definition. It shows the captured
object origin even if the next picture has lost that instance. Interface,
music and not-known starts have their own kinds. Use the route and original
comparison when checking what the game actually did.

[Describe a new game](catalog-port.md) explains the worked route.
[Catalog direction](catalog-direction.md) records the next work.

For external ports, keep generated sheet slices in the client until another
port needs the same contract. An authored control can point to a specific
record in a different room. That link persists independently of its visuals.
