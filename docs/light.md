# Light

[LightMap](../include/definitive/light.hpp) computes optional 2D light for a scene seen from the side. [sdl::Light](../include/definitive/sdl_light.hpp) lays it over the picture. Dangerous Dave shows it. Rules never know of light, and the comparison with the original picture runs without it.

A pack gives lamps to its items and a light to the room. An image, animation, tile or glyph can declare `light` with a six-digit `rgb` value, logical `reach` from 1 to 256, `opacity` from 1 to 255 and `flicker` from 0 to 100. Opacity defaults to 80 and flicker to zero. Optional `x` and `y` offsets default to the logical center. A layer can declare the room color with six-digit `roomLight`. `shadowHeight` gives the client a logical height from 0 to 64 for a ground shadow.

**Light is apart from art.** A pack can light the original graphics without any art of its own. Of several layers the topmost one that says something decides, for each item on its own. A layer that only repaints a torch keeps the lamp below it, and a layer with lamps alone changes no picture. `"light": "none"` puts a lamp out. Read both with `pack_light` and `pack_room_light`. Without a room light the game skips the whole pass.

A game can bring its own lamps in the program. Write them as the text of a manifest and load it with `load_built_in_pack`, below the packs of the player. This is the same layer on every platform and needs no extra file.

1. For a lit picture collect lamps from tiles, including some beside the view, and moving objects at their sampled positions. `ScenePack::light(object)` uses the object's art binding first and falls back to its animation binding when the art has no light declaration. An explicit `"light": "none"` stops the fallback. `pack_lamp` converts each item lamp to world coordinates. Use a stable seed to stagger flicker across placements.
2. Pass the world view, room color, lamps and a solid-cell query to `LightMap::spread`. The grid stays fixed in world coordinates, so moving the camera does not shift the light. The default cell size is four logical pixels. The light calculation uses the same grid at any output resolution or art density.
3. Draw the scene, then apply light with a playfield clip. Draw emissive details over it and HUD or text afterward. Pass the detail's output rectangle to `draw_haze`. It reuses the most recent draw's haze and field, intersected with the current clip. With a software renderer at unit scale, the initial draw scales the haze once so each detail can copy its own area.

The [pack guide](packs.md) covers authoring and layers. Changing light must leave collision, activation and the step clock alone.
