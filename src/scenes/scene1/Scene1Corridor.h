#pragma once
// Scene 1: a hospital corridor with two rooms off it (patient room, MRI room).
// Member B.
//
// Layout (metres, Y up, floor at y = 0, seen from above; -Z is "north"):
//
//   z = -5  +-------------+---------------+
//           | PATIENT     | MRI           |
//           |             |               |
//   z =  0  +----[door]---+----[door]-----+
//           |   CORRIDOR (lamps overhead)  |
//   z =  3  +------------------------------+
//         x = -10       -3.5          x = 3.5
//
// Interactions (Scene1Objects.h): wheelchair (translation), ceiling fan (rotation),
// heart monitor (colour), medical cart (rotation: rolls out, turns, rolls back). The two room doors open and
// close with E (toggleNearestDoor). Horror: lamps swing, fan races and lurches, monitor
// flashes like lightning, every door keeps slamming open and shut.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <vector>
#include <iostream>
#include <map>
#include <cmath>

#include "Contract.h"
#include "core/Footprint.h"
#include "render/Shader.h"
#include "render/Box.h"
#include "scenes/scene1/Scene1Objects.h"
// Scene 1 keeps the Lab 4 loader (in namespace lab4) for its per-model texture overrides
// and normal fixes; Member C's Model class is used by the Morgue.
#include "scenes/scene1/lab4/model.h"

#ifndef PROJECT_ROOT
#define PROJECT_ROOT "."
#endif

// A rectangle on the floor the player may stand in (x/z only).
struct WalkArea { float minX, maxX, minZ, maxZ; };

class Scene1Corridor : public Scene
{
    using Model = lab4::Model;
    using Mesh = lab4::Mesh;
    using Vertex = lab4::Vertex;

public:
    // ---- Room dimensions ----
    static constexpr float X_MIN = -10.0f, X_MAX = 3.5f;
    static constexpr float Z_BACK = -5.0f, Z_FRONT = 3.0f;   // back wall of the rooms, south wall of the corridor
    static constexpr float Z_CORRIDOR = 0.0f;                // wall between the rooms and the corridor
    static constexpr float HEIGHT = 3.0f;                    // ceiling
    static constexpr float WALL = 0.2f;                      // wall thickness
    static constexpr float DOOR_W = 1.2f, DOOR_H = 2.2f;
    static constexpr float ROOM_DIVIDERS[1] = { -3.5f };
    static constexpr float DOOR_X[2] = { -6.75f, 0.0f }; // centre of each doorway

    void load() override { load(std::string(PROJECT_ROOT) + "/assets/scene1"); }

    void load(const std::string& assetDir)
    {
        dir = assetDir;
        // place() returns a reference into `placed`; reserving stops the vector from
        // moving (and those references from dangling) as more models are added.
        placed.reserve(64);
        buildRoom();
        placeFurniture();
        placeDoors();
        placeLamps();
        buildWalkAreas();
        setUpObjects();
    }

    std::vector<Interactable*>& interactables() override { return objects; }

    // The whole building's inside. The walls between the rooms are not in it: use canStand().
    Bounds bounds() const override
    {
        return { X_MIN + 0.4f, X_MAX - 0.4f, Z_BACK + 0.4f, Z_FRONT - 0.4f };
    }

    void draw(Shader& lit) override { draw(lit, camPos.y < HEIGHT); }   // camera above the roof: no ceiling

