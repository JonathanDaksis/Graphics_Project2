#pragma once
// Scene 1: a hospital corridor with three rooms off it (patient room, supply room,
// doctor's office). Member B.
//
// Layout (metres, Y up, floor at y = 0, seen from above; -Z is "north"):
//
//   z = -5  +-------------+---------------+-------------+
//           | PATIENT     | SUPPLY        | OFFICE      |
//           |             |               |             |
//   z =  0  +----[door]---+----[door]-----+---[door]----+
//           |   CORRIDOR (lamps overhead)                |
//   z =  3  +--------------------------------------------+
//         x = -10       -3.5            3.5           x = 10
//
// Still to add: the patient-room door (interactive), the desk, the 4 interactions,
// horror motion. Until Contract.h exists this is a plain class, not a Scene subclass.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <vector>
#include <iostream>

#include "render/Shader.h"
#include "render/Box.h"
#include "lab4/model.h"   // stand-in for Member C's Model class

// A rectangle on the floor the player may stand in (x/z only).
struct WalkArea { float minX, maxX, minZ, maxZ; };

class Scene1Corridor
{
public:
    // ---- Room dimensions ----
    static constexpr float X_MIN = -10.0f, X_MAX = 10.0f;
    static constexpr float Z_BACK = -5.0f, Z_FRONT = 3.0f;   // back wall of the rooms, south wall of the corridor
    static constexpr float Z_CORRIDOR = 0.0f;                // wall between the rooms and the corridor
    static constexpr float HEIGHT = 3.0f;                    // ceiling
    static constexpr float WALL = 0.2f;                      // wall thickness
    static constexpr float DOOR_W = 1.2f, DOOR_H = 2.2f;
    static constexpr float ROOM_DIVIDERS[2] = { -3.5f, 3.5f };
    static constexpr float DOOR_X[3] = { -6.75f, 0.0f, 6.75f }; // centre of each doorway

    void load(const std::string& assetDir)
    {
        dir = assetDir;
        buildRoom();
        placeFurniture();
        placeLamps();
        buildWalkAreas();
    }

    // Draws everything that uses the lit shader. The caller has already set the
    // camera, light and material uniforms.
    // showCeiling = false for the Top view (and Front/Side), so the camera can see in.
    void draw(Shader& lit, bool showCeiling = true)
    {
        lit.setFloat("tintAmount", 0.0f);
        glActiveTexture(GL_TEXTURE0);
        lit.setMat4("model", glm::mat4(1.0f));   // boxes are built in world coordinates

        glBindTexture(GL_TEXTURE_2D, floorTex);
        for (const Box& b : floorBoxes) b.draw();
        glBindTexture(GL_TEXTURE_2D, wallTex);
        for (const Box& b : wallBoxes) b.draw();
        if (showCeiling)
        {
            glBindTexture(GL_TEXTURE_2D, ceilingTex);
            for (const Box& b : ceilingBoxes) b.draw();
        }

        for (Placed& p : placed)
        {
            lit.setMat4("model", p.matrix);
            p.model->Draw(lit);
        }
    }

    // Lamp panels glow, so they are drawn with the unlit shader (one colour).
    void drawLamps(Shader& unlit)
    {
        unlit.setMat4("model", glm::mat4(1.0f));
        unlit.setVec3("color", 1.0f, 0.97f, 0.85f);
        for (const Box& b : lampBoxes) b.draw();
    }

    const std::vector<glm::vec3>& lampPositions() const { return lamps; }
    const std::vector<WalkArea>& walkAreas() const { return walk; }
    glm::vec3 spawnPoint() const { return glm::vec3(-9.0f, 0.0f, 1.5f); }

    // True if a point on the floor is inside at least one walkable area.
    bool canStand(float x, float z) const
    {
        for (const WalkArea& a : walk)
            if (x >= a.minX && x <= a.maxX && z >= a.minZ && z <= a.maxZ) return true;
        return false;
    }

private:
    struct Placed { std::string name; Model* model; glm::mat4 matrix; glm::vec3 size; };

    std::string dir;
    std::vector<Box> floorBoxes, wallBoxes, ceilingBoxes, lampBoxes;
    std::vector<Placed> placed;
    std::vector<glm::vec3> lamps;
    std::vector<WalkArea> walk;
    unsigned int floorTex = 0, wallTex = 0, ceilingTex = 0;

    void wall(float x0, float x1, float y0, float y1, float z0, float z1)
    {
        wallBoxes.emplace_back(glm::vec3(x0, y0, z0), glm::vec3(x1, y1, z1), 1.0f);
    }

