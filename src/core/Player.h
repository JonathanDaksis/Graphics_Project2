#pragma once
// The player: a doctor who walks through the scene (Member A).
//
// Position = feet on the floor; yaw 0 looks along +X, -90 along -Z; pitch = looking up/down
// (the same yaw / pitch -> direction formula as the labs' camera). W/S move along the facing
// direction, A/D sideways, arrows turn and look. Everything is multiplied by dt, so the speed
// is the same at any frame rate. Speed and turning blend towards the keys' values with
// glm::mix, so he does not start and stop dead.
// Collision: the feet must stay inside scene->bounds() and on ground the scene allows
// (scene->canStand: Scene 1's inner walls and doorways), and out of the furniture
// (scene->blocked). X and Z are tried separately, so walking into a wall at an angle slides
// along it instead of stopping dead.
//
// The model ("Doctor 3d" by torreact6, Sketchfab) has a skeleton and a standing animation;
// it is loaded and played as in learnopengl's Skeletal Animation chapter (anim/SkinnedModel.h,
// anim/Animator.h) and drawn with shaders/skinned.vert. Walking swings his legs on top of
// that animation.
// The model is drawn with one model matrix: translate(feet) * rotate(facing) * scale.

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <iostream>
#include <string>

#include "Contract.h"
#include "render/Shader.h"
#include "anim/SkinnedModel.h"
#include "anim/Animator.h"

class Player
{
public:
    glm::vec3 feet{ 0.0f };
    float yaw = 0.0f, pitch = 0.0f;   // degrees
    float moveSpeed = 2.2f;           // m/s, a brisk walk
    float turnSpeed = 90.0f;          // deg/s
    static constexpr float HEIGHT = 1.75f, EYE = 1.62f;

    // The doctor: his file names no textures, so they are given by material.
    void load(const std::string& dir)
    {
        const std::string file = dir + "/Doctor.fbx";
        model = new anim::SkinnedModel(file, { { "Material #4", "Doc-D-1024.png" }, { "Material #3", "Doc-head-D-512.png" } });
        animation = new anim::Animation(file, model);
        animator = new anim::Animator(animation, { "Bip001 Pelvis", "Bip001 Head",
                                                   "Bip001 L Thigh", "Bip001 R Thigh", "Bip001 L Calf", "Bip001 R Calf" });
        // His file has its own axes: turn his left / up / forward (from his skeleton) onto X / Y / Z.
        orient = glm::mat4(glm::transpose(glm::mat3(animator->left, animator->up, animator->forward)));
        // His size standing: every vertex moved by its bones, as the shader does.
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const anim::Mesh& m : model->meshes)
            for (const anim::Vertex& v : m.vertices)
            {
                glm::vec4 p(0.0f);
                for (int i = 0; i < anim::MAX_BONE_INFLUENCE; i++)
                    if (v.m_BoneIDs[i] >= 0 && v.m_BoneIDs[i] < anim::MAX_BONES)
                        p += animator->finalBoneMatrices[v.m_BoneIDs[i]] * glm::vec4(v.Position, 1.0f) * v.m_Weights[i];
                if (p.w == 0.0f) p = glm::vec4(v.Position, 1.0f);
                glm::vec3 q = glm::vec3(orient * p);
                lo = glm::min(lo, q); hi = glm::max(hi, q);
            }
        glm::vec3 size = hi - lo;
        scale = HEIGHT / size.y;
        base = glm::vec3((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);   // bottom centre
        std::cout << "  doctor: size " << size.x << " x " << size.y << " x " << size.z
                  << " (file units), scaled to " << HEIGHT << " m tall" << std::endl;
    }

    // His file's animation (standing) always plays; walking adds a stride, one per STRIDE
    // metres walked, so his feet keep pace with the floor. He eases into and out of it.
    void animate(float dt)
    {
        if (!animator) return;
        float speed = glm::length(glm::vec2(velocity.x, velocity.z));
        walkPhase += speed * dt * 2.0f * 3.14159265f / STRIDE;
        walkAmount = glm::mix(walkAmount, glm::min(1.0f, speed / moveSpeed), glm::min(1.0f, 8.0f * dt));
        animator->UpdateAnimation(dt, walkPhase, walkAmount);
    }

    void place(glm::vec3 at, float yawDeg)
    {
        feet = at; yaw = yawDeg; pitch = 0.0f;
        velocity = glm::vec3(0.0f); turnRate = pitchRate = 0.0f;
    }

