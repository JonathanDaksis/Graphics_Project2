#pragma once
// scenes/scene2/Scene2Morgue.h - Scene 2: the Morgue (Member C). Code: Scene2Morgue.cpp.
// Object animations: MorgueObjects.h. Sounds: Scene2Sounds.h.

#include "Contract.h"                        // Scene, Interactable, SceneLights
#include "render/Box.h"                      // floor / wall / ceiling boxes
#include "model/Model.h"                     // Model (Member C's loader)
#include "scenes/scene2/MorgueObjects.h"     // the 4 interactive objects

#include <glm/glm.hpp>
#include <map>                               // std::map (each model file loaded once)
#include <memory>                            // std::unique_ptr
#include <string>
#include <vector>

class Shader;   // render/Shader.h

class Scene2Morgue : public Scene {
public:
    // ---- SCENE 2 ROOM SIZE (metres) ----
    static constexpr float X_MIN = -4.5f, X_MAX = 4.5f;      // west wall and east wall
    static constexpr float Z_MIN = -3.5f, Z_MAX = 3.5f;      // north wall and south wall
    static constexpr float HEIGHT = 3.0f;   // ceiling height
    static constexpr float WALL = 0.2f;     // wall thickness (centred on the lines above)
    static constexpr float TABLE_X = 0.6f, TABLE_Z = -0.9f;   // autopsy table centre
    static constexpr float DOOR_X = -0.9f;                     // door centre, in the south wall

    // MORGUE LAMP COLOUR (R, G, B, 0..1): pale green fluorescent light, used for the lamp's light
    // and its glowing bulb.
    static constexpr glm::vec3 LAMP_COLOR{ 0.70f, 1.0f, 0.78f };

    Scene2Morgue() = default;
    // interactables() hands out pointers to this object's members, so a copy would point
    // into the original. Not copyable: keep the scene where it was created (e.g. new / unique_ptr).
    Scene2Morgue(const Scene2Morgue&) = delete;
    Scene2Morgue& operator=(const Scene2Morgue&) = delete;

    void load() override;                              // build the room, load every model (once at start)
    void update(const FrameContext& f) override;       // every frame: horror motion
    void draw(Shader& s) override;                     // every frame: draw everything
    Bounds bounds() const override;                    // where the player may go (inside the walls)
    bool blocked(float x, float z) const override;   // furniture collision (Member A)
    // SCENE 2 SPAWN POINT: where the player starts, just inside the door. (The direction he faces is spawnYaw in main.cpp.)
    glm::vec3 spawnPoint() const override { return glm::vec3(DOOR_X, 0.0f, Z_MAX - 0.8f); }
    SceneLights lights() const override;               // the moonlight and the lamp
    std::vector<Interactable*>& interactables() override { return objects; }   // the E objects
    // Where the fridge's sounds come from (the middle of the drawn unit). Member B, for Scene2Sounds.
    glm::vec3 fridgeSoundPos() const { return glm::vec3(fridgeMatrix * glm::vec4((unitMin + unitMax) * 0.5f, 1.0f)); }

private:
    struct Placed { Model* model; glm::mat4 matrix; };      // a static model and its model matrix

    std::map<std::string, std::unique_ptr<Model>> models;   // each file loaded once
    std::vector<Placed> placed;                             // the static models

    // Room surfaces, one list per wall so a wall can be hidden when the camera is
    // outside it (the Top / Front / Side views look in from outside the room).
    std::vector<Box> floorBoxes, ceilingBoxes;              // floor and ceiling
    std::vector<Box> wallNorth, wallSouth, wallWest, wallEast;   // the four walls
    std::vector<Box> builtInBoxes;          // the wall around the fridge (side, and above it)
    float tableTop = 0.9f;                  // height of the autopsy table's top, metres
    unsigned int floorTex = 0, wallTex = 0;  // texture ids (buildRoom)
    // The door (south wall): built from boxes like the walls, one list per texture.
    std::vector<Box> doorLeaf, doorFrame, doorPlates, doorGlass;
    unsigned int doorLeafTex = 0, doorFrameTex = 0, doorPlateTex = 0, doorGlassTex = 0;   // door texture ids
    glm::vec3 camPos{ 0.0f, 1.7f, 4.0f };   // last camera position, from update()

    // The interactive objects and the models they draw.
    MorgueDrawer drawer;                    // body drawer (fridge cell)
    MorgueBody body;                        // covered body
    MorgueLamp lamp;                        // surgical lamp
    MorgueXray xray;                        // X-ray viewer
    std::vector<Interactable*> objects;     // the list E searches
    Model* fridge = nullptr;                // fridge model
    Model* bodyModel = nullptr;             // covered body model
    Model* lampModel = nullptr;             // hanging lamp model
    Model* xrayModel = nullptr;             // X-ray viewer model
    std::string drawerDoor, drawerTray;   // mesh names of the interactive fridge cell
    glm::mat4 fridgeMatrix{ 1.0f };          // the fridge unit's model matrix
    float fridgeFront = X_MIN, fridgeSouth = Z_MIN;   // the unit's front (x) and south end (z), for blocked()
    glm::vec3 unitMin{ 0.0f }, unitMax{ 0.0f };   // the drawn fridge unit, in the file's coordinates
    glm::mat4 xrayMatrix{ 1.0f };            // the X-ray viewer's model matrix

    Model* loadModel(const std::string& file);   // load a model file (once)
    // Loads (once) and places a model: scaled so its height (or its longest side, if
    // byLength) is `size` metres, its bottom centre at `pos`, turned yawDeg around Y.
    // stretch: extra non-uniform scale after fitting. Returns the matrix.
    glm::mat4 place(const std::string& file, float size, glm::vec3 pos, float yawDeg = 0.0f,
                    bool byLength = false, glm::vec3 stretch = glm::vec3(1.0f), bool isStatic = true);

    void buildRoom();             // floor, walls, ceiling
    void buildDoor();             // the steel door
    void placeFurniture();        // every static model
    void setUpFridge();           // the fridge and its interactive cell
    void setUpInteractions();     // the 4 E objects' settings
    bool drawFridgePart(const Mesh& mesh) const;   // only one of the file's two units
};
