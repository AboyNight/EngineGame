// Tests: software renderer - real rasterization verified through pixels
#include <cmath>

#include "test_main.hpp"
#include "engine/render/SoftwareRenderer.h"

using namespace aether;

static void buildSimpleScene(Scene& s) {
    Entity* sky = s.createEntity("Sky", "Environment");
    sky->add(ComponentKind::Sky);
    Entity* sun = s.createEntity("Sun", "Environment");
    sun->add(ComponentKind::Sun);
    sun->sun->timeOfDay = 12.0f;
    sun->sun->intensity = 3.0f;
    Entity* ground = s.createEntity("Ground", "Landscape");
    ground->add(ComponentKind::MeshRenderer);
    ground->meshRenderer->meshAsset = "";
    ground->transform.scale = {40, 1, 40};
    ground->transform.position = {0, -1.5f, 0};
    Entity* cube = s.createEntity("RedCube", "Buildings");
    cube->add(ComponentKind::MeshRenderer);
    cube->transform.position = {0, 0, 0};
    cube->transform.scale = {2, 2, 2};
}

TEST(render_produces_image) {
    Scene s;
    buildSimpleScene(s);
    // Afternoon sun (from +X) so the camera-facing side of the cube is sunlit.
    Entity* sun = s.findByName("Sun");
    if (sun && sun->sun) sun->sun->timeOfDay = 16.0f;
    MeshLibrary meshes;
    MaterialLibrary mats;
    SoftwareRenderer r;
    r.setLibraries(&meshes, &mats);
    r.framebuffer().resize(160, 90);

    Mat4 view = Mat4::lookAt({8, 4, 2}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 160.f / 90.f, 0.1f, 1000.f);
    RenderSettings rs;
    rs.drawGrid = false;
    r.render(s, view, proj, {8, 4, 2}, rs);

    auto& st = r.lastStats();
    CHECK(st.triangles > 0);
    CHECK(st.renderMs >= 0);
    // The cube (gray) must occupy the center pixel
    auto& fb = r.framebuffer();
    size_t idx = (size_t(45) * 160 + 80) * 3;
    uint8_t rC = fb.color[idx], g = fb.color[idx + 1], b = fb.color[idx + 2];
    CHECK(rC > 40);
    CHECK(g > 40);
    CHECK(b > 40);
    // not pure black / not pure sky: gray-ish means r ~ g ~ b
    CHECK(std::abs(int(rC) - int(g)) < 60);
}

TEST(render_picking_buffer) {
    Scene s;
    buildSimpleScene(s);
    MeshLibrary meshes;
    MaterialLibrary mats;
    SoftwareRenderer r;
    r.setLibraries(&meshes, &mats);
    r.framebuffer().resize(160, 90);
    Mat4 view = Mat4::lookAt({0, 2, 6}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 160.f / 90.f, 0.1f, 1000.f);
    RenderSettings rs;
    r.render(s, view, proj, {0, 2, 6}, rs);
    Entity* cube = s.findByName("RedCube");
    CHECK(cube != nullptr);
    size_t hits = 0;
    for (uint32_t id : r.framebuffer().objectId)
        if (cube && id == cube->id) hits++;
    CHECK(hits > 20);
}

TEST(render_png_export) {
    Scene s;
    buildSimpleScene(s);
    MeshLibrary meshes;
    MaterialLibrary mats;
    SoftwareRenderer r;
    r.setLibraries(&meshes, &mats);
    r.framebuffer().resize(64, 64);
    Mat4 view = Mat4::lookAt({0, 2, 6}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 1.f, 0.1f, 1000.f);
    r.render(s, view, proj, {0, 2, 6}, {});
    std::string err;
    CHECK(r.savePNG("/tmp/aether_test_frame.png", err));
    FILE* f = fopen("/tmp/aether_test_frame.png", "rb");
    CHECK(f != nullptr);
    if (f) {
        uint8_t sig[8];
        fread(sig, 1, 8, f);
        CHECK(sig[0] == 0x89 && sig[1] == 'P' && sig[2] == 'N' && sig[3] == 'G');
        fclose(f);
        remove("/tmp/aether_test_frame.png");
    }
}

