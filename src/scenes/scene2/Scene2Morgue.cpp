// scenes/scene2/Scene2Morgue.cpp - Scene 2: the Morgue (Member C). Declared in Scene2Morgue.h.
#include "scenes/scene2/Scene2Morgue.h"
#include "model/Texture.h"                // loadTexture, solidColorTexture, placeholderTexture
#include "render/Shader.h"                // Shader
#include "core/Footprint.h"               // furniture collision boxes

#include <glad/glad.h>                    // OpenGL functions
#include <glm/gtc/matrix_transform.hpp>   // glm::translate, glm::rotate, glm::scale
#include <algorithm>                      // std::sort, std::max, std::min
#include <cmath>                          // std::abs, std::atan2
#include <iostream>                       // prints each model's size at start

namespace {

// A file inside assets/scene2/.
std::string assetPath(const std::string& relative)
{
    return std::string(PROJECT_ROOT) + "/assets/scene2/" + relative;
}

glm::vec3 centre(const Mesh& m) { return (m.boundsMin + m.boundsMax) * 0.5f; }              // a mesh's middle
bool startsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }   // e.g. a mesh name

} // namespace

// ---- LOAD SCENE 2 ----
// Called once at start (main.cpp): builds the room and loads every model.
void Scene2Morgue::load()
{
    std::cout << "Scene 2 (Morgue) models (width x height x depth, before rotation):" << std::endl;
    placed.reserve(16);      // room for the static models
    buildRoom();             // floor, walls, ceiling, door (WALLS)
    placeFurniture();        // static models (FURNITURE)
    setUpFridge();           // the fridge (FRIDGE)
    setUpInteractions();     // the 4 E objects (INTERACTIONS)
}

// Load a model file once; later calls return the same model.
Model* Scene2Morgue::loadModel(const std::string& file)
{
    std::unique_ptr<Model>& m = models[file];                 // already loaded?
    if (!m) m = std::make_unique<Model>(assetPath(file));     // no: load it now
    return m.get();
}

// ---- PLACE A MODEL (scale, position, rotation) ----
//   file      the model file, inside assets/scene2/
//   size      its height in metres (or its longest side if byLength)   -> SCALE
//   pos       where its bottom centre stands (x, y, z)                  -> POSITION
//   yawDeg    turn around the vertical axis, degrees                    -> ROTATION
//   stretch   extra scale per axis (1 = none)
//   isStatic  true = drawn with the other static models; false = an interactive object draws it
glm::mat4 Scene2Morgue::place(const std::string& file, float size, glm::vec3 pos, float yawDeg,
                              bool byLength, glm::vec3 stretch, bool isStatic)
{
    Model* m = loadModel(file);                                                // load (once)
    glm::mat4 fit = byLength ? m->fitToLength(size) : m->fitToHeight(size);    // scale to metres, bottom centre to the origin

    // model = translate * rotate * scale * fit (fit puts the bottom centre at the origin
    // and scales the file's units to metres)
    glm::mat4 mat(1.0f);
    mat = glm::translate(mat, pos);                                            // POSITION
    mat = glm::rotate(mat, glm::radians(yawDeg), glm::vec3(0.0f, 1.0f, 0.0f)); // ROTATION (turn left / right)
    mat = glm::scale(mat, stretch);                                            // extra stretch
    mat = mat * fit;                                                           // SCALE (fit to size)

    glm::vec3 s = m->size();                                                   // size in file units
    float measured = byLength ? std::max({ s.x, s.y, s.z }) : s.y;             // the side `size` refers to
    glm::vec3 real = s * (measured > 0.0f ? size / measured : 1.0f) * stretch; // size in metres
    std::cout << "  " << file << ": " << real.x << " x " << real.y << " x " << real.z << " m" << std::endl;

    if (isStatic && m->ok())
        placed.push_back({ m, mat });                                          // add to the static models
    return mat;
}

