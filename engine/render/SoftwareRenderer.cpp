// AETHER ENGINE - software renderer implementation (v0.1 reference backend)
#include "SoftwareRenderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../third_party/stb/stb_image_write.h"
#include "../core/Log.h"

namespace aether {

static double nowMs() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

static const EntityId kGizmoX = 0xF0000001;
static const EntityId kGizmoY = 0xF0000002;
static const EntityId kGizmoZ = 0xF0000003;

// ---------------------------------------------------------------------------
// Framebuffer
// ---------------------------------------------------------------------------
void Framebuffer::resize(int w, int h) {
    width = w;
    height = h;
    color.assign(size_t(w) * h * 3, 0);
    depth.assign(size_t(w) * h, 1.0f);
    objectId.assign(size_t(w) * h, 0);
}

void Framebuffer::clear(const Vec3& c) {
    for (size_t i = 0; i < size_t(width) * height; i++) {
        color[i * 3 + 0] = uint8_t(c.x * 255);
        color[i * 3 + 1] = uint8_t(c.y * 255);
        color[i * 3 + 2] = uint8_t(c.z * 255);
        depth[i] = 1.0f;
        objectId[i] = 0;
    }
}

SoftwareRenderer::SoftwareRenderer() = default;

Ray SoftwareRenderer::screenRay(int px, int py, int width, int height, const Mat4& view,
                                const Mat4& projection) {
    float ndcX = (float(px) + 0.5f) / width * 2.0f - 1.0f;
    float ndcY = 1.0f - (float(py) + 0.5f) / height * 2.0f;
    Vec3 right{view.m[0][0], view.m[1][0], view.m[2][0]};
    Vec3 up{view.m[0][1], view.m[1][1], view.m[2][1]};
    Vec3 forward{-view.m[0][2], -view.m[1][2], -view.m[2][2]};
    Vec3 origin = -right * view.m[0][3] - up * view.m[1][3] - forward * view.m[2][3];
    float tanHalfFov = 1.0f / projection.m[1][1];
    float aspect = projection.m[1][1] / projection.m[0][0];
    Vec3 dir = (forward + right * (ndcX * tanHalfFov * aspect) + up * (ndcY * tanHalfFov)).normalized();
    return {origin, dir};
}

// ---------------------------------------------------------------------------
// Terrain cache
// ---------------------------------------------------------------------------
struct TerrainCacheKey {
    EntityId id;
    int resolution;
    float size, maxHeight, seed, noiseScale, snowAlt, sandAlt;
    bool operator==(const TerrainCacheKey& o) const {
        return id == o.id && resolution == o.resolution && size == o.size &&
               maxHeight == o.maxHeight && seed == o.seed && noiseScale == o.noiseScale &&
               snowAlt == o.snowAlt && sandAlt == o.sandAlt;
    }
};

static std::mutex terrainCacheMutex;
static std::vector<std::pair<TerrainCacheKey, Mesh>> terrainCache;

static const Mesh& buildTerrainMesh(TerrainComponent& t, EntityId id,
                                    std::vector<std::unique_ptr<Mesh>>& frameOwned) {
    TerrainCacheKey key{id, t.resolution, t.size, t.maxHeight, float(t.seed), t.noiseScale,
                        t.snowAltitude, t.sandAltitude};
    {
        std::lock_guard<std::mutex> lock(terrainCacheMutex);
        for (auto& [k, m] : terrainCache)
            if (k == key) return m;
    }
    if (!t.generated || t.heights.empty()) t.generate();
    auto mesh = std::make_unique<Mesh>();
    int res = std::clamp(t.resolution, 8, 512);
    float half = t.size * 0.5f;
    mesh->positions.reserve(size_t(res) * res);
    for (int z = 0; z < res; z++)
        for (int x = 0; x < res; x++) {
            float u = float(x) / (res - 1), v = float(z) / (res - 1);
            float h = t.heights[size_t(z) * t.resolution + x];
            mesh->positions.push_back({-half + u * t.size, h, -half + v * t.size});
            mesh->uvs.push_back({u, v});
        }
    mesh->colors.resize(mesh->positions.size());
    for (int z = 0; z < res; z++)
        for (int x = 0; x < res; x++) {
            float wx = -half + (float(x) / (res - 1)) * t.size;
            float wz = -half + (float(z) / (res - 1)) * t.size;
            mesh->colors[size_t(z) * res + x] = t.layerColorAtWorld(wx, wz);
        }
    for (int z = 0; z < res - 1; z++)
        for (int x = 0; x < res - 1; x++) {
            uint32_t a = uint32_t(z * res + x), b = a + 1, c = uint32_t((z + 1) * res + x),
                     d = c + 1;
            mesh->indices.insert(mesh->indices.end(), {a, c, b, b, c, d});
        }
    auto hAt = [&](int x, int z) {
        x = std::clamp(x, 0, res - 1);
        z = std::clamp(z, 0, res - 1);
        return t.heights[size_t(z) * t.resolution + x];
    };
    mesh->normals.resize(mesh->positions.size());
    float step = t.size / (res - 1);
    for (int z = 0; z < res; z++)
        for (int x = 0; x < res; x++) {
            float dx = hAt(x + 1, z) - hAt(x - 1, z);
            float dz = hAt(x, z + 1) - hAt(x, z - 1);
            mesh->normals[size_t(z) * res + x] = Vec3(-dx, 2 * step, -dz).normalized();
        }
    mesh->computeBounds();
    std::lock_guard<std::mutex> lock(terrainCacheMutex);
    if (terrainCache.size() > 8) terrainCache.clear();
    terrainCache.push_back({key, Mesh(*mesh)});
    frameOwned.push_back(std::move(mesh));
    return *frameOwned.back();
}

// ---------------------------------------------------------------------------
// Main frame
// ---------------------------------------------------------------------------
void SoftwareRenderer::render(const Scene& scene, const Mat4& view, const Mat4& projection,
                              const Vec3& cameraPos, const RenderSettings& settings) {
    double t0 = nowMs();
    view_ = view;
    proj_ = projection;
    vp_ = proj_ * view_;
    camPos_ = cameraPos;
    settings_ = settings;
    frameOwnedMeshes_.clear();
    scene_ = &scene;

    stats_ = RenderStats();
    stats_.width = fb_.width;
    stats_.height = fb_.height;

    sunDir_ = Vec3(0.4f, 0.8f, 0.2f).normalized();
    sunColor_ = Vec3(1, 0.95f, 0.85f);
    sunIntensity_ = 0;
    for (auto* e : scene.listEntities()) {
        if (e->sun) {
            if (e->sun->dayNightCycle)
                e->sun->timeOfDay =
                    std::fmod(e->sun->timeOfDay + settings.time * e->sun->cycleSpeed, 24.0f);
            sunDir_ = e->sun->sunDirection();
            sunColor_ = e->sun->sunColor();
            sunIntensity_ = e->sun->intensity;
            break;
        }
    }
    if (sunIntensity_ == 0) {
        for (auto* e : scene.listEntities()) {
            if (e->light && e->light->type == int(LightType::Directional)) {
                sunDir_ = e->transform.rotation().rotate(Vec3(0, 1, 0)).normalized();
                sunColor_ = e->light->color;
                sunIntensity_ = e->light->intensity;
                break;
            }
        }
    }
    if (sunDir_.y < -0.05f) {
        sunIntensity_ = std::max(sunIntensity_, 0.15f);
        sunColor_ = Vec3(0.55f, 0.65f, 0.9f);
        sunDir_ = Vec3(sunDir_.x, -sunDir_.y, sunDir_.z).normalized();
    }
    cloudDim_ = 1.0f;
    for (auto* e : scene.listEntities())
        if (e->clouds && e->clouds->enabled && e->visible) {
            cloudDim_ = 1.0f - e->clouds->coverage * e->clouds->shadowOpacity * 0.7f;
            break;
        }
    fogOverride_ = nullptr;
    for (auto* e : scene.listEntities())
        if (e->fog && e->fog->enabled && e->visible) {
            fogOverride_ = e->fog.get();
            break;
        }
    gizmoPosition_ = Vec3();
    if (settings_.selectedEntity) {
        Entity* sel = scene.getEntity(settings_.selectedEntity);
        if (sel) gizmoPosition_ = sel->transform.position;
    }

    gatherLights(scene);
    clearFrame();
    drawSky(scene);
    drawClouds(scene, settings_.time);

    bool shadows = settings_.shadowsEnabled && sunIntensity_ > 0.05f &&
                   settings_.mode == RenderMode::Lit;

    opaqueQueue_.clear();
    transparentQueue_.clear();
    for (auto* e : scene.listEntities()) {
        if (!e->visible) continue;
        if (e->terrain) {
            const Mesh& tm = buildTerrainMesh(*e->terrain, e->id, frameOwnedMeshes_);
            opaqueQueue_.push_back({&tm, e->transform.matrix(), e->id, nullptr, false, true});
            continue;
        }
        if (e->water) {
            transparentQueue_.push_back({nullptr, e->transform.matrix(), e->id, nullptr, true, false});
            continue;
        }
        if (!e->meshRenderer || !e->meshRenderer->visible) continue;
        std::shared_ptr<Mesh> mesh;
        if (!e->meshRenderer->meshAsset.empty())
            mesh = meshes_->get(e->meshRenderer->meshAsset);
        else
            mesh = meshes_->primitive("cube");
        if (!mesh) continue;
        std::shared_ptr<Material> mat;
        if (!e->meshRenderer->materialAsset.empty())
            mat = materials_->get(e->meshRenderer->materialAsset);
        bool transparent = mat && mat->opacity < 0.999f;
        Queued q{mesh.get(), e->transform.matrix(), e->id, mat, transparent,
                 e->meshRenderer->castShadows};
        (transparent ? transparentQueue_ : opaqueQueue_).push_back(q);
    }

    if (shadows) renderShadowMap(scene);

    for (auto& q : opaqueQueue_) drawEntityMesh(q);
    for (auto& q : transparentQueue_) {
        Entity* e = scene.getEntity(q.entityId);
        if (e && e->water)
            drawWater(*e, settings_.time);
        else if (q.mesh)
            drawEntityMesh(q);
    }

    if (settings_.drawGrid) drawGrid();
    if (settings_.drawGizmos && settings_.selectedEntity) drawGizmo(settings_.selectedEntity);

    stats_.renderMs = nowMs() - t0;
}

void SoftwareRenderer::clearFrame() { fb_.clear(Vec3(0.1f, 0.15f, 0.25f)); }

void SoftwareRenderer::gatherLights(const Scene& scene) {
    pointLightPos_.clear();
    pointLightColor_.clear();
    pointLightRange_.clear();
    for (auto* e : scene.listEntities()) {
        if (!e->light || !e->visible) continue;
        if (e->light->type == int(LightType::Directional)) continue;
        pointLightPos_.push_back(e->transform.position);
        float f = e->light->type == int(LightType::Spot) ? 0.9f : 1.0f;
        pointLightColor_.push_back(e->light->color * e->light->intensity * f);
        pointLightRange_.push_back(std::max(0.5f, e->light->range));
    }
}

// ---------------------------------------------------------------------------
// Sky
// ---------------------------------------------------------------------------
void SoftwareRenderer::drawSky(const Scene& scene) {
    const SkyComponent* sky = nullptr;
    for (auto* e : scene.listEntities())
        if (e->sky && e->visible) {
            sky = e->sky.get();
            break;
        }
    Vec3 zenith = sky ? sky->zenithColor : Vec3(0.16f, 0.36f, 0.75f);
    Vec3 horizon = sky ? sky->horizonColor : Vec3(0.72f, 0.82f, 0.94f);
    Vec3 sunset = sky ? sky->sunsetColor : Vec3(0.98f, 0.48f, 0.22f);
    float density = sky ? std::max(0.05f, sky->atmosphereDensity) : 1.0f;
    float stars = 0.0f;
    if (sky && sky->drawStars)
        stars = std::clamp(std::max(sky->starIntensity, -sunDir_.y), 0.f, 1.f);

    float sunLow = std::clamp(-sunDir_.y * 4.0f, 0.0f, 1.0f);
    zenith = lerp(zenith, sunset * 0.4f, sunLow * 0.6f);
    horizon = lerp(horizon, sunset, sunLow * 0.8f);
    if (sunDir_.y < -0.05f) {
        zenith *= 0.18f;
        horizon *= 0.25f;
    }

    float sunSize = 1.0f;
    for (auto* e : scene.listEntities())
        if (e->sun) {
            sunSize = e->sun->sunSize;
            break;
        }
    float sunCos = std::cos(0.032f * std::max(0.2f, sunSize));

    for (int y = 0; y < fb_.height; y++) {
        for (int x = 0; x < fb_.width; x++) {
            Ray ray = screenRay(x, y, fb_.width, fb_.height, view_, proj_);
            float h = ray.direction.y;
            float t = std::pow(std::clamp(1.0f - std::max(0.0f, h), 0.0f, 1.0f),
                               1.0f / (0.5f + density));
            Vec3 c = lerp(zenith, horizon, t);
            float sd = dot(ray.direction, sunDir_);
            if (sd > 0) {
                c += sunColor_ * sunIntensity_ * 0.10f * std::pow(sd, 6.0f + 4.0f * density);
                if (sd > sunCos) c += sunColor_ * std::min(4.0f, sunIntensity_) * 0.8f;
            }
            if (stars > 0.01f && h > 0.0f) {
                float fx = std::floor(ray.direction.x * 260.0f);
                float fy = std::floor(ray.direction.y * 260.0f);
                float fz = std::floor(ray.direction.z * 260.0f);
                float cell = hash21(fx + fz * 57.0f, fy + fx * 131.0f);
                if (cell > 0.9972f)
                    c += Vec3(1, 1, 0.95f) * stars * (cell - 0.9972f) * 360.0f *
                         (0.6f + 0.4f * std::sin(settings_.time * 2.0f + cell * 90.0f));
            }
            size_t idx = (size_t(y) * fb_.width + x) * 3;
            fb_.color[idx + 0] = uint8_t(std::clamp(c.x, 0.f, 1.f) * 255);
            fb_.color[idx + 1] = uint8_t(std::clamp(c.y, 0.f, 1.f) * 255);
            fb_.color[idx + 2] = uint8_t(std::clamp(c.z, 0.f, 1.f) * 255);
        }
    }
}

// ---------------------------------------------------------------------------
// Shadow map
// ---------------------------------------------------------------------------
void SoftwareRenderer::renderShadowMap(const Scene& scene) {
    (void)scene;
    Vec3 center = camPos_ - sunDir_ * 40.0f;
    float extent = 90.0f;
    Vec3 eye = center + sunDir_ * 250.0f;
    Vec3 up = std::fabs(sunDir_.y) > 0.95f ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
    sunViewProj_ = Mat4::ortho(-extent, extent, -extent, extent, 1.0f, 600.0f) *
                   Mat4::lookAt(eye, center, up);
    shadowRes_ = settings_.quality == QualityProfile::Low
                     ? 512
                     : (settings_.quality == QualityProfile::Ultra ? 2048 : 1024);
    shadowMap_.assign(size_t(shadowRes_) * shadowRes_, 255);

    auto drawDepth = [&](const Mesh& mesh, const Mat4& model) {
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            Vec3 p[3];
            bool ok = true;
            for (int k = 0; k < 3; k++) {
                Vec3 wp = model.transformPoint(mesh.positions[mesh.indices[i + k]]);
                Vec3 sc = sunViewProj_.transformPoint(wp);
                if (sc.z < -1 || sc.z > 1 || std::fabs(sc.x) > 1.2f || std::fabs(sc.y) > 1.2f) {
                    ok = false;
                    break;
                }
                p[k] = sc;
            }
            if (!ok) continue;
            int x0 = int((p[0].x * 0.5f + 0.5f) * shadowRes_);
            int y0 = int((p[0].y * 0.5f + 0.5f) * shadowRes_);
            int x1 = int((p[1].x * 0.5f + 0.5f) * shadowRes_);
            int y1 = int((p[1].y * 0.5f + 0.5f) * shadowRes_);
            int x2 = int((p[2].x * 0.5f + 0.5f) * shadowRes_);
            int y2 = int((p[2].y * 0.5f + 0.5f) * shadowRes_);
            int minX = std::max(0, std::min({x0, x1, x2}));
            int maxX = std::min(shadowRes_ - 1, std::max({x0, x1, x2}));
            int minY = std::max(0, std::min({y0, y1, y2}));
            int maxY = std::min(shadowRes_ - 1, std::max({y0, y1, y2}));
            float area = float((x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0));
            if (std::fabs(area) < 1e-6f) continue;
            for (int y = minY; y <= maxY; y++)
                for (int x = minX; x <= maxX; x++) {
                    float w0 = float((x1 - x) * (y2 - y) - (x2 - x) * (y1 - y)) / area;
                    float w1 = float((x2 - x) * (y0 - y) - (x0 - x) * (y2 - y)) / area;
                    float w2 = 1 - w0 - w1;
                    if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                    float z = w0 * p[0].z + w1 * p[1].z + w2 * p[2].z;
                    uint8_t stored = uint8_t(std::clamp(z * 0.5f + 0.5f, 0.f, 1.f) * 255.0f);
                    uint8_t& slot = shadowMap_[size_t(y) * shadowRes_ + x];
                    if (stored < slot) slot = stored;
                }
        }
    };