    // Draws everything that uses the lit shader. The caller has already set the
    // camera, light and material uniforms.
    // showCeiling = false for the Top view (and Front/Side), so the camera can see in. It
    // also leaves out the walls above the tiles and the ceiling lamps (a cut-away view), so
    // the wall between the corridor and the rooms does not hide the rooms (Member A).
    void draw(Shader& lit, bool showCeiling)
    {
        lit.setFloat("tintAmount", 0.0f);
        glActiveTexture(GL_TEXTURE0);
        lit.setMat4("model", glm::mat4(1.0f));   // boxes are built in world coordinates

        glBindTexture(GL_TEXTURE_2D, floorTex);
        for (const Box& b : floorBoxes) b.draw();
        glBindTexture(GL_TEXTURE_2D, wallTex);        // lower half: tiles
        for (const Box& b : wallBoxes) b.draw();
        if (showCeiling)
        {
            glBindTexture(GL_TEXTURE_2D, upperWallTex);   // upper half: peeling off-white paint
            for (const Box& b : upperWallBoxes) b.draw();
            glBindTexture(GL_TEXTURE_2D, ceilingTex);
            for (const Box& b : ceilingBoxes) b.draw();
        }

        for (int i = 0; i < (int)placed.size(); i++)
        {
            Placed& p = placed[i];
            // Cut-away: leave out what hangs above the tiles (wall clocks, ceiling fan).
            glm::vec3 bottom(p.matrix * glm::vec4((p.lo.x + p.hi.x) * 0.5f, p.lo.y, (p.lo.z + p.hi.z) * 0.5f, 1.0f));
            if (!showCeiling && bottom.y > WALL_SPLIT) continue;
            glm::mat4 m = matrixOf(i);
            if (i == monitorIdx)
            {
                lit.setVec3("tint", monitor.tintColor);
                lit.setFloat("tintAmount", monitor.tintAmount);
            }
            lit.setMat4("model", m);
            p.model->Draw(lit);
            if (i == monitorIdx) lit.setFloat("tintAmount", 0.0f);
        }

        // Doors: each turns around its hinge (see doorMatrix()).
        for (const Door& d : doors)
        {
            lit.setMat4("model", doorMatrix(d));
            doorModel->Draw(lit);
        }

        // Ceiling lamps: each part has its own matrix (the stem is stretched).
        // The glass glows (full tint towards the light colour); the rest is lit normally.
        lit.setVec3("tint", LAMP_COLOR);
        for (const LampPart& part : lampParts)
        {
            if (!showCeiling) break;   // cut-away: no ceiling to hang from
            lit.setMat4("model", lampSwing[part.lamp] * part.matrix);
            lit.setFloat("tintAmount", part.glows ? 1.0f : 0.0f);
            part.mesh->Draw(lit);
        }
        lit.setFloat("tintAmount", 0.0f);
    }

    // The colour of the lamps' light: cool white, like hospital lighting. The lights use it too.
    static constexpr glm::vec3 LAMP_COLOR{ 0.95f, 0.98f, 1.0f };

    const std::vector<glm::vec3>& lampPositions() const { return lamps; }
    const std::vector<WalkArea>& walkAreas() const { return walk; }
    glm::vec3 spawnPoint() const override { return glm::vec3(-9.0f, 0.0f, 1.5f); }

    // Moonlight through the windows (dim, cold blue) and the row of ceiling lamps.
    SceneLights lights() const override
    {
        SceneLights l;
        l.dirDirection = glm::vec3(0.3f, -1.0f, 0.5f);
        l.dirColor = glm::vec3(0.20f, 0.24f, 0.40f);
        l.pointPos = lamps.empty() ? glm::vec3(0.0f, 2.0f, 0.0f) : lamps[0];
        if (lamps.size() > 1) l.morePointPos.assign(lamps.begin() + 1, lamps.end());
        l.pointColor = LAMP_COLOR;
        l.pointLinear = 0.14f; l.pointQuadratic = 0.07f;   // a longer building: reach about 30 m
        l.pointStrength = 0.65f;                           // several lamps add up, so each is softer
        return l;
    }

    // True if a point on the floor is inside a room or the corridor, or inside a doorway
    // whose door is open (a closed door blocks its doorway).
    bool canStand(float x, float z) const override
    {
        auto inside = [&](const WalkArea& a) { return x >= a.minX && x <= a.maxX && z >= a.minZ && z <= a.maxZ; };
        for (const WalkArea& a : walk)
            if (inside(a)) return true;
        for (size_t i = 0; i < doorways.size(); i++)
            if (doorOpenness((int)i) > 0.6f && inside(doorways[i])) return true;
        return false;
    }

    // Furniture: the player may not walk into any placed model (moving ones where they are now).
    bool blocked(float x, float z) const override
    {
        for (int i = 0; i < (int)placed.size(); i++)
        {
            const Placed& p = placed[i];
            if (footprint::blocks(matrixOf(i), p.lo, p.hi, x, z)) return true;
        }
        // The square around the circle the cart sweeps while it turns: she never stands where
        // it would hit her.
        glm::vec3 c = cart.centre + cart.outDir * cart.outDistance;
        footprint::FloorBox swing{ glm::vec2(c.x, c.z) - cart.swingRadius, glm::vec2(2.0f * cart.swingRadius) };
        return footprint::checkCollision(footprint::playerBox(x, z), swing);
    }