// ---- SCENE 2 WALLS (floor, walls, ceiling) ----
// The floor, ceiling and four walls, as boxes. To change a texture: change its file name
// (files are in assets/scene2/room/). The last number of each box = size of one texture tile (metres).
void Scene2Morgue::buildRoom()
{
    floorTex = loadTexture(assetPath("room/floor.jpg"));       // floor texture
    wallTex  = loadTexture(assetPath("room/wall.jpg"));        // wall texture
    if (floorTex == 0) floorTex = placeholderTexture();         // missing file: grey checker
    if (wallTex == 0)  wallTex = placeholderTexture();

    const float h = WALL / 2.0f;                                // half the wall thickness
    // Floor and ceiling slabs. Box texture coordinates are in metres / tileSize, so the
    // tiles repeat every tileSize metres instead of stretching over the whole room.
    floorBoxes.emplace_back(glm::vec3(X_MIN, -0.1f, Z_MIN), glm::vec3(X_MAX, 0.0f, Z_MAX), 2.0f);
    ceilingBoxes.emplace_back(glm::vec3(X_MIN, HEIGHT, Z_MIN), glm::vec3(X_MAX, HEIGHT + 0.1f, Z_MAX), 3.0f);

    // Four walls, each its own list so it can be hidden from outside (see draw()).
    wallNorth.emplace_back(glm::vec3(X_MIN - h, 0.0f, Z_MIN - h), glm::vec3(X_MAX + h, HEIGHT, Z_MIN + h), 1.5f);   // north wall
    wallSouth.emplace_back(glm::vec3(X_MIN - h, 0.0f, Z_MAX - h), glm::vec3(X_MAX + h, HEIGHT, Z_MAX + h), 1.5f);   // south wall (door)
    wallWest.emplace_back(glm::vec3(X_MIN - h, 0.0f, Z_MIN), glm::vec3(X_MIN + h, HEIGHT, Z_MAX), 1.5f);            // west wall (fridge)
    wallEast.emplace_back(glm::vec3(X_MAX - h, 0.0f, Z_MIN), glm::vec3(X_MAX + h, HEIGHT, Z_MAX), 1.5f);            // east wall (sink)

    buildDoor();
}

// ---- MORGUE DOOR ----
// A closed steel door in the south wall, the way the player came in: a worn steel leaf in a
// green-painted frame, with a small dark window, a push plate and a kick plate. Each piece
// stands a few millimetres proud of the one behind it, so the surfaces never z-fight.
void Scene2Morgue::buildDoor()
{
    doorLeafTex  = loadTexture(assetPath("room/door_leaf.jpg"));       // door leaf texture
    doorFrameTex = loadTexture(assetPath("room/door_frame.jpg"));      // door frame texture
    doorPlateTex = loadTexture(assetPath("room/door_plate.jpg"));      // push / kick plate texture
    doorGlassTex = solidColorTexture(glm::vec3(0.03f, 0.04f, 0.05f));   // dark wired glass
    if (doorLeafTex == 0)  doorLeafTex = placeholderTexture();
    if (doorFrameTex == 0) doorFrameTex = placeholderTexture();
    if (doorPlateTex == 0) doorPlateTex = placeholderTexture();

    const float face = Z_MAX - WALL / 2.0f;           // the wall's inner face
    const float halfW = 0.5f, height = 2.1f;          // the leaf: 1.0 m x 2.1 m
    const float frameW = 0.08f;                       // frame width (8 cm)
    const float x0 = DOOR_X - halfW, x1 = DOOR_X + halfW;   // the leaf's left and right edges

    // Leaf, 4 cm thick, against the wall.
    doorLeaf.emplace_back(glm::vec3(x0, 0.0f, face - 0.04f), glm::vec3(x1, height, face), 1.0f);

    // Frame: two sides and a head, standing 6 cm out from the wall.
    doorFrame.emplace_back(glm::vec3(x0 - frameW, 0.0f, face - 0.06f), glm::vec3(x0, height + frameW, face), 0.5f);   // left side
    doorFrame.emplace_back(glm::vec3(x1, 0.0f, face - 0.06f), glm::vec3(x1 + frameW, height + frameW, face), 0.5f);   // right side
    doorFrame.emplace_back(glm::vec3(x0, height, face - 0.06f), glm::vec3(x1, height + frameW, face), 0.5f);          // top

    // On the leaf's room side (5 mm proud of it): window, push plate, kick plate.
    const float z0 = face - 0.045f, z1 = face - 0.04f;
    doorGlass.emplace_back(glm::vec3(DOOR_X - 0.15f, 1.35f, z0), glm::vec3(DOOR_X + 0.15f, 1.80f, z1), 1.0f);   // window
    // A thin steel surround for the window.
    const float rim = 0.03f, gz0 = face - 0.05f;
    doorPlates.emplace_back(glm::vec3(DOOR_X - 0.15f - rim, 1.35f - rim, gz0), glm::vec3(DOOR_X + 0.15f + rim, 1.35f, z1), 0.5f);   // below
    doorPlates.emplace_back(glm::vec3(DOOR_X - 0.15f - rim, 1.80f, gz0), glm::vec3(DOOR_X + 0.15f + rim, 1.80f + rim, z1), 0.5f);   // above
    doorPlates.emplace_back(glm::vec3(DOOR_X - 0.15f - rim, 1.35f, gz0), glm::vec3(DOOR_X - 0.15f, 1.80f, z1), 0.5f);               // left
    doorPlates.emplace_back(glm::vec3(DOOR_X + 0.15f, 1.35f, gz0), glm::vec3(DOOR_X + 0.15f + rim, 1.80f, z1), 0.5f);               // right
    doorPlates.emplace_back(glm::vec3(x0 + 0.08f, 0.95f, z0), glm::vec3(x0 + 0.20f, 1.35f, z1), 0.5f);   // push plate
    doorPlates.emplace_back(glm::vec3(x0 + 0.04f, 0.02f, z0), glm::vec3(x1 - 0.04f, 0.27f, z1), 0.5f);   // kick plate
}

