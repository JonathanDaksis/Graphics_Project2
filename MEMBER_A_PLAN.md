# Member A Plan: Engine, Player, Cameras, Interactions

**Goal:** one game executable (`hospital.exe`) that runs both scenes with a player you walk with the keyboard, two perspective cameras, four on-screen view buttons, the E-key interaction system, scene switching, and horror camera shake.

**Deadline:** submit **Sat Dec 12, 11:59 PM**. Today is Fri Dec 11, so each phase below ends with something that builds and runs; if time runs out, the last working phase is what we submit.

**Already done (B and C), only needs plugging in:** `Scene1Corridor` and `Scene2Morgue` (both real `Scene`s), `Lights` (I / O / P / L and horror lighting), `Scene1Sounds` / `Scene2Sounds`, the interaction objects, C's `Model` loader. The sandboxes (`sandbox/b_main.cpp`, `sandbox/c_scene.cpp`) already show working movement, collision, E interaction and the camera fly-in; we lift that logic into proper classes.

---

## Files

| File | What it does |
|---|---|
| `src/main.cpp` | Window, GLAD, game loop, key/mouse callbacks, owns everything below |
| `src/core/Player.h` | Position, yaw, pitch; time-based WASD + arrows; collision (`bounds()` + `canStand()`); draws the player model |
| `src/core/CameraRig.h` | First person, third person, Top / Front / Side (from `Bounds`), horror shake, smooth fly to an interaction and back |
| `src/core/Interaction.h` | E: nearest object inside range AND angle, start, update, reset after `duration`; Scene 1 doors when nothing qualifies |
| `src/core/Hud.h` | The four buttons: 2D quads in an orthographic projection, labels drawn from a tiny built-in pixel font (no image files), highlight, mouse click |
| `shaders/hud.vert`, `shaders/hud.frag` | Flat 2D shader for the buttons |
| `CMakeLists.txt` | New `hospital` target: main + glad + miniaudio, links scene2, model_loader, assimp, glfw |

---

## Phase 1: the game runs (about 1.5 h)

- [ ] `hospital` target in CMake; window 1280x720, OpenGL 3.3 core, depth test, `dt` each frame.
- [ ] Load **both** scenes at start (`Scene1Corridor`, `Scene2Morgue`), plus `Lights` and both sound sets.
- [ ] Fill `FrameContext` each frame; `scene->update(frame)`, `lights.apply(...)`, `scene->draw(shader)`.
- [ ] **1 / 2** switch scene at any time: player goes to `spawnPoint()`, any running interaction is cancelled and reset, the other scene's sounds `mute(dt)`.
- [ ] Keys routed in one callback: H horror, I / O / P / L to `lights.onKey`, Esc quit.

**Done when:** both scenes show and switch with 1 / 2, lights and horror work.

## Phase 2: player and first / third person (about 2 h)

- [ ] `Player`: W/S along facing, A/D strafe, arrows turn and look (pitch clamped to ±80°), all times `dt`.
- [ ] Collision: clamp to `bounds()`, and try X and Z separately against `canStand()` so the player slides along walls (as in the B sandbox).
- [ ] Player model: a guard or nurse loaded with C's `Model`, scaled to 1.75 m, turned with yaw. **Until you download one, a box stands in.**
- [ ] **First person:** eye at 1.7 m; the player model is not drawn.
- [ ] **Third person:** camera about 2 m behind and 0.6 m above the shoulder, looking past the head, so the upper body is visible. In Scene 1's 3 m corridor the camera is pulled closer if the spot behind is inside a wall.
- [ ] **F4** toggles first / third person.

**Done when:** you can walk both scenes in both perspectives without passing through walls.

## Phase 3: view buttons (about 2 h)

- [ ] **Top / Front / Side** cameras computed from `bounds()`, so they frame each whole room automatically (Top: straight down; Front: from +Z towards −Z; Side: from +X towards −X).
- [ ] The player keeps moving normally in every view and is drawn so it is visible; the flashlight is off in these views.
- [ ] **F1 / F2 / F3** select Top / Front / Side; **F4** (Perspective) returns to normal navigation, and in normal navigation toggles first / third person.
- [ ] HUD: four labelled buttons along the top of the screen, drawn last with depth test off; the active one highlighted; **mouse click** on a button works too.
- [ ] Scene 1 fix (B's code): hide the outer wall between the camera and the rooms in the Front and Side views (the Morgue already does this).

**Done when:** each button shows the whole room with the player in it, by key and by mouse.

## Phase 4: interactions and horror camera (about 1.5 h)

- [ ] **E:** nearest interactable with distance ≤ `range` AND angle to the player's facing ≤ `maxAngleDeg`; nothing happens otherwise. In Scene 1, if none qualifies, E opens or closes the nearest room door.
- [ ] On trigger: `start()`, input off, camera flies (0.8 s, eased) to `focusCamPos` / `focusCamTarget`; `update(dt)` each frame; after `duration`, `reset()` and fly back; input on. E is ignored while one runs.
- [ ] **Horror shake:** small offsets to camera position and target from mixed `sin`s of time, in every camera mode (including the fly-in).

**Done when:** all 8 interactions (4 per scene) trigger only in range and angle, and reset.

## Phase 5: finish (Sat Dec 12)

- [ ] Play the checklist in `TEAM_TASKS.md` §5 end to end; fix what fails.
- [ ] Fresh clone, build from scratch (a compile error = zero).
- [ ] Submission zip: only sources (`.h`, `.cpp`, shaders, `CMakeLists.txt`) as `[Team name]-[Name].zip`.
- [ ] Record the video (2–5 min, voiceover; order: university name and logo, course and semester, project name, students' names, gameplay, thank you). Show every key, view button, light, interaction and horror in both scenes.

---

## Keys (from `THEME_AND_SCENES.md` §6)

| Key | Action |
|---|---|
| W / S, A / D | Move forward / back, left / right |
| Arrows | Turn and look |
| E | Interact (Scene 1: else open / close a door) |
| F1 / F2 / F3 | Top / Front / Side view (also clickable) |
| F4 | Perspective: first / third person, and back from Top / Front / Side |
| 1 / 2 | Scene 1 / Morgue |
| H | Horror mode |
| I / O / P, L | Light intensities, automatic light effect |
| Esc | Quit |

## What I need from you

1. **A player model** (guard or nurse), textured, in `.fbx` / `.obj` / `.glb`, saved to `assets/player/`. It must not be one of the scene models. Until then a box stands in, so this does not block anything.
2. Your **team name**, for the zip file name.
