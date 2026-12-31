# Touch stick behavior

| Input | Pre2 Pad | Former SDL stick | Shared behavior |
|---|---|---|---|
| First contact | Thumb position becomes the center, inside the client's activation area | Same, with a special case for the old pad box | The home mark does not restrict where the thumb can land. The area can be mirrored. |
| Thumb outside the ring | Keep ownership and clamp the knob along the thumb vector | Keep ownership, but round the clamped vector to integer pixels | Keep Pre2's floating-point clamp and follow movement outside the ring. |
| Dead zone and diagonals | A radial dead zone and inclusive thresholds per axis give eight directions | Similar thresholds with integer rounding and strict comparison | Use Pre2's 28% radial dead zone and 34% axis threshold. There is no directional hysteresis in either stick. |
| Release and cancellation | Lift releases the stick immediately. A short action-button tap can survive until the next poll. Cancel clears ownership without latching a tap. | Lift and cancel release the stick immediately. Button edges are read by each application. | One owner per stick. Keep the client's action-button sampling contract. |
| Second contact | Action buttons take priority in their hit areas and can be held while the stick is active. A second stick contact is ignored. | Action buttons can stay held independently. The pad box may retain its own directional behavior. | Keep one stick, with a separate action-button contact. |
| Left-handed layouts | The activation side and home mark mirror with the controls | Overkill inferred the side from the editable movement control | The client supplies the activation area from its layout. The stick uses the same motion and thresholds on either side. |

| Game | Actions kept separate from direction |
|---|---|
| Pre2 | Jump, bash, upward bash, look, and pause have their own buttons. A player can jump or bash while holding a direction. The attack and flying states keep their existing Up behavior. |
| Dave | Jump sends the original Up direction so a second finger can jump while the stick moves sideways. Fire and the jetpack toggle remain available during movement. Stick Up serves climbing and flight. |
| Overkill | Fire and upgrade remain available during steering. The ship uses both stick axes. The existing fixed movement option anchors the same stick at home. |
| Vlak | Password, back and confirm navigate the game screens. The stick issues a turn when it enters a cardinal direction. |
| UGH! | Use and menu remain independent of movement. A separate Thrust button lets one finger steer while another controls lift. The Controls page also offers thrust on stick Up. |
| Aladdin | A, B, C and Start retain the cartridge's button assignments. The cartridge samples the controller groups at their original read points. |

The home ring appears for the first three gestures that produce movement. A fixed stick keeps its home mark. The idle art fits inside the safe area, while an active floating stick stays planted at the thumb. Dave and UGH! share the automatic action placement, which uses picture gutters when they can fit thumb-sized buttons. Existing layout files keep their control IDs and format. Vlak and UGH! use the old left control's position as the movement anchor.
