# Describe a new game

Start with one object that you can follow through a short recording. Export
its faithful art and sound privately. Put the names a player uses on the
objects. Keep original record numbers as information and keep existing pack
keys usable.

1. Declare the original items with `PackCatalog::add`. Reuse the game's
   decoded pictures and sounds. An ordinary item is already a look. An item
   with frames already supplies its clip.
2. Read the tables the game already uses. Add `CatalogObject` entries for
   objects that need more than the item's own look. A clip has authored steps.
   A driven look selects a picture or clip from a published value. A composed
   look specifies slots and their anchors. A generated look specifies inputs
   to an effect or display that the rules build. A script cursor can name a
   state even when its branches and repeats form no single clip. One
   declaration can read multiple editions through the same asset decoder.
3. Give each visible instance an ID that lasts until it leaves the scene.
   Carry its selected asset, real state, current animation phase or driver,
   direction and position in the existing scene publication. Use native
   offsets to verify parts before projection. Publish creator and attachment
   only when the game knows them. A child can carry its own animation phase.
   An effect phase can run alongside that animation on the same node.
   Use the native visible cel in the audit. Dave and Overkill can interpolate
   a replacement continuously between cels. Keep the part order of each
   authored pose. Mark an ordered subset only where the native publication
   omits parts. Margin-only draws, apertures,
   priority between objects and edge pixels belong to the native scene.
4. Route existing sound starts to `CatalogAudit::observe` as `SoundEmission`
   records. An unattributed cue can stay unplaced. Record scripted departures,
   fades and early exits through the same scene. Add facts the tables say and
   let the audit derive use, appearance, changes and disappearance.
5. Replay a route. Compare its pictures, events and rules with the reference.
   Require the catalog to resolve references and follow every published
   identity. Check the stand-in at multiple phases, then export again with
   `DEF_CATALOG_ROUTES` set to the route JSON files joined by semicolons.
   Keep a route for the awkward case, such as a clip interrupted by a state
   change before the animation advances. Check any remaining gaps separately.

Vlak's wall is one tile item. Its publication only needs that item's binding,
the wall's ID and position. Its gate already has an animation item. The gate
adds three meaningful states and points each at the same existing clip:

```cpp
auto& gate = catalog.objects[gate_object];
gate.name = "gate";
gate.source = def::ContentSource::rule;
for (const auto state : {"closed", "opening", "open"})
    gate.states.push_back({state, def::ContentSource::rule, gate_binding});
```

The scene supplies the gate's state and existing `AnimationPhase`. A level
view calls the ordinary renderer to capture the board. The game writes no
list of pictures the gate uses and no separate gallery.

DuckTales can begin with the named sprite records, one authored sequence and
one frozen route. Add movement state names at their rule owner and preserve
the raw numbers for comparison. Add independently timed parts or unusual
compositor constraints once a scene or replay demonstrates why they matter.
