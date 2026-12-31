# Rayman save name entry

Open `def::sdl::NameInput` in the SDL host during the name loop in `src/game/menus/front_end.c:398`. Give it a limit of three and the alphabet `abcdefghijklmnopqrstuvwxyz `. Start the engine's length at the number of positions already entered. The original slot starts as `aaa` and the game owns those bytes and the cursor.

Route committed text from `src/platform/host.cpp:478` into that loop through the existing C port boundary. Insert replaces the current slot and advances exactly as the existing confirm branch in `src/game/world_map/world_map.c:1111`. Delete returns to the preceding position using the existing back-up behavior. Done finishes through that confirm branch and cancel keeps the existing return at line 1159.

Keep the D-pad and stick on the original letter roll at lines 1131 and 1143. Leave its wrap, timing, animation, sound and internal back-up sentinel intact. Remove `touch_name_action` and its call in `front_end.c:328`, along with the name-only UP and DN touch targets. On Android give the engine the drawn field rectangle and fit the presented frame into the area it returns. Touch devices without a system keyboard use the shared grid.

Compare all six demos and the frozen save menu references. Keep the existing save codec and add an SDL route for a direct three-letter name, delete, Done, cancellation and the original stick roll.
