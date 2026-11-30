// Tests: full game runtime pipeline (scene + scripts + blueprints + physics + render)

#include <filesystem>
#include <fstream>

#include "test_main.hpp"
#include "engine/gameplay/GameRuntime.h"

using namespace aether;

static void writeFile(const std::string& path, const std::string& content) {
    std::ofstream f(path);
    f << content;
}

static std::string makeFullProject(const std::string& root) {
    std::filesystem::create_directories(root);
    for (auto d : {"Scenes", "Scripts", "Blueprints", "Models", "Materials"})
        std::filesystem::create_directories((root + "/" + d));

    writeFile(root + "/Scenes/main.ascene", R"({
 "format": "aether-scene", "version": 1, "name": "TestGame",
 "entities": [
  {"name": "Sun", "folder": "Environment", "components": [{"__component": "Sun", "Time of Day": 10.0}]},
  {"name": "Sky", "folder": "Environment", "components": [{"__component": "Sky"}]},
  {"name": "Terrain", "folder": "Landscape", "components": [{"__component": "Terrain", "Size": 200.0, "Resolution": 48}]},
  {"name": "Hero", "folder": "Characters",
   "transform": {"position": [0, 20, 0]},
   "components": [{"__component": "CharacterController", "Walk Speed": 5.0},
                  {"__component": "Script", "Script": "Scripts/player.py"},
                  {"__component": "Blueprint", "Blueprint": "Blueprints/test.abp"}]},
  {"name": "Crate", "folder": "Props", "transform": {"position": [3, 0.5, -3]},
   "components": [{"__component": "MeshRenderer", "Mesh": "", "Material": ""},
                  {"__component": "RigidBody", "Body Type": 1, "Mass": 2.0}]}
 ]})");

    writeFile(root + "/Scripts/player.py", R"(
class Script:
    def begin_play(self):
        self.engine.log("hero ready")
    def update(self, delta):
        pass
)");

    writeFile(root + "/Blueprints/test.abp", R"({
 "nodes": [
  {"id": 1, "type": "EventBeginPlay"},
  {"id": 2, "type": "Spawn", "params": {"name": "BPPawn", "mesh": "builtin:sphere", "x": "5", "y": "1", "z": "5"}}
 ],
 "links": [{"from": [1, "exec"], "to": [2, "exec"]}]
})");
    return root;
}

TEST(runtime_full_pipeline) {
    std::string root = makeFullProject("/tmp/aether_rt_test");
    GameRuntime rt(root);
    std::string err;
    CHECK(rt.loadScene("Scenes/main.ascene", err));
    if (!err.empty()) std::printf("  load error: %s\n", err.c_str());

    rt.startPlay();
    CHECK(rt.playing());
    CHECK(rt.possessedCharacter() != 0);

    // Blueprint spawned an entity
    CHECK(rt.scene().findByName("BPPawn") != nullptr);

    // Run 2 seconds of game with movement input
    GameInput gi;
    const float dt = 1.0f / 60.0f;
    Entity* hero = rt.scene().getEntity(rt.possessedCharacter());
    float z0 = hero->transform.position.z;
    for (int i = 0; i < 120; i++) {
        if (i > 10) gi.keys.keys["forward"] = true;
        rt.tick(dt, &gi);
        gi.keys.keys.clear();
    }
    CHECK(hero->transform.position.z < z0);
    CHECK_NEAR(hero->transform.position.y,
               rt.scene().firstTerrainEntity()->terrain->heightAtWorld(
                   hero->transform.position.x, hero->transform.position.z),
               1.0f);

    // Render one frame exactly like the game would
    Vec3 camPos = hero->transform.position + Vec3(0, 3, 8);
    Mat4 view = Mat4::lookAt(camPos, hero->transform.position, Vec3(0, 1, 0));
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 1.777f, 0.1f, 4000.f);
    RenderSettings rs;
    rs.drawGrid = false;
    rt.render(view, proj, camPos, rs);
    CHECK(rt.renderer().lastStats().triangles > 0);
    CHECK(!rt.scriptError().empty() == false);

    // Save + reload
    std::string meta, err2;
    SaveSystem saves(root + "/Saves");
    CHECK(saves.saveGame("slot_rt", rt.scene(), "{}", err2));
}

TEST(runtime_missing_scene_fails_cleanly) {
    GameRuntime rt("/tmp/aether_rt_missing");
    std::string err;
    CHECK(!rt.loadScene("Scenes/nope.ascene", err));
    CHECK(!err.empty());
}
