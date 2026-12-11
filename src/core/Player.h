#pragma once
// The player: a nurse that walks through the scene (Member A).
//
// Position = feet on the floor; yaw 0 looks along +X, -90 along -Z; pitch = looking up/down.
// W/S move along the facing direction, A/D sideways, arrows turn and look. Everything is
// multiplied by dt, so the speed is the same at any frame rate.
// Collision: the feet must stay inside scene->bounds() and on ground the scene allows
// (scene->canStand: Scene 1's inner walls and doorways), and out of the furniture
// (scene->blocked). X and Z are tried separately, so
// walking into a wall at an angle slides along it instead of stopping dead.
//
// Walk animation: the model file is one mesh in a T-pose with no skeleton, so the body
// parts are found by measuring it (see buildRig). Each vertex gets a weight for the left and
// right arm and leg, blended near the joints so the mesh bends instead of tearing. Every
// frame the arms are lowered at the shoulders and, while walking, arms and legs swing in
// opposite pairs; the vertices are moved on the CPU and sent to the GPU again.

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <vector>
#include <functional>
#include <glm/gtc/constants.hpp>
#include <iostream>
#include <string>

#include "Contract.h"
#include "render/Shader.h"
#include "scenes/scene1/lab4/model.h"   // the loader that can force a texture onto a model

class Player
{
public:
    glm::vec3 feet{ 0.0f };
    float yaw = 0.0f, pitch = 0.0f;   // degrees
    float moveSpeed = 2.2f;           // m/s, a brisk walk
    float turnSpeed = 90.0f;          // deg/s
    static constexpr float HEIGHT = 1.75f, EYE = 1.62f;

    // The nurse model. Its file names a broken texture path, so the texture is given here.
    void load(const std::string& dir)
    {
        model = new lab4::Model(dir + "/nurse.fbx", "nurse_diffuse.png");
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const lab4::Mesh& m : model->meshes)
            for (const lab4::Vertex& v : m.vertices) { lo = glm::min(lo, v.Position); hi = glm::max(hi, v.Position); }
        glm::vec3 size = hi - lo;
        scale = HEIGHT / size.y;
        base = glm::vec3((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);   // bottom centre
        std::cout << "  nurse: " << model->meshes.size() << " meshes, file size " << size.x << " x " << size.y
                  << " x " << size.z << ", scaled to " << HEIGHT << " m tall" << std::endl;
        buildRig(lo, hi);
        pose();
    }

