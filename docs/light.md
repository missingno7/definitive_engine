# Light

[LightMap](../include/definitive/light.hpp) computes optional 2D light for a scene seen from the side. [sdl::Light](../include/definitive/sdl_light.hpp) lays it over the picture. Dangerous Dave is the intended client for the shared pass. Its client-side lighting runs independently of the rules and original picture comparison.

An item can declare `light` with a six-digit `rgb` value, logical `reach` from 1 to 256, `opacity` from 1 to 255 and `flicker` from 0 to 100. Opacity defaults to 80 and flicker to zero. Optional `x` and `y` offsets default to the logical center. A layer can declare the room color with six-digit `roomLight`. `shadowHeight` gives the client a logical height from 0 to 64 for a ground shadow. These fields can accompany the original art or a replacement.

1. For a lit picture collect lamps from tiles, including some beside the view, and moving objects at their sampled positions. `pack_lamp` converts each item lamp to world coordinates. Use a stable seed to stagger flicker across placements.
2. Pass the world view, room color, lamps and a solid-cell query to `LightMap::spread`. The grid stays fixed in world coordinates, so moving the camera does not shift the light. The default cell size is four logical pixels. The light calculation uses the same grid at any output resolution or art density.
3. Draw the scene, then apply light with a playfield clip. Draw emissive details over it and HUD or text afterward.

The [pack guide](packs.md) covers authoring and layers. Changing light must leave collision, activation and the step clock alone.
