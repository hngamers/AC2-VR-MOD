# Quest 3 Touch Plus controls

[Preview guide](https://hngamers.github.io/AC2-VR-MOD/#controls) · [Project](../README.md) · [Test record](testing.md)

The diagrams show development bindings. Older builds can differ. The index trigger sits under your index finger and the side grip sits under your middle finger.

## First person

![First-person control diagram](../assets/quest/first.png)

## Third person

![Third-person control diagram](../assets/quest/third.png)

| Input | First person | Third person |
| --- | --- | --- |
| Headset | Look freely, including up and down | Look freely from the follow camera. Head movement does not steer Ezio. |
| Left stick | Move | Move in any direction |
| Left-stick click | Switch to the follow camera | Switch to eye height |
| Full forward | Run after 0.3 seconds with Auto Run enabled. Ease back to walk. | Same |
| Right stick | Horizontal turn. Hold down to lower the camera outside climbing. | Turn left or right |
| Right-stick click | Open or dismiss the Codex | Same |
| A | Fast walk. Press while moving forward to jump or while hanging to mantle. | Fast walk |
| B | Gentle push or contextual release | Gentle push or contextual release |
| X | Toggle focus on an eligible character | Same |
| Y | Eagle Vision | Same |
| Left grip | High profile when free. Close the left hand in Fists mode. | High profile |
| Right grip | Talk when free. Close the right hand in Fists mode. | Talk when prompted |
| Left trigger | Contextual wheel, climb, grab or item use | Draw or sheathe |
| Right trigger | Contextual wheel, climb, grab or item use | Attack with the equipped weapon |
| Either grip while drawn | Request a guard. Raise the equipped weapon across the incoming strike for a physical block. | Guard |

Lowering the camera does not change collision or detection. Raise the back of your right hand toward your face to check the map. Florins appear on the left hand and health on the right forearm.

## Motion and context

![Gesture spread](../assets/quest/gestures.png)

- **Climbing** — Approach a reachable surface with empty hands. Reach above shoulder height, hold the trigger and pull down. Release and repeat. A side grip can also work outside Fists mode when no dropped sword is active. Pull sideways to traverse, raise the gripping hand to request descent, or use B when release is available.
- **Loot animation (local candidate)** — Stand still beside the chest or fallen character and hold B, the native empty-hand action. AC2 takes the camera into stereo third person during a sustained low-profile hold. Release B to return to tracked first person. The Family Heirloom chest has an additional delay for the scripted outfit change.
- **Character interaction** — Open-hand touch can request a gentle push. Hold a free trigger or grip on contact to request a grab. Move the hand sideways or forward, or steer and tap B, to request a throw. Release to reset. AC II decides whether the action succeeds. The vendor exclusion is pending.
- **Wheel** — Hold either trigger at your chest. Select with either stick, then release that trigger and center both sticks. The top slot selects the hidden blade. The opposite grip requests both. A free wrist flick toggles its in-game blade.
- **Equipment** — The left hip maps to the long sword and the right to the short one. Hold the trigger to draw. Release at the matching hip to stow. A wheel draw uses the same grip and guard as a hip draw. After wheel selection, press and release the trigger to stow at the hip or drop away from it. Hold grip to lift a dropped item and trigger to catch. Swing either sword or an extended hidden blade to strike. Withdraw before the next hit. For a physical block, intercept the incoming strike with the weapon. Raising it away from the strike leaves you exposed. Fists uses the side grips and raising both closed hands requests a guard.
- **Contextual items** — In the current development mapping the selected bracer action uses the left grip for the aim state and left trigger for the charge and release input. The throwing-knife preview uses a fresh trigger press and release away from the chest. These controls are subject to story availability and still require gameplay verification.
- **Supplies** — Move the selecting hand away from your chest. Tap its trigger for coins or smoke. Bring medicine to your mouth briefly when missing health. A separate experimental build tested a swing-and-release gesture.

## First-person fists

With empty hands and triggers released, squeeze both side grips to make fists. Punch with either closed hand. Raise both fists to guard. Release both grips to leave temporary fist mode. You can also choose Fists on the wheel and squeeze each grip separately.

## Codex

Click the right stick to open the Codex. If it appears closed, sweep left across the cover. Hold a free trigger at a page edge, move across the spine and release. Reverse to turn back. Use the left stick vertically to select a row and horizontally to adjust. Right-stick click returns to play.

Choose T-pose in Camera or hold both grips for about a second with the book open. Clear the space around you, stand upright and hold both arms out at shoulder height for two seconds. Right-stick click cancels. Check your runtime floor height first. Gameplay continues during calibration.

## White robes and hidden wrist pistol

Choose White robes on the Camera page of the VR settings book for Ezio’s new first-person body, tracked arms and hands. Choose Native to return to the equipped outfit.

With the hidden pistol unlocked and ammunition available, bring your right controller to your chest and hold the right trigger to open the weapon wheel. Point the right stick at the pistol (upper right), then release the right trigger to equip it. Hold the left grip and aim your left wrist at a guard. Hold the left index trigger to charge, then release it to fire. The recorded Rome shot used about three seconds of charge.