// ---- SCENE 2 FURNITURE (every static model) ----
// Every static model in the Morgue, one place(...) line each:
//   place(file, SIZE, { X, Y, Z }, TURN degrees, byLength, stretch)
void Scene2Morgue::placeFurniture()
{
    const float wallIn = WALL / 2.0f;   // distance from a wall's centre line to its inner face

    // Autopsy table in the middle, 2.2 m long, raised to a working height of about 0.9 m.
    // The covered body lies on it (interactive, see setUpInteractions).
    glm::mat4 table = place("autopsy_table/model.glb", 2.2f, { TABLE_X, 0.0f, TABLE_Z }, 0.0f, true, { 1.0f, 1.35f, 1.0f });
    tableTop = glm::vec3(table * glm::vec4(0.0f, loadModel("autopsy_table/model.glb")->boundsMax.y, 0.0f, 1.0f)).y;   // height of its top

    // Instrument cart beside the table, the weighing scale on top of it.
    glm::mat4 cart = place("medical_cart/model.glb", 1.0f, { TABLE_X + 1.8f, 0.0f, TABLE_Z - 0.2f }, -90.0f);   // instrument cart
    float cartTop = glm::vec3(cart * glm::vec4(0.0f, loadModel("medical_cart/model.glb")->boundsMax.y, 0.0f, 1.0f)).y;   // height of its top
    place("weighing_scale/model.glb", 0.45f, { TABLE_X + 1.8f, cartTop, TABLE_Z - 0.2f }, -90.0f);   // weighing scale, on the cart

    // Steel shelf against the back wall, sink on the east wall, cleaning cart in the corner.
    place("steel_shelf/model.glb", 1.9f, { 2.6f, 0.0f, Z_MIN + wallIn + 0.32f });                     // steel shelf
    place("metal_sink/scene.gltf", 0.8f, { X_MAX - wallIn - 0.3f, 0.25f, -1.6f }, -90.0f);           // metal sink
    place("cleaning_cart/model.glb", 1.1f, { X_MAX - 0.9f, 0.0f, Z_MAX - 0.8f }, -135.0f);           // cleaning cart

    // Empty transport gurney in the south-west corner, beside the door.
    place("gurney/model.glb", 1.9f, { X_MIN + 1.3f, 0.0f, Z_MAX - 0.9f }, 0.0f, true);
}

