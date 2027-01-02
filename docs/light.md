# Light

`light.hpp` computes 2D light for a game seen from the side, `sdl_light.hpp` lays it over the picture. A game
does not need it, and its rules never know of it. Dangerous Dave is the example.

1. A pack gives lamps to its items (`light`) and a light to the room (`roomLight` of a layer). It can do so for the
   original graphics, without any art of its own. Of several layers the topmost one that says something decides.
   Without a room light the game skips everything below.
2. For each picture the game collects its lamps with `pack_lamp`, from tiles, also some beside the view, and from
   moving objects at their sampled places.
3. `LightMap::spread` gets the view, the room, the lamps and a function that tells where walls are.
4. The game draws its scene, lays `sdl::Light` over the field with a clip, and draws fire, shots and other things
   that shine by themselves again after it. Bars and text come last and stay as they are.

The grid has cells of 4 pixels of the game. Its cost does not depend on the size of the window or on the density
of the art. The comparison with the original picture runs without light.
