# Test record · 3 December 2026

[Overview](../README.md) · [Technical notes](technical.md)

| Check | Evidence | Remaining check |
| --- | --- | --- |
| Stereo gameplay | XR Sim submitted binocular scenes in both perspectives. Earlier headset feedback confirmed gameplay. | Current build in-headset clarity, startup clouds, water, visibility and loading screen |
| Wardrobe | A separate Rome test switched Plain → Medici → Venetian → Auditore → Plain. Left and right eye captures showed the cloth change. Tuscany offered only Plain. | Armor, dyes, complete story outfits and progression across saves |
| Climbing | A Tuscany market ladder ascent reached the rooftop in simulation. | Other ladders, ledges, hand placement and comfort |
| Body and controls | V.2 XR simulation showed tracked hands in civilian Florence and later Tuscany. Two NPCs registered a change from 6 to 2 after fist contact. | Physical headset alignment, story outfit changes and fist feedback |
| Codex | Simulator captures show the closed book, open spread and page turn. | Readability, reach and height calibration on hardware |
| Combat | A development build exposes contact feedback. | Reliable contact-specific damage is unfinished |
| Inventory | A separate test showed coin deduction and a smoke effect. Medicine input registered at full health. | Healing with missing health, item depletion and parity with the main preview |

The footage on the site comes from multiple development sessions. The hero illustrations are design artwork. The clips are animations of still captures, with no audio or real-time performance claim.

## Reporting a problem

Include the build name, runtime, headset, controller type, location, perspective, outfit, exact action and what happened. For a visual fault, identify the affected eye and whether it also appeared on the monitor. Remove personal information from shared logs and captures.

## Quest 3 book preview

The three 1440 × 880 spreads were rendered for the website and exported as RGB book textures. A separate Codex build compiled with the extended page order. In-headset legibility, page turns and calibration remain unverified for that build.

## Shopkeeper exclusion

Doctors, tailors and every other shop vendor must retain dialogue and trade. Physical contact, attacks, pushes, grabs and displacement must leave them unaffected. All non-vendor NPCs, including civilians, should retain their normal responses.

The [offline rule](../examples/vendor_policy.cpp) passed 49 combinations of role and interaction. The current renderer identifies a touched surface but does not reliably associate it with a vendor role. No in-game protection is claimed. A live check must distinguish a shopkeeper from an adjacent civilian and verify trading before and after contact.

## Family Heirloom candidate, 30 December 2026

Sequence 1, Memory 11 starts with civilian Ezio in the Auditore courtyard. Use Eagle Vision to find the secret study and open the family chest. The civilian doublet, the first Assassin robes and the late-game outfit have different native mesh layouts.

- The v3.1 control run showed a detached hand, missing sleeves and cloth crossing the first-person camera after the outfit change.
- On the local candidate, both hands and sleeves followed the simulated controllers in the study, including while walking and looking down. The physical Steam Link session reached this checkpoint through SteamVR on Quest 3. The desktop mirror showed both native hands and cuffs.
- In AC2 gameplay on XR Sim, the revised finger build completed the entire story chest. The native B hold lasted 4.03 seconds. Stereo third person continued after release while Ezio opened the chest and lifted the robes. Tracked first person returned 17.02 seconds after the press.
- Outside the study, Ezio searched both fallen guards. On the second search, the money HUD increased from 1,008 to 1,011 florins. The first-person hands returned 0.61 seconds after B was released.
- Both supplied Steam Link failure logs stop at OpenXR instance creation with error -51. The candidate recovered from a deliberately unavailable runtime in the same process when XR Sim became available. All three supplied VirtualDesktopXR logs reached two-eye projection.
- The headset tester confirmed that the body and hands stayed attached on Steam Link. After the finger revision they confirmed both hands opened and closed correctly on Virtual Desktop. The chest and guard tests above used simulated headset input.

- In XR Sim, the original Florence save reproduced the Family Heirloom chest and outfit change. After the HUD fix, the Weapon Selection panel showed its native illustration and instruction with the room visible underneath in first and third person. The Palace database notification and mission acceptance panel also rendered. Physical headset confirmation for the notification change is pending.

## v4.1 · Native avatar stability

On the Family Heirloom save in XR Sim, both native palms showed zero measured drift over 29 seconds standing and 27 seconds walking with the controllers held still. The run averaged 26 and 28 submitted frames per second, respectively, at 2112 × 2304 per eye. Physical Virtual Desktop headset smoothness remains unverified.