// ---- MORGUE FRIDGE ----
// The refrigerator file holds two units and a loading trolley. We draw one unit against the
// west wall, and pick one of its cells for the interaction (door + tray).
void Scene2Morgue::setUpFridge()
{
    fridge = loadModel("morgue_fridge/model.glb");     // the fridge model
    if (!fridge->ok()) return;                           // missing: no fridge

    // 1. Find the two units: the cell frames ("base_...") form two groups; split them at the
    //    biggest gap along the axis where they are most spread out.
    std::vector<glm::vec3> bases;                        // the middle of every cell frame
    for (const Mesh& m : fridge->meshes)
        if (startsWith(m.name, "base")) bases.push_back(centre(m));
    glm::vec3 lo(1e9f), hi(-1e9f);                       // the box around them
    for (const glm::vec3& c : bases) { lo = glm::min(lo, c); hi = glm::max(hi, c); }
    int axis = (hi.x - lo.x > hi.z - lo.z) ? 0 : 2;      // the axis they spread along most (0 = x, 2 = z)
    std::vector<float> along;                            // their positions along it
    for (const glm::vec3& c : bases) along.push_back(c[axis]);
    std::sort(along.begin(), along.end());
    float split = along.back(), bestGap = 0.0f;          // the split point: the middle of the biggest gap
    for (size_t i = 1; i < along.size(); i++)
        if (along[i] - along[i - 1] > bestGap) { bestGap = along[i] - along[i - 1]; split = (along[i] + along[i - 1]) * 0.5f; }

    // 2. The unit we keep = the one with the first cell ("base_Base_0"; the other unit has
    //    open doors and a cell frame pulled out onto the floor), grown a little so the doors
    //    and trays in front of its frames count too.
    bool keepBelow = true;                               // keep the unit below the split?
    for (const Mesh& m : fridge->meshes)
        if (m.name == "base_Base_0") keepBelow = centre(m)[axis] < split;
    unitMin = glm::vec3(1e9f); unitMax = glm::vec3(-1e9f);   // the kept unit's box
    for (const Mesh& m : fridge->meshes)
        if (startsWith(m.name, "base") && (centre(m)[axis] < split) == keepBelow)
        { unitMin = glm::min(unitMin, m.boundsMin); unitMax = glm::max(unitMax, m.boundsMax); }
    glm::vec3 grow = (unitMax - unitMin) * 0.08f;        // 8% bigger
    unitMin -= grow; unitMax += grow;
    unitMin.y = -1e9f; unitMax.y = 1e9f;                 // any height

    // 3. Its real bounds, and which way it faces: from the cells' middle towards their doors.
    glm::vec3 bMin(1e9f), bMax(-1e9f), doorSum(0.0f), baseSum(0.0f);
    int doors = 0, nBases = 0;
    for (const Mesh& m : fridge->meshes)
    {
        if (!drawFridgePart(m)) continue;                // only the kept unit
        bMin = glm::min(bMin, m.boundsMin); bMax = glm::max(bMax, m.boundsMax);
        if (startsWith(m.name, "door")) { doorSum += centre(m); doors++; }   // sum of door middles
        if (startsWith(m.name, "base")) { baseSum += centre(m); nBases++; }  // sum of frame middles
    }
    glm::vec3 front = doorSum / (float)std::max(doors, 1) - baseSum / (float)std::max(nBases, 1);   // frames -> doors = the front
    front.y = 0.0f;
    // round the front to the nearest axis (+x, -x, +z or -z)
    front = (std::abs(front.x) > std::abs(front.z)) ? glm::vec3(front.x > 0 ? 1.f : -1.f, 0, 0)
                                                    : glm::vec3(0, 0, front.z > 0 ? 1.f : -1.f);
    glm::vec3 lateral = (front.x != 0.0f) ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);   // the sideways axis

    // 4. Place it (2.1 = its height in metres): 2.1 m tall, turned so its front faces +X (into the room), back to the west wall.
    float scale = 2.1f / (bMax.y - bMin.y);              // fridge height: file units -> 2.1 m
    glm::vec3 size = (bMax - bMin) * scale;              // its size in metres
    float depth = (front.x != 0.0f) ? size.x : size.z;   // front to back
    float width = (front.x != 0.0f) ? size.z : size.x;   // side to side
    float yaw = std::atan2(front.z, front.x);   // turns the file's front onto +X
    glm::vec3 bottomCentre((bMin.x + bMax.x) * 0.5f, bMin.y, (bMin.z + bMax.z) * 0.5f);
    // In the north-west corner: back against the west wall, one end against the north wall.
    glm::vec3 pos(X_MIN + WALL / 2.0f + depth / 2.0f + 0.02f, 0.0f, Z_MIN + WALL / 2.0f + width / 2.0f + 0.02f);

    fridgeMatrix = glm::translate(glm::mat4(1.0f), pos);                       // POSITION
    fridgeMatrix = glm::rotate(fridgeMatrix, yaw, glm::vec3(0.0f, 1.0f, 0.0f)); // ROTATION
    fridgeMatrix = glm::scale(fridgeMatrix, glm::vec3(scale));                 // SCALE
    fridgeMatrix = glm::translate(fridgeMatrix, -bottomCentre);                // bottom centre to the origin
    std::cout << "  morgue_fridge (one unit): " << width << " m wide x " << size.y << " m x "
              << depth << " m deep" << std::endl;

    // Built into the wall like a real cold store: a tiled wall closes the unit's open south
    // end, and a tiled strip fills the gap above it up to the ceiling.
    const float frontX = X_MIN + WALL / 2.0f + depth + 0.02f;   // the fridge's front (x)
    const float southZ = pos.z + width / 2.0f;                  // its south end (z)
    builtInBoxes.emplace_back(glm::vec3(X_MIN, 0.0f, southZ), glm::vec3(frontX + 0.05f, HEIGHT, southZ + WALL), 1.5f);   // side wall
    builtInBoxes.emplace_back(glm::vec3(X_MIN, size.y, Z_MIN), glm::vec3(frontX, HEIGHT, southZ), 1.5f);                 // strip above it
    fridgeFront = frontX;   // for blocked(): the player stays out of the unit
    fridgeSouth = southZ;

    // 5. The interactive cell: the door nearest chest height in the middle of the unit.
    const Mesh* door = nullptr;                          // the chosen door
    float best = 1e9f;                                   // its score (smaller = better)
    glm::vec3 unitMid = (bMin + bMax) * 0.5f;
    for (const Mesh& m : fridge->meshes)
    {
        if (!startsWith(m.name, "door") || !drawFridgePart(m)) continue;   // doors of the kept unit only
        glm::vec3 c = centre(m);
        float heightOff = std::abs((c.y - bMin.y) * scale - 1.1f);         // how far from 1.1 m high
        float sideOff = std::abs(glm::dot(c - unitMid, lateral)) * scale;  // how far from the middle
        if (heightOff + 0.5f * sideOff < best) { best = heightOff + 0.5f * sideOff; door = &m; }
    }
    if (!door) return;

    // Door "door_7_Door_0" goes with tray "br_7_Takht_0" ("door_Door_0" with "br_Takht_0").
    drawerDoor = door->name;
    std::string middle = drawerDoor.substr(4, drawerDoor.size() - 4 - std::string("_Door_0").size());   // e.g. "_7"
    drawerTray = "br" + middle + "_Takht_0";

    // Hinge: the door's left edge (seen in the file), at its middle depth.
    glm::vec3 dc = centre(*door);
    float halfWidth = glm::dot(door->boundsMax - door->boundsMin, lateral) * 0.5f;
    drawer.hingeLocal = dc - lateral * halfWidth;
    // Swing direction: so the free edge moves out of the cell (towards `front`).
    drawer.hingeSign = glm::cross(lateral, front).y > 0.0f ? 1.0f : -1.0f;
    drawer.fridgeMatrix = fridgeMatrix;
    drawer.slideDir = glm::normalize(glm::vec3(fridgeMatrix * glm::vec4(front, 0.0f)));   // the tray slides out this way

    float trayDepth = 1.2f;                              // tray length (metres)
    for (const Mesh& m : fridge->meshes)
        if (m.name == drawerTray)
            trayDepth = std::abs(glm::dot(m.boundsMax - m.boundsMin, front)) * scale;
    drawer.slideDistance = std::min(1.2f, trayDepth * 0.85f);   // tray slide distance: 85% of the tray, at most 1.2 m
}