    // ---- Doors ----
    // Rooms are numbered like their doors: 0 = patient room, 1 = MRI room. -1 = corridor.
    int roomAt(glm::vec3 p) const
    {
        if (p.z > Z_CORRIDOR) return -1;
        return (p.x < ROOM_DIVIDERS[0]) ? 0 : 1;
    }

    // 0 = closed, 1 = fully open.
    float doorOpenness(int door) const
    {
        const Door& d = doors[door];
        return d.openAngleDeg != 0.0f ? glm::clamp(d.angleDeg / d.openAngleDeg, 0.0f, 1.0f) : 0.0f;
    }

    // E key (when no interactable is in reach): opens or closes the room door nearest to
    // `p`. Returns the door's index, or -1 if none is within `reach` metres.
    int toggleNearestDoor(glm::vec3 p, float reach = 2.0f)
    {
        int best = -1;
        float bestDist = reach;
        for (int i = 0; i < 2; i++)   // the two room doors
        {
            glm::vec3 to = p - glm::vec3(DOOR_X[i], p.y, Z_CORRIDOR);
            if (glm::length(to) < bestDist) { bestDist = glm::length(to); best = i; }
        }
        if (best >= 0)
        {
            Door& d = doors[best];
            d.targetDeg = (d.targetDeg == 0.0f) ? d.openAngleDeg : 0.0f;
        }
        return best;
    }

    void update(const FrameContext& f) override
    {
        camPos = f.camPos;

        float step = f.dt * 0.7f;   // horror fades in and out over ~1.5 s
        horrorWeight += glm::clamp((f.horror ? 1.0f : 0.0f) - horrorWeight, -step, step);

        // Room doors: towards the angle the player chose with E; in horror they slam open
        // and shut by themselves, then go back to the player's choice.
        for (int i = 0; i < 2; i++)
        {
            Door& d = doors[i];
            if (f.horror)
                d.angleDeg = slamDoor(d.angleDeg, d.openAngleDeg, 1.0f, f.time + 2.3f * i, f.dt, d.slamOpen, d.nextSlam);
            else
            {
                float diff = d.targetDeg - d.angleDeg, move = 150.0f * f.dt;   // degrees per second
                d.angleDeg = (std::abs(diff) <= move) ? d.targetDeg : d.angleDeg + (diff > 0 ? move : -move);
            }
        }

        // Lamps swing on their cables from the ceiling mount, each out of step with the others;
        // the light moves with the bulb.
        for (size_t i = 0; i < lampSwing.size(); i++)
        {
            float k = (float)i;
            float ax = horrorWeight * (16.0f * std::sin(f.time * 1.7f + k * 1.3f) + 6.0f * wobble(f.time * 2.0f + k * 7.0f));
            float az = horrorWeight * (11.0f * std::sin(f.time * 1.2f + k * 2.1f) + 6.0f * wobble(f.time * 2.3f + k * 3.0f));
            glm::mat4 m = glm::translate(glm::mat4(1.0f), lampPivot[i]);
            m = glm::rotate(m, glm::radians(ax), glm::vec3(1, 0, 0));
            m = glm::rotate(m, glm::radians(az), glm::vec3(0, 0, 1));
            lampSwing[i] = glm::translate(m, -lampPivot[i]);
            lamps[i] = glm::vec3(lampSwing[i] * glm::vec4(lampRest[i], 1.0f));
        }

        // Horror motion (each object skips it while its interaction runs).
        wheelchair.horror(f.horror, f.time, f.dt);
        fan.horror(f.horror, f.time, f.dt);
        monitor.horror(f.horror, f.time, f.dt);
        cart.horror(f.horror, f.time, f.dt);
    }

    // Where each looping sound comes from, and which room it is in.
    glm::vec3 heartMonitorSound() const { return heartMonitorPos; }
    glm::vec3 mriSound() const { return glm::vec3(MRI_X, 1.0f, MRI_Z); }

private:
    Wheelchair wheelchair;
    CeilingFan fan;
    HeartMonitor monitor;
    MedicalCart cart;
    std::vector<Interactable*> objects{ &wheelchair, &fan, &monitor, &cart };
    int wheelchairIdx = -1, fanIdx = -1, monitorIdx = -1;   // their entries in `placed`
    int cartIdx = -1, cartItemsEnd = -1;   // the cart, then what stands on it, up to (not incl.) cartItemsEnd

