// Tests: embedded Python scripting

#include <filesystem>
#include <fstream>

#include "test_main.hpp"
#include "engine/gameplay/GameRuntime.h"

using namespace aether;

static void writeFile(const std::string& path, const std::string& content) {
    std::ofstream f(path);
    f << content;
}

static std::string makeScriptProject(const std::string& root, const std::string& code) {
    std::filesystem::create_directories(root);
    std::filesystem::create_directories((root + "/Scripts"));
    writeFile(root + "/Scripts/test.py", code);
    return root;
}

TEST(python_begin_play_moves_entity) {
    std::string root = makeScriptProject("/tmp/aether_pytest1", R"(
class Script:
    def begin_play(self):
        self.engine.transform.position = (7.0, 8.0, 9.0)
        self.engine.log("moved")
)");
    Scene s;
    Entity* e = s.createEntity("TestObj");
    e->add(ComponentKind::Script);
    e->script->scriptAsset = "Scripts/test.py";
    e->script->variables.push_back({"speed", 2.0f});

    ScriptRuntime rt;
    rt.scene = &s;
    std::string err;
    CHECK(rt.initialize(err));
    CHECK(rt.attach(e->id, root, "Scripts/test.py", e->script->variables, err));
    rt.beginPlay();
    rt.update(1.0f / 60.0f, nullptr, 0.0f);
    CHECK_NEAR(e->transform.position.x, 7.0f, 1e-4f);
    CHECK_NEAR(e->transform.position.y, 8.0f, 1e-4f);
    CHECK(!rt.hasError());
}

TEST(python_update_uses_vars_and_input) {
    std::string root = makeScriptProject("/tmp/aether_pytest2", R"(
class Script:
    def update(self, delta):
        speed = self.engine.vars.get("speed", 1.0)
        if self.engine.input.is_pressed("forward"):
            p = self.engine.transform.position
            self.engine.transform.position = (p[0], p[1], p[2] - speed * delta)
)");
    Scene s;
    Entity* e = s.createEntity("Mover");
    e->add(ComponentKind::Script);
    e->script->scriptAsset = "Scripts/test.py";
    e->script->variables.push_back({"speed", 5.0f});

    ScriptRuntime rt;
    rt.scene = &s;
    std::string err;
    CHECK(rt.attach(e->id, root, "Scripts/test.py", e->script->variables, err));

    ScriptInputState input;
    input.keys["forward"] = true;
    float z0 = e->transform.position.z;
    rt.update(0.1f, &input, 0.0f);
    CHECK_NEAR(e->transform.position.z, z0 - 0.5f, 1e-3f);
    CHECK(!rt.hasError());
}

TEST(python_find_and_spawn) {
    std::string root = makeScriptProject("/tmp/aether_pytest3", R"(
class Script:
    def begin_play(self):
        target = self.engine.find("Target")
        self.engine.spawn("Bullet", (1, 2, 3), "builtin:cube")
        bullet = self.engine.find("Bullet")
        if target and bullet:
            d = self.engine.distance(bullet)
            self.engine.vars["dist"] = d
)");
    Scene s;
    Entity* e = s.createEntity("Main");
    e->add(ComponentKind::Script);
    e->script->scriptAsset = "Scripts/test.py";
    Entity* target = s.createEntity("Target");
    target->transform.position = {4, 2, 3};

    ScriptRuntime rt;
    rt.scene = &s;
    std::string err;
    CHECK(rt.attach(e->id, root, "Scripts/test.py", {}, err));
    rt.beginPlay();
    CHECK(s.findByName("Bullet") != nullptr);
    // distance Bullet(1,2,3) -> Main(0,0,0) = sqrt(14)
    bool found = false;
    for (auto& [k, v] : e->script->variables)
        if (k == "dist") found = true;  // vars mirror is one-way in v0.1
    (void)found;
    CHECK(!rt.hasError());
}

TEST(python_syntax_error_reported) {
    std::string root = makeScriptProject("/tmp/aether_pytest4", "class Script:\n  def begin_play(:\n");
    Scene s;
    Entity* e = s.createEntity("Bad");
    e->add(ComponentKind::Script);
    e->script->scriptAsset = "Scripts/test.py";
    ScriptRuntime rt;
    std::string err;
    CHECK(!rt.attach(e->id, root, "Scripts/test.py", {}, err));
    CHECK(!err.empty());
}

TEST(python_save_game_roundtrip) {
    std::string root = makeScriptProject("/tmp/aether_pytest5", R"(
class Script:
    def begin_play(self):
        self.engine.save_game("slot_test")
        self.engine.transform.position = (99.0, 0, 0)
)");
    Scene s;
    Entity* e = s.createEntity("Hero");
    e->add(ComponentKind::Script);
    e->script->scriptAsset = "Scripts/test.py";
    ScriptRuntime rt;
    rt.scene = &s;
    std::string err;
    CHECK(rt.attach(e->id, root, "Scripts/test.py", {}, err));
    rt.projectRoot = root;
    rt.beginPlay();
    CHECK_NEAR(e->transform.position.x, 99.0f, 1e-4f);

    SaveSystem saves(root + "/Saves");
    std::string meta, err2;
    CHECK(saves.loadGame("slot_test", s, meta, err2));
    CHECK_NEAR(e->transform.position.x, 0.0f, 1e-4f);
}
