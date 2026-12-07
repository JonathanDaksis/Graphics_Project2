# Member B Plan: Lighting & Scene 1 (Patient Ward)

**You own:** `src/render/`, `shaders/`, `src/scenes/scene1/`, `assets/scene1/`
**Deadline:** Sat Dec 12, 11:59 PM (team target: 6 PM). **Feature freeze:** Thu Dec 10.
**Rule:** write all code yourself. The spec bans AI-written code.

Your three sources, and what each is good for:

| Source | Use it for |
|---|---|
| `Sources/` Lab 4 template (`shader.h`, `mesh.h`, `model.h`, `model.vert/.frag`, `main.cpp`) | Loading `.obj`/`.fbx` models with Assimp, the file-based `Shader` class, placing a model with its own model matrix |
| `Sources/` Lab 5 template (`1_colors.cpp` … `6_multiple_lights.cpp`) + Lab 5 Manual PDF | All lighting: Phong, light structs, directional / point / spot, multiple lights in one shader, animated light colour |
| `Sources/` Lab 3 notes + `Lab4Camera.cpp` | Transformations (translate/rotate/scale order) and the camera (`camera.Position`, `camera.Front` for the flashlight) |
| learnopengl.com | The same chapters in more depth: *Lighting → Basic Lighting, Materials, Lighting maps, Light casters, Multiple lights*; *Model Loading → Assimp, Mesh, Model*; *Getting started → Transformations, Textures* |
| github.com/abdlrhman08/CameraTransformVisualization | `CMakeLists.txt` (fetches GLFW, GLM and Assimp automatically, so all 3 laptops build the same way); `uTint` / `uTintAmount` colour-tint idea in `Renderer.cpp`; the `fit` matrix in `Model.h` that centres and scales any model into a 1×1×1 box (fixes downloaded models with crazy sizes) |

---

## Day 1: Mon Dec 7 (today). Shader + first lit model

**Goal by tonight:** a downloaded model on screen, textured and lit by one light, and the uniform names posted to the team.

1. **Agree the build setup with Member A** (30 min, today). Two options:
   - Lab 4 Visual Studio template (`Template.sln` + `vcpkg.json` for Assimp). Everyone already built it in the lab.
   - CMake with FetchContent, copying the GLFW / GLM / Assimp blocks from the reference repo's `CMakeLists.txt`. Nobody has to copy `.lib`/`.dll` files around.

   Pick one and stick to it. The CMake one is less likely to break on a teammate's laptop.

2. **Shader class** → `src/render/Shader.h`
   - Start from the Lab 4 `shader.h` (loads `.vert`/`.frag` **files**). Lab 5's version takes strings; files are better here because the shaders live in `shaders/`.
   - Keep `use`, `setBool`, `setInt`, `setFloat`, `setVec3`, `setMat4` and the compile-error printing.

