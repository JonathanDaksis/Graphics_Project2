#pragma once
// Contract.h - the shared rules every scene follows: FrameContext, Interactable, SceneLights, Scene.
// Used by all three members; change it only when all agree.

#include <vector>        // std::vector
#include <glm/glm.hpp>   // vec3, mat4

class Shader;   // Member B (src/render/) - declared here, defined in render/Shader.h

// ---- FRAME CONTEXT ----
// Filled by Member A every frame and passed to the current scene's update() and draw().
struct FrameContext {
    glm::mat4 view{1.0f}, projection{1.0f};                // camera matrices (view = where it is, projection = its lens)
    glm::vec3 camPos{0.0f}, camFront{0.0f, 0.0f, -1.0f};   // camera position and direction; B's flashlight uses these
    glm::vec3 playerPos{0.0f};                             // the player's feet
    float time = 0.0f, dt = 0.0f;                          // seconds since start, seconds since last frame
    bool horror = false;                                   // horror mode: H key, toggled by A
};

// Bounds: the inside of the room's walls (minus a small margin). The player is kept inside it.
struct Bounds { float minX, maxX, minZ, maxZ; };

// ---- INTERACTABLE (an E object) ----
// One per interactive object. Written by B (Scene 1) and C (Scene 2), driven by A:
// on E, A checks range and angle, calls start(), flies the camera to the focus pose,
// calls update(dt) every frame, and after `duration` seconds calls reset().
class Interactable {
public:
    // Interaction settings - these are DEFAULTS; each object sets its own in its scene.
    glm::vec3 position{0.0f};                       // object centre (the E range is measured from here)
    float range = 2.0f;                             // interaction range, metres: how close the player must be for E
    float maxAngleDeg = 30.0f;                      // interaction angle, degrees: how directly the player must face it
    glm::vec3 focusCamPos{0.0f}, focusCamTarget{0.0f};   // where the camera flies to, and looks at
    float duration = 3.0f;                          // interaction duration: seconds the animation runs, then reset

    virtual void start() = 0;                       // E pressed: begin the animation
    virtual void update(float dt) = 0;              // every frame while it runs
    virtual void reset() = 0;                       // exact starting position, rotation, scale and colour
    virtual ~Interactable() = default;
};

// ---- SCENE LIGHTS ----
// Light placement per scene. B's lighting code applies it; the spotlight is the
// player's flashlight (camPos / camFront), so it isn't here.
struct SceneLights {
    glm::vec3 dirDirection, dirColor;   // moonlight direction and colour
    glm::vec3 pointPos,     pointColor; // the room's lamp: position and colour
    // Optional (defaults suit a small room like the Morgue):
    std::vector<glm::vec3> morePointPos;            // extra lamps, same colour (Scene 1's row of ceiling lamps)
    // Lamp brightness / reach DEFAULTS (a scene can set its own in its lights(); the Morgue does).
    float pointLinear = 0.22f, pointQuadratic = 0.20f;   // attenuation: smaller = reaches further
    float pointStrength = 1.2f;                     // lamp brightness: diffuse = pointColor * pointStrength
};

// ---- SCENE ----
// What every scene must have. Scene 1 = scenes/scene1/Scene1Corridor.h, Scene 2 = scenes/scene2/Scene2Morgue.h / .cpp.
class Scene {
public:
    virtual void load() = 0;                          // load models and textures (GL context is ready)
    virtual void update(const FrameContext& f) = 0;   // every frame; includes horror object motion
    virtual void draw(Shader& s) = 0;                 // draw everything; sets the model matrix and tint per model
    virtual Bounds bounds() const = 0;                // where the player may go (outer walls)
    virtual glm::vec3 spawnPoint() const = 0;         // where the player starts in this scene
    virtual SceneLights lights() const = 0;           // the scene's moonlight and lamps
    virtual std::vector<Interactable*>& interactables() = 0;   // the scene's E objects
    // Optional: true if the player may stand at (x, z). For scenes with inner walls
    // (Scene 1's rooms and doorways); A should check it as well as bounds().
    virtual bool canStand(float x, float z) const { (void)x; (void)z; return true; }
    // Optional: true if furniture stands at (x, z), so the player may not walk there. Unlike
    // canStand, the third-person camera may still float over it.
    virtual bool blocked(float x, float z) const { (void)x; (void)z; return false; }
    virtual ~Scene() = default;
};

// Shader uniforms, as used by Member B's shaders/lit.vert and shaders/lit.frag:
//   model, view, projection             (mat4, lit.vert)
//   viewPos                             (vec3, camera position)
//   tint, tintAmount                    (vec3, float: colour-change interactions; tintAmount 0 = off)
//   material.texture_diffuse1           (set by Mesh::draw)
//   material.specularStrength, material.shininess
//   dirLight.*, pointLights[i].* + numPointLights, spotLight.*   (each light has an `intensity`)