// True if this fridge part belongs to the unit we draw.
bool Scene2Morgue::drawFridgePart(const Mesh& mesh) const
{
    glm::vec3 c = centre(mesh);
    return c.x >= unitMin.x && c.x <= unitMax.x && c.z >= unitMin.z && c.z <= unitMax.z;
}

// ---- SCENE 2 INTERACTIONS (E objects' settings) ----
// Each object: where it is, how close and how squarely the player must face it, where the
// camera flies to (so the object fills most of the view), and how long it lasts:
//   position        where the object is (the E range is measured from here)
//   range           how close the player must be (metres)
//   maxAngleDeg     how directly he must face it (degrees)
//   focusCamPos     where the camera flies to;  focusCamTarget = what it looks at
//   duration        how long the animation runs (seconds), then everything is put back
void Scene2Morgue::setUpInteractions()
{
    // ---- Body drawer ----
    if (fridge && fridge->ok() && !drawerDoor.empty())
    {
        glm::vec3 doorCentre(0.0f);                      // the drawer door's middle in the world
        for (const Mesh& m : fridge->meshes)
            if (m.name == drawerDoor) doorCentre = glm::vec3(fridgeMatrix * glm::vec4(centre(m), 1.0f));
        glm::vec3 out = drawer.slideDir;                 // out of the fridge
        glm::vec3 side = glm::normalize(glm::cross(glm::vec3(0, 1, 0), out));   // sideways
        drawer.position = doorCentre;
        drawer.range = 2.0f;
        drawer.maxAngleDeg = 30.0f;
        drawer.duration = 4.5f;
        // From the side, looking along the drawer as it slides out.
        drawer.focusCamTarget = doorCentre + out * (drawer.slideDistance * 0.5f);
        drawer.focusCamPos = doorCentre + out * 2.2f + side * 1.4f + glm::vec3(0.0f, 0.35f, 0.0f);
        objects.push_back(&drawer);
    }

    // ---- Covered body on the autopsy table (towards its foot end) ----
    {
        bodyModel = loadModel("covered_body/model.glb");
        glm::vec3 base(TABLE_X + 0.15f, tableTop, TABLE_Z);   // where it lies: on the table top
        // 1.7 m long; the sheet is spread wide in the file, so it is narrowed to the table.
        body.placement = place("covered_body/model.glb", 1.7f, base, 0.0f, true, { 1.0f, 1.0f, 0.65f }, false);
        body.fixedPoint = base;                          // it swells upwards from here
        body.position = base + glm::vec3(0.0f, 0.2f, 0.0f);
        body.range = 2.0f;
        body.maxAngleDeg = 35.0f;
        body.duration = 4.5f;
        // From above, at an angle, from the table's north-east side.
        body.focusCamTarget = base + glm::vec3(0.0f, 0.15f, 0.0f);
        body.focusCamPos = base + glm::vec3(1.3f, 1.4f, -1.3f);
        objects.push_back(&body);
    }

    // ---- Surgical lamp over the head end of the autopsy table ----
    // Stand at the table's head (west) end to use it; from the long side E picks the body.
    {
        const float hang = 1.25f;   // cord + shade, metres
        glm::vec3 pivot(TABLE_X - 0.6f, HEIGHT, TABLE_Z);    // where it hangs from the ceiling
        lampModel = loadModel("hanging_lamp/model.glb");
        lamp.placement = place("hanging_lamp/model.glb", hang, pivot - glm::vec3(0.0f, hang, 0.0f), 0.0f, false,
                               glm::vec3(1.0f), false);
        lamp.pivot = pivot;                              // it swings around this point
        lamp.bulbLocal = glm::vec3(0.0f);                // the bulb, in the file
        for (const Mesh& m : lampModel->meshes)
            if (m.name.find("Bulb") != std::string::npos) lamp.bulbLocal = centre(m);
        lamp.position = glm::vec3(pivot.x, 1.2f, pivot.z);   // under the lamp, at table height
        lamp.range = 2.5f;
        lamp.maxAngleDeg = 45.0f;
        lamp.duration = 5.0f;
        // Low and close, looking up at the whole lamp (cord and shade fill most of the view),
        // side-on to the swing so it sweeps across the picture.
        glm::vec3 lampMiddle = pivot - glm::vec3(0.0f, hang * 0.55f, 0.0f);
        lamp.focusCamTarget = lampMiddle;
        lamp.focusCamPos = lampMiddle + glm::vec3(1.0f, -1.0f, 0.9f);
        objects.push_back(&lamp);
    }

    // ---- X-ray viewer on the south wall, right of the door ----
    {
        xrayModel = loadModel("xray_viewer/scene.gltf");
        glm::vec3 base(DOOR_X + 2.9f, 1.15f, Z_MAX - WALL / 2.0f - 0.12f);   // on the wall, 1.15 m up
        xrayMatrix = place("xray_viewer/scene.gltf", 1.4f, base, 180.0f, true, glm::vec3(1.0f), false);   // 1.4 m wide, facing into the room
        glm::vec3 mid = base + glm::vec3(0.0f, 0.35f, 0.0f);                 // its middle
        xray.position = mid;
        xray.range = 1.5f;
        xray.maxAngleDeg = 25.0f;
        xray.duration = 4.0f;
        // Straight on, close.
        xray.focusCamTarget = mid;
        xray.focusCamPos = mid + glm::vec3(0.0f, 0.05f, -1.3f);
        objects.push_back(&xray);
    }
}

