# Video plan (2–5 minutes, target about 4)

Record the screen with OBS at 1280 × 720 or larger, game window only, with a voiceover. The video may be published online.
Run `build\hospital.exe`. Before recording, run `build\hospital.exe --test`: it must end with "all interactions OK".

## Required order

| # | Time | On screen | Voiceover (suggested) |
|---|---|---|---|
| 1 | 0:00–0:05 | Title card: German University in Cairo + logo | "German University in Cairo." |
| 2 | 0:05–0:10 | DMET 502 Computer Graphics, Winter 2026 | "Computer Graphics, Winter 2026." |
| 3 | 0:10–0:15 | Project 2: St. Agatha's Hospital | "Our project: St. Agatha's Hospital." |
| 4 | 0:15–0:22 | Team name and the three students' names | Read the names. |
| 5 | 0:22–3:45 | Gameplay (below) | Description, aim, how to play |
| 6 | 3:45–3:55 | "Thank you" card | "Thank you for watching." |

## Gameplay, in this order

**Description and aim (over Scene 1, first person):** a night-shift nurse explores an abandoned hospital: a corridor with a patient room and an MRI room, and the morgue. The aim is to explore both, interact with what is left behind, and survive what happens when the hospital turns (horror mode).

1. **Moving (Scene 1, ~20 s).** W / S / A / D to walk, the arrow keys to turn and look. Walk into a wall and into the waiting chairs: she cannot pass. Mention that speed is time-based.
2. **Perspectives (~15 s).** F4: third person (her upper body is visible), F4 again: first person.
3. **View buttons (~25 s).** Click Top, Front and Side with the mouse (also F1 / F2 / F3). Walk a few steps in each: she moves normally. Click Perspective to return.
4. **Doors and interactions, Scene 1 (~45 s).** E at a room door opens it. Then each of the four, saying its animation type: patient room, **ceiling fan** (rotation) and **heart monitor** (colour change); the **medical cart** by the west wall (rolls out and turns: translation + rotation); in the corridor, the **wheelchair** (translation). Point out that the camera flies to the object and back, and the object resets. Show E from too far away, or facing away: nothing happens.
5. **Lights (~20 s).** I / O / P change the moonlight (directional), lamps (point) and flashlight (spot); L runs the automatic light effect.
6. **Switch scenes (~5 s).** Press 2: the morgue. Press 1 and 2 again to show it works at any time.
7. **Morgue interactions (~40 s).** **Body drawer** (door swings, tray slides: rotation + translation), **covered body** (breathes: scaling), **hanging lamp** from the head end of the table (swings: rotation), **X-ray viewer** (lights up, flickers red: colour change).
8. **Horror (~40 s).** Press H in the morgue: the camera shakes, the lights dim and flicker, objects move on their own, horror sounds play. Press 1 to show Scene 1 in horror: the lamps swing, the fan races, the monitor flashes, the doors slam, the wheelchair races the corridor, the cart shudders. Show one view button while in horror (the shake works in every view). Press H to end it.
9. **Sounds (bonus, over step 8).** Mention the sound effects: heart monitor, MRI, fridge hum and banging, lights, horror ambience.

## Keys (for the voiceover)

| Key | Action |
|---|---|
| W / S, A / D | Walk forward / back, left / right |
| Arrows | Turn and look |
| E | Interact (Scene 1: otherwise open / close the nearest door) |
| F1 / F2 / F3 or click | Top / Front / Side view |
| F4 or click | Perspective: first / third person, and back from the views |
| 1 / 2 | Scene 1 / morgue, at any time |
| H | Horror mode |
| I / O / P, L | Light intensities, automatic light effect |
| Esc | Quit |
