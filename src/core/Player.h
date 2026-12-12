#pragma once
// core/Player.h - the player: a doctor who walks through the scene (Member A).

#include <GLFW/glfw3.h>                  // glfwGetKey (reading held keys)
#include <glm/glm.hpp>                   // vec3, mat4
#include <glm/gtc/matrix_transform.hpp>  // glm::translate, glm::rotate, glm::scale
#include <cmath>                         // std::sin, std::cos
#include <iostream>                      // std::cout (prints the model's size)
#include <string>                        // std::string

#include "Contract.h"                    // Scene (bounds, canStand, blocked)
#include "render/Shader.h"               // Shader (to draw the model)
#include "anim/SkinnedModel.h"           // the model with a skeleton
#include "anim/Animator.h"               // plays the model's animation + walk leg swing

class Player
{
public:
    // ---- PLAYER SETTINGS ----
    glm::vec3 feet{ 0.0f };           // player position: the point on the floor between his feet
    float yaw = 0.0f, pitch = 0.0f;   // which way he looks, degrees: yaw = left/right, pitch = up/down
    float moveSpeed = 2.2f;           // Player speed (walking speed, metres per second)
    float turnSpeed = 90.0f;          // Turning speed (arrow keys, degrees per second)
    // Player height (the model is scaled to it) / eye height (first-person camera height).
    static constexpr float HEIGHT = 1.75f, EYE = 1.62f;