// ---- UPDATE SCENE 2 (called every frame) ----
void Scene2Morgue::update(const FrameContext& f)
{
    camPos = f.camPos;                       // remember the camera (draw() hides walls it is outside of)
    // Horror: objects move on their own (each one waits while it is being interacted with).
    drawer.horror(f.horror, f.time, f.dt);   // drawer rattles
    body.horror(f.horror, f.time, f.dt);     // body twitches
    lamp.horror(f.horror, f.time, f.dt);     // lamp sways
    xray.horror(f.horror, f.time, f.dt);     // X-ray flickers
}

// ---- COLLISION (furniture, walls) ----
// Furniture: the player may not walk into the placed models or the fridge unit (Member A).
bool Scene2Morgue::blocked(float x, float z) const
{
    for (const Placed& p : placed)                                   // every static model
        if (footprint::blocks(p.matrix, p.model->boundsMin, p.model->boundsMax, x, z)) return true;
    // The fridge, in the north-west corner: from the walls to its front (x) and south end (z).
    footprint::FloorBox fridgeBox{ glm::vec2(X_MIN, Z_MIN), glm::vec2(fridgeFront - X_MIN, fridgeSouth - Z_MIN) };
    return footprint::checkCollision(footprint::playerBox(x, z), fridgeBox);
}