    for (auto& q : opaqueQueue_) {
        if (!q.castShadows || !q.mesh) continue;
        drawDepth(*q.mesh, q.model);
    }
    stats_.drawCalls += opaqueQueue_.size();
}

bool SoftwareRenderer::sampleShadow(const Vec3& worldPos) const {
    Vec3 sc = sunViewProj_.transformPoint(worldPos);
    if (sc.x < -1 || sc.x > 1 || sc.y < -1 || sc.y > 1 || sc.z < -1 || sc.z > 1) return true;
    float u = (sc.x * 0.5f + 0.5f) * shadowRes_;
    float v = (sc.y * 0.5f + 0.5f) * shadowRes_;
    float ref = (sc.z * 0.5f + 0.5f) * 255.0f;
    int lit = 0, total = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            int x = std::clamp(int(u) + dx, 0, shadowRes_ - 1);
            int y = std::clamp(int(v) + dy, 0, shadowRes_ - 1);
            total++;
            if (float(shadowMap_[size_t(y) * shadowRes_ + x]) + 2.5f >= ref) lit++;
        }
    return lit > 0;
}

// ---------------------------------------------------------------------------
// Shading
// ---------------------------------------------------------------------------
Vec3 SoftwareRenderer::shadePixel(const Vec3& pos, const Vec3& nIn, const Vec2&,
                                  const Vec3& albedoIn, const Material& mat, float viewDist,
                                  EntityId, const Vec3&) {
    Vec3 n = nIn.normalized();
    Vec3 V = (camPos_ - pos).normalized();
    if (dot(n, V) < 0) n = -n;

    Vec3 albedo = mat.baseColor * albedoIn;
    float sunVis = 1.0f;
    if (settings_.shadowsEnabled && !shadowMap_.empty())
        sunVis = sampleShadow(pos) ? 1.0f : 0.15f;

    Vec3 skyAmb = lerp(Vec3(0.25f, 0.3f, 0.4f), Vec3(0.5f, 0.6f, 0.8f), n.y * 0.5f + 0.5f);
    float dayFactor = clampf(sunDir_.y * 2.0f + 0.35f, 0.05f, 1.0f);
    Vec3 ambient = skyAmb * 0.35f * dayFactor;

    Vec3 L = sunDir_;
    float ndl = std::max(dot(n, L), 0.0f);
    float shadow = sunVis * cloudDim_;
    Vec3 H = (L + V).normalized();
    float rough = clampf(mat.roughness, 0.03f, 1.0f);
    float shininess = lerpf(8.0f, 512.0f, (1.0f - rough) * (1.0f - rough));
    Vec3 F0 = lerp(Vec3(0.04f), albedo, mat.metallic);
    float specMask = lerpf(1.0f, clampf(albedo.x * 0.3f + albedo.y * 0.4f + albedo.z * 0.3f, 0, 1),
                           mat.metallic);
    float spec = std::pow(std::max(dot(n, H), 0.0f), shininess) * specMask;
    float fres = F0.x + (1 - F0.x) * std::pow(1.0f - std::max(dot(n, V), 0.0f), 5.0f);
    Vec3 color = albedo * ambient +
                 albedo * sunColor_ * (sunIntensity_ * 0.25f) * ndl * shadow +
                 sunColor_ * (sunIntensity_ * 0.25f) * spec * shadow * (0.2f + 0.8f * fres) +
                 albedo * mat.emissiveColor * mat.emissiveStrength;

    for (size_t i = 0; i < pointLightPos_.size(); i++) {
        Vec3 d = pointLightPos_[i] - pos;
        float dist = d.length();
        float range = pointLightRange_[i];
        if (dist > range) continue;
        Vec3 l = d / dist;
        float att = clampf(1.0f - dist / range, 0.f, 1.f);
        att *= att;
        float pnl = std::max(dot(n, l), 0.0f);
        color += albedo * pointLightColor_[i] * 0.1f * pnl * att;
    }

    if (fogOverride_ && fogOverride_->enabled) {
        const FogComponent* fog = fogOverride_;
        float heightFactor = std::exp(-std::max(0.0f, pos.y) * fog->heightFalloff);
        float amount = 1.0f - std::exp(-viewDist * fog->density * heightFactor);
        Vec3 fogColor = fog->color;
        float sunAmt = std::pow(std::max(dot(V, -sunDir_), 0.0f), 3.0f) * fog->anisotropy;
        fogColor = lerp(fogColor, sunColor_, sunAmt * 0.6f * clampf(sunIntensity_, 0, 1));
        color = lerp(color, fogColor, clampf(amount, 0.f, 1.f));
    }

    color *= settings_.exposure;
    color = Vec3((color.x * (2.51f * color.x + 0.03f)) / (color.x * (2.43f * color.x + 0.59f) + 0.14f),
                 (color.y * (2.51f * color.y + 0.03f)) / (color.y * (2.43f * color.y + 0.59f) + 0.14f),
                 (color.z * (2.51f * color.z + 0.03f)) / (color.z * (2.43f * color.z + 0.59f) + 0.14f));
    return Vec3(clampf(color.x, 0, 1), clampf(color.y, 0, 1), clampf(color.z, 0, 1));
}