    // The model matrix of placed[i] right now, with any moving object's animation.
    glm::mat4 matrixOf(int i) const
    {
        glm::mat4 m = placed[i].matrix;
        if (i == wheelchairIdx) m = wheelchair.apply(m);
        if (i == fanIdx) m = fan.apply(m);
        if (i >= cartIdx && i < cartItemsEnd) m = cart.apply(m);
        return m;
    }
    glm::vec3 camPos{ 0.0f };

    // Range, viewing angle, camera pose and duration of each interaction.
    void setUpObjects()
    {
        const Placed& f = placed[fanIdx];
        float fanY = HEIGHT - f.size.y * 0.5f;

        wheelchair.position = { 2.2f, 0.5f, 1.5f };
        wheelchair.home = { 2.2f, 0.0f, 1.5f };
        wheelchair.runLength = 10.2f;   // to x = -8.0, short of the west wall
        wheelchair.range = 2.0f; wheelchair.maxAngleDeg = 35.0f;
        wheelchair.focusCamPos = { -2.0f, 1.7f, 2.5f }; wheelchair.focusCamTarget = { 1.0f, 0.4f, 1.5f };
        wheelchair.duration = 4.0f;

        fan.axisPoint = { -6.75f, fanY, -2.5f };
        fan.position = fan.axisPoint;
        fan.range = 3.0f; fan.maxAngleDeg = 60.0f;
        fan.focusCamPos = { -4.9f, 1.5f, -1.3f }; fan.focusCamTarget = fan.axisPoint;   // under the room lamp, so it is out of view
        fan.duration = 5.0f;

        monitor.position = heartMonitorPos;
        monitor.range = 1.8f; monitor.maxAngleDeg = 30.0f;
        monitor.focusCamPos = { -4.6f, 1.4f, -3.2f }; monitor.focusCamTarget = heartMonitorPos;
        monitor.duration = 4.0f;

        const Placed& c = placed[cartIdx];
        cart.centre = glm::vec3(c.matrix * glm::vec4((c.lo + c.hi) * 0.5f, 1.0f));
        cart.centre.y = 0.0f;
        cart.outDir = glm::vec3(1.0f, 0.0f, 0.0f);   // the cart stands against the west wall
        cart.swingRadius = 0.5f * std::sqrt(c.size.x * c.size.x + c.size.z * c.size.z);
        cart.outDistance = (X_MIN + WALL / 2.0f) + cart.swingRadius + 0.04f - cart.centre.x;   // just clear of the wall for the whole turn
        cart.position = cart.centre + glm::vec3(0.0f, 0.7f, 0.0f);
        cart.range = 2.0f; cart.maxAngleDeg = 35.0f;
        cart.focusCamPos = { -7.2f, 1.9f, -0.7f }; cart.focusCamTarget = cart.centre + glm::vec3(0.4f, 0.6f, 0.0f);
        cart.duration = 6.0f;
    }

    struct Placed { std::string name; Model* model; glm::mat4 matrix; glm::vec3 size; glm::vec3 lo, hi; };   // lo / hi: its box in the file

    std::string dir;
    std::vector<Box> floorBoxes, wallBoxes, upperWallBoxes, ceilingBoxes;
    std::vector<Placed> placed;
    std::vector<glm::vec3> lamps;            // where each lamp's light comes from (its bulb)
    Model* lampModel = nullptr;
    struct LampPart { Mesh* mesh; glm::mat4 matrix; bool glows; int lamp; };
    std::vector<glm::vec3> lampPivot, lampRest;   // per lamp: ceiling mount, bulb at rest
    std::vector<glm::mat4> lampSwing;            // per lamp: horror swing around the mount
    float horrorWeight = 0.0f;                   // 0 = normal, 1 = full horror
    std::vector<LampPart> lampParts;         // every part of every lamp, with its own matrix
    std::map<std::string, Model*> loaded;    // each file is loaded once, then reused

