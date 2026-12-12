#pragma once
// The shared contract between Member A (engine), B (lighting + Scene 1) and C (models + Scene 2).
// Everyone codes against this file. Change it only when all three agree; to add something,
// add an optional field with a default value so nobody else's code breaks.
//
// World units: 1 unit = 1 metre, Y is up, the floor is at y = 0, "front" looks toward -Z.

#include <vector>
#include <glm/glm.hpp>

class Shader;   // Member B (src/render/)

// Filled by Member A every frame and passed to the current scene's update() and draw().
struct FrameContext {
    glm::mat4 view{1.0f}, projection{1.0f};
    glm::vec3 camPos{0.0f}, camFront{0.0f, 0.0f, -1.0f};   // B's flashlight uses these
    glm::vec3 playerPos{0.0f};
    float time = 0.0f, dt = 0.0f;                          // seconds since start, seconds since last frame
    bool horror = false;                                   // H key, toggled by A
};

// The inside of the room's walls (minus a small margin). A keeps the player inside it.
struct Bounds { float minX, maxX, minZ, maxZ; };

// One per interactive object. Written by B (Scene 1) and C (Scene 2), driven by A:
// on E, A checks range and angle, calls start(), flies the camera to the focus pose,
// calls update(dt) every frame, and after `duration` seconds calls reset().
class Interactable {
public:
    glm::vec3 position{0.0f};                       // object centre
    float range = 2.0f;                             // metres
    float maxAngleDeg = 30.0f;                      // degrees from the player's facing
    glm::vec3 focusCamPos{0.0f}, focusCamTarget{0.0f};   // interaction camera pose
    float duration = 3.0f;                          // seconds, then reset

    virtual void start() = 0;
    virtual void update(float dt) = 0;
    virtual void reset() = 0;                       // exact starting position, rotation, scale and colour
    virtual ~Interactable() = default;
};

// Light placement per scene. B's lighting code applies it; the spotlight is the
// player's flashlight (camPos / camFront), so it isn't here.
struct SceneLights {
    glm::vec3 dirDirection, dirColor;   // moonlight
    glm::vec3 pointPos,     pointColor; // the room's lamp
    // Optional (defaults suit a small room like the Morgue):
    std::vector<glm::vec3> morePointPos;            // extra lamps, same colour (Scene 1's row of ceiling lamps)
    float pointLinear = 0.22f, pointQuadratic = 0.20f;   // attenuation: smaller = reaches further
    float pointStrength = 1.2f;                     // diffuse = pointColor * pointStrength
};

class Scene {
public:
    virtual void load() = 0;                          // load models and textures (GL context is ready)
    virtual void update(const FrameContext& f) = 0;   // includes horror object motion
    virtual void draw(Shader& s) = 0;                 // sets uModel and uTint per model
    virtual Bounds bounds() const = 0;
    virtual glm::vec3 spawnPoint() const = 0;
    virtual SceneLights lights() const = 0;
    virtual std::vector<Interactable*>& interactables() = 0;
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