// ---------------------------------------------------------------------------
// Rasterization
// ---------------------------------------------------------------------------
static Vec3 projectClip(const Vec4& clip, int width, int height) {
    float w = clip.w;
    if (std::fabs(w) < 1e-6f) w = w < 0 ? -1e-6f : 1e-6f;
    float ndcX = clip.x / w, ndcY = clip.y / w, ndcZ = clip.z / w;
    return {(ndcX * 0.5f + 0.5f) * width, (1.0f - (ndcY * 0.5f + 0.5f)) * height, ndcZ};
}

void SoftwareRenderer::rasterizeTriangle(Vertex a, Vertex b, Vertex c, const Material& mat,
                                         EntityId id, bool wireframe, bool writeDepth, bool blend,
                                         const Vec3* overrideColor) {
    const float eps = 1e-3f;
    Vertex poly[5];
    poly[0] = a;
    poly[1] = b;
    poly[2] = c;
    Vertex out[5];
    int outN = 0;
    for (int i = 0; i < 3; i++) {
        Vertex cur = poly[i], nxt = poly[(i + 1) % 3];
        bool curIn = cur.clip.w > eps, nxtIn = nxt.clip.w > eps;
        if (curIn && outN < 5) out[outN++] = cur;
        if (curIn != nxtIn && outN < 5) {
            float t = (eps - cur.clip.w) / (nxt.clip.w - cur.clip.w);
            Vertex v;
            v.clip.x = cur.clip.x + (nxt.clip.x - cur.clip.x) * t;
            v.clip.y = cur.clip.y + (nxt.clip.y - cur.clip.y) * t;
            v.clip.z = cur.clip.z + (nxt.clip.z - cur.clip.z) * t;
            v.clip.w = eps;
            v.worldPos = cur.worldPos + (nxt.worldPos - cur.worldPos) * t;
            v.normal = (cur.normal + (nxt.normal - cur.normal) * t).normalized();
            v.uv = cur.uv + (nxt.uv - cur.uv) * t;
            v.color = cur.color + (nxt.color - cur.color) * t;
            out[outN++] = v;
        }
    }
    if (outN < 3) return;

    Vec3 p0 = projectClip(out[0].clip, fb_.width, fb_.height);
    Vec3 p1 = projectClip(out[1].clip, fb_.width, fb_.height);
    Vec3 p2 = projectClip(out[2].clip, fb_.width, fb_.height);
    float area = (p1.x - p0.x) * (p2.y - p0.y) - (p2.x - p0.x) * (p1.y - p0.y);
    if (std::fabs(area) < 1e-5f) return;
    stats_.triangles++;

    if (wireframe) {
        for (int i = 0; i < 3; i++)
            rasterLine3D(out[i].worldPos, out[(i + 1) % 3].worldPos, Vec3(0.25f, 0.9f, 0.45f), 1);
        return;
    }

    int minX = std::max(0, int(std::min({p0.x, p1.x, p2.x})));
    int maxX = std::min(fb_.width - 1, int(std::max({p0.x, p1.x, p2.x})) + 1);
    int minY = std::max(0, int(std::min({p0.y, p1.y, p2.y})));
    int maxY = std::min(fb_.height - 1, int(std::max({p0.y, p1.y, p2.y})) + 1);
    if (minX > maxX || minY > maxY) return;

    const Vertex* verts[3] = {&out[0], &out[1], &out[2]};
    Vec3 scr[3] = {p0, p1, p2};
    float invW[3];
    for (int i = 0; i < 3; i++) invW[i] = 1.0f / std::max(verts[i]->clip.w, 1e-6f);

    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((scr[1].x - px) * (scr[2].y - py) - (scr[2].x - px) * (scr[1].y - py)) / area;
            float w1 = ((scr[2].x - px) * (scr[0].y - py) - (scr[0].x - px) * (scr[2].y - py)) / area;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            float z = w0 * scr[0].z + w1 * scr[1].z + w2 * scr[2].z;
            size_t idx = size_t(y) * fb_.width + x;
            if (z >= fb_.depth[idx]) continue;
            if (writeDepth) fb_.depth[idx] = z;
            if (!blend) fb_.objectId[idx] = id;

            float wInterp = w0 * invW[0] + w1 * invW[1] + w2 * invW[2];
            float corr[3] = {w0 * invW[0] / wInterp, w1 * invW[1] / wInterp, w2 * invW[2] / wInterp};
            Vec3 worldPos, normal, vcol(0, 0, 0);
            Vec2 uv;
            for (int i = 0; i < 3; i++) {
                float t = corr[i];
                worldPos += verts[i]->worldPos * t;
                normal += verts[i]->normal * t;
                vcol += verts[i]->color * t;
                uv += verts[i]->uv * t;
            }
            if (overrideColor) vcol = *overrideColor;
            float viewDist = (worldPos - camPos_).length();

            Vec3 col;
            switch (settings_.mode) {
                case RenderMode::Unlit:
                case RenderMode::Materials: {
                    col = mat.baseColor * vcol * settings_.exposure;
                    col = Vec3(clampf(col.x, 0, 1), clampf(col.y, 0, 1), clampf(col.z, 0, 1));
                    break;
                }
                case RenderMode::LightingOnly: {
                    Material gray;
                    gray.baseColor = Vec3(0.75f);
                    gray.roughness = mat.roughness;
                    gray.metallic = mat.metallic;
                    gray.emissiveColor = mat.emissiveColor;
                    gray.emissiveStrength = mat.emissiveStrength;
                    col = shadePixel(worldPos, normal, uv, Vec3(1, 1, 1), gray, viewDist, id, {});
                    break;
                }
                default:
                    col = shadePixel(worldPos, normal, uv, vcol, mat, viewDist, id, {});
                    break;
            }

            uint8_t* dst = &fb_.color[idx * 3];
            if (blend) {
                float alpha = clampf(mat.opacity > 0.999f ? 0.85f : mat.opacity, 0.f, 1.f);
                dst[0] = uint8_t(col.x * 255 * alpha + dst[0] * (1 - alpha));
                dst[1] = uint8_t(col.y * 255 * alpha + dst[1] * (1 - alpha));
                dst[2] = uint8_t(col.z * 255 * alpha + dst[2] * (1 - alpha));
            } else {
                dst[0] = uint8_t(col.x * 255);
                dst[1] = uint8_t(col.y * 255);
                dst[2] = uint8_t(col.z * 255);
            }
        }
    }
}

