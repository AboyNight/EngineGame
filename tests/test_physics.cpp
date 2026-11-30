// Tests: physics - gravity, collisions, raycast, character controller
#include <cmath>

#include "test_main.hpp"
#include "engine/physics/Physics.h"

using namespace aether;

TEST(raycast_hits_box) {
    Scene s;
    Entity* box = s.createEntity("Wall");
    box->add(ComponentKind::MeshRenderer);
    box->transform.position = {0, 0, 10};
    box->transform.scale = {4, 4, 4};
    PhysicsWorld w(&s);
    auto hit = w.raycast({0, 0, 0}, {0, 0, 1}, 100.0f);
    CHECK(hit.hit);
    CHECK_EQ(hit.entity, box->id);
    CHECK_NEAR(hit.distance, 8.0f, 0.1f);
}

TEST(raycast_misses) {
    Scene s;
    Entity* box = s.createEntity("Wall");
    box->add(ComponentKind::MeshRenderer);
    box->transform.position = {0, 0, 10};
    PhysicsWorld w(&s);
    auto hit = w.raycast({0, 0, 0}, {0, 0, -1}, 100.0f);
    CHECK(!hit.hit);
}

TEST(raycast_terrain_height) {
    Scene s;
    Entity* t = s.createEntity("Terrain");
    t->add(ComponentKind::Terrain);
    t->terrain->resolution = 32;
    t->terrain->size = 100;
    PhysicsWorld w(&s);
    auto hit = w.raycast({0, 100, 0}, {0, -1, 0}, 200.0f);
    CHECK(hit.hit);
    CHECK_EQ(hit.entity, t->id);
    float h = t->terrain->heightAtWorld(0, 0);
    CHECK_NEAR(hit.point.y, h, 0.5f);
}

TEST(dynamic_box_falls_and_lands_on_terrain) {
    Scene s;
    Entity* t = s.createEntity("Terrain");
    t->add(ComponentKind::Terrain);
    t->terrain->resolution = 32;
    t->terrain->size = 200;
    Entity* crate = s.createEntity("Crate");
    crate->add(ComponentKind::MeshRenderer);
    crate->add(ComponentKind::RigidBody);
    crate->rigidBody->bodyType = 1;
    crate->rigidBody->restitution = 0.1f;
    crate->transform.position = {0, 30, 0};

    PhysicsWorld w(&s);
    for (int i = 0; i < 240; i++) w.step(1.0f / 60.0f);  // 4 s
    float ground = t->terrain->heightAtWorld(0, 0);
    CHECK(crate->transform.position.y < 30.0f);
    CHECK(crate->transform.position.y >= ground - 0.5f);
    CHECK(crate->transform.position.y <= ground + 5.0f);
}

TEST(water_level_query) {
    Scene s;
    Entity* ocean = s.createEntity("Ocean");
    ocean->add(ComponentKind::Water);
    ocean->transform.position = {0, -2, 0};
    ocean->water->level = 4.0f;
    PhysicsWorld w(&s);
    CHECK_NEAR(w.waterLevelAt({5, 0, 5}), 2.0f, 1e-4f);
    CHECK(w.waterLevelAt({9999, 0, 0}) < -1e5f);
}

TEST(character_walks_and_stays_on_ground) {
    Scene s;
    Entity* t = s.createEntity("Terrain");
    t->add(ComponentKind::Terrain);
    t->terrain->resolution = 32;
    t->terrain->size = 200;
    Entity* hero = s.createEntity("Hero");
    hero->add(ComponentKind::CharacterController);
    hero->transform.position = {0, 50, 0};

    PhysicsWorld w(&s);
    CharacterController ctl(&s, &w);
    CharacterInput in;
    in.moveAxis = {0, 1};
    in.cameraForward = {0, 0, -1};
    for (int i = 0; i < 300; i++) ctl.update(hero->id, in, 1.0f / 60.0f);

    CHECK(hero->transform.position.z < 0);           // moved forward
    CHECK(hero->transform.position.z > -30);
    float ground = t->terrain->heightAtWorld(hero->transform.position.x, hero->transform.position.z);
    CHECK_NEAR(hero->transform.position.y, ground, 0.6f);
    CHECK(ctl.isOnGround(hero->id));
}

TEST(character_jumps) {
    Scene s;
    Entity* t = s.createEntity("Terrain");
    t->add(ComponentKind::Terrain);
    t->terrain->resolution = 16;
    t->terrain->size = 100;
    Entity* hero = s.createEntity("Hero");
    hero->add(ComponentKind::CharacterController);
    hero->transform.position = {0, 0, 0};

    PhysicsWorld w(&s);
    CharacterController ctl(&s, &w);
    CharacterInput idle;
    for (int i = 0; i < 120; i++) ctl.update(hero->id, idle, 1.0f / 60.0f);
    float baseY = hero->transform.position.y;
    CharacterInput jump;
    jump.jump = true;
    for (int i = 0; i < 8; i++) ctl.update(hero->id, jump, 1.0f / 60.0f);
    float peak = hero->transform.position.y;
    for (int i = 0; i < 180; i++) {
        ctl.update(hero->id, idle, 1.0f / 60.0f);
        if (hero->transform.position.y > peak) peak = hero->transform.position.y;
    }
    CHECK(peak > baseY + 0.2f);
    CHECK_NEAR(hero->transform.position.y, baseY, 0.3f);
}