    // Walk cycle: call every frame after update().
    // The legs move as fast as she does (one full stride, both feet, covers STRIDE metres), so
    // her feet do not slide. Turning on the spot makes her shuffle with small steps.
    void animate(float dt)
    {
        float speed = glm::length(velocity);
        float turning = std::abs(turnRate) / turnSpeed;   // 0..1
        float target = glm::max(speed / moveSpeed, 0.35f * turning);
        walk += (target - walk) * (1.0f - std::exp(-10.0f * dt));
        if (walk < 0.005f) walk = 0.0f;
        float cycles = glm::max(speed / STRIDE, 0.9f * turning);   // strides per second
        if (walk > 0.0f) phase += dt * 2.0f * glm::pi<float>() * cycles;
        else phase = 0.0f;
        if (walk > 0.0f || lastWalk > 0.0f) pose();
        lastWalk = walk;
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

    // `input` false = she stands still (an interaction is running).
    // Turning and walking speed up and slow down over about a fifth of a second instead of
    // starting and stopping dead.
    void update(GLFWwindow* window, const Scene& scene, float dt, bool input = true)
    {
        auto down = [&](int key) { return input && glfwGetKey(window, key) == GLFW_PRESS; };
        auto ease = [&](float& v, float want, float k) { v += (want - v) * (1.0f - std::exp(-k * dt)); };
        ease(turnRate, ((down(GLFW_KEY_RIGHT) ? 1.0f : 0.0f) - (down(GLFW_KEY_LEFT) ? 1.0f : 0.0f)) * turnSpeed, 12.0f);
        ease(pitchRate, ((down(GLFW_KEY_UP) ? 1.0f : 0.0f) - (down(GLFW_KEY_DOWN) ? 1.0f : 0.0f)) * turnSpeed, 12.0f);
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
        velocity += (want - velocity) * (1.0f - std::exp(-10.0f * dt));
        if (glm::length(velocity) < 0.01f) { velocity = glm::vec3(0.0f); return; }

        glm::vec3 step = velocity * dt;
        // Where she may step. If she is already somewhere she may not stand, she may still
        // step out, but never out of the scene: a door closed on her in its doorway, or the
        // racing wheelchair ran into her (then the walls still count).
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

    // model = translate(feet) * rotate(facing) * scale * (bottom centre to the origin)
    void draw(const Shader& shader) const
    {
        if (!model) return;
        glm::mat4 m = glm::translate(glm::mat4(1.0f), feet + glm::vec3(0.0f, -dip, 0.0f));
        // The model faces +Z in its file; turn +Z onto the walking direction (yaw).
        m = glm::rotate(m, glm::radians(90.0f - yaw + modelYawFix), glm::vec3(0, 1, 0));
        m = glm::rotate(m, glm::radians(4.0f * walk), glm::vec3(1, 0, 0));   // leans into the walk
        m = glm::scale(m, glm::vec3(scale));
        m = glm::translate(m, -base);
        shader.setMat4("model", m);
        shader.setFloat("tintAmount", 0.0f);
        model->Draw(const_cast<Shader&>(shader));
    }

    bool forceWalk = false;     // screenshots: walk as if W is held
    float modelYawFix = 0.0f;   // extra turn if the file's model does not face +Z

private:
    // ---- The rig: joints and per-vertex weights, in the model file's coordinates ----
    // Eight parts: upper arm, forearm, thigh and shin, each left and right.
    enum Part { UpperL, UpperR, ForeL, ForeR, ThighL, ThighR, ShinL, ShinR, PARTS };
    struct Weights { float w[PARTS]; };
    std::vector<std::vector<lab4::Vertex>> rest;   // per mesh: the T-pose as loaded
    std::vector<std::vector<Weights>> weights;     // per mesh, per vertex
    glm::vec3 shoulderL{ 0.0f }, shoulderR{ 0.0f }, elbowL{ 0.0f }, elbowR{ 0.0f };
    glm::vec3 hipL{ 0.0f }, hipR{ 0.0f }, kneeL{ 0.0f }, kneeR{ 0.0f };
    float legLength = 0.9f;      // hip to floor, metres (for the body bob)
    glm::vec3 velocity{ 0.0f };  // m/s, eased towards the keys' direction
    float turnRate = 0.0f, pitchRate = 0.0f;   // deg/s, eased
    float walk = 0.0f, lastWalk = 0.0f, phase = 0.0f;
    float dip = 0.0f;            // how far the body drops while the legs are apart
    static constexpr float STRIDE = 1.6f;      // metres per full walk cycle (two steps)

    static float smooth(float a, float b, float x) { float t = glm::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }

    // Body landmarks as fractions of her height (measured on this model: arms out at 0.81 of
    // her height, the shoulder joint 0.10 from the middle, the elbow 0.29, hips at 0.52, knees
    // at 0.28).
    void buildRig(glm::vec3 lo, glm::vec3 hi)
    {
        float H = hi.y - lo.y, cx = (lo.x + hi.x) * 0.5f, cz = (lo.z + hi.z) * 0.5f;
        auto y = [&](float f) { return lo.y + f * H; };
        shoulderL = glm::vec3(cx + 0.10f * H, y(0.81f), cz);
        shoulderR = glm::vec3(cx - 0.10f * H, y(0.81f), cz);
        elbowL = glm::vec3(cx + 0.29f * H, y(0.81f), cz);
        elbowR = glm::vec3(cx - 0.29f * H, y(0.81f), cz);
        hipL = glm::vec3(cx + 0.05f * H, y(0.52f), cz);
        hipR = glm::vec3(cx - 0.05f * H, y(0.52f), cz);
        kneeL = glm::vec3(cx + 0.05f * H, y(0.28f), cz);
        kneeR = glm::vec3(cx - 0.05f * H, y(0.28f), cz);
        legLength = 0.52f * HEIGHT;

        for (const lab4::Mesh& m : model->meshes)
        {
            rest.push_back(m.vertices);
            std::vector<int> legSide = splitLegs(m, cx, y(0.50f));
            std::vector<Weights> w;
            for (size_t vi = 0; vi < m.vertices.size(); vi++)
            {
                const lab4::Vertex& v = m.vertices[vi];
                float dx = v.Position.x - cx, ax = std::abs(dx);
                Weights k{};
                // Arms: out past the shoulder, at arm height (blend over the shoulder joint);
                // the forearm is the part past the elbow (blend over the elbow).
                float arm = smooth(0.080f * H, 0.130f * H, ax) * smooth(y(0.70f), y(0.74f), v.Position.y);
                float fore = smooth(0.27f * H, 0.31f * H, ax);
                int upper = dx > 0 ? UpperL : UpperR;
                k.w[upper] = arm * (1.0f - fore);
                k.w[upper + 2] = arm * fore;
                // Legs: below the hips (blend over the hip), split left/right; the shin is the
                // part below the knee (blend over the knee).
                float leg = smooth(y(0.55f), y(0.46f), v.Position.y);
                float side = legSide[vi] >= 0 ? (float)legSide[vi]                  // a leg piece: all one side
                                              : smooth(-0.012f * H, 0.012f * H, dx);   // pelvis: soft middle
                float shin = smooth(y(0.31f), y(0.25f), v.Position.y);
                k.w[ThighL] = leg * side * (1.0f - shin);
                k.w[ShinL] = leg * side * shin;
                k.w[ThighR] = leg * (1.0f - side) * (1.0f - shin);
                k.w[ShinR] = leg * (1.0f - side) * shin;
                w.push_back(k);
            }
            weights.push_back(w);
        }
    }

    // Below `cutY` the mesh falls apart into pieces that belong to one leg each. Joins the
    // triangles' corners (union-find) and gives every piece the side its middle is on:
    // 1 = left (+x), 0 = right (-x); -1 for vertices above cutY.
    static std::vector<int> splitLegs(const lab4::Mesh& m, float cx, float cutY)
    {
        size_t n = m.vertices.size();
        std::vector<int> parent(n);
        for (size_t i = 0; i < n; i++) parent[i] = (int)i;
        std::function<int(int)> find = [&](int i) { while (parent[i] != i) i = parent[i] = parent[parent[i]]; return i; };
        auto low = [&](unsigned idx) { return m.vertices[idx].Position.y < cutY; };
        for (size_t t = 0; t + 2 < m.indices.size(); t += 3)
        {
            unsigned a = m.indices[t], b = m.indices[t + 1], c = m.indices[t + 2];
            if (low(a) && low(b)) parent[find(a)] = find(b);
            if (low(b) && low(c)) parent[find(b)] = find(c);
            if (low(a) && low(c)) parent[find(a)] = find(c);
        }
        std::vector<double> sumX(n, 0.0);
        std::vector<int> count(n, 0);
        for (size_t i = 0; i < n; i++)
            if (m.vertices[i].Position.y < cutY) { int r = find((int)i); sumX[r] += m.vertices[i].Position.x - cx; count[r]++; }
        std::vector<int> side(n, -1);
        for (size_t i = 0; i < n; i++)
            if (m.vertices[i].Position.y < cutY) { int r = find((int)i); side[i] = sumX[r] > 0.0 ? 1 : 0; }
        return side;
    }

    // Moves every vertex: lowered arms, plus the walk cycle.
    // Angles: rx(+) swings a hanging limb backwards; the model faces +Z.
    void pose()
    {
        const float armDown = 72.0f;                 // from straight out to hanging by her side
        float s = std::sin(phase), c = std::cos(phase);
        float legL = 24.0f * s * walk, legR = -legL;   // + = backwards
        float armL = 18.0f * s * walk, armR = -armL;   // + = forwards (opposite to the leg on its side)
        // The knee bends while that leg swings forwards (its hip angle is falling), most in
        // the middle of the swing; a little bend always, so the legs are not stiff.
        float kneeBendL = walk * (6.0f + 40.0f * glm::max(0.0f, -c));
        float kneeBendR = walk * (6.0f + 40.0f * glm::max(0.0f, c));
        // Elbows: slightly bent at rest, more when that arm swings forwards.
        float elbowBendL = 12.0f + 22.0f * walk * glm::max(0.0f, s);
        float elbowBendR = 12.0f + 22.0f * walk * glm::max(0.0f, -s);
        // The legs apart lift the hips; drop the body so the standing foot stays on the floor.
        dip = legLength * (1.0f - std::cos(glm::radians(std::abs(legL))));

        auto joint = [](glm::vec3 pivot, const glm::mat4& r)
        {
            return glm::translate(glm::mat4(1.0f), pivot) * r * glm::translate(glm::mat4(1.0f), -pivot);
        };
        auto rx = [](float deg) { return glm::rotate(glm::mat4(1.0f), glm::radians(deg), glm::vec3(1, 0, 0)); };
        auto ry = [](float deg) { return glm::rotate(glm::mat4(1.0f), glm::radians(deg), glm::vec3(0, 1, 0)); };
        auto rz = [](float deg) { return glm::rotate(glm::mat4(1.0f), glm::radians(deg), glm::vec3(0, 0, 1)); };
        glm::mat4 M[PARTS];
        M[UpperL] = joint(shoulderL, rx(-armL) * rz(-armDown));    // +x arm: down = turn +X towards -Y
        M[UpperR] = joint(shoulderR, rx(-armR) * rz(armDown));
        M[ForeL] = M[UpperL] * joint(elbowL, ry(-elbowBendL));     // forearm turns towards +Z (her front)
        M[ForeR] = M[UpperR] * joint(elbowR, ry(elbowBendR));
        M[ThighL] = joint(hipL, rx(legL));
        M[ThighR] = joint(hipR, rx(legR));
        M[ShinL] = M[ThighL] * joint(kneeL, rx(kneeBendL));        // the foot swings back
        M[ShinR] = M[ThighR] * joint(kneeR, rx(kneeBendR));
        glm::mat3 N[PARTS];
        for (int k = 0; k < PARTS; k++) N[k] = glm::mat3(M[k]);

        for (size_t mi = 0; mi < model->meshes.size(); mi++)
        {
            lab4::Mesh& mesh = model->meshes[mi];
            for (size_t i = 0; i < mesh.vertices.size(); i++)
            {
                const lab4::Vertex& r = rest[mi][i];
                const Weights& w = weights[mi][i];
                float still = 1.0f;
                for (int k = 0; k < PARTS; k++) still -= w.w[k];
                glm::vec4 p0(r.Position, 1.0f);
                glm::vec3 p = r.Position * still, n = r.Normal * still;
                for (int k = 0; k < PARTS; k++)
                    if (w.w[k] > 0.0f) { p += w.w[k] * glm::vec3(M[k] * p0); n += w.w[k] * (N[k] * r.Normal); }
                mesh.vertices[i].Position = p;
                mesh.vertices[i].Normal = glm::length(n) > 1e-6f ? glm::normalize(n) : r.Normal;
            }
            mesh.uploadVertices();
        }
    }

    lab4::Model* model = nullptr;
    float scale = 1.0f;
    glm::vec3 base{ 0.0f };
};
