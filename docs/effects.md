# Full-screen effects

Old machines faded by changing a palette, and wiped by copying rows, because that was what they could do. A port
carries over what the effect **means**, and the engine draws it for the screen of today: in all colours, at the
density of the picture and between two steps of the game. This works with the original graphics. Replacement art
follows by itself, without a version of its own for each light.

Every game keeps its own transitions. The engine has no list of them, only three things to build them from, in
[screen_effects.hpp](../include/definitive/screen_effects.hpp), [palette.hpp](../include/definitive/palette.hpp) and
[color_shift.hpp](../include/definitive/color_shift.hpp):

| What changes | Parts | Examples |
| --- | --- | --- |
| The light | `fade_palette` for colours of the live palette, `ColorShift` for painted art | fades, flashes, a dark room, a grey pause |
| Which picture is seen where | `mask_screen` with a shape, `blend_screens` | iris, curtain, bands, a growing title, a dissolve |
| The place that is seen | `bend_screen`, which reads any source | lens, wave, roll, a turning panel |

## What the game does

1. **Rules** count the steps, wait, read input, draw random numbers and play sounds exactly as the original. They
   publish which effect runs, its parameters and how far it is: the step, the number of steps and when the next
   one comes.
2. **The exact picture** is the original's own arithmetic with its rounding. It stays in the game, it is the
   default, and the comparisons with the original use it.
3. **Smooth effects** is an option of the player (`Standard::smooth_effects`). The game samples its progress at the
   time of the picture and describes the same effect with the parts above. It works at least at four pixels for
   each one of the original. `enlarge_screen` repeats whole pixels to reach the next multiple of the art's
   density at or above the requested minimum.

The picture outside of what changes stays as it is without the effect: with the player's image filter and the density
of the pack. Draw the normal picture and lay the changing part over it, or filter first and make the effect at a
multiple of that density. Otherwise the whole screen changes its look when an effect begins.

Draw in this order: scene, replacement art, light, shape or movement of the whole picture, then bars that the
original leaves out.

## Painted art and the palette

`ColorShift::between(palette the art was painted for, palette shown now)` finds the change of light. The game does
not say that it fades. It leaves out entries that turn for another reason, such as a water cycle. When distinct
source colours have all reached one colour, the painted art reaches that exact colour. Partial fades, grey pictures
and other changes use a regularized fit. With few distinct colours the fit favours uniform dimming.
This is needed with exact effects too: painted art must go dark with the rest.

Give it the colours of the pixels that the art replaces rather than each entry once. Then a colour counts as much as
is seen of it, and the result is nearer. Measure it against the live art. Where colours reach their end one after the
other or some of them stay, as in DuckTales, a rule of the game's own for each channel or a mask is better.

Art that needs more than a change of light, such as lit windows at night, would need its own version to blend in.
No game asks for that yet.

## What stays in the game

Arithmetic on palette numbers, writes past an edge, order of cells, retained rows and everything a rule reads
later: the fade level that stops the taxi in UGH!, the shake that moves the player in Prehistorik 2.
