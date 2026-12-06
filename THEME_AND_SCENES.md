# Theme & Scene Specification: Abandoned Hospital

**Course:** DMET 502 Computer Graphics, Winter 2026
**Deadline:** Saturday, December 12, 2026 @ 11:59 PM (our internal target is 6 PM)

---

## 1. The theme

**St. Agatha's Hospital** has been closed since the 1980s. The player is a **night guard** who walks through two parts of the building at night, armed with only a flashlight.

| | Scene 1: Patient Ward | Scene 2: Morgue |
|---|---|---|
| **Owner** | Member B | Member C |
| **Mood** | Long, quiet room with beds, moonlight through tall windows | Cold, tiled basement room, green fluorescent light |
| **Room size** | about 16 m (X) × 10 m (Z), ceiling 3.5 m | about 14 m (X) × 10 m (Z), ceiling 3 m |
| **Ground** | Textured floor plane (old linoleum / worn tiles) | Textured floor plane (wet white tiles) |
| **Walls** | Textured walls on all 4 sides (peeling paint) | Textured walls on all 4 sides (dirty tiles) |
| **Switch key** | `1` | `2` |

**Player model (Member A):** a security guard or nurse character. It is used in both scenes and is **not** part of either scene's model count.

---

## 2. Rules that apply to both scenes

These come directly from the project description. Breaking any of them loses marks.

1. **At least 8 imported models per scene.** Floor and walls do not count toward the 8, so aim for 10 to be safe.
2. **No model is repeated.** Not inside a scene, and not between the two scenes. Two different chair models are fine; the same chair file twice is not.
3. **Every model is textured.** A model that only has flat colours does not count. Check the texture shows up before you place the model.
4. **Every model has its own model matrix** (its own translation, rotation and scale).
5. **The scene must look realistic.** Objects sit on the floor, against walls, in places they would really be. No random floating objects.
6. **Boundaries:** the player cannot walk through the walls (left, right, forward, back). The scene returns its `Bounds` and Member A clamps the player to them.
7. **4 interactive objects per scene**, using **several animation types** (translation, rotation, scaling, colour change).
8. Each interactive object has its **own range, own viewing angle and own camera focus pose**, and **returns to its starting state** after the interaction.
9. **Horror mode (H key):** the scene's objects must animate slowly **on their own**, without the player interacting.

### Where to get models
- Sketchfab (filter: *Downloadable*, free), Poly Pizza, CGTrader free section, TurboSquid free.
- Download as `.fbx` or `.obj` **with textures**. If the format is `.glb`/`.gltf`, open it in Blender and export as `.fbx` or `.obj`.
- In Blender, before exporting: apply scale, set the origin to the bottom centre of the object, and check the size is real-world (a bed is about 2 m long). This makes placement in code much easier.
- Keep every scene's models in its own folder: `assets/scene1/<model_name>/` and `assets/scene2/<model_name>/`.
- **Add every model you pick to the model list in section 5**, so the other scene owner does not pick the same one.

---

## 3. Scene 1: Patient Ward (Member B)

### 3.1 Layout
A long ward. One long wall has 3 tall windows (moonlight comes in through them). Beds line the opposite wall. The nurse's corner with the medicine cabinet is at one end. The player spawns at the door end, at about `(0, 0, 4)`, facing −Z.

### 3.2 Models (minimum 8; this list has 10)

| # | Model | Interactive? | Placement idea |
|---|---|---|---|
| 1 | Hospital bed | No | Against the back wall |
| 2 | Wheelchair | **Yes** | In the middle aisle |
| 3 | Ceiling fan | **Yes** | Hanging from the ceiling, centre of the room |
| 4 | Heart monitor (on a stand) | **Yes** | Next to the bed |
| 5 | Medicine cabinet (with door) | **Yes** | Nurse's corner, against the wall |
| 6 | IV drip stand | No | Other side of the bed |
| 7 | Privacy screen / curtain divider | No | Between bed areas |
| 8 | Bedside table | No | Next to the bed |
| 9 | Visitor chair | No | Near the bedside table |
| 10 | Wall clock | No | On the wall above the beds |

### 3.3 Interactive objects

All values are starting suggestions; tune them in the scene.

| Object | Animation type | What happens on E | Range | Max angle | Camera focus |
|---|---|---|---|---|---|
| **Wheelchair** | **Translation** | Rolls forward 1.5 m and back (wheels may spin too) | 2.0 m | 35° | Low, from the side, 2 m away |
| **Ceiling fan** | **Rotation** | Blades start spinning fast, then slow down | 3.0 m (player stands under it) | 60° | Looking up from below |
| **Heart monitor** | **Colour change** | Screen flashes from green to red and pulses | 1.8 m | 30° | Straight on, close to the screen |
| **Medicine cabinet** | **Rotation (hinge)** | Door swings open 100° on its hinge | 1.8 m | 30° | Front, slightly to the side of the door |

The ward uses translation, rotation and colour change, so it meets the "multiple animation types" rule.

