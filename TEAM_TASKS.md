 # Team Tasks: Abandoned Hospital

Each member owns one slice of the project and one set of folders. The only thing we share is `src/Contract.h`. Read `THEME_AND_SCENES.md` for the theme, the scene contents and the key bindings.

**Team split overview (shared doc):** https://claude.ai/artifact/UC3Va3dopAzqYuVdSRwcjE

---

## 0. Everyone, before splitting up (kickoff, about 1 hour)

1. Create one Git repo and this folder layout:
   ```
   src/
     Contract.h          <- shared, frozen after kickoff
     main.cpp            <- Member A
     core/               <- Member A
     render/             <- Member B
     model/              <- Member C
     audio/              <- Member C
     scenes/scene1/      <- Member B
     scenes/scene2/      <- Member C
   shaders/              <- Member B
   assets/player/        <- Member A
   assets/scene1/        <- Member B
   assets/scene2/        <- Member C
   assets/sounds/        <- Member C
   ```
2. Agree on the libraries: **GLFW, GLAD (OpenGL 3.3 core), GLM, Assimp, stb_image, miniaudio** (bonus).
3. Set up one CMake (or Visual Studio) project that builds on all three laptops. Everyone confirms an empty window opens.
4. Write `src/Contract.h` together (section 4 below). After today, nobody changes it unless all three agree.
5. Agree the world units: **1 unit = 1 metre, Y up, floor at y = 0, "front" looks toward −Z**.

---

## 1. Member A: Engine, Player & Camera

You build everything the player touches: the window, input, movement, cameras, view buttons, the interaction system and scene switching. You do not build a scene.

### Day 1 (Mon Dec 7): push the skeleton
Everyone else tests inside this, so it comes first.
- [ ] `main.cpp`: GLFW window, GLAD, depth test, game loop.
- [ ] Delta time each frame (`dt = now - lastFrame`).
- [ ] Fill a `FrameContext` each frame and pass it to the current scene's `update()` and `draw()`.
- [ ] A free-flying camera (WASD + arrows) so B and C can look around their scenes.
- [ ] A `DummyScene` (floor + a few cubes) that implements `Scene`, so you can test without B or C.
- [ ] Keys `1` / `2` switch between the scenes registered in `main.cpp`.

### Day 2–3 (Tue–Wed): the real features

**Player & movement**
- [ ] Load the player model (guard or nurse) using C's `Model` class. Until it is ready, use a box.
- [ ] Player has position and yaw. W/S move along the facing direction, A/D strafe.
- [ ] Arrow left/right change yaw, arrow up/down change pitch (clamp pitch to about ±80°).
- [ ] All movement and turning multiplied by `dt` (time-based).
- [ ] Clamp the player inside `scene->bounds()`, with a small margin so the model does not clip into walls. Report when the player hits a wall (C uses this for a sound).
- [ ] On scene switch, move the player to `scene->spawnPoint()`.

**Cameras**
- [ ] **First person:** camera at the player's eye height (about 1.7 m), looking along yaw/pitch. Do not draw the player model's head in this mode (or skip drawing it entirely).
- [ ] **Third person:** camera behind and above the shoulder, so the upper body is visible. The player model rotates with yaw.
- [ ] **Top view:** camera directly above the room's centre, high enough to see the whole `Bounds`.
- [ ] **Front view:** camera in front of the room (+Z side), looking toward −Z, framing the whole room.
- [ ] **Side view:** camera at the +X side looking toward −X, framing the whole room.
- [ ] Compute Top/Front/Side camera positions from `Bounds`, so they work for both rooms automatically.
- [ ] The player must keep moving normally in every view and stay visible in Top/Front/Side.
- [ ] F4 toggles first/third person, and also returns from Top/Front/Side to normal navigation.

