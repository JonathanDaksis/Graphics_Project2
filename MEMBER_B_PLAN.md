# Member B Plan: Lights + Patient Ward

**Your job in one sentence:** make the game's lighting (3 lights, in your own shaders) and build Scene 1, the Patient Ward (room, 10 models, 4 interactive objects).

**Your folders:** `src/render/`, `shaders/`, `src/scenes/scene1/`, `assets/scene1/`
**Deadlines:** feature freeze **Thu Dec 10 night**, submit **Sat Dec 12** (team target 6 PM).

---

## 1. Your 3 sources: where to look for what

| I need to... | Look here |
|---|---|
| Load a shader from `.vert` / `.frag` files | Lab 4 template → `shader.h` |
| Load a model + its textures | Lab 4 template → `model.h`, `mesh.h`, `main.cpp` · Lab 4 Manual PDF · learnopengl *Model Loading* |
| Understand Phong lighting | Lab 5 Manual §2 · learnopengl *Lighting → Basic Lighting* |
| Directional / point / spot light | Lab 5 Manual §5 · `5_1`, `5_2`, `5_3_light_casters_*.cpp` · learnopengl *Light casters* |
| All 3 lights in one shader | Lab 5 → `6_multiple_lights.cpp` (your main reference) · learnopengl *Multiple lights* |
| Animate a light's colour | Lab 5 Manual §3 (`sin(glfwGetTime())` per colour channel) · `3_materials.cpp` |
| Draw a little "lamp" cube | Lab 5 → `1_colors.cpp` (white lamp shader) |
| Textures that repeat on the floor | Lab 5 Manual "Textures recap" (`GL_REPEAT`) · learnopengl *Textures* |
| Blend a colour over an object | Lab 3 Notes p.7 (`mix(color, highlight, amount)`) · reference repo `uTint` / `uTintAmount` in `src/Renderer.cpp` |
| One key press = one action | Lab 3 Notes p.5 (key callback) · `Lab4Camera.cpp` `keyCallback` (`if (action != GLFW_PRESS) return;`) |
| Translate / rotate / scale order | learnopengl *Transformations* · reference repo README ("Object → Rotate → Translate means M = T * R") |
| Shrink a huge downloaded model to a known size | reference repo `src/Model.cpp` lines ~139–142 (the `fit` matrix) |
| A build that works on all 3 laptops | reference repo `CMakeLists.txt` (fetches GLFW, GLM, Assimp) |

---

## 2. Settle 4 things with the team today

These affect A and C too, so agree on them before you write much code.

1. **Uniform names.** `TEAM_TASKS.md` says `uModel`, `uView`... but every lab uses `model`, `view`, `projection`, `viewPos`. **Suggest the lab names** so nobody renames anything.
2. **Texture name.** Lab 4's `mesh.h` sets the sampler called **`material.texture_diffuse1`**, but Lab 4's `model.frag` declares plain `texture_diffuse1`. (It only works because both default to texture unit 0.) Agree with C on one name and use it in your shader.
3. **GLSL version.** The labs use `#version 430 core`; the project only needs 3.3. **Use `#version 330 core`** so it runs on every laptop. Nothing in the lab shaders needs 4.3.
4. **Keys.** GLFW allows only **one** key callback per window, and A owns it. Ask A to call your function from it, for example `Lights::onKey(key)`, for I / O / P / L.

---

## 3. Day by day

### Day 1: Mon Dec 7. One lit, textured model on screen

- [ ] **Shader class** → `src/render/Shader.h`
  Base it on Lab 4 `shader.h` (it reads files). Keep `use`, `setBool/Int/Float/Vec3/Mat4`, and the error printing.
- [ ] **Shaders** → `shaders/lit.vert` and `shaders/lit.frag`
  - Vertex shader: Lab 5 `lightingVS` (sends `FragPos`, `Normal`, `TexCoords`).
  - Fragment shader: start with **one directional light** only (Lab 5 `CalcDirLight`).
  - Change 1: read colour from the model's texture (the name you agreed in step 2.2).
  - Change 2: most downloaded models have **no specular map**. Use a `float specularStrength` uniform (around 0.3) instead of `texture(material.specular, ...)`.