### 3.4 Lights (positions are owned by Scene 1, the lighting code by Member B)
- **Directional:** cold blue moonlight, coming in at an angle through the windows.
- **Point:** a single old ceiling lamp over the beds, warm yellow, slight flicker.
- **Spot:** the player's flashlight. It follows the camera; it is the same in both scenes.

### 3.5 Horror behaviour (H on)
- The wheelchair slowly creeps back and forth on its own.
- The ceiling fan spins slowly and unevenly.
- The heart monitor flashes red every few seconds.
- The privacy screen sways slightly.

---

## 4. Scene 2: Morgue (Member C)

### 4.1 Layout
A tiled basement room. The wall of body drawers (cold storage) runs along one side. The autopsy table with the surgical lamp is in the centre. Sinks and shelves are on the opposite wall. The X-ray lightbox hangs near the door. The player spawns at the door, at about `(0, 0, 4)`, facing −Z.

### 4.2 Models (minimum 8; this list has 10)

| # | Model | Interactive? | Placement idea |
|---|---|---|---|
| 1 | Morgue body drawer unit (cold storage) | **Yes** | Along the left wall |
| 2 | Covered body on a gurney (sheet over body) | **Yes** | Near the drawers |
| 3 | Surgical / operating lamp | **Yes** | Hanging over the autopsy table |
| 4 | X-ray lightbox (wall-mounted viewer) | **Yes** | On the wall near the door |
| 5 | Autopsy table (steel) | No | Centre of the room |
| 6 | Instrument tray / trolley | No | Next to the autopsy table |
| 7 | Steel sink | No | Against the right wall |
| 8 | Medical weighing scale | No | Near the sink |
| 9 | Metal storage shelf | No | Against the back wall |
| 10 | Mop and bucket | No | In a corner |

Every one of these must be a different model from anything in Scene 1, including the gurney (Scene 1 has a bed, not a gurney).

### 4.3 Interactive objects

| Object | Animation type | What happens on E | Range | Max angle | Camera focus |
|---|---|---|---|---|---|
| **Body drawer** | **Translation** | One drawer slides out 1.2 m, then back | 2.0 m | 30° | From the side, looking along the drawer |
| **Covered body** | **Scaling** | The sheet "breathes": swells up and back down | 2.0 m | 35° | From above at an angle |
| **Surgical lamp** | **Rotation** | Lamp swings on its arm like a pendulum | 2.5 m | 45° | Low, looking up at the lamp |
| **X-ray lightbox** | **Colour change** | Panel lights up white, then flickers to red | 1.5 m | 25° | Straight on, close |

The morgue uses translation, scaling, rotation and colour change.

### 4.4 Lights (positions are owned by Scene 2, the lighting code by Member B)
- **Directional:** very dim moonlight from a small high window.
- **Point:** a buzzing fluorescent tube over the autopsy table, pale green.
- **Spot:** the player's flashlight (same as Scene 1).

### 4.5 Horror behaviour (H on)
- One drawer slides out and in by itself, slowly.
- The sheet over the body slowly breathes.
- The surgical lamp sways gently.
- The X-ray lightbox flickers.

---

## 5. Shared model list (fill this in, never duplicate)

Write the exact file name of every model as soon as you pick it.

| Scene | Model | File name | Source link | Textured? |
|---|---|---|---|---|
| Player | Guard / nurse | | | |
| 1 | Hospital bed | | | |
| 1 | Wheelchair | | | |
| 1 | Ceiling fan | | | |
| 1 | Heart monitor | | | |
| 1 | Medicine cabinet | | | |
| 1 | IV drip stand | | | |
| 1 | Privacy screen | | | |
| 1 | Bedside table | | | |
| 1 | Visitor chair | | | |
| 1 | Wall clock | | | |
| 2 | Body drawer unit | | | |
| 2 | Covered body on gurney | | | |
| 2 | Surgical lamp | | | |
| 2 | X-ray lightbox | | | |
| 2 | Autopsy table | | | |
| 2 | Instrument tray | | | |
| 2 | Steel sink | | | |
| 2 | Weighing scale | | | |
| 2 | Storage shelf | | | |
| 2 | Mop and bucket | | | |

If a model cannot be found with good textures, swap it for another realistic hospital object, update this table and tell the team.

---

## 6. Keys (whole game)

| Key | Action |
|---|---|
| W / S | Move forward / backward |
| A / D | Move left / right |
| Arrow keys | Turn the view left, right, up, down |
| E | Interact with the nearest object in range |
| F1 / F2 / F3 | Top / Front / Side view (on-screen buttons, also clickable) |
| F4 | Perspective button: toggle first / third person, and return from Top/Front/Side |
| 1 / 2 | Go to Patient Ward / Morgue |
| H | Toggle horror mode |
| I / O / P | Change directional / point / spot light intensity |
| L | Toggle automatic light animation |
| M | Mute music |
| Esc | Quit |