**On-screen buttons (HUD)**
- [ ] Four buttons drawn on screen: **Top, Front, Side, Perspective**.
- [ ] Draw them as 2D textured quads with an orthographic projection after the 3D scene (disable depth test for the HUD). Make a small PNG for each label.
- [ ] Pressed with F1–F4, and also clickable with the mouse (check the cursor against each quad's rectangle).
- [ ] Highlight the active button.

**Interaction system** (you write the logic; B and C write the objects)
- [ ] On E, loop over `scene->interactables()`. An object triggers only when **both**:
  - distance from player to `obj->position` ≤ `obj->range`, and
  - angle between the player's horizontal facing and the direction to the object ≤ `obj->maxAngleDeg` (use `dot(normalize(forward), normalize(toObject)) >= cos(maxAngle)`).
- [ ] If several qualify, pick the nearest. If none qualify, do nothing at all.
- [ ] On trigger: call `obj->start()`, disable player input, and smoothly move the camera from its current pose to `obj->focusCamPos` / `obj->focusCamTarget` (lerp over about 0.8 s).
- [ ] Each frame while active, call `obj->update(dt)`.
- [ ] After `obj->duration` seconds: call `obj->reset()`, move the camera smoothly back, re-enable input.
- [ ] Ignore E while an interaction is running.

**Horror (your slice)**
- [ ] H toggles `FrameContext::horror`.
- [ ] When on, add camera shake: small offsets to the camera position and target based on `sin`/noise of time. Apply it in every camera mode.

### Day 4 (Thu Dec 10): integration
- [ ] Register `Scene1Ward` and `Scene2Morgue` in `main.cpp` (one line each).
- [ ] Play both scenes end to end with B and C, using the checklist in section 5.

### Day 5–6: final build
- [ ] Clone the repo into a fresh folder and build it from scratch. **A compile error = zero.**
- [ ] Zip **only source files** (`.h`, `.cpp`, shaders, CMake/solution files) as `[Team name]-[Your name].zip`, upload to Drive, grant access, submit the form.

---

## 2. Member B: Lighting & Scene 1 (Patient Ward)

You build the shaders and all lighting for the whole game, plus the full Patient Ward scene.

### Day 1 (Mon Dec 7): push the shader
- [ ] `Shader` class: load vertex + fragment files, compile, link, print errors, `setMat4/setVec3/setFloat/setInt/setBool`.
- [ ] A first textured shader (texture × simple light) that C and A can use immediately.
- [ ] Publish the **final uniform names** to the team (add them as comments in `Contract.h`): `uModel`, `uView`, `uProjection`, `uTint`, `texture_diffuse1`, `uViewPos`, and the three light structs.
- [ ] Start hunting Scene 1 models (see `THEME_AND_SCENES.md` §3.2) and fill in the shared model list.

### Day 2–3 (Tue–Wed): lighting
- [ ] Lighting fragment shader (Phong or Blinn-Phong) with **three light types**, each struct with ambient/diffuse/specular and an `intensity` float:
  - `DirLight`: direction (moonlight).
  - `PointLight`: position + attenuation (constant, linear, quadratic).
  - `SpotLight`: position, direction, inner and outer cut-off (soft edge).
- [ ] Final colour = texture colour × lighting × `uTint` (tint defaults to white; interactions change it for colour effects).
- [ ] A `Lights` module that each frame reads `scene->lights()` and the `FrameContext`, then sets all uniforms.
- [ ] The **spotlight is the player's flashlight**: position = `camPos`, direction = `camFront`.
- [ ] Each light's effect clearly visible on the textured models: test by turning each one off alone.
- [ ] Keys: **I / O / P** cycle the intensity of directional / point / spot (for example 0.2 → 0.6 → 1.0). **L** toggles an automatic effect (for example the point light slowly pulses or changes colour).
- [ ] **Horror (your slice):** when `horror` is true:
  - directional light dims strongly,
  - point light flickers randomly,
  - flashlight direction wobbles slightly and its colour shifts toward red.

### Day 2–3 (Tue–Wed): Scene 1, Patient Ward
Follow `THEME_AND_SCENES.md` §3 for the full list.
- [ ] Class `Scene1Ward : public Scene` in `src/scenes/scene1/`.
- [ ] Textured floor, 4 textured walls, ceiling optional.
- [ ] Load all 10 models with C's `Model` class (until it is ready, use textured cubes as placeholders at the right positions).
- [ ] Each model has its own `glm::mat4` built from translate × rotate × scale. Place them so the room looks real.
- [ ] `bounds()` matches the inside of the walls. `spawnPoint()` is at the door.
- [ ] `lights()` returns moonlight direction, lamp position and colour.
- [ ] **4 interactive objects** (subclasses of `Interactable`), each with its own range, angle, focus camera pose and duration:
  - [ ] Wheelchair: translation
  - [ ] Ceiling fan: rotation
  - [ ] Heart monitor: colour change (via `uTint`)
  - [ ] Medicine cabinet door: hinge rotation. If the door is not a separate mesh, split it in Blender first.
- [ ] Each `reset()` restores the exact starting position, rotation, scale and colour.
- [ ] **Horror (Scene 1 objects):** in `update()`, when `horror` is true, the wheelchair creeps, the fan spins slowly, the monitor flashes, the screen sways. Turning horror off returns them to normal.

### Day 4 (Thu Dec 10): integration
- [ ] Check every light in **both** scenes, including C's light positions in the Morgue.
- [ ] Play through the checklist in section 5.

---

## 3. Member C: Model Loading, Scene 2 (Morgue), Sound & Video

You build model loading for the whole game, the full Morgue scene, the bonus sounds, and the video.

### Day 1 (Mon Dec 7): push the model loader
- [ ] `Mesh` class: VAO/VBO/EBO with position, normal and texture coordinates; `draw(Shader&)` binds its textures.
- [ ] `Model` class using Assimp: load `.obj`/`.fbx` with `aiProcess_Triangulate | aiProcess_FlipUVs | aiProcess_GenNormals`, walk all nodes and meshes, load diffuse textures with stb_image.
- [ ] Cache textures so the same image is loaded once.
- [ ] Print a clear warning if a model has **no texture**, so we catch it early (untextured models do not count).
- [ ] Push a test that loads one model and draws it. Tell A and B it is ready.
- [ ] Start hunting Scene 2 models (see `THEME_AND_SCENES.md` §4.2) and fill in the shared model list.

### Day 2–3 (Tue–Wed): Scene 2, Morgue
Follow `THEME_AND_SCENES.md` §4 for the full list.
- [ ] Class `Scene2Morgue : public Scene` in `src/scenes/scene2/`.
- [ ] Textured tile floor and 4 textured walls.
- [ ] Load all 10 models, each with its own model matrix (translate × rotate × scale). Make the room look real.
- [ ] `bounds()` matches the inside of the walls. `spawnPoint()` is at the door.
- [ ] `lights()` returns dim moonlight direction, fluorescent tube position and its pale green colour.
- [ ] **4 interactive objects**, each with its own range, angle, focus camera pose and duration:
  - [ ] Body drawer: translation (slides out). Split the drawer from the cabinet in Blender if needed.
  - [ ] Covered body: scaling (sheet "breathes")
  - [ ] Surgical lamp: rotation (pendulum swing)
  - [ ] X-ray lightbox: colour change (via `uTint`)
- [ ] Each `reset()` restores the exact starting state.
- [ ] **Horror (Scene 2 objects):** when `horror` is true, a drawer slides slowly, the sheet breathes, the lamp sways, the lightbox flickers.
- [ ] Make sure no Scene 2 model is also used in Scene 1 (check the shared list).

### Day 3 (Wed): sound (bonus)
- [ ] `Audio` module using miniaudio: `Audio::init()`, `Audio::play("name")`, `Audio::loop("name")`, `Audio::toggleMute()`.
- [ ] Find at least **5 different sounds** (freesound.org, Pixabay): footsteps, interaction, hitting a wall, scene switch, horror stinger, plus background ambience.
- [ ] On integration day, add the one-line `Audio::play(...)` calls in A's and B's code at the right places (agree the spots with them).
- [ ] **M** mutes the music.

### Day 5–6 (Fri–Sat): the video
- [ ] Record gameplay (OBS) showing **every** requirement: both scenes, scene switching, all 8 interactions, all 4 view buttons, both perspectives, every light and light key, boundaries, horror mode.
- [ ] Record the voiceover: what the game is, its aim, how to play.
- [ ] Edit to **2–5 minutes**, in this exact order:
  1. University name and logo (GUC)
  2. Course name and semester (DMET 502 Computer Graphics, Winter 2026)
  3. Project name
  4. Students' names
  5. Gameplay with voiceover
  6. Thank you
- [ ] Upload, give the link to A for the submission form.

---

## 4. The shared contract (`src/Contract.h`)

Written together at kickoff. Change only if all three agree.

```cpp
#pragma once
#include <vector>
#include <glm/glm.hpp>
class Shader;   // Member B

// Filled by Member A every frame
struct FrameContext {
    glm::mat4 view, projection;
    glm::vec3 camPos, camFront;   // flashlight uses these
    glm::vec3 playerPos;
    float time, dt;
    bool horror;                  // H key
};

struct Bounds { float minX, maxX, minZ, maxZ; };

// Written by B (Scene 1) and C (Scene 2), driven by A
class Interactable {
public:
    glm::vec3 position;                     // object centre
    float range;                            // metres
    float maxAngleDeg;                      // degrees from player facing
    glm::vec3 focusCamPos, focusCamTarget;  // interaction camera pose
    float duration;                         // seconds, then reset
    virtual void start() = 0;
    virtual void update(float dt) = 0;
    virtual void reset() = 0;
    virtual ~Interactable() = default;
};

// Light placement per scene; Member B's code applies it
struct SceneLights {
    glm::vec3 dirDirection, dirColor;
    glm::vec3 pointPos,     pointColor;
};

class Scene {
public:
    virtual void load() = 0;
    virtual void update(const FrameContext& f) = 0;   // includes horror object motion
    virtual void draw(Shader& s) = 0;                 // sets uModel and uTint per model
    virtual Bounds bounds() const = 0;
    virtual glm::vec3 spawnPoint() const = 0;
    virtual SceneLights lights() const = 0;
    virtual std::vector<Interactable*>& interactables() = 0;
    virtual ~Scene() = default;
};

// Shader uniforms (Member B fills in the final list on day 1):
// uModel, uView, uProjection, uViewPos, uTint, texture_diffuse1,
// dirLight.*, pointLight.*, spotLight.*
```

---

## 5. Integration checklist (Thu Dec 10, all three together)

Play the game and tick each item. Anything unticked is the owner's job for Friday.

| Requirement | Owner | ✓ |
|---|---|---|
| Player model visible, moves with keyboard only | A |✓ |
| Movement is time-based | A |✓ |
| Cannot walk through walls in either scene | A + scene owner |✓ |
| First and third person work, upper body visible in third person | A |✓ |
| Top / Front / Side / Perspective buttons on screen, each frames the whole room | A |✓ |
| Player moves normally in every view, can return to normal navigation | A |✓ |
| E works only inside each object's range and angle | A |✓ |
| Camera flies to each object, then returns; object resets | A + scene owner |✓ |
| Scene switch with 1 / 2 at any time | A |✓ |
| Horror: camera shakes | A |✓ |
| Lighting in our own shaders | B |✓ |
| Directional, point and spot each clearly visible | B |✓ |
| Light keys / automatic light effect work | B |✓ |
| Horror: lights dim and flicker | B |✓ |
| Ward: 8+ unique textured models, realistic | B |✓ |
| Ward: 4 interactions, several animation types | B |✓ |
| Ward: objects move on their own in horror mode | B |✓ |
| Models loaded from files with textures | C |✓ |
| Morgue: 8+ unique textured models, none shared with Ward | C |✓ |
| Morgue: 4 interactions, several animation types | C |✓ |
| Morgue: objects move on their own in horror mode | C |✓ |
| 5 sound effects (bonus) | C |✓ |
| Clean build from a fresh clone, no compile errors | A |✓ |

---

### Plugging in Member B's part (for A's `main.cpp`)

```cpp
#include "render/Lights.h"
#include "scenes/scene1/Scene1Corridor.h"   // Scene 1 (corridor, patient room, MRI room)

Lights lights;                               // one for the whole game
// key callback, on GLFW_PRESS:  lights.onKey(key);   // I / O / P / L
// every frame, after shader.use() and the camera uniforms:
//   lights.apply(shader, scene->lights(), frame, /*flashlight=*/ normal view only);
//   scene->update(frame); scene->draw(shader);
```

- Also set `material.specularStrength` (0.3) and `material.shininess` (32) once.
- Scene 1 has inner walls: check `scene->canStand(x, z)` as well as `bounds()` when moving the player (the Morgue returns true).
- Scene 1's model loader includes Assimp headers, so the game target needs
  `target_link_libraries(... assimp::assimp model_loader)` and `PROJECT_ROOT` like the sandboxes.
- Scene 1's room doors open and close with E: when E finds no interactable in range and angle, call
  `static_cast<Scene1Corridor*>(scene)->toggleNearestDoor(playerPos)` (or `dynamic_cast` it when on Scene 1).
- Scene 1 sounds: `Scene1Sounds sounds; sounds.init(dir, scene1); sounds.update(scene1, playerPos, dt, horror);`
- Morgue sounds: `Scene2Sounds sounds2; sounds2.init(dir, morgue.fridgeSoundPos(), morgue.lights().pointPos);`
  then `sounds2.update(playerPos, morgue.lights().pointPos, dt, horror);`
- Only update the shown scene's sounds; call `mute(dt)` every frame on the other one so it fades out.

## 6. Rules for working independently

1. **Only edit your own folders.** The one exception is registering your scene in `main.cpp` (one line).
2. **Never wait for someone.** If a teammate's part is late, use a placeholder (a box instead of a model, a plain shader instead of lights) and keep going.
3. **Build the whole project before every push.** Never push code that does not compile.
4. **Commit small and often**, with clear messages.
5. **Post in the group chat** when you push something others use (skeleton, shader, loader).
6. **Feature freeze Thursday night.** Friday and Saturday are only for fixes and the video.