3. **Lit model shader** → `shaders/lit.vert`, `shaders/lit.frag`
   - Vertex shader: Lab 5 `lightingVS` in `6_multiple_lights.cpp` (outputs `FragPos`, `Normal` with the normal matrix, `TexCoords`).
   - Fragment shader: Lab 5 `lightingFS`, **with two changes**:
     - Sample colour from `texture_diffuse1` (the name Lab 4's `mesh.h` binds) instead of `material.diffuse`.
     - Most downloaded models have **no specular map**. Replace `texture(material.specular, ...)` with a `float specularStrength` uniform (for example 0.3).
   - Use `#version 330 core`. The spec only requires 3.3, and some laptops may not support 4.3.

4. **Test it:** in a throwaway `main.cpp` (or A's skeleton when it's pushed), load the Lab 4 backpack model with your shader and one directional light.

5. **Post the uniform names to the team.** Suggest the names the labs already use, so nobody has to rename anything:
   `model`, `view`, `projection`, `viewPos`, `texture_diffuse1`, `tint`, `specularStrength`, `dirLight.*`, `pointLight.*`, `spotLight.*`.
   (TEAM_TASKS.md wrote `uModel` etc.; get A and C to agree to the lab names instead and update `Contract.h`.)

6. **Start the model hunt** for Scene 1 (list in `THEME_AND_SCENES.md` §3.2). Fill the shared model list as you go. Check each one shows its texture before keeping it.

---

## Day 2: Tue Dec 8. All three lights + keys

**Goal:** every light type clearly visible on textured models, with keyboard control.

1. **Three light structs in `lit.frag`**, one function each, results added (Lab 5 `6_multiple_lights.cpp`, *learnopengl → Multiple lights*):
   - `DirLight` → moonlight.
   - `PointLight` → the ward's ceiling lamp. Lab 5 uses an array of 4; you need **1** (change `NR_POINT_LIGHTS` or drop the array).
   - `SpotLight` → the flashlight (Lab 5 `5_3_light_casters_spot.cpp`: position = `camera.Position`, direction = `camera.Front`, soft edge with `cutOff` 12.5° / `outerCutOff` 17.5°).
   - Add a `float intensity` to each struct and multiply that light's result by it.
   - Attenuation: pick constants from the table on *learnopengl → Light casters* for about a 32 m range (constant 1.0, linear 0.14, quadratic 0.07), since the ward is 16 m long.
   - Multiply the final colour by `tint` (white by default). The interactions use it for colour changes.

2. **Lights module** → `src/render/Lights.h/.cpp`
   - Each frame: read `scene->lights()` (directional direction + colour, point position + colour) and the `FrameContext` (`camPos`, `camFront`, `time`, `horror`), then set every uniform.
   - Draw a small marker at the point light's position so it's obvious where the light is (Lab 5 `1_colors.cpp` lamp-cube shader that always outputs white). Better: put it inside the ceiling lamp model.

3. **Keys**
   - `I` / `O` / `P`: cycle directional / point / spot intensity (for example 0.0 → 0.3 → 0.7 → 1.0). Use key-release detection so one press = one step.
   - `L`: toggle an automatic light animation. Lab 5 Manual §3 (Materials) animates colour with `sin(glfwGetTime())` at a different speed per channel (2.0, 0.7, 1.3). Apply that idea to the point light, or make it pulse.

4. **Test each light on its own:** turn the other two to 0 and check the effect is clearly visible on the textured models. The spec requires each light to be clearly visible.

---

## Day 2–3: Tue–Wed Dec 8–9. Build Scene 1 (Patient Ward)

Spec: `THEME_AND_SCENES.md` §3. Class `Scene1Ward : public Scene` in `src/scenes/scene1/`.

1. **Room shell**
   - Floor: a textured quad (reuse the Lab 5 cube vertex layout: position, normal, texcoord). Make the texture repeat across 16 × 10 m by setting `GL_REPEAT` and using texcoords bigger than 1 (Lab 5 Manual, *Textures recap → Wrapping*).
   - 4 walls the same way, with a peeling-paint texture.
   - Ceiling optional.

2. **Load and place 10 models**
   - Load with C's `Model` class. If it isn't pushed yet, use the Lab 4 `model.h`/`mesh.h` directly; it's the same thing.
   - In Blender, before exporting: apply scale, origin at bottom-centre, real-world size. If a model still has a strange size, use the reference repo's `fit` idea: compute the model's bounding box and scale it to a known size.
   - Each model gets its own matrix: `translate * rotate * scale` (Lab 4 `main.cpp` render loop; *learnopengl → Transformations* explains why the order matters).
   - Lay them out like a real ward: beds against the back wall, IV stand and monitor beside a bed, cabinet in the nurse's corner, clock on the wall.

3. **Scene data**
   - `bounds()`: the inside of the walls minus about 0.3 m.
   - `spawnPoint()`: by the door, about `(0, 0, 4)`.
   - `lights()`: cold blue moonlight direction, warm yellow ceiling lamp over the beds.

4. **4 interactive objects** (each a class deriving from `Interactable`). Each has `position`, `range`, `maxAngleDeg`, `focusCamPos`, `focusCamTarget`, `duration` (values in `THEME_AND_SCENES.md` §3.3).
   - Use a small timer: `start()` sets `t = 0` and `active = true`; `update(dt)` advances `t` and computes the animation from `t`; `reset()` puts every value back to its starting value.
   - **Wheelchair (translation):** offset along its forward axis, for example `1.5 * sin(t * speed)`, clamped to go out and back.
   - **Ceiling fan (rotation):** `angle += spinSpeed * dt` around Y; spin speed rises then falls.
   - **Heart monitor (colour):** set `tint` from green to red with `mix()` and a pulse from `sin(t)`. Set the tint back to white after drawing it.
   - **Medicine cabinet door (rotation about a hinge):** you must rotate around the hinge, not the door's centre: `translate(hinge) * rotate(angle, Y) * translate(-hinge)`. *learnopengl → Transformations* and Lab 3 notes cover combining transforms. The door must be a **separate mesh**: split it in Blender and export the door as its own file.

5. **Horror object motion** (in `update()` when `horror` is true; `THEME_AND_SCENES.md` §3.5): wheelchair creeps slowly, fan turns slowly and unevenly, monitor flashes red every few seconds, privacy screen sways (small rotation with `sin(time)`). When horror turns off, return them to their normal state.

---

## Day 3: Wed Dec 9. Horror lighting + polish

1. **Horror lights** (in `Lights` when `horror` is true):
   - Directional intensity drops to about 0.15.
   - Point light flickers: multiply its intensity by a fast-changing value built from a few `sin()`s at odd speeds, sometimes dropping near 0.
   - Flashlight wobbles: add small `sin(time)` offsets to its direction, shift its colour toward red.
2. **Check both scenes:** pull C's Morgue and make sure your lighting looks good with their light positions too.
3. **Clean up:** no shader errors in the console, no flat-colour models, nothing floating or clipping through walls.

---

## Day 4: Thu Dec 10. Integration (feature freeze tonight)

- Merge with A and C. Play both scenes end to end.
- Tick your rows in the TEAM_TASKS.md integration checklist:
  - lighting in our own shaders
  - directional, point, spot each clearly visible
  - light keys + automatic animation
  - horror lights
  - Ward: 8+ unique textured models, realistic
  - Ward: 4 interactions with several animation types, all resetting
  - Ward: objects move on their own in horror mode

## Day 5–6: Fri–Sat Dec 11–12

- Fix bugs only. Tune light colours and intensities so they look good in the video.
- Help C record: make sure every light, key and interaction of the Ward appears on screen.
- Build from a fresh clone before submitting. A compile error is a zero.

---

## Things that commonly go wrong

| Problem | Likely cause |
|---|---|
| Model is black | No normals (keep `aiProcess_GenNormals`), or the light uniforms aren't set before drawing |
| Model is untextured / pink / black textures | Texture path in the `.mtl`/`.fbx` is absolute or wrong. Fix it in Blender or edit the `.mtl` so the texture sits next to the model |
| Lighting looks wrong after scaling | Normal matrix missing: `mat3(transpose(inverse(model)))` (Lab 5 Manual §2) |
| Spotlight doesn't move with the player | `spotLight.position` / `direction` not updated every frame from `camPos` / `camFront` |
| A key changes intensity many steps per press | Use press-then-release detection, not "is held down" |
| Door rotates around its middle | Missing the hinge translate before and after the rotation |
| Everything is too dark at night | Raise each light's ambient a little (Lab 5: ambient = diffuse × 0.2) |