    // A door leaf that turns around a vertical hinge on one edge.
    // angleDeg 0 = closed in its doorway; it swings towards targetDeg (0 or openAngleDeg).
    struct Door { glm::vec3 hinge; float baseYawDeg; float angleDeg; float targetDeg; float openAngleDeg;
                  bool slamOpen = false; float nextSlam = 0.0f; };   // horror slamming state
    Model* doorModel = nullptr;
    std::vector<Door> doors;
    glm::vec3 doorScale{ 1.0f };       // fits the leaf to the doorway (DOOR_W x DOOR_H)
    glm::vec3 doorHingeLocal{ 0.0f };  // the hinge edge, in the model file's coordinates

    // model = translate(hinge) * rotate(yaw + angle) * scale * translate(-hinge in the file)
    // Moving the hinge to the origin first is what makes the leaf swing around its edge
    // instead of its middle.
    glm::mat4 doorMatrix(const Door& d) const
    {
        glm::mat4 m(1.0f);
        m = glm::translate(m, d.hinge);
        m = glm::rotate(m, glm::radians(d.baseYawDeg + d.angleDeg), glm::vec3(0, 1, 0));
        m = glm::scale(m, doorScale);
        m = glm::translate(m, -doorHingeLocal);
        return m;
    }
    std::vector<WalkArea> walk;        // corridor and rooms: always walkable
    std::vector<WalkArea> doorways;    // doorway i is walkable only while door i is open
    glm::vec3 heartMonitorPos{ 0.0f };
    static constexpr float MRI_X = 1.0f, MRI_Z = -2.7f;
    unsigned int floorTex = 0, wallTex = 0, upperWallTex = 0, ceilingTex = 0;

    // Walls are two-tone like an old hospital: tiles up to WALL_SPLIT, painted plaster above.
    // A wall piece that crosses the split becomes two boxes.
    static constexpr float WALL_SPLIT = 1.2f;

    void wall(float x0, float x1, float y0, float y1, float z0, float z1)
    {
        if (y0 < WALL_SPLIT)
            wallBoxes.emplace_back(glm::vec3(x0, y0, z0), glm::vec3(x1, glm::min(y1, WALL_SPLIT), z1), 1.0f);
        if (y1 > WALL_SPLIT)
            upperWallBoxes.emplace_back(glm::vec3(x0, glm::max(y0, WALL_SPLIT), z0), glm::vec3(x1, y1, z1), 2.0f);
    }