void SoftwareRenderer::drawEntityMesh(const Queued& q) {
    const Mesh& mesh = *q.mesh;
    Material fallback;
    const Material& mat = q.material ? *q.material : fallback;
    bool wire = settings_.mode == RenderMode::Wireframe;
    bool blend = q.transparent;
    bool writeDepth = !blend;
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        Vertex v[3];
        for (int k = 0; k < 3; k++) {
            uint32_t idx = mesh.indices[i + k];
            if (idx >= mesh.positions.size()) break;
            Vec3 lp = mesh.positions[idx];
            Vec3 wp = q.model.transformPoint(lp);
            Vec3 n = idx < mesh.normals.size() ? q.model.transformVector(mesh.normals[idx])
                                               : Vec3(0, 1, 0);
            v[k].worldPos = wp;
            v[k].normal = n.normalized();
            v[k].uv = idx < mesh.uvs.size() ? mesh.uvs[idx] : Vec2();
            v[k].color = idx < mesh.colors.size() ? mesh.colors[idx] : Vec3(1, 1, 1);
            v[k].clip = vp_.transformPoint4(wp);
        }
        Vec3 e1 = v[1].worldPos - v[0].worldPos;
        Vec3 e2 = v[2].worldPos - v[0].worldPos;
        if (!blend && !wire && dot(cross(e1, e2), camPos_ - v[0].worldPos) <= 0) continue;
        rasterizeTriangle(v[0], v[1], v[2], mat, q.entityId, wire, writeDepth, blend, nullptr);
    }
    stats_.drawCalls++;
}

