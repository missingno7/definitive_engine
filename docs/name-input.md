# Name input

Open `def::sdl::NameInput` on entry to the game's name screen. Give it the font's character set, length, case policy and starting text. Send SDL events and renderer-space pointer events to the session. Read the queue in order at the original editor's input cut. The game owns the text, cursor, save format and meaning of Accept and Cancel.

Use the area returned by `layout` to fit the picture. Pass the drawn field rectangle to `field` so tapping it can reopen the system keyboard. Use `draw` to paint the shared grid with the game's UI style. Suspend the session when the app loses focus or displays its settings. Close it when the game leaves name entry.

The Android activity tracks how far the IME overlaps the SDL surface. A resized surface already ends above the IME. If the surface extends behind it, the shared layout reserves the overlapping area. The activity listens after import and keeps SDL's input connection for system layouts and dead keys. The editor action is Done. It has no fullscreen extract view, no multiline entry and no suggestions.

| Game | Original editor behavior |
|---|---|
| Ancient Empires | Eight characters. The first letter is capitalized by the game. Escape cancels. West accepts and East cancels with the default bindings. Start still opens Settings. |
| Overkill | Ten characters. The game accepts Enter, ignores Escape and plays its original bell on overflow. |
| Dave | Three uppercase initials. Enter finishes. Left remains a shortcut for Backspace. |
| UGH! | Twelve-character score names and twenty-character passwords. Passwords exclude spaces. Enter finishes and Escape has no editor action. |