    void buildRoom()
    {
        floorTex   = TextureFromFile("textures/wall_tiles.jpg", dir);   // TODO: real floor texture
        wallTex    = TextureFromFile("textures/wall_tiles.jpg", dir);
        ceilingTex = TextureFromFile("textures/ceiling_tiles.png", dir);

        const float h = WALL / 2.0f;

        // Floor and ceiling: one slab each over the whole building.
        floorBoxes.emplace_back(glm::vec3(X_MIN, -0.1f, Z_BACK), glm::vec3(X_MAX, 0.0f, Z_FRONT), 1.5f);
        ceilingBoxes.emplace_back(glm::vec3(X_MIN, HEIGHT, Z_BACK), glm::vec3(X_MAX, HEIGHT + 0.1f, Z_FRONT), 1.2f);

        // Outer walls.
        wall(X_MIN, X_MAX, 0, HEIGHT, Z_BACK - h, Z_BACK + h);        // back of the rooms
        wall(X_MIN, X_MAX, 0, HEIGHT, Z_FRONT - h, Z_FRONT + h);      // corridor's south wall
        wall(X_MIN - h, X_MIN + h, 0, HEIGHT, Z_BACK, Z_FRONT);       // west end
        wall(X_MAX - h, X_MAX + h, 0, HEIGHT, Z_BACK, Z_FRONT);       // east end

        // Walls between the rooms.
        for (float x : ROOM_DIVIDERS)
            wall(x - h, x + h, 0, HEIGHT, Z_BACK, Z_CORRIDOR);

        // Corridor wall with three doorways: solid pieces between the doors,
        // plus a lintel above each doorway.
        float x = X_MIN;
        for (float c : DOOR_X)
        {
            float left = c - DOOR_W / 2.0f, right = c + DOOR_W / 2.0f;
            wall(x, left, 0, HEIGHT, Z_CORRIDOR - h, Z_CORRIDOR + h);
            wall(left, right, DOOR_H, HEIGHT, Z_CORRIDOR - h, Z_CORRIDOR + h);
            x = right;
        }
        wall(x, X_MAX, 0, HEIGHT, Z_CORRIDOR - h, Z_CORRIDOR + h);
    }

    // Loads a model, scales it so its longest side is realSize metres, stands its
    // bottom centre at `pos`, then rotates it (degrees, around its own base).
    // override: texture file (relative to the model's folder) for models whose file
    // names no texture; "" = use the model's own textures.
    Placed& place(const std::string& name, const std::string& file, const std::string& override,
                  float realSize, glm::vec3 pos, glm::vec3 rotationDeg = glm::vec3(0.0f))
    {
        Model* m = new Model(dir + "/" + file, override);

        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const Mesh& mesh : m->meshes)
            for (const Vertex& v : mesh.vertices)
            {
                lo = glm::min(lo, v.Position);
                hi = glm::max(hi, v.Position);
            }
        glm::vec3 size = hi - lo;
        float longest = glm::max(size.x, glm::max(size.y, size.z));
        float s = (longest > 0.0f) ? realSize / longest : 1.0f;
        glm::vec3 bottomCentre((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);

        // model = translate * rotate * scale * (move bottom centre to the origin)
        glm::mat4 mat(1.0f);
        mat = glm::translate(mat, pos);
        mat = glm::rotate(mat, glm::radians(rotationDeg.y), glm::vec3(0, 1, 0));
        mat = glm::rotate(mat, glm::radians(rotationDeg.x), glm::vec3(1, 0, 0));
        mat = glm::rotate(mat, glm::radians(rotationDeg.z), glm::vec3(0, 0, 1));
        mat = glm::scale(mat, glm::vec3(s));
        mat = glm::translate(mat, -bottomCentre);

        placed.push_back({ name, m, mat, size * s });
        std::cout << "  " << name << ": " << size.x * s << " x " << size.y * s << " x "
                  << size.z * s << " m" << std::endl;
        return placed.back();
    }

