# What other engines taught us

A survey of December 2026. It looked at jazz2-native, OpenJazz, Omnispeak, RigelEngine, ScummVM, DevilutionX, Cannonball and its editor, OpenRCT2, the HD packs of Mesen and libultraship, at fixed revisions and by reading only. Except libultraship (MIT) their licences do not allow code in this engine, so only experience was taken. The aim was to check the direction, not to collect features.

**Result.** The direction holds: one simulation, one published scene, several presentations, and proof against the original at every step. No large part is missing. A few small duplicates are worth removing now. Most of what the others have is due only when two of our games need it.

## Now

| What | Games | What goes | Proof |
| --- | --- | --- | --- |
| One lookup of the world position of an attached object | UGH!, Overkill | The walk in UGH!'s scene and the one in the sound emitter | Sign and passenger positions, sound following, both games' references |
| One SHA-256 with a C interface | Aladdin, UGH! | 99 lines in the two games | Known vectors, accepted and refused ROM and pack |
| One reader of CPU time | UGH!, Overkill | 25 lines | Old and new report side by side |
| One expansion of six bit colours | Rayman, Overkill | Two copies of the formula | All 64 values, fades and cockpit against the originals |
| One settings menu with two painters | Pre2, Aladdin, Vlak, Overkill, Dave, UGH! | The second settings system | Pictures before and after, saved settings, all suites |
| A test pack that replaces everything by rule | Dave, Overkill, UGH! | Replacement probes of single games | Every binding is seen, the rules stay equal |

## Later, and what makes it due

| What | Due when |
| --- | --- |
| Figures of several parts as one replaceable object | Rayman and Pre2 or Aladdin both ship such a pack. Rayman's ordered parts with palette, clip and flip are the model |
| Named anchors, blending between animations, several effects on one draw | Two packs need the same one |
| A light pass and shadows | Two packs need it. Until then the glow is enough |
| Models in a flat scene, spatial scenes, skeletons | Two real uses. The scene already carries identity, phase, pivot, owner and order, and that is all it has to carry today |
| Loading in advance, caches, reload while playing, pack archives, a list of packs | Two packs show a measured delay or two authors ask |
| Own levels and an editor | A real author and a game whose format we can write as well as read. Dangerous Dave and Ancient Empires can already do both. The editor is a separate session, never an overlay in a faithful game |
| One table of editions for the installer and the game | An edition changes in two games |
| Online play | A concrete wish and a second user. Two players at one machine are already a rule of UGH! and need nothing new |

## Never

| What | Why |
| --- | --- |
| Rules that depend on the end of an animation or on pixels of a picture that can be replaced | jazz2-native returns control, fires shots and removes enemies when a clip ends. Other art would change the game |
| A second implementation of the rules for a modern look | RigelEngine keeps two and pays for every rule twice |
| Entities and components for reconstructed rules | The original order of visits, slots and random numbers is the rule. A general store hides it |
| One simulation of particles, fades or random numbers | Debris in Prehistorik 2 can be picked up, rain in UGH! meets the ground, stars in Overkill look at the picture |
| Replacement names made of numbers, or conditions on memory addresses | Numbers shift silently. In Mesen's language a misspelt condition makes a rule wider |
| One detector of original data for all games | It would delete no line. Each game checks something else for a good reason |
| A global platform object, a plugin launcher, a common script machine | They serve one program with many games. We build one program per game |
| A shared recorder of window events | The tape of what the rules asked for is stronger and has two users |

## Where ours is better

- An object keeps its identity when its slot is used again, and a sound stays where its source ended.
- A pack is checked for names, size and pivot, and a broken item falls back alone.
- A difference is reported with its step, channel and field. The others compare a final state or one checksum.
- Original pictures, sounds and states are recorded from the original, not from the port.

## What the mistakes of others say about our method

The audit of the old OpenJazz showed rules written by eye: they looked right, but enemies fired in one common rhythm, springs missed the player and invisible hands hurt him. OpenJazz replaced them by a reconstructed simulation with recorded comparisons. Rules are recovered from the original and compared step by step. A picture that looks similar proves nothing.