    // ---- LOAD PLAYER MODEL ----
    // Player model. The doctor's file names no textures, so they are given here by
    // material name. The bone names ("Bip001 ...") are the ones the walk swings.
    void load(const std::string& dir)
    {
        const std::string file = dir + "/Doctor.fbx";                    // player model file
        // load the model; texture for each material: body/clothes, head
        model = new anim::SkinnedModel(file, { { "Material #4", "Doc-D-1024.png" }, { "Material #3", "Doc-head-D-512.png" } });
        animation = new anim::Animation(file, model);                    // the file's animation (standing idle)
        // the animator, told which bones are the hips, head, thighs and calves (for the walk)
        animator = new anim::Animator(animation, { "Bip001 Pelvis", "Bip001 Head",
                                                   "Bip001 L Thigh", "Bip001 R Thigh", "Bip001 L Calf", "Bip001 R Calf" });
        // His file has its own axes: turn his left / up / forward (from his skeleton) onto X / Y / Z.
        orient = glm::mat4(glm::transpose(glm::mat3(animator->left, animator->up, animator->forward)));
        // His size standing: every vertex moved by its bones, as the shader does.
        glm::vec3 lo(1e9f), hi(-1e9f);                                   // smallest / largest corner found so far
        for (const anim::Mesh& m : model->meshes)                        // every part of the model
            for (const anim::Vertex& v : m.vertices)                     // every vertex of it
            {
                glm::vec4 p(0.0f);                                       // the vertex after its bones move it
                for (int i = 0; i < anim::MAX_BONE_INFLUENCE; i++)       // each bone that moves this vertex
                    if (v.m_BoneIDs[i] >= 0 && v.m_BoneIDs[i] < anim::MAX_BONES)
                        p += animator->finalBoneMatrices[v.m_BoneIDs[i]] * glm::vec4(v.Position, 1.0f) * v.m_Weights[i];   // bone matrix x weight
                if (p.w == 0.0f) p = glm::vec4(v.Position, 1.0f);       // no bones: the vertex stays where it is
                glm::vec3 q = glm::vec3(orient * p);                     // into our axes
                lo = glm::min(lo, q); hi = glm::max(hi, q);              // grow the box around the model
            }
        glm::vec3 size = hi - lo;                                        // model size in file units
        scale = HEIGHT / size.y;                                         // scale so he is HEIGHT metres tall
        base = glm::vec3((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);   // bottom centre
        std::cout << "  doctor: size " << size.x << " x " << size.y << " x " << size.z
                  << " (file units), scaled to " << HEIGHT << " m tall" << std::endl;
    }

    // ---- WALK ANIMATION ----
    // Walk animation - STRIDE (bottom of this file) = metres per two steps; the leg swing
    // angles are legSwing / kneeBend in anim/Animator.h.
    // His file's animation (standing) always plays; walking adds a stride, one per STRIDE
    // metres walked, so his feet keep pace with the floor. He eases into and out of it.
    void animate(float dt)
    {
        if (!animator) return;                                                   // model not loaded
        float speed = glm::length(glm::vec2(velocity.x, velocity.z));            // how fast he moves now (m/s)
        walkPhase += speed * dt * 2.0f * 3.14159265f / STRIDE;                   // advance the stride: one full cycle per STRIDE metres
        // walk amount: eases towards 1 when walking at full speed, 0 when standing (8 = how fast)
        walkAmount = glm::mix(walkAmount, glm::min(1.0f, speed / moveSpeed), glm::min(1.0f, 8.0f * dt));
        animator->UpdateAnimation(dt, walkPhase, walkAmount);                    // compute this frame's bone matrices
    }

    // Place player: puts him somewhere, standing still (used when a scene starts).
    void place(glm::vec3 at, float yawDeg)
    {
        feet = at; yaw = yawDeg; pitch = 0.0f;                   // position and direction, looking straight ahead
        velocity = glm::vec3(0.0f); turnRate = pitchRate = 0.0f; // not moving or turning
    }

    // Forward direction: the direction he faces, flat on the floor (for walking).
    glm::vec3 forward() const { return glm::vec3(std::cos(glm::radians(yaw)), 0.0f, std::sin(glm::radians(yaw))); }
    // Look direction: the direction he looks, including up / down (for the first-person camera).
    glm::vec3 lookDir() const
    {
        return glm::normalize(glm::vec3(std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch)),   // x
                                        std::sin(glm::radians(pitch)),                                  // y (up / down)
                                        std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch))));  // z
    }
    // Eye position: where the first-person camera is.
    glm::vec3 eye() const { return feet + glm::vec3(0.0f, EYE, 0.0f); }

    // COLLISION: true if the feet may stand at (x, z) in this scene: inside its walls, not in
    // an inner wall (scene.canStand), not in furniture (scene.blocked).
    static bool canStand(const Scene& scene, float x, float z)
    {
        Bounds b = scene.bounds();   // the scene's outer limits
        return x >= b.minX && x <= b.maxX && z >= b.minZ && z <= b.maxZ && scene.canStand(x, z) && !scene.blocked(x, z);
    }

    // ---- MOVEMENT (called every frame) ----
    // Movement keys - the GLFW_KEY_... names below (held keys; one-press keys are in main.cpp).
    // `input` false = he stands still (an interaction is running).
    void update(GLFWwindow* window, const Scene& scene, float dt, bool input = true)
    {
        auto down = [&](int key) { return input && glfwGetKey(window, key) == GLFW_PRESS; };   // is this key held down?
        // Smoothness of turning (12) and of starting / stopping (10 below): bigger = snappier.
        const float blend = glm::min(1.0f, 12.0f * dt);   // how far to move towards the keys' value this frame
        // Turn keys: right arrow turns right, left arrow turns left
        float wantTurn = ((down(GLFW_KEY_RIGHT) ? 1.0f : 0.0f) - (down(GLFW_KEY_LEFT) ? 1.0f : 0.0f)) * turnSpeed;
        // Look keys: up arrow looks up, down arrow looks down
        float wantPitch = ((down(GLFW_KEY_UP) ? 1.0f : 0.0f) - (down(GLFW_KEY_DOWN) ? 1.0f : 0.0f)) * turnSpeed;
        turnRate = glm::mix(turnRate, wantTurn, blend);              // ease the turning speed towards the keys'
        pitchRate = glm::mix(pitchRate, wantPitch, blend);           // ease the look up/down speed
        yaw += turnRate * dt;                                        // turn
        pitch = glm::clamp(pitch + pitchRate * dt, -80.0f, 80.0f);   // How far up / down he can look (degrees)

        glm::vec3 fwd = forward();                                   // the way he faces
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));   // the way to his right
        glm::vec3 move(0.0f);                                        // movement direction from the keys
        if (down(GLFW_KEY_W) || (input && forceWalk)) move += fwd;   // W: forward
        if (down(GLFW_KEY_S)) move -= fwd;                           // S: back
        if (down(GLFW_KEY_D)) move += right;                         // D: right
        if (down(GLFW_KEY_A)) move -= right;                         // A: left
        // the velocity the keys ask for: moveSpeed in that direction (diagonals not faster)
        glm::vec3 want = glm::length(move) > 0.0f ? glm::normalize(move) * moveSpeed : glm::vec3(0.0f);
        velocity = glm::mix(velocity, want, glm::min(1.0f, 10.0f * dt));   // speed up / slow down smoothly (10 = how fast)
        if (glm::length(velocity) < 0.01f) { velocity = glm::vec3(0.0f); return; }   // practically stopped: stop

        // COLLISION: the step is tried in X and in Z separately, so he slides along walls.
        glm::vec3 step = velocity * dt;                              // this frame's step (metres)
        // Where he may step. If he is already somewhere he may not stand, he may still
        // step out, but never out of the scene: a door closed on him in its doorway, or the
        // racing wheelchair ran into him (then the walls still count).
        Bounds b = scene.bounds();                                   // the scene's outer limits
        auto inside = [&](float x, float z) { return x >= b.minX && x <= b.maxX && z >= b.minZ && z <= b.maxZ; };   // inside the scene?
        bool inWall = !scene.canStand(feet.x, feet.z);               // standing in a wall / doorway now?
        bool inFurniture = scene.blocked(feet.x, feet.z);            // standing in furniture now?
        auto mayStep = [&](float x, float z)                         // may his feet go to (x, z)?
        {
            if (inWall) return inside(x, z);                         // stuck in a wall: anywhere in the scene
            if (inFurniture) return inside(x, z) && scene.canStand(x, z);   // stuck in furniture: walls still count
            return canStand(scene, x, z);                            // normal: walls and furniture count
        };
        if (mayStep(feet.x + step.x, feet.z)) feet.x += step.x; else velocity.x = 0.0f;   // move in X, or stop in X
        if (mayStep(feet.x, feet.z + step.z)) feet.z += step.z; else velocity.z = 0.0f;   // move in Z, or stop in Z
    }

    // ---- DRAW PLAYER ----
    // model matrix = translate(feet) * rotate(facing) * scale * (bottom centre to the origin) * orient
    // Player size -> HEIGHT at the top;  which way the model faces -> modelYawFix (degrees).
    void draw(const Shader& shader) const
    {
        if (!model) return;                                                      // model not loaded
        glm::mat4 m = glm::translate(glm::mat4(1.0f), feet);                     // 4. move him to his position
        // The model faces +Z in its file; turn +Z onto the walking direction (yaw).
        m = glm::rotate(m, glm::radians(90.0f - yaw + modelYawFix), glm::vec3(0, 1, 0));   // 3. turn him to face yaw
        m = glm::scale(m, glm::vec3(scale));                                     // 2. scale file units to metres
        m = glm::translate(m, -base);                                            // 1. his bottom centre to the origin
        m = m * orient;                                                          // 0. the file's axes onto ours
        shader.setMat4("model", m);                                              // send the model matrix
        shader.setFloat("tintAmount", 0.0f);                                     // no colour tint
        // The bones' matrices this frame, for shaders/skinned.vert (it moves each vertex with its bones).
        for (int i = 0; i < anim::MAX_BONES; i++)
            shader.setMat4("finalBonesMatrices[" + std::to_string(i) + "]", animator->finalBoneMatrices[i]);
        model->Draw(shader);                                                     // draw every part of the model
    }

    bool forceWalk = false;     // screenshots: walk as if W is held
    float modelYawFix = 0.0f;   // Turn the model (degrees) if it faces the wrong way

private:
    glm::vec3 velocity{ 0.0f };               // velocity, m/s, blended towards the keys' direction
    float turnRate = 0.0f, pitchRate = 0.0f;  // turning speeds now, deg/s, blended
    anim::SkinnedModel* model = nullptr;      // the doctor model
    anim::Animation* animation = nullptr;     // its animation from the file
    anim::Animator* animator = nullptr;       // plays it (and the walk)
    glm::mat4 orient{ 1.0f };                 // turns the file's axes onto ours (left X, up Y, forward Z)
    float walkPhase = 0.0f;                   // where in the stride he is (radians, one stride per 2*pi)
    float walkAmount = 0.0f;                  // 0 = standing, 1 = walking fully (eases in and out)
    static constexpr float STRIDE = 1.4f;     // Walk animation - metres per two steps
    float scale = 1.0f;                       // file units -> metres (so he is HEIGHT tall)
    glm::vec3 base{ 0.0f };                   // the model's bottom centre in its file (moved to his feet)
};