    void placeFurniture()
    {
        std::cout << "Scene 1 models (width x height x depth, before rotation):" << std::endl;

        // ---- Patient room (x -10 .. -3.5) ----
        place("hospital bed",  "hospital_bed/hospital_bed.obj",      "",            2.1f,  { -6.75f, 0.0f, -3.6f }, { 0, 90, 0 });
        Placed& table = place("bedside table", "bedside_table/bedside_table.gltf", "", 0.6f, { -5.0f, 0.0f, -4.5f });
        place("heart monitor", "heart_monitor/heart_monitor.fbx",    "",            0.45f, { -5.0f, table.size.y, -4.5f });
        place("IV stand",      "iv_stand/iv_stand.fbx",              "diffuse.jpg", 1.9f,  { -8.4f, 0.0f, -4.2f });
        place("visitor stool", "visitor_stool/visitor_stool.fbx",    "diffuse.png", 0.6f,  { -4.8f, 0.0f, -2.4f });
        Placed& fan = place("ceiling fan", "ceiling_fan/ceiling_fan.fbx", "diffuse.png", 1.2f, { -6.75f, 0.0f, -2.5f });
        fan.matrix = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, HEIGHT - fan.size.y, 0.0f)) * fan.matrix;

        // ---- Supply room (x -3.5 .. 3.5) ----
        Placed& cart = place("medical cart", "medical_cart/medical_cart.fbx", "diffuse.jpg", 1.0f, { -1.5f, 0.0f, -4.3f });
        place("med box",       "med_box/med_box.fbx",                "diffuse.png", 0.4f,  { -1.7f, cart.size.y, -4.3f });
        place("notepad",       "notepad/notepad.fbx",                "diffuse.png", 0.3f,  { -1.2f, cart.size.y, -4.2f });
        place("syringe",       "syringe/syringe.fbx",                "diffuse.png", 0.15f, { -1.3f, cart.size.y, -4.45f });

        // ---- Doctor's office (x 3.5 .. 10) ----
        place("office chair",  "office_chair/office_chair.obj",      "",            1.0f,  { 6.75f, 0.0f, -3.0f });
        place("wall clock",    "wall_clock/wall_clock.gltf",         "",            0.35f, { 6.75f, 2.2f, Z_BACK + WALL / 2.0f + 0.03f });

        // ---- Corridor ----
        place("wheelchair",    "wheelchair/wheelchair.gltf",         "textures/Wheel_Chair_diffuse.jpeg", 1.0f, { 3.0f, 0.0f, 1.5f }, { 0, 90, 0 });
        place("waiting chairs","waiting_chairs/waiting_chairs.fbx",  "diffuse.png", 1.8f,  { -2.0f, 0.0f, 2.55f }, { 0, 180, 0 });
        place("fire extinguisher", "fire_extinguisher/fire_extinguisher.gltf", "", 0.6f, { -9.6f, 0.0f, 2.6f });
    }

    void placeLamps()
    {
        // Corridor: 4 lamps down the middle. Rooms: one each (patient room's is off to
        // the side, the fan hangs in the middle).
        lamps = {
            { -7.5f, HEIGHT - 0.1f, 1.5f }, { -2.5f, HEIGHT - 0.1f, 1.5f },
            {  2.5f, HEIGHT - 0.1f, 1.5f }, {  7.5f, HEIGHT - 0.1f, 1.5f },
            { -4.8f, HEIGHT - 0.1f, -2.5f }, { 0.0f, HEIGHT - 0.1f, -2.5f }, { 6.75f, HEIGHT - 0.1f, -2.5f },
        };
        // A glowing panel under each lamp, 1.2 m x 0.3 m (a fluorescent fixture).
        for (const glm::vec3& p : lamps)
            lampBoxes.emplace_back(p + glm::vec3(-0.6f, -0.04f, -0.15f), p + glm::vec3(0.6f, 0.1f, 0.15f), 1.0f);
    }

    void buildWalkAreas()
    {
        // Keep the player's centre 0.4 m from wall centre lines (wall half-thickness
        // 0.1 m + 0.3 m for the player's body).
        const float m = 0.4f;
        walk.push_back({ X_MIN + m, X_MAX - m, Z_CORRIDOR + m, Z_FRONT - m });                   // corridor
        walk.push_back({ X_MIN + m, ROOM_DIVIDERS[0] - m, Z_BACK + m, Z_CORRIDOR - m });         // patient room
        walk.push_back({ ROOM_DIVIDERS[0] + m, ROOM_DIVIDERS[1] - m, Z_BACK + m, Z_CORRIDOR - m }); // supply room
        walk.push_back({ ROOM_DIVIDERS[1] + m, X_MAX - m, Z_BACK + m, Z_CORRIDOR - m });         // office
        for (float c : DOOR_X)   // doorways join the corridor to each room
            walk.push_back({ c - DOOR_W / 2.0f + 0.3f, c + DOOR_W / 2.0f - 0.3f, Z_CORRIDOR - m - 0.1f, Z_CORRIDOR + m + 0.1f });
    }
};