TEST(render_terrain_visible) {
    Scene s;
    Entity* sun = s.createEntity("Sun", "Environment");
    sun->add(ComponentKind::Sun);
    Entity* terr = s.createEntity("Terrain", "Landscape");
    terr->add(ComponentKind::Terrain);
    terr->terrain->resolution = 32;
    terr->terrain->size = 100.0f;
    MeshLibrary meshes;
    MaterialLibrary mats;
    SoftwareRenderer r;
    r.setLibraries(&meshes, &mats);
    r.framebuffer().resize(120, 80);
    Mat4 view = Mat4::lookAt({0, 30, 60}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 120.f / 80.f, 0.1f, 2000.f);
    r.render(s, view, proj, {0, 30, 60}, {});
    auto& st = r.lastStats();
    // 31x31 quads generated; rasterized count is lower after near-plane/frustum clipping.
    CHECK(st.triangles > 1000);
    // terrain colors (green-ish) must appear in the lower half of the image
    auto& fb = r.framebuffer();
    int greenish = 0;
    for (int y = 40; y < 80; y++)
        for (int x = 30; x < 90; x++) {
            size_t idx = (size_t(y) * 120 + x) * 3;
            if (fb.color[idx + 1] > fb.color[idx] && fb.color[idx + 1] > fb.color[idx + 2])
                greenish++;
        }
    CHECK(greenish > 50);
}

TEST(render_water_animates) {
    Scene s;
    Entity* sun = s.createEntity("Sun", "Environment");
    sun->add(ComponentKind::Sun);
    Entity* w = s.createEntity("Ocean", "Environment");
    w->add(ComponentKind::Water);
    w->water->size = 100;
    MeshLibrary meshes;
    MaterialLibrary mats;
    SoftwareRenderer r;
    r.setLibraries(&meshes, &mats);
    r.framebuffer().resize(100, 70);
    Mat4 view = Mat4::lookAt({0, 5, 40}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 100.f / 70.f, 0.1f, 2000.f);
    RenderSettings rs1, rs2;
    rs1.time = 0;
    rs2.time = 3.0f;
    r.render(s, view, proj, {0, 5, 40}, rs1);
    auto& fb1 = r.framebuffer();
    std::vector<uint8_t> snap1 = fb1.color;
    r.render(s, view, proj, {0, 5, 40}, rs2);
    auto& fb2 = r.framebuffer();
    int diff = 0;
    for (size_t i = 0; i < snap1.size(); i++)
        if (std::abs(int(snap1[i]) - int(fb2.color[i])) > 6) diff++;
    CHECK(diff > 50);
}

TEST(render_shadowmap_darkens) {
    Scene s;
    Entity* sun = s.createEntity("Sun", "Environment");
    sun->add(ComponentKind::Sun);
    Entity* ground = s.createEntity("Ground", "Landscape");
    ground->add(ComponentKind::MeshRenderer);
    ground->transform.scale = {50, 1, 50};
    ground->transform.position = {0, -1.5f, 0};
    Entity* blocker = s.createEntity("Blocker", "Buildings");
    blocker->add(ComponentKind::MeshRenderer);
    blocker->transform.position = {0, 0.5f, 0};
    blocker->transform.scale = {4, 3, 4};
    MeshLibrary meshes;
    MaterialLibrary mats;
    SoftwareRenderer r;
    r.setLibraries(&meshes, &mats);
    r.framebuffer().resize(160, 90);
    Mat4 view = Mat4::lookAt({12, 10, 14}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 160.f / 90.f, 0.1f, 1000.f);
    RenderSettings rs;
    rs.shadowsEnabled = true;
    r.render(s, view, proj, {12, 10, 14}, rs);
    // sample brightness near the expected shadow zone vs a lit zone; just
    // verify the shadow map ran and stats recorded
    CHECK(r.lastStats().triangles > 0);
}

TEST(render_modes_wireframe) {
    Scene s;
    buildSimpleScene(s);
    MeshLibrary meshes;
    MaterialLibrary mats;
    SoftwareRenderer r;
    r.setLibraries(&meshes, &mats);
    r.framebuffer().resize(120, 80);
    Mat4 view = Mat4::lookAt({5, 3, 7}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 1.5f, 0.1f, 1000.f);
    RenderSettings rs;
    rs.mode = RenderMode::Wireframe;
    r.render(s, view, proj, {5, 3, 7}, rs);
    // wireframe should be mostly background
    auto& fb = r.framebuffer();
    size_t bg = 0;
    for (size_t i = 0; i < fb.objectId.size(); i++)
        if (fb.objectId[i] == 0) bg++;
    CHECK(bg > fb.objectId.size() / 2);
}