// ---------------------------------------------------------------------------
// Water
// ---------------------------------------------------------------------------
void SoftwareRenderer::drawWater(const Entity& e, float time) {
    const WaterComponent& w = *e.water;
    int gridN = 48;
    float size = w.size;
    Mat4 model = e.transform.matrix();
    Material wmat;
    wmat.baseColor = Vec3(1, 1, 1);
    wmat.roughness = 0.08f;
    wmat.metallic = 0.0f;
    wmat.opacity = clampf(1.0f - w.transparency * 0.8f, 0.08f, 1.0f);

    Vec3 skyRefl{0.5f, 0.65f, 0.85f};
    for (auto* ent : scene_->listEntities())
        if (ent->sky) {
            skyRefl = ent->sky->horizonColor;
            break;
        }

    auto waveH = [&](float x, float z, float* nxOut, float* nzOut) {
        float t = time * w.waveSpeed;
        float h = w.waveHeight *
                  (std::sin(x * 0.14f + t) * 0.6f + std::sin(z * 0.21f + t * 1.4f) * 0.4f +
                   std::sin((x + z) * 0.09f - t * 0.7f) * 0.35f);
        if (nxOut)
            *nxOut = w.waveHeight * (0.6f * 0.14f * std::cos(x * 0.14f + t) +
                                     0.35f * 0.09f * std::cos((x + z) * 0.09f - t * 0.7f));
        if (nzOut)
            *nzOut = w.waveHeight * (0.4f * 0.21f * std::cos(z * 0.21f + t * 1.4f) +
                                     0.35f * 0.09f * std::cos((x + z) * 0.09f - t * 0.7f));
        return h;
    };

    for (int gz = 0; gz < gridN; gz++)
        for (int gx = 0; gx < gridN; gx++) {
            float u0 = float(gx) / gridN - 0.5f, v0 = float(gz) / gridN - 0.5f;
            float u1 = float(gx + 1) / gridN - 0.5f, v1 = float(gz + 1) / gridN - 0.5f;
            Vertex quad[4];
            Vec2 corners[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            bool skip = false;
            for (int k = 0; k < 4; k++) {
                float lx = corners[k].x * size, lz = corners[k].y * size;
                float nx, nz;
                float h = waveH(lx, lz, &nx, &nz);
                Vec3 lp(lx, w.level + h, lz);
                Vec3 wp = model.transformPoint(lp);
                quad[k].worldPos = wp;
                quad[k].normal =
                    model.transformVector(Vec3(-nx * 8.0f, 1.0f, -nz * 8.0f)).normalized();
                quad[k].clip = vp_.transformPoint4(wp);
                quad[k].color = lerp(w.deepColor, w.shallowColor,
                                     clampf(h / std::max(0.05f, w.waveHeight) * 0.5f + 0.5f, 0, 1));
                if (quad[k].clip.w <= 0.01f) skip = true;
            }
            if (skip) continue;
            (void)skyRefl;
            (void)w.foam;
            rasterizeTriangle(quad[0], quad[1], quad[2], wmat, e.id, false, false, true, nullptr);
            rasterizeTriangle(quad[0], quad[2], quad[3], wmat, e.id, false, false, true, nullptr);
        }
    stats_.drawCalls++;
}

// ---------------------------------------------------------------------------
// Clouds
// ---------------------------------------------------------------------------
void SoftwareRenderer::drawClouds(const Scene& scene, float time) {
    const CloudsComponent* cl = nullptr;
    for (auto* e : scene.listEntities())
        if (e->clouds && e->clouds->enabled && e->visible) {
            cl = e->clouds.get();
            break;
        }
    if (!cl || cl->coverage <= 0.001f) return;
    if (settings_.mode == RenderMode::Wireframe || settings_.mode == RenderMode::Unlit) return;

    Vec3 right = view_.right();
    Vec3 up = view_.up();
    float windPhase = time * cl->windSpeed * 0.4f;
    Vec3 windDir = cl->windDirection.normalized();
    int puffs = settings_.quality == QualityProfile::Low ? 40 : 90;

    for (int i = 0; i < puffs; i++) {
        float fx = hash11(i * 17.13f) - 0.5f;
        float fz = hash11(i * 31.71f) - 0.5f;
        float fy = hash11(i * 7.77f);
        float radius = 220.0f + hash11(i * 3.3f) * 480.0f;
        float px = fx * 9000.0f + windDir.x * windPhase;
        float pz = fz * 9000.0f + windDir.z * windPhase;
        float py = cl->altitude + fy * cl->thickness * 180.0f;
        px = camPos_.x + std::fmod(px - camPos_.x + 4500.0f, 9000.0f) - 4500.0f;
        pz = camPos_.z + std::fmod(pz - camPos_.z + 4500.0f, 9000.0f) - 4500.0f;
        Vec3 center(px, py, pz);
        float dist = (center - camPos_).length();
        if (dist > cl->renderDistance || dist < 50.0f) continue;

        Vec3 quad[4];
        Vec2 corners[4] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (int k = 0; k < 4; k++) {
            quad[k] = center + right * (corners[k].x * radius) + up * (corners[k].y * radius * 0.55f);
        }
        Vec4 c0c = vp_.transformPoint4(quad[0]);
        Vec4 c2c = vp_.transformPoint4(quad[2]);
        if (c0c.w < 1.0f && c2c.w < 1.0f) continue;
        auto toScreen = [&](const Vec4& c) {
            float w = std::max(c.w, 1e-6f);
            return Vec3((c.x / w * 0.5f + 0.5f) * fb_.width,
                        (1.0f - (c.y / w * 0.5f + 0.5f)) * fb_.height, c.z / w);
        };
        Vec3 c0 = toScreen(c0c), c2 = toScreen(c2c);
        int minX = std::max(0, int(std::min(c0.x, c2.x)));
        int maxX = std::min(fb_.width - 1, int(std::max(c0.x, c2.x)) + 1);
        int minY = std::max(0, int(std::min(c0.y, c2.y)));
        int maxY = std::min(fb_.height - 1, int(std::max(c0.y, c2.y)) + 1);
        if (minX > maxX || minY > maxY) continue;
        float depth = (c0.z + c2.z) * 0.5f;
        float cx = (c0.x + c2.x) * 0.5f, cy = (c0.y + c2.y) * 0.5f;
        float rx = std::max(1.0f, std::fabs(c2.x - c0.x) * 0.5f);
        float ry = std::max(1.0f, std::fabs(c2.y - c0.y) * 0.5f);

        float shade = clampf(0.55f + 0.45f * dot(Vec3(0, 1, 0), sunDir_), 0.3f, 1.0f);
        Vec3 puffColor = cl->color * shade;
        float sunLow = clampf(-sunDir_.y * 3.0f, 0.f, 1.f);
        puffColor = lerp(puffColor, Vec3(0.9f, 0.5f, 0.35f), sunLow * 0.7f);
        if (sunDir_.y < -0.05f) puffColor *= 0.25f;

        for (int y = minY; y <= maxY; y++)
            for (int x = minX; x <= maxX; x++) {
                float nx = (x - cx) / rx, ny = (y - cy) / ry;
                float r2 = nx * nx + ny * ny;
                if (r2 > 1.0f) continue;
                float edge = 1.0f - r2;
                float n = fbm2D((x + float(i) * 37.0f) * 0.02f, (y + float(i) * 91.0f) * 0.02f, 4);
                float alpha =
                    clampf(edge * (0.5f + n) * cl->coverage * 2.2f, 0.f, 1.f) *
                    clampf(cl->density + 0.25f, 0.f, 1.f);
                if (alpha < 0.01f) continue;
                size_t idx = size_t(y) * fb_.width + x;
                if (depth >= fb_.depth[idx]) continue;
                uint8_t* dst = &fb_.color[idx * 3];
                dst[0] = uint8_t(puffColor.x * 255 * alpha + dst[0] * (1 - alpha));
                dst[1] = uint8_t(puffColor.y * 255 * alpha + dst[1] * (1 - alpha));
                dst[2] = uint8_t(puffColor.z * 255 * alpha + dst[2] * (1 - alpha));
                if (alpha > 0.5f) fb_.depth[idx] = depth;
            }
        stats_.triangles++;
    }
    stats_.drawCalls++;
}

// ---------------------------------------------------------------------------
// Editor helpers
// ---------------------------------------------------------------------------
void SoftwareRenderer::rasterLine3D(const Vec3& a, const Vec3& b, const Vec3& color, float) {
    Vec4 ca = vp_.transformPoint4(a);
    Vec4 cb = vp_.transformPoint4(b);
    if (ca.w < 0.01f || cb.w < 0.01f) return;
    Vec3 pa((ca.x / ca.w * 0.5f + 0.5f) * fb_.width,
            (1.0f - (ca.y / ca.w * 0.5f + 0.5f)) * fb_.height, ca.z / ca.w);
    Vec3 pb((cb.x / cb.w * 0.5f + 0.5f) * fb_.width,
            (1.0f - (cb.y / cb.w * 0.5f + 0.5f)) * fb_.height, cb.z / cb.w);
    int steps = int(std::max(std::fabs(pb.x - pa.x), std::fabs(pb.y - pa.y))) + 1;
    steps = std::clamp(steps, 1, 4000);
    for (int i = 0; i <= steps; i++) {
        float t = float(i) / steps;
        int x = int(pa.x + (pb.x - pa.x) * t);
        int y = int(pa.y + (pb.y - pa.y) * t);
        float z = pa.z + (pb.z - pa.z) * t;
        if (x < 0 || y < 0 || x >= fb_.width || y >= fb_.height) continue;
        size_t idx = size_t(y) * fb_.width + x;
        if (z >= fb_.depth[idx]) continue;
        uint8_t* dst = &fb_.color[idx * 3];
        dst[0] = uint8_t(clampf(color.x, 0, 1) * 255);
        dst[1] = uint8_t(clampf(color.y, 0, 1) * 255);
        dst[2] = uint8_t(clampf(color.z, 0, 1) * 255);
    }
}

void SoftwareRenderer::drawGrid() {
    float extent = 60.0f;
    Vec3 cMinor(0.32f), cMajor(0.45f);
    for (int i = -int(extent); i <= int(extent); i++) {
        const Vec3& c = (i % 10 == 0) ? cMajor : cMinor;
        rasterLine3D({float(i), 0.001f, -extent}, {float(i), 0.001f, extent}, c, 1);
        rasterLine3D({-extent, 0.001f, float(i)}, {extent, 0.001f, float(i)}, c, 1);
    }
    rasterLine3D({-extent, 0.002f, 0}, {extent, 0.002f, 0}, Vec3(0.75f, 0.25f, 0.25f), 1);
    rasterLine3D({0, 0.002f, -extent}, {0, 0.002f, extent}, Vec3(0.25f, 0.35f, 0.85f), 1);
}

void SoftwareRenderer::drawGizmo(EntityId selected) {
    (void)selected;
    Vec3 pos = gizmoPosition_;
    float len = std::max(1.0f, (pos - camPos_).length() * 0.12f);
    auto handle = [&](Vec3 dir, Vec3 color, EntityId id) {
        Vec3 tip = pos + dir * len;
        rasterLine3D(pos, tip, color, 2);
        Vec4 ct = vp_.transformPoint4(tip);
        if (ct.w < 0.01f) return;
        int sx = int((ct.x / ct.w * 0.5f + 0.5f) * fb_.width);
        int sy = int((1.0f - (ct.y / ct.w * 0.5f + 0.5f)) * fb_.height);
        int r = 6;
        for (int y = -r; y <= r; y++)
            for (int x = -r; x <= r; x++) {
                if (x * x + y * y > r * r) continue;
                int px = sx + x, py = sy + y;
                if (px < 0 || py < 0 || px >= fb_.width || py >= fb_.height) continue;
                size_t idx = size_t(py) * fb_.width + px;
                fb_.color[idx * 3 + 0] = uint8_t(clampf(color.x, 0, 1) * 255);
                fb_.color[idx * 3 + 1] = uint8_t(clampf(color.y, 0, 1) * 255);
                fb_.color[idx * 3 + 2] = uint8_t(clampf(color.z, 0, 1) * 255);
                fb_.objectId[idx] = id;
            }
    };
    handle(Vec3(1, 0, 0), Vec3(0.9f, 0.2f, 0.2f), kGizmoX);
    handle(Vec3(0, 1, 0), Vec3(0.2f, 0.9f, 0.3f), kGizmoY);
    handle(Vec3(0, 0, 1), Vec3(0.25f, 0.4f, 0.95f), kGizmoZ);
}

bool SoftwareRenderer::savePNG(const std::string& path, std::string& errorOut) const {
    if (!stbi_write_png(path.c_str(), fb_.width, fb_.height, 3, fb_.color.data(), fb_.width * 3)) {
        errorOut = "failed to write PNG: " + path;
        return false;
    }
    return true;
}

} // namespace aether