    void buildRoom()
    {
        floorTex   = lab4::TextureFromFile("textures/wall_tiles.jpg", dir);   // TODO: real floor texture
        wallTex    = lab4::TextureFromFile("textures/wall_tiles.jpg", dir);
        upperWallTex = lab4::TextureFromFile("textures/wall_plaster.jpg", dir);
        ceilingTex = lab4::TextureFromFile("textures/ceiling_tiles.png", dir);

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

        // Corridor wall with two doorways: solid pieces between the doors,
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

    // Loads a model (once per file), scales it so its longest side (or its height, if
    // byHeight) is realSize metres, stands its bottom centre at `pos`, then rotates it
    // (degrees, around its own base).
    // override: texture file (relative to the model's folder) for models whose file
    // names no texture; "" = use the model's own textures.
    Placed& place(const std::string& name, const std::string& file, const std::string& override,
                  float realSize, glm::vec3 pos, glm::vec3 rotationDeg = glm::vec3(0.0f),
                  bool byHeight = false, glm::vec3 stretch = glm::vec3(1.0f))
    {
        Model*& m = loaded[file];
        if (!m) m = new Model(dir + "/" + file, override);

        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const Mesh& mesh : m->meshes)
            for (const Vertex& v : mesh.vertices)
            {
                lo = glm::min(lo, v.Position);
                hi = glm::max(hi, v.Position);
            }
        glm::vec3 size = hi - lo;
        float longest = glm::max(size.x, glm::max(size.y, size.z));
        float measured = byHeight ? size.y : longest;
        float s = (measured > 0.0f) ? realSize / measured : 1.0f;
        glm::vec3 bottomCentre((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);

        // model = translate * rotate * scale * (move bottom centre to the origin)
        glm::mat4 mat(1.0f);
        mat = glm::translate(mat, pos);
        mat = glm::rotate(mat, glm::radians(rotationDeg.y), glm::vec3(0, 1, 0));
        mat = glm::rotate(mat, glm::radians(rotationDeg.x), glm::vec3(1, 0, 0));
        mat = glm::rotate(mat, glm::radians(rotationDeg.z), glm::vec3(0, 0, 1));
        mat = glm::scale(mat, glm::vec3(s) * stretch);   // stretch: extra non-uniform scale (e.g. a longer desk)
        mat = glm::translate(mat, -bottomCentre);

        glm::vec3 finalSize = size * s * stretch;
        placed.push_back({ name, m, mat, finalSize, lo, hi });
        std::cout << "  " << name << ": " << finalSize.x << " x " << finalSize.y << " x "
                  << finalSize.z << " m" << std::endl;
        return placed.back();
    }

    void placeFurniture()
    {
        std::cout << "Scene 1 models (width x height x depth, before rotation):" << std::endl;

        // ---- Patient room (x -10 .. -3.5) ----
        place("hospital bed",  "hospital_bed/hospital_bed.obj",      "",            2.1f,  { -6.75f, 0.0f, -3.6f }, { 0, 90, 0 });
        Placed& table = place("bedside table", "bedside_table/bedside_table.gltf", "", 0.75f, { -5.0f, 0.0f, -4.4f }, { 0, 0, 0 }, true);
        place("heart monitor", "heart_monitor/heart_monitor.fbx",    "",            0.7f,  { -5.0f, table.size.y, -4.4f });
        monitorIdx = (int)placed.size() - 1;
        heartMonitorPos = glm::vec3(-5.0f, table.size.y + 0.3f, -4.4f);   // its beeping comes from here
        place("IV stand",      "iv_stand/iv_stand.fbx",              "diffuse.jpg", 1.9f,  { -8.4f, 0.0f, -4.2f });
        place("wall clock",    "wall_clock/wall_clock.gltf",         "",            0.45f, { -6.75f, 2.2f, Z_BACK + WALL / 2.0f + 0.03f });   // above the bed
        place("visitor stool", "visitor_stool/visitor_stool.fbx",    "diffuse.png", 0.65f,  { -4.8f, 0.0f, -2.4f });
        Placed& fanModel = place("ceiling fan", "ceiling_fan/ceiling_fan.fbx", "diffuse.png", 1.3f, { -6.75f, 0.0f, -2.5f });
        fanModel.matrix = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, HEIGHT - fanModel.size.y, 0.0f)) * fanModel.matrix;
        fanIdx = (int)placed.size() - 1;

        // Medical cart against the west wall (turned so its long side runs along the
        // wall), with the med box, notepad and syringe on its top shelf.
        Placed& cartModel = place("medical cart", "medical_cart/medical_cart.fbx", "diffuse.jpg", 1.35f, { -9.55f, 0.0f, -1.7f }, { 0, 90, 0 });
        place("med box",       "med_box/med_box.fbx",                "diffuse.png", 0.4f,  { -9.55f, cartModel.size.y, -2.0f }, { 0, 90, 0 });
        place("notepad",       "notepad/notepad.fbx",                "diffuse.png", 0.3f,  { -9.55f, cartModel.size.y, -1.35f });
        place("syringe",       "syringe/syringe.fbx",                "diffuse.png", 0.15f, { -9.45f, cartModel.size.y, -1.65f });
        cartIdx = (int)placed.size() - 4;   // the cart and the three things on it
        cartItemsEnd = (int)placed.size();

        // ---- MRI room (x -3.5 .. 3.5) ----
        place("MRI machine",   "mri/mri.fbx",                        "",            3.3f,  { MRI_X, 0.0f, MRI_Z });

        // Operator's desk facing the machine, with two chairs behind it (between the desk
        // and the left wall), also facing the machine.
        // The desk download had no textures, so it uses the cart's metal texture recoloured brown.
        // 0.8 m tall like a real desk, then stretched 25% along its length so two chairs fit.
        Placed& desk = place("desk", "desk/desk.fbx",                "diffuse.jpg", 0.8f,  { -2.0f, 0.0f, -2.6f }, { 0, 180, 0 }, true, { 1.0f, 1.0f, 1.25f });
        // Two monitors on the desk's far edge, one in front of each chair, screens facing the
        // chairs (-X). A copy of the heart monitor whose screen texture shows scan images
        // instead of a heart rate. NOTE: still the same mesh as the patient room's monitor.
        for (float z : { -3.15f, -2.05f })
            place("desk monitor", "desk_monitor/desk_monitor.fbx",   "",            0.5f,  { -1.82f, desk.size.y, z }, { 0, -90, 0 });
        // NOTE: the same chair model twice; the project bans repeated models.
        place("office chair",  "office_chair/office_chair.obj",      "",            0.85f, { -2.85f, 0.0f, -3.15f }, { 0, 90, 0 }, true);
        place("office chair",  "office_chair/office_chair.obj",      "",            0.85f, { -2.85f, 0.0f, -2.05f }, { 0, 90, 0 }, true);
        // NOTE: the same clock model as the patient room's; the project bans repeated models.
        place("wall clock",    "wall_clock/wall_clock.gltf",         "",            0.45f, { 2.4f, 2.2f, Z_BACK + WALL / 2.0f + 0.03f });     // beside the machine

