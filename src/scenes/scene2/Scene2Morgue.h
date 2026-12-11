#pragma once
// Scene 2: the Morgue, a cold tiled basement room (Member C).
//
// Layout (metres, Y up, floor at y = 0, seen from above; -Z is "north", the door is south):
//
//   z = -3.5  +--------------------------------------+
//             | fridge          shelf                 |
//             | (built into     table + body,    cart | sink
//             |  the wall)      lamp over its         |
//             |                 head end              |
//             | gurney                       cleaning |
//   z =  3.5  +------[door]----- X-ray viewer -------+
//           x = -4.5                               x = 4.5
//
// Spawn just inside the door, (-0.9, 0, 2.7), facing -Z: the autopsy table straight ahead,
// the cold store on the left.

#include "Contract.h"
#include "render/Box.h"
#include "model/Model.h"
#include "scenes/scene2/MorgueObjects.h"

#include <glm/glm.hpp>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Shader;

class Scene2Morgue : public Scene {
public:
    // ---- Room size ----
    static constexpr float X_MIN = -4.5f, X_MAX = 4.5f;
    static constexpr float Z_MIN = -3.5f, Z_MAX = 3.5f;
    static constexpr float HEIGHT = 3.0f;   // ceiling
    static constexpr float WALL = 0.2f;     // wall thickness (centred on the lines above)
    static constexpr float TABLE_X = 0.6f, TABLE_Z = -0.9f;   // autopsy table centre
    static constexpr float DOOR_X = -0.9f;                     // door centre, in the south wall

    // Pale green fluorescent light, used for the lamp's light and its glowing bulb.
    static constexpr glm::vec3 LAMP_COLOR{ 0.70f, 1.0f, 0.78f };

    Scene2Morgue() = default;
    // interactables() hands out pointers to this object's members, so a copy would point
    // into the original. Not copyable: keep the scene where it was created (e.g. new / unique_ptr).
    Scene2Morgue(const Scene2Morgue&) = delete;
    Scene2Morgue& operator=(const Scene2Morgue&) = delete;

    void load() override;
    void update(const FrameContext& f) override;
    void draw(Shader& s) override;
    Bounds bounds() const override;
    bool blocked(float x, float z) const override;   // furniture (Member A)
    glm::vec3 spawnPoint() const override { return glm::vec3(DOOR_X, 0.0f, Z_MAX - 0.8f); }
    SceneLights lights() const override;
    std::vector<Interactable*>& interactables() override { return objects; }
    // Where the fridge's sounds come from (the middle of the drawn unit). Member B, for Scene2Sounds.
    glm::vec3 fridgeSoundPos() const { return glm::vec3(fridgeMatrix * glm::vec4((unitMin + unitMax) * 0.5f, 1.0f)); }

private:
    struct Placed { Model* model; glm::mat4 matrix; };

    std::map<std::string, std::unique_ptr<Model>> models;   // each file loaded once
    std::vector<Placed> placed;                             // the static models

    // Room surfaces, one list per wall so a wall can be hidden when the camera is
    // outside it (the Top / Front / Side views look in from outside the room).
    std::vector<Box> floorBoxes, ceilingBoxes;
    std::vector<Box> wallNorth, wallSouth, wallWest, wallEast;
    std::vector<Box> builtInBoxes;          // the wall around the fridge (side, and above it)
    float tableTop = 0.9f;                  // height of the autopsy table's top, metres
    unsigned int floorTex = 0, wallTex = 0;
    // The door (south wall): built from boxes like the walls, one list per texture.
    std::vector<Box> doorLeaf, doorFrame, doorPlates, doorGlass;
    unsigned int doorLeafTex = 0, doorFrameTex = 0, doorPlateTex = 0, doorGlassTex = 0;
    glm::vec3 camPos{ 0.0f, 1.7f, 4.0f };   // last camera position, from update()

    // The interactive objects and the models they draw.
    MorgueDrawer drawer;
    MorgueBody body;
    MorgueLamp lamp;
    MorgueXray xray;
    std::vector<Interactable*> objects;
    Model* fridge = nullptr;
    Model* bodyModel = nullptr;
    Model* lampModel = nullptr;
    Model* xrayModel = nullptr;
    std::string drawerDoor, drawerTray;   // mesh names of the interactive fridge cell
    glm::mat4 fridgeMatrix{ 1.0f };
    float fridgeFront = X_MIN, fridgeSouth = Z_MIN;   // the unit's front (x) and south end (z), for blocked()
    glm::vec3 unitMin{ 0.0f }, unitMax{ 0.0f };   // the drawn fridge unit, in the file's coordinates
    glm::mat4 xrayMatrix{ 1.0f };

    Model* loadModel(const std::string& file);
    // Loads (once) and places a model: scaled so its height (or its longest side, if
    // byLength) is `size` metres, its bottom centre at `pos`, turned yawDeg around Y.
    // stretch: extra non-uniform scale after fitting. Returns the matrix.
    glm::mat4 place(const std::string& file, float size, glm::vec3 pos, float yawDeg = 0.0f,
                    bool byLength = false, glm::vec3 stretch = glm::vec3(1.0f), bool isStatic = true);

    void buildRoom();
    void buildDoor();
    void placeFurniture();
    void setUpFridge();
    void setUpInteractions();
    bool drawFridgePart(const Mesh& mesh) const;   // only one of the file's two units
};
