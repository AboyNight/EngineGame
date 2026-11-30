// Tests: scene CRUD, components, serialization

#include <cmath>
#include <filesystem>

#include "test_main.hpp"
#include "engine/scene/Scene.h"

using namespace aether;

TEST(scene_create_entities) {
    Scene s;
    Entity* sun = s.createEntity("Sun", "Environment");
    sun->add(ComponentKind::Sun);
    sun->sun->timeOfDay = 14.0f;
    Entity* rock = s.createEntity("Rock", "Landscape");
    rock->add(ComponentKind::MeshRenderer);
    rock->meshRenderer->meshAsset = "Models/rock.obj";
    CHECK_EQ(s.count(), size_t(2));
    CHECK(s.findByName("Sun") != nullptr);
    CHECK(s.getEntity(sun->id) == sun);
    CHECK(s.firstTerrainEntity() == nullptr);
}

TEST(scene_roundtrip_serialization) {
    Scene s;
    Entity* e = s.createEntity("Cube01", "Buildings");
    e->transform.position = {1, 2, 3};
    e->transform.rotationEulerDeg = {0, 45, 0};
    e->transform.scale = {2, 1, 1};
    e->add(ComponentKind::MeshRenderer);
    e->meshRenderer->meshAsset = "Models/box.obj";
    e->add(ComponentKind::RigidBody);
    e->rigidBody->mass = 3.5f;
    e->rigidBody->bodyType = 1;
    e->add(ComponentKind::Water);
    e->water->waveHeight = 0.7f;

    std::string jsonText = s.toJson();
    Scene s2;
    std::string err;
    CHECK(s2.fromJson(jsonText, err));
    Entity* e2 = s2.findByName("Cube01");
    CHECK(e2 != nullptr);
    if (e2) {
        CHECK_NEAR(e2->transform.position.x, 1.0f, 1e-5f);
        CHECK_NEAR(e2->transform.rotationEulerDeg.y, 45.0f, 1e-5f);
        CHECK(e2->meshRenderer != nullptr && e2->meshRenderer->meshAsset == "Models/box.obj");
        CHECK(e2->rigidBody != nullptr && e2->rigidBody->bodyType == 1);
        CHECK_NEAR(e2->rigidBody->mass, 3.5f, 1e-5f);
        CHECK_NEAR(e2->water->waveHeight, 0.7f, 1e-5f);
    }
}

TEST(scene_patch_entity) {
    Scene s;
    Entity* e = s.createEntity("Obj");
    e->add(ComponentKind::MeshRenderer);
    std::string err;
    CHECK(s.entityFromJsonPatch(e->id, R"({"transform":{"position":[5,6,7]}})", err));
    CHECK_NEAR(e->transform.position.y, 6.0f, 1e-5f);
    CHECK(!s.entityFromJsonPatch(e->id, "{invalid", err));
}

TEST(scene_save_load_file) {
    std::string dir = "/tmp/aether_test_scene";
    std::filesystem::create_directories(dir);
    Scene s;
    Entity* e = s.createEntity("Light1", "Lights");
    e->add(ComponentKind::Light);
    e->light->intensity = 22.0f;
    std::string err;
    std::string path = dir + "/test.ascene";
    CHECK(s.saveToFile(path, err));
    Scene s2;
    CHECK(s2.loadFromFile(path, err));
    Entity* e2 = s2.findByName("Light1");
    CHECK(e2 != nullptr && e2->light != nullptr);
    if (e2 && e2->light) CHECK_NEAR(e2->light->intensity, 22.0f, 1e-4f);
}

TEST(sun_direction_day_cycle) {
    SunComponent sun;
    sun.timeOfDay = 12.0f;
    CHECK(sun.sunDirection().y > 0.9f);
    sun.timeOfDay = 0.0f;
    CHECK(sun.sunDirection().y < -0.9f);
}