        // ---- Corridor ----
        place("wheelchair",    "wheelchair/wheelchair.gltf",         "textures/Wheel_Chair_diffuse.jpeg", 1.1f, { 2.2f, 0.0f, 1.5f }, { 0, 180, 0 });   // faces -X, down the corridor
        wheelchairIdx = (int)placed.size() - 1;
        // Rows of waiting chairs along the corridor's south wall, facing the doors.
        // NOTE: the same model twice; the project bans repeated models (see MEMBER_B_PLAN).
        for (float x : { -6.0f, -1.5f })
            place("waiting chairs", "waiting_chairs/waiting_chairs.fbx", "diffuse.png", 2.4f, { x, 0.0f, 2.45f }, { 0, 180, 0 });
        place("fire extinguisher", "fire_extinguisher/fire_extinguisher.gltf", "", 0.6f, { -9.6f, 0.0f, 2.6f });
    }

    void placeDoors()
    {
        // The model is a door leaf (with a small window) whose textures were made from the
        // scene's own textures, tinted to the model's colours (it came untextured).
        // NOTE: the same model 3 times; the project bans repeated models.
        doorModel = new Model(dir + "/door/door.gltf", "door_{material}.jpg", true);   // true: its normals are broken, rebuild them

        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const Mesh& mesh : doorModel->meshes)
            for (const Vertex& v : mesh.vertices) { lo = glm::min(lo, v.Position); hi = glm::max(hi, v.Position); }
        glm::vec3 size = hi - lo;

        // Leaf: 1 cm smaller than the doorway on each side; thickness scaled like the height.
        float sy = (DOOR_H - 0.01f) / size.y;
        float sx = (DOOR_W - 0.02f) / size.x;
        doorScale = glm::vec3(sx, sy, sy);
        // The hinge is the edge away from the handle (the +X edge in the file), at floor level.
        doorHingeLocal = glm::vec3(hi.x, lo.y, (lo.z + hi.z) * 0.5f);
        std::cout << "  door: " << size.x * sx << " x " << size.y * sy << " m, "
                  << size.z * sy << " m thick (with handles)" << std::endl;

        const float half = DOOR_W / 2.0f - 0.01f;
        // Rooms: hinge on the right-hand side of each doorway, seen from the corridor.
        // Turning by -90 swings the leaf into the room.
        doors.push_back({ { DOOR_X[0] + half, 0.0f, Z_CORRIDOR }, 0.0f,   0.0f,   0.0f, -95.0f });   // patient room: closed
        doors.push_back({ { DOOR_X[1] + half, 0.0f, Z_CORRIDOR }, 0.0f,   0.0f,   0.0f, -95.0f });   // MRI room: closed
    }

    void placeLamps()
    {
        // Industrial pendant lamps hanging from the ceiling: 4 down the corridor, one per
        // room (the patient room's is off to the side, the fan hangs in the middle).
        // At most 8: lit.frag's MAX_POINT_LIGHTS.
        // NOTE: the same model 6 times; the project bans repeated models (see MEMBER_B_PLAN).
        const glm::vec2 spots[] = {
            { -8.0f, 1.5f }, { -4.5f, 1.5f }, { -1.0f, 1.5f }, { 2.0f, 1.5f },   // corridor
            { -5.0f, -1.2f },   // patient room
            {  0.0f, -0.6f },   // MRI room (in front of the machine)
        };
        const float modelHeight = 0.7f;   // the lamp as modelled: ceiling mount to bottom of the glass
        const float hangHeight  = 1.0f;   // how far it hangs from the ceiling once the stem is longer
        const float stemThicken = 20.0f;  // the modelled cable is 1 mm wide; this makes it ~2.3 cm
        const float extra = hangHeight - modelHeight;

        lampModel = new Model(dir + "/ceiling_lamp/ceiling_lamp.fbx", "Industrial_Celling_Lamp_{material}_Diffuse.png");

        // Size of the whole lamp and of its stem (the "Cable" part), in the file's units.
        glm::vec3 lo(1e9f), hi(-1e9f), stemLo(1e9f), stemHi(-1e9f);
        for (const Mesh& mesh : lampModel->meshes)
            for (const Vertex& v : mesh.vertices)
            {
                lo = glm::min(lo, v.Position); hi = glm::max(hi, v.Position);
                if (partIs(mesh, "Cable")) { stemLo = glm::min(stemLo, v.Position); stemHi = glm::max(stemHi, v.Position); }
            }
        float s = modelHeight / (hi.y - lo.y);
        glm::vec3 bottomCentre((lo.x + hi.x) * 0.5f, lo.y, (lo.z + hi.z) * 0.5f);
        glm::vec3 stemAxis((stemLo.x + stemHi.x) * 0.5f, stemLo.y, (stemLo.z + stemHi.z) * 0.5f);   // bottom of the stem
        float stemLength = (stemHi.y - stemLo.y) * s;
        float stretch = (stemLength + extra) / stemLength;
        std::cout << "  ceiling lamp: hangs " << hangHeight << " m, shade "
                  << (hi.x - lo.x) * s << " m wide, stem " << stemLength + extra << " m" << std::endl;

        for (const glm::vec2& p : spots)
        {
            float bottomY = HEIGHT - hangHeight;

            // The lamp as modelled, with its bottom centre at (p, bottomY).
            glm::mat4 lamp(1.0f);
            lamp = glm::translate(lamp, glm::vec3(p.x, bottomY, p.y));
            lamp = glm::scale(lamp, glm::vec3(s));
            lamp = glm::translate(lamp, -bottomCentre);

            // Ceiling mount: moved up by `extra` so it still touches the ceiling.
            glm::mat4 mount = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, extra, 0.0f)) * lamp;

            // Stem: scaled around its own bottom centre (longer in Y, thicker in X and Z),
            // so it still starts at the shade and now reaches the ceiling.
            glm::mat4 stem = lamp;
            stem = glm::translate(stem, stemAxis);
            stem = glm::scale(stem, glm::vec3(stemThicken, stretch, stemThicken));
            stem = glm::translate(stem, -stemAxis);

            for (Mesh& mesh : lampModel->meshes)
            {
                glm::mat4 m = partIs(mesh, "Cable") ? stem : partIs(mesh, "Lamp_Holder_") ? mount : lamp;
                lampParts.push_back({ &mesh, m, partIs(mesh, "Glass"), (int)lamps.size() });
            }
            lamps.push_back(glm::vec3(p.x, bottomY + 0.05f, p.y));   // light comes from the bottom of the shade
            lampRest.push_back(lamps.back());
            lampPivot.push_back(glm::vec3(p.x, HEIGHT, p.y));
            lampSwing.push_back(glm::mat4(1.0f));
        }
    }

    // Lamp parts are recognised by their texture file name (named after their material).
    static bool partIs(const Mesh& mesh, const char* name)
    {
        return !mesh.textures.empty() && mesh.textures[0].path.find(name) != std::string::npos;
    }

    void buildWalkAreas()
    {
        // Keep the player's centre 0.4 m from wall centre lines (wall half-thickness
        // 0.1 m + 0.3 m for the player's body).
        const float m = 0.4f;
        walk.push_back({ X_MIN + m, X_MAX - m, Z_CORRIDOR + m, Z_FRONT - m });                   // corridor
        walk.push_back({ X_MIN + m, ROOM_DIVIDERS[0] - m, Z_BACK + m, Z_CORRIDOR - m });         // patient room
        walk.push_back({ ROOM_DIVIDERS[0] + m, X_MAX - m, Z_BACK + m, Z_CORRIDOR - m });         // MRI room
        for (float c : DOOR_X)   // doorways join the corridor to each room
            doorways.push_back({ c - DOOR_W / 2.0f + 0.3f, c + DOOR_W / 2.0f - 0.3f, Z_CORRIDOR - m - 0.1f, Z_CORRIDOR + m + 0.1f });
    }
};