    glm::vec3 forward() const { return glm::vec3(std::cos(glm::radians(yaw)), 0.0f, std::sin(glm::radians(yaw))); }
    glm::vec3 lookDir() const
    {
        return glm::normalize(glm::vec3(std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch)),
                                        std::sin(glm::radians(pitch)),
                                        std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch))));
    }
    glm::vec3 eye() const { return feet + glm::vec3(0.0f, EYE, 0.0f); }

    // True if the feet may stand at (x, z) in this scene: inside it and not in furniture.
    static bool canStand(const Scene& scene, float x, float z)
    {
        Bounds b = scene.bounds();
        return x >= b.minX && x <= b.maxX && z >= b.minZ && z <= b.maxZ && scene.canStand(x, z) && !scene.blocked(x, z);
    }

    // `input` false = he stands still (an interaction is running).
    void update(GLFWwindow* window, const Scene& scene, float dt, bool input = true)
    {
        auto down = [&](int key) { return input && glfwGetKey(window, key) == GLFW_PRESS; };
        const float blend = glm::min(1.0f, 12.0f * dt);   // how far to move towards the keys' value this frame
        float wantTurn = ((down(GLFW_KEY_RIGHT) ? 1.0f : 0.0f) - (down(GLFW_KEY_LEFT) ? 1.0f : 0.0f)) * turnSpeed;
        float wantPitch = ((down(GLFW_KEY_UP) ? 1.0f : 0.0f) - (down(GLFW_KEY_DOWN) ? 1.0f : 0.0f)) * turnSpeed;
        turnRate = glm::mix(turnRate, wantTurn, blend);
        pitchRate = glm::mix(pitchRate, wantPitch, blend);
        yaw += turnRate * dt;
        pitch = glm::clamp(pitch + pitchRate * dt, -80.0f, 80.0f);

        glm::vec3 fwd = forward();
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
        glm::vec3 move(0.0f);
        if (down(GLFW_KEY_W) || (input && forceWalk)) move += fwd;
        if (down(GLFW_KEY_S)) move -= fwd;
        if (down(GLFW_KEY_D)) move += right;
        if (down(GLFW_KEY_A)) move -= right;
        glm::vec3 want = glm::length(move) > 0.0f ? glm::normalize(move) * moveSpeed : glm::vec3(0.0f);
        velocity = glm::mix(velocity, want, glm::min(1.0f, 10.0f * dt));
        if (glm::length(velocity) < 0.01f) { velocity = glm::vec3(0.0f); return; }

        glm::vec3 step = velocity * dt;
        // Where he may step. If he is already somewhere he may not stand, he may still
        // step out, but never out of the scene: a door closed on him in its doorway, or the
        // racing wheelchair ran into him (then the walls still count).
        Bounds b = scene.bounds();
        auto inside = [&](float x, float z) { return x >= b.minX && x <= b.maxX && z >= b.minZ && z <= b.maxZ; };
        bool inWall = !scene.canStand(feet.x, feet.z);
        bool inFurniture = scene.blocked(feet.x, feet.z);
        auto mayStep = [&](float x, float z)
        {
            if (inWall) return inside(x, z);
            if (inFurniture) return inside(x, z) && scene.canStand(x, z);
            return canStand(scene, x, z);
        };
        if (mayStep(feet.x + step.x, feet.z)) feet.x += step.x; else velocity.x = 0.0f;
        if (mayStep(feet.x, feet.z + step.z)) feet.z += step.z; else velocity.z = 0.0f;
    }

    // model = translate(feet) * rotate(facing) * scale * (bottom centre to the origin) * orient
    void draw(const Shader& shader) const
    {
        if (!model) return;
        glm::mat4 m = glm::translate(glm::mat4(1.0f), feet);
        // The model faces +Z in its file; turn +Z onto the walking direction (yaw).
        m = glm::rotate(m, glm::radians(90.0f - yaw + modelYawFix), glm::vec3(0, 1, 0));
        m = glm::scale(m, glm::vec3(scale));
        m = glm::translate(m, -base);
        m = m * orient;
        shader.setMat4("model", m);
        shader.setFloat("tintAmount", 0.0f);
        for (int i = 0; i < anim::MAX_BONES; i++)
            shader.setMat4("finalBonesMatrices[" + std::to_string(i) + "]", animator->finalBoneMatrices[i]);
        model->Draw(shader);
    }

    bool forceWalk = false;     // screenshots: walk as if W is held
    float modelYawFix = 0.0f;   // extra turn if the file's model does not face +Z

private:
    glm::vec3 velocity{ 0.0f };               // m/s, blended towards the keys' direction
    float turnRate = 0.0f, pitchRate = 0.0f;  // deg/s, blended
    anim::SkinnedModel* model = nullptr;
    anim::Animation* animation = nullptr;
    anim::Animator* animator = nullptr;
    glm::mat4 orient{ 1.0f };
    float walkPhase = 0.0f, walkAmount = 0.0f;
    static constexpr float STRIDE = 1.4f;   // metres per two steps
    float scale = 1.0f;
    glm::vec3 base{ 0.0f };
};