- [ ] **Test:** load the Lab 4 backpack with your shader. It should be textured and shaded.
- [ ] **Tell the team** the uniform names. Add them as comments in `Contract.h`.
- [ ] **Model hunt:** start finding the 10 Ward models (`THEME_AND_SCENES.md` §3.2). Write each one in the shared table (§5) as soon as you pick it.

**Done when:** the backpack is lit from one side and darker on the other.

---

### Day 2: Tue Dec 8. All 3 lights + keys

- [ ] **Add the point light and spotlight** to `lit.frag`, copying the structure of Lab 5 `6_multiple_lights.cpp`:
  one function per light, results added together.
  - You need **1 point light**, not 4: remove the array and the loop.
  - Give every light struct a `float intensity` and multiply that light's result by it.
  - Point light attenuation: use the Lab 5 table row for range 50: `1.0, 0.09, 0.032`. It suits a 16 m room.
  - Spotlight soft edge: `cutOff = cos(12.5°)`, `outerCutOff = cos(17.5°)` (Lab 5 `5_3`).
- [ ] **Colour tint for interactions:** add `uniform vec3 tint;` and `uniform float tintAmount;`, then at the end: `result = mix(result, tint, tintAmount);`
  `tintAmount = 0` means normal colour. (Same idea as the Lab 3 highlight and the reference repo's `uTint`.)
- [ ] **Lights module** → `src/render/Lights.h/.cpp`. One function called every frame that sets all light uniforms from:
  - `scene->lights()`: moon direction + colour, lamp position + colour
  - the `FrameContext`: `camPos`, `camFront` (the flashlight), `time`, `horror`
- [ ] **Flashlight:** `spotLight.position = camPos`, `spotLight.direction = camFront`, updated **every frame**.
- [ ] **Lamp marker:** draw a small white cube at the point light (Lab 5 `1_colors.cpp` lamp shader), or put it inside the ceiling lamp model.
- [ ] **Keys:**
  - `I` / `O` / `P`: cycle directional / point / spot intensity, e.g. `0.0 → 0.3 → 0.7 → 1.0 → 0.0`
  - `L`: toggle auto effect: point light colour changes with `sin(time)` at speeds 2.0, 0.7, 1.3 per channel (Lab 5 Manual §3)

**Done when:** you turn two lights to 0 and the third is still clearly visible. Do this for each light.

---

### Day 2–3: Tue–Wed Dec 8–9. Build the Ward

Full spec: `THEME_AND_SCENES.md` §3. Class `Scene1Ward : public Scene` in `src/scenes/scene1/`.

**Room (16 m × 10 m, ceiling 3.5 m)**
- [ ] Floor: a quad with position + normal + texcoord (same 8-float layout as the Lab 5 cube). Give it texcoords bigger than 1 (e.g. 8 × 5) so the texture **repeats** instead of stretching.
- [ ] 4 walls the same way. Ceiling is optional.
- [ ] Load the floor/wall images with `TextureFromFile` from Lab 4 `model.h`. It already sets `GL_REPEAT`.

**10 models**
- [ ] Load each one with C's `Model` class. If it isn't ready, use Lab 4 `model.h` directly; it's the same code.
- [ ] Each model gets its own matrix: `translate * rotate * scale` (Lab 4 `main.cpp`, learnopengl *Transformations*).
- [ ] If a model is the wrong size, either fix it in Blender (apply scale, origin at bottom centre) or use the reference repo's `fit` idea: scale by `1 / biggest side`, then scale up to the real size.
- [ ] Place them like a real ward: beds against the back wall, monitor + IV stand beside a bed, cabinet in a corner, clock on the wall. **Nothing floats.**

**Scene data**
- [ ] `bounds()`: inside of the walls minus ~0.3 m (e.g. x from −7.7 to 7.7, z from −4.7 to 4.7)
- [ ] `spawnPoint()`: by the door, `(0, 0, 4)`
- [ ] `lights()`: cold blue moonlight direction, warm yellow lamp over the beds

**4 interactive objects**, each its own class deriving from `Interactable`.
They all use the same pattern:

| Function | What it does |
|---|---|
| `start()` | `t = 0`, `active = true` |
| `update(dt)` | `t += dt`, then compute the animation from `t` |
| `reset()` | put position, angle, scale and colour back to the **starting** values |

| Object | Type | Idea | Range / angle |
|---|---|---|---|
| Wheelchair | translation | move along its forward axis by `1.5 * sin(...)`, out and back | 2.0 m / 35° |
| Ceiling fan | rotation | `angle += speed * dt` around Y; speed goes up, then down | 3.0 m / 60° |
| Heart monitor | colour | `tint` = red, `tintAmount` pulses with `sin(t)`. Set it back to 0 after drawing it | 1.8 m / 30° |
| Medicine cabinet door | hinge rotation | `translate(hinge) * rotate(angle, Y) * translate(-hinge)` so it turns on its edge, not its middle. The door must be its **own mesh** (split it in Blender) | 1.8 m / 30° |

Each one also needs `focusCamPos`, `focusCamTarget` and `duration` (see `THEME_AND_SCENES.md` §3.3).

**Done when:** you can walk around a room that looks like a hospital ward, and all 4 objects animate and reset.

---

### Day 3: Wed Dec 9. Horror mode + checks

When `horror` is true:

- [ ] **Lights**
  - directional intensity drops to about 0.15
  - point light flickers: multiply by a mix of fast `sin()`s at odd speeds so it sometimes drops near 0
  - flashlight direction wobbles a little (`sin(time)` offsets) and its colour shifts to red
- [ ] **Ward objects** (in `Scene1Ward::update`, with no player input):
  - wheelchair creeps slowly back and forth
  - fan spins slowly and unevenly
  - monitor flashes red every few seconds
  - privacy screen sways (small rotation with `sin(time)`)
- [ ] When horror turns **off**, everything goes back to normal.
- [ ] Pull C's Morgue and check your lights look good there too.

---

### Day 4: Thu Dec 10. Integration (freeze tonight)

Play both scenes with A and C and tick your rows in `TEAM_TASKS.md` §5:

- [ ] Lighting done in our own shaders
- [ ] Directional, point and spot each clearly visible
- [ ] I / O / P / L work
- [ ] Horror: lights dim and flicker
- [ ] Ward: 8+ different textured models, looks realistic
- [ ] Ward: 4 interactions, several animation types, all reset
- [ ] Ward: objects move on their own in horror mode

### Day 5–6: Fri–Sat Dec 11–12

- [ ] Bug fixes only. Tune colours so the video looks good.
- [ ] Help C record: every light, key and Ward interaction must appear in the video.
- [ ] Build from a **fresh clone**. A compile error = zero.

---

## 4. Cheat sheet (from Lab 5 Manual p.9)

| What | Formula |
|---|---|
| Normal matrix (vertex shader) | `mat3(transpose(inverse(model))) * aNormal` |
| Diffuse | `max(dot(N, L), 0.0) * light.diffuse * tex` |
| Specular | `pow(max(dot(V, reflect(-L, N)), 0.0), shininess) * light.specular * specularStrength` |
| Directional L | `normalize(-light.direction)` |
| Attenuation | `1.0 / (Kc + Kl*d + Kq*d*d)` |
| Spotlight soft edge | `clamp((theta - outerCutOff) / (cutOff - outerCutOff), 0.0, 1.0)` |
| Too bright? | Many lights added together go past 1.0 and wash out. Lower diffuse values |

---

## 5. When something goes wrong

| What you see | Probably |
|---|---|
| Model is completely black | Light uniforms not set before drawing, or normals missing (keep `aiProcess_GenNormals`) |
| Model has no texture / is pink | Texture path in the `.mtl`/`.fbx` is wrong or absolute. Put the image next to the model and fix the path |
| "Texture failed to load" in console | Same as above; the message prints the path it tried |
| Lighting looks wrong after scaling | Normal matrix missing |
| Flashlight stays in one place | `spotLight.position/direction` not updated every frame |
| One key press jumps several steps | Using `glfwGetKey` (held down) instead of the key callback with `GLFW_PRESS` |
| Door spins around its middle | Missing the hinge `translate` before and after the rotate |
| Floor texture is one stretched blur | Texcoords only go 0 to 1; make them bigger |
| Everything too dark | Raise ambient a little (Lab 5: ambient = diffuse × 0.2) |
| Shader error at start | Read the console: Lab 4 `shader.h` prints the GLSL line that failed |
