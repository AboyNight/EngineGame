// Tests: Blueprint VM - real graph execution
#include "test_main.hpp"
#include "engine/blueprint/Blueprint.h"

using namespace aether;

TEST(blueprint_move_on_begin_play) {
    Blueprint bp;
    std::string err;
    CHECK(bp.fromJson(R"({
        "variables": {"speed": 4.0},
        "nodes": [
            {"id": 1, "type": "EventUpdate"},
            {"id": 2, "type": "Number", "params": {"value": "0.5"}},
            {"id": 3, "type": "Move", "params": {"dx": "0", "dy": "0", "dz": "-1", "speed": "4"}}
        ],
        "links": [
            {"from": [1, "exec"], "to": [3, "exec"]},
            {"from": [2, "value"], "to": [3, "speed"]}
        ]
    })", err));
    Scene s;
    Entity* e = s.createEntity("Actor");
    BlueprintVM vm;
    vm.bind(&bp, &s, e->id);
    vm.beginPlay();
    vm.update(0.5f, nullptr, 0.5f);
    CHECK_NEAR(e->transform.position.z, -0.25f, 1e-3f);  // data-linked speed 0.5 * dt 0.5, dir (0,0,-1)
    CHECK(!vm.hasError());
}

TEST(blueprint_branch_and_print) {
    Blueprint bp;
    std::string err;
    CHECK(bp.fromJson(R"({
        "nodes": [
            {"id": 1, "type": "EventBeginPlay"},
            {"id": 2, "type": "Branch"},
            {"id": 3, "type": "Print", "params": {"text": "hello bp"}},
            {"id": 4, "type": "Compare", "params": {"op": "gt", "a": "5", "b": "3"}}
        ],
        "links": [
            {"from": [1, "exec"], "to": [2, "exec"]},
            {"from": [4, "value"], "to": [2, "condition"]},
            {"from": [2, "true"], "to": [3, "exec"]}
        ]
    })", err));
    Scene s;
    Entity* e = s.createEntity("A");
    BlueprintVM vm;
    vm.bind(&bp, &s, e->id);
    vm.beginPlay();
    CHECK(vm.lastExecuted().count(3) == 1);
    CHECK(!vm.hasError());
}

TEST(blueprint_delay_and_forloop) {
    Blueprint bp;
    std::string err;
    CHECK(bp.fromJson(R"({
        "nodes": [
            {"id": 1, "type": "EventBeginPlay"},
            {"id": 2, "type": "Delay", "params": {"seconds": "1.0"}},
            {"id": 3, "type": "ForLoop", "params": {"first": "0", "last": "2"}},
            {"id": 4, "type": "Print", "params": {"text": "tick"}}
        ],
        "links": [
            {"from": [1, "exec"], "to": [2, "exec"]},
            {"from": [2, "exec"], "to": [3, "exec"]},
            {"from": [3, "body"], "to": [4, "exec"]}
        ]
    })", err));
    Scene s;
    Entity* e = s.createEntity("A");
    BlueprintVM vm;
    vm.bind(&bp, &s, e->id);
    vm.beginPlay();
    CHECK(vm.lastExecuted().count(4) == 0);   // not yet: delayed
    vm.update(0.5f, nullptr, 0.5f);
    CHECK(vm.lastExecuted().count(4) == 0);   // still waiting
    vm.update(0.6f, nullptr, 1.1f);           // past 1.0 s
    CHECK(vm.lastExecuted().count(4) == 1);   // executed 3 times via ForLoop
    CHECK(!vm.hasError());
}

TEST(blueprint_update_rotate) {
    Blueprint bp;
    std::string err;
    CHECK(bp.fromJson(R"({
        "nodes": [
            {"id": 1, "type": "EventUpdate"},
            {"id": 2, "type": "Rotate", "params": {"degPerSec": "90", "axis": "1"}}
        ],
        "links": [{"from": [1, "exec"], "to": [2, "exec"]}]
    })", err));
    Scene s;
    Entity* e = s.createEntity("Spinner");
    BlueprintVM vm;
    vm.bind(&bp, &s, e->id);
    vm.beginPlay();
    vm.update(1.0f, nullptr, 1.0f);
    CHECK_NEAR(e->transform.rotationEulerDeg.y, 90.0f, 1e-3f);
    vm.update(1.0f, nullptr, 2.0f);
    CHECK_NEAR(e->transform.rotationEulerDeg.y, 180.0f, 1e-3f);
}

TEST(blueprint_spawn_destroy) {
    Blueprint bp;
    std::string err;
    CHECK(bp.fromJson(R"({
        "nodes": [
            {"id": 1, "type": "EventBeginPlay"},
            {"id": 2, "type": "Spawn", "params": {"name": "Minion", "mesh": "builtin:sphere", "x": "1", "y": "2", "z": "3"}}
        ],
        "links": [{"from": [1, "exec"], "to": [2, "exec"]}]
    })", err));
    Scene s;
    Entity* e = s.createEntity("A");
    BlueprintVM vm;
    vm.bind(&bp, &s, e->id);
    vm.beginPlay();
    Entity* minion = s.findByName("Minion");
    CHECK(minion != nullptr);
    if (minion) {
        CHECK_NEAR(minion->transform.position.y, 2.0f, 1e-4f);
        CHECK(minion->meshRenderer != nullptr);
        CHECK_EQ(minion->meshRenderer->meshAsset, std::string("builtin:sphere"));
    }
}

TEST(blueprint_error_unknown_node) {
    Blueprint bp;
    std::string err;
    CHECK(bp.fromJson(R"({
        "nodes": [
            {"id": 1, "type": "EventBeginPlay"},
            {"id": 2, "type": "NotANode"}
        ],
        "links": [{"from": [1, "exec"], "to": [2, "exec"]}]
    })", err));
    Scene s;
    Entity* e = s.createEntity("A");
    BlueprintVM vm;
    vm.bind(&bp, &s, e->id);
    vm.beginPlay();
    CHECK(vm.hasError());
    CHECK(!vm.error().empty());
}

TEST(blueprint_serialization_roundtrip) {
    Blueprint bp;
    std::string err;
    CHECK(bp.fromJson(R"({
        "variables": {"hp": 100.0},
        "nodes": [{"id": 1, "type": "EventBeginPlay", "x": 100, "y": 200}],
        "links": []
    })", err));
    std::string text = bp.toJson();
    Blueprint bp2;
    CHECK(bp2.fromJson(text, err));
    CHECK_EQ(bp2.variables["hp"], 100.0);
    CHECK_EQ(bp2.nodes.size(), size_t(1));
    CHECK_NEAR(bp2.nodes[0].x, 100.0f, 1e-4f);
}
