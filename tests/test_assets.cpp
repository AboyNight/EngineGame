// Tests: mesh primitives, OBJ import, materials, asset database

#include <filesystem>

#include <cstdio>
#include <fstream>

#include "test_main.hpp"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/Material.h"
#include "engine/assets/Mesh.h"

using namespace aether;

TEST(primitive_cube_topology) {
    Mesh cube = primitives::cube(2.0f);
    CHECK_EQ(cube.positions.size(), size_t(24));
    CHECK_EQ(cube.indices.size(), size_t(36));
    CHECK_NEAR(cube.boundsMax.x, 1.0f, 1e-5f);
    cube.computeNormals();
    CHECK(cube.normals.size() == cube.positions.size());
}

TEST(primitive_sphere) {
    Mesh s = primitives::sphere(1.0f, 16);
    CHECK(s.triangleCount() > 100);
    CHECK_NEAR(s.boundsMax.y, 1.0f, 1e-5f);
}

TEST(obj_import_roundtrip) {
    std::string path = "/tmp/aether_test_cube.obj";
    FILE* f = fopen(path.c_str(), "w");
    CHECK(f != nullptr);
    if (!f) return;
    fprintf(f, "# test cube\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n");
    fprintf(f, "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n");
    fprintf(f, "vn 0 0 1\nf 1/1/1 2/2/1 3/3/1 4/4/1\n");
    fclose(f);
    Mesh m;
    std::string err;
    CHECK(importOBJ(path, m, err));
    CHECK_EQ(m.positions.size(), size_t(6));   // 2 triangles from a quad
    CHECK_EQ(m.indices.size(), size_t(6));
    CHECK_EQ(m.uvs.size(), size_t(6));
    CHECK(err.empty());

    MeshLibrary lib;
    auto mesh = lib.get(path);
    CHECK(mesh != nullptr && mesh->triangleCount() == 2);
    auto again = lib.get(path);   // cached
    CHECK(again == mesh);
    remove(path.c_str());
}

TEST(obj_import_negative_indices) {
    std::string path = "/tmp/aether_test_neg.obj";
    FILE* f = fopen(path.c_str(), "w");
    fprintf(f, "v -1 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n");
    fclose(f);
    Mesh m;
    std::string err;
    CHECK(importOBJ(path, m, err));
    CHECK_EQ(m.triangleCount(), size_t(1));
    remove(path.c_str());
}

TEST(material_roundtrip) {
    std::string path = "/tmp/aether_test.mat";
    MaterialLibrary lib;
    Material m;
    m.baseColor = {0.2f, 0.5f, 0.9f};
    m.metallic = 0.8f;
    m.roughness = 0.2f;
    m.emissiveColor = {1, 0, 0};
    m.emissiveStrength = 2.0f;
    std::string err;
    CHECK(lib.save(path, m, err));
    Material m2;
    CHECK(lib.load(path, m2, err));
    CHECK_NEAR(m2.baseColor.z, 0.9f, 1e-5f);
    CHECK_NEAR(m2.metallic, 0.8f, 1e-5f);
    CHECK_NEAR(m2.emissiveStrength, 2.0f, 1e-5f);
    remove(path.c_str());
}

TEST(asset_database_scan_import_create) {
    std::string root = "/tmp/aether_test_project";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    std::filesystem::create_directories((root + "/Models"));
    std::filesystem::create_directories((root + "/Materials"));
    { std::ofstream f(root + "/Models/rock.obj"); f << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"; }

    AssetDatabase db(root);
    db.rescan();
    CHECK_EQ(db.entries().size(), size_t(1));
    CHECK_EQ(db.entries()[0].type, std::string("Model"));

    { std::ofstream f("/tmp/external.obj"); f << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"; }
    std::string err;
    std::string rel = db.importFile("/tmp/external.obj", "Models", err);
    CHECK_EQ(rel, std::string("Models/external.obj"));
    CHECK(db.exists(rel));

    std::string matRel = db.createAsset("material", "rust", err);
    CHECK_EQ(matRel, std::string("Materials/rust.amat"));
    std::string pyRel = db.createAsset("script", "orbit", err);
    CHECK(pyRel == "Scripts/orbit.py");

    std::string folder = "Audio";
    CHECK(db.createFolder(folder, err));
    CHECK(db.exists("Audio"));

    CHECK(db.rename("Materials/rust.amat", "rust_old", err));
    CHECK(db.exists("Materials/rust_old.amat"));
    CHECK(db.remove("Materials/rust_old.amat", err));
    CHECK(!db.exists("Materials/rust_old.amat"));
}

TEST(mesh_lod) {
    Mesh s = primitives::sphere(1.0f, 24);
    Mesh lod = s.makeLOD(2);
    CHECK(lod.triangleCount() < s.triangleCount());
    CHECK(lod.triangleCount() > 0);
}