// Where the player may go: inside the walls.
Bounds Scene2Morgue::bounds() const
{
    // Inside of the walls, minus 0.3 m so the player's body doesn't poke through them.
    const float m = WALL / 2.0f + 0.3f;
    return { X_MIN + m, X_MAX - m, Z_MIN + m, Z_MAX - m };
}

// ---- SCENE 2 LIGHTS ----
// (How these values become light: render/Lights.h and shaders/lit.frag.)
SceneLights Scene2Morgue::lights() const
{
    SceneLights l;
    l.dirDirection = glm::vec3(0.35f, -1.0f, 0.25f);   // dim moonlight from a small high window
    l.dirColor = glm::vec3(0.30f, 0.36f, 0.50f);       // moonlight colour (R, G, B)
    l.pointPos = lamp.bulbPosition();                  // follows the lamp as it swings
    l.pointColor = LAMP_COLOR;                         // lamp colour (Scene2Morgue.h)
    // Brighter and further-reaching than the defaults, so the lamp lights the whole room
    // (learnopengl's attenuation table, the 50 m row).
    l.pointLinear = 0.09f;      // how fast the light fades with distance (smaller = reaches further)
    l.pointQuadratic = 0.032f;
    l.pointStrength = 1.6f;     // lamp brightness
    return l;
}

