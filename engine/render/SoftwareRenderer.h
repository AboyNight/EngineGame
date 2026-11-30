// AETHER ENGINE - software renderer v0.1 (the reference backend).
//
// A real rasterizer: projection, viewport transform, z-buffer, per-pixel
// Blinn-Phong lighting, directional shadow map, analytic fog, sky gradient,
// sun disc + stars, animated water, terrain vertex layers, cloud billboards,
// object-ID picking buffer and translate-gizmo handles.
//
// The same scene + camera interface will be implemented by the GPU (Vulkan)
// backend; see docs/ARCHITECTURE.md for the backend plan.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../assets/Material.h"
#include "../assets/Mesh.h"
#include "../core/Math.h"
#include "../scene/Scene.h"

namespace aether {

enum class RenderMode { Lit = 0, Unlit = 1, Wireframe = 2, Materials = 3, LightingOnly = 4 };
enum class QualityProfile { Low = 0, Medium = 1, High = 2, Ultra = 3, Custom = 4 };

struct RenderStats {
    int width = 0, height = 0;
    uint64_t triangles = 0;
    uint64_t drawCalls = 0;
    double renderMs = 0;
};

struct Framebuffer {
    int width = 0, height = 0;
    std::vector<uint8_t> color;      // RGB8
    std::vector<float> depth;        // 0..1, 1 = far
    std::vector<uint32_t> objectId;  // entity id per pixel, 0 = none

    void resize(int w, int h);
    void clear(const Vec3& clearColor = {0, 0, 0});
};

struct RenderSettings {
    RenderMode mode = RenderMode::Lit;
    QualityProfile quality = QualityProfile::High;
    bool drawGrid = false;
    bool drawGizmos = false;
    EntityId selectedEntity = 0;
    float exposure = 1.0f;
    bool shadowsEnabled = true;
    float time = 0.0f;   // simulation time (water waves, clouds, day cycle)
};

struct Ray {
    Vec3 origin, direction;
};

class SoftwareRenderer {
public:
    SoftwareRenderer();

    void setLibraries(MeshLibrary* meshes, MaterialLibrary* materials) {
        meshes_ = meshes;
        materials_ = materials;
    }

    Framebuffer& framebuffer() { return fb_; }
    const RenderStats& lastStats() const { return stats_; }

    void render(const Scene& scene, const Mat4& view, const Mat4& projection,
                const Vec3& cameraPos, const RenderSettings& settings);

    // Camera helpers shared with the editor and the runtime.
    static Ray screenRay(int px, int py, int width, int height, const Mat4& view,
                         const Mat4& projection);

    bool savePNG(const std::string& path, std::string& errorOut) const;

private:
    struct Vertex {
        Vec4 clip;
        Vec3 worldPos;
        Vec3 normal;
        Vec2 uv;
        Vec3 color;
    };

    struct Queued {
        const Mesh* mesh;
        Mat4 model;
        EntityId entityId;
        std::shared_ptr<Material> material;
        bool transparent;
        bool castShadows;
    };

    Framebuffer fb_;
    RenderStats stats_;
    MeshLibrary* meshes_ = nullptr;
    MaterialLibrary* materials_ = nullptr;
    const Scene* scene_ = nullptr;
    std::vector<std::unique_ptr<Mesh>> frameOwnedMeshes_;
    float cloudDim_ = 1.0f;
    const FogComponent* fogOverride_ = nullptr;
    Vec3 gizmoPosition_;

    // Frame state
    Mat4 view_, proj_, vp_;
    Vec3 camPos_;
    RenderSettings settings_;
    Vec3 sunDir_, sunColor_;
    float sunIntensity_ = 0;
    std::vector<uint8_t> shadowMap_;
    int shadowRes_ = 1024;
    Mat4 sunViewProj_;
    float shadowTexel_ = 0;
    std::vector<Queued> opaqueQueue_, transparentQueue_;
    std::vector<Vec3> pointLightPos_, pointLightColor_;
    std::vector<float> pointLightRange_;

    void gatherLights(const Scene& scene);
    void renderShadowMap(const Scene& scene);
    void drawSky(const Scene& scene);
    void drawEntityMesh(const Queued& q);
    void drawTerrain(const Scene& scene);
    void drawWater(const Entity& e, float timeSeconds);
    void drawClouds(const Scene& scene, float timeSeconds);
    void drawGrid();
    void drawGizmo(EntityId selected);
    Vec3 shadePixel(const Vec3& pos, const Vec3& normal, const Vec2& uv,
                    const Vec3& albedo, const Material& mat, float viewDist, EntityId id,
                    const Vec3& extraLight);
    bool sampleShadow(const Vec3& worldPos) const;
    void rasterizeTriangle(Vertex v0, Vertex v1, Vertex v2, const Material& mat,
                           EntityId id, bool wireframe, bool writeDepth, bool blend,
                           const Vec3* overrideColor);
    void rasterLine3D(const Vec3& a, const Vec3& b, const Vec3& color, float thickness);
    void clearFrame();

    // Per-entity water handling: water entities are queued specially.
    bool entityIsWater(const Entity& e) { return e.water != nullptr; }
};

} // namespace aether