// ---- DRAW SCENE 2 (called every frame) ----
void Scene2Morgue::draw(Shader& s)
{
    s.setFloat("tintAmount", 0.0f);              // no colour tint
    glActiveTexture(GL_TEXTURE0);                // textures on unit 0
    s.setInt("material.texture_diffuse1", 0);

    // ---- Room: boxes are built in world coordinates ----
    s.setMat4("model", glm::mat4(1.0f));
    glBindTexture(GL_TEXTURE_2D, floorTex);      // floor
    for (const Box& b : floorBoxes) b.draw();
    glBindTexture(GL_TEXTURE_2D, wallTex);       // walls
    // A wall is drawn only when the camera is on the room's side of it, so the Top, Front
    // and Side views can look in from outside the room. The ceiling likewise.
    if (camPos.z > Z_MIN) for (const Box& b : wallNorth) b.draw();
    if (camPos.z < Z_MAX)
    {
        for (const Box& b : wallSouth) b.draw();
        // The door hangs on the south wall, so it hides with it.
        glBindTexture(GL_TEXTURE_2D, doorLeafTex);
        for (const Box& b : doorLeaf) b.draw();
        glBindTexture(GL_TEXTURE_2D, doorFrameTex);
        for (const Box& b : doorFrame) b.draw();
        glBindTexture(GL_TEXTURE_2D, doorPlateTex);
        for (const Box& b : doorPlates) b.draw();
        glBindTexture(GL_TEXTURE_2D, doorGlassTex);
        for (const Box& b : doorGlass) b.draw();
        glBindTexture(GL_TEXTURE_2D, wallTex);
    }
    if (camPos.x > X_MIN) for (const Box& b : wallWest)  b.draw();
    if (camPos.x < X_MAX) for (const Box& b : wallEast)  b.draw();
    if (camPos.y < HEIGHT) for (const Box& b : ceilingBoxes) b.draw();
    // The fridge's side wall always; the strip above it hides with the ceiling (Top view).
    if (!builtInBoxes.empty()) builtInBoxes[0].draw();
    if (builtInBoxes.size() > 1 && camPos.y < HEIGHT) builtInBoxes[1].draw();

    // ---- Static models ----
    for (const Placed& p : placed)
    {
        s.setMat4("model", p.matrix);            // its model matrix
        p.model->draw(s.ID);                     // draw it
    }

    // ---- Refrigerator: one unit; the interactive cell's door and tray move ----
    if (fridge && fridge->ok())
    {
        glm::mat4 doorM = drawer.doorMatrix(), trayM = drawer.trayMatrix();   // the moving door and tray
        for (const Mesh& m : fridge->meshes)
        {
            if (!drawFridgePart(m)) continue;    // only the kept unit
            s.setMat4("model", m.name == drawerDoor ? doorM : m.name == drawerTray ? trayM : fridgeMatrix);
            m.draw(s.ID);
        }
    }

    // ---- Covered body (scales) ----
    if (bodyModel && bodyModel->ok())
    {
        s.setMat4("model", body.matrix());       // with its breathing scale
        bodyModel->draw(s.ID);
    }

    // ---- Lamp (swings); its bulb glows in the light's colour ----
    if (lampModel && lampModel->ok())
    {
        s.setMat4("model", lamp.matrix());       // with its swing
        lampModel->drawPart(s.ID, "Bulb", true); // everything but the bulb
        s.setVec3("tint", LAMP_COLOR);
        s.setFloat("tintAmount", 1.0f);          // the bulb glows fully in the lamp colour
        lampModel->drawPart(s.ID, "Bulb");
        s.setFloat("tintAmount", 0.0f);
    }

    // ---- X-ray viewer: the film panels change colour ----
    if (xrayModel && xrayModel->ok())
    {
        s.setMat4("model", xrayMatrix);
        xrayModel->drawPart(s.ID, "XRAY", true); // the frame, normal colours
        s.setVec3("tint", xray.tint());          // the film's colour now (white / red)
        s.setFloat("tintAmount", xray.tintAmount());
        xrayModel->drawPart(s.ID, "XRAY");       // the film panels, tinted
        s.setFloat("tintAmount", 0.0f);
    }
}
