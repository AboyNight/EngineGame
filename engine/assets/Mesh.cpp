// AETHER ENGINE - mesh implementation
#include "Mesh.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "../core/Log.h"

namespace aether {

void Mesh::computeNormals() {
    normals.assign(positions.size(), Vec3());
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        uint32_t a = indices[i], b = indices[i + 1], c = indices[i + 2];
        if (a >= positions.size() || b >= positions.size() || c >= positions.size()) continue;
        Vec3 n = cross(positions[b] - positions[a], positions[c] - positions[a]);
        normals[a] += n;
        normals[b] += n;
        normals[c] += n;
    }
    for (auto& n : normals) n = n.normalized();
}

void Mesh::computeBounds() {
    if (positions.empty()) {
        boundsMin = boundsMax = Vec3();
        return;
    }
    boundsMin = Vec3(1e30f, 1e30f, 1e30f);
    boundsMax = Vec3(-1e30f, -1e30f, -1e30f);
    for (auto& p : positions) {
        boundsMin = {std::min(boundsMin.x, p.x), std::min(boundsMin.y, p.y), std::min(boundsMin.z, p.z)};
        boundsMax = {std::max(boundsMax.x, p.x), std::max(boundsMax.y, p.y), std::max(boundsMax.z, p.z)};
    }
}

void Mesh::append(const Mesh& other, const Mat4& t) {
    uint32_t base = uint32_t(positions.size());
    for (auto& p : other.positions) positions.push_back(t.transformPoint(p));
    if (other.normals.size() == other.positions.size())
        for (auto& n : other.normals) normals.push_back(t.transformVector(n).normalized());
    else
        normals.resize(positions.size());
    if (other.uvs.size() == other.positions.size()) uvs.insert(uvs.end(), other.uvs.begin(), other.uvs.end());
    else uvs.resize(positions.size());
    for (auto i : other.indices) indices.push_back(base + i);
}

Mesh Mesh::makeLOD(int level) const {
    if (level <= 0) return *this;
    Mesh out;
    int stride = 1 << level;
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        if (i % (3 * stride) != 0) continue;
        for (int k = 0; k < 3; k++) {
            uint32_t idx = indices[i + k];
            if (idx < positions.size()) {
                out.positions.push_back(positions[idx]);
                out.normals.push_back(idx < normals.size() ? normals[idx] : Vec3(0, 1, 0));
                out.uvs.push_back(idx < uvs.size() ? uvs[idx] : Vec2());
            }
        }
    }
    out.indices.resize(out.positions.size());
    for (uint32_t i = 0; i < out.positions.size(); i++) out.indices[i] = i;
    out.computeBounds();
    return out;
}

namespace primitives {

Mesh cube(float size) {
    float h = size * 0.5f;
    Mesh m;
    Vec3 faces[6][4] = {
        {{-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}},
        {{h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}},
        {{h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}},
        {{-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}},
        {{-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}},
        {{-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}},
    };
    Vec3 faceNormals[6] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    Vec2 quadUV[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int f = 0; f < 6; f++) {
        uint32_t base = uint32_t(m.positions.size());
        for (int i = 0; i < 4; i++) {
            m.positions.push_back(faces[f][i]);
            m.normals.push_back(faceNormals[f]);
            m.uvs.push_back(quadUV[i]);
        }
        m.indices.insert(m.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    m.computeBounds();
    return m;
}

Mesh sphere(float radius, int segments) {
    Mesh m;
    int rings = segments, cols = segments;
    for (int r = 0; r <= rings; r++) {
        float phi = 3.14159265f * float(r) / rings;
        for (int c = 0; c <= cols; c++) {
            float theta = 6.2831853f * float(c) / cols;
            Vec3 p{std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta)};
            m.positions.push_back(p * radius);
            m.normals.push_back(p);
            m.uvs.push_back({float(c) / cols, 1.0f - float(r) / rings});
        }
    }
    for (int r = 0; r < rings; r++)
        for (int c = 0; c < cols; c++) {
            uint32_t a = uint32_t(r * (cols + 1) + c), b = a + cols + 1;
            m.indices.insert(m.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    m.computeBounds();
    return m;
}

Mesh plane(float size, int subdivisions) {
    Mesh m;
    float h = size * 0.5f;
    int n = std::max(1, subdivisions);
    for (int z = 0; z <= n; z++)
        for (int x = 0; x <= n; x++) {
            float u = float(x) / n, v = float(z) / n;
            m.positions.push_back({-h + u * size, 0, -h + v * size});
            m.normals.push_back({0, 1, 0});
            m.uvs.push_back({u, v});
        }
    for (int z = 0; z < n; z++)
        for (int x = 0; x < n; x++) {
            uint32_t a = uint32_t(z * (n + 1) + x), b = a + n + 1;
            m.indices.insert(m.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    m.computeBounds();
    return m;
}

Mesh cone(float radius, float height, int segments) {
    Mesh m;
    Vec3 apex{0, height, 0};
    for (int i = 0; i < segments; i++) {
        float a0 = 6.2831853f * i / segments, a1 = 6.2831853f * (i + 1) / segments;
        Vec3 p0{std::cos(a0) * radius, 0, std::sin(a0) * radius};
        Vec3 p1{std::cos(a1) * radius, 0, std::sin(a1) * radius};
        uint32_t base = uint32_t(m.positions.size());
        m.positions.push_back(apex);
        m.positions.push_back(p1);
        m.positions.push_back(p0);
        Vec3 n = cross(p1 - apex, p0 - apex).normalized();
        for (int k = 0; k < 3; k++) m.normals.push_back(n);
        m.indices.insert(m.indices.end(), {base, base + 1, base + 2});
    }
    m.computeNormals();
    m.computeBounds();
    return m;
}

Mesh cylinder(float radius, float height, int segments) {
    Mesh m;
    for (int i = 0; i < segments; i++) {
        float a0 = 6.2831853f * i / segments, a1 = 6.2831853f * (i + 1) / segments;
        Vec3 d0{std::cos(a0), 0, std::sin(a0)}, d1{std::cos(a1), 0, std::sin(a1)};
        Vec3 b0 = d0 * radius, b1 = d1 * radius;
        Vec3 t0 = b0 + Vec3(0, height, 0), t1 = b1 + Vec3(0, height, 0);
        uint32_t base = uint32_t(m.positions.size());
        for (auto& p : {b0, b1, t1, t0}) m.positions.push_back(p);
        Vec3 n = d0.normalized();
        for (int k = 0; k < 4; k++) m.normals.push_back(n);
        m.indices.insert(m.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    m.computeNormals();
    m.computeBounds();
    return m;
}

} // namespace primitives

bool importOBJ(const std::string& path, Mesh& out, std::string& errorOut) {
    std::ifstream file(path);
    if (!file.is_open()) {
        errorOut = "cannot open OBJ file: " + path;
        return false;
    }
    Mesh raw;
    std::vector<Vec3> objV, objVN;
    std::vector<Vec2> objVT;
    std::string line;
    size_t lineNo = 0;
    while (std::getline(file, line)) {
        lineNo++;
        std::istringstream ss(line);
        std::string tag;
        ss >> tag;
        if (tag == "v") {
            float x, y, z;
            if (!(ss >> x >> y >> z)) {
                errorOut = "bad vertex at line " + std::to_string(lineNo);
                return false;
            }
            objV.push_back({x, y, z});
        } else if (tag == "vn") {
            float x, y, z;
            ss >> x >> y >> z;
            objVN.push_back({x, y, z});
        } else if (tag == "vt") {
            float u, v;
            ss >> u >> v;
            objVT.push_back({u, v});
        } else if (tag == "f") {
            std::vector<uint32_t> faceV, faceN, faceT;
            std::string tok;
            while (ss >> tok) {
                int vi = 0, ti = 0, ni = 0;
                if (sscanf(tok.c_str(), "%d/%d/%d", &vi, &ti, &ni) == 3) {
                } else if (sscanf(tok.c_str(), "%d//%d", &vi, &ni) == 2) {
                } else if (sscanf(tok.c_str(), "%d/%d", &vi, &ti) == 2) {
                } else if (sscanf(tok.c_str(), "%d", &vi) == 1) {
                } else {
                    errorOut = "bad face token '" + tok + "' at line " + std::to_string(lineNo);
                    return false;
                }
                auto resolve = [](int idx, size_t count) -> uint32_t {
                    if (idx > 0) return uint32_t(idx - 1);
                    return uint32_t(int64_t(count) + idx);
                };
                uint32_t rv = resolve(vi, objV.size());
                if (rv >= objV.size()) {
                    errorOut = "face references missing vertex at line " + std::to_string(lineNo);
                    return false;
                }
                faceV.push_back(rv);
                if (ni != 0) faceN.push_back(resolve(ni, objVN.size()));
                if (ti != 0) faceT.push_back(resolve(ti, objVT.size()));
            }
            for (size_t i = 1; i + 1 < faceV.size(); i++) {
                uint32_t base = uint32_t(raw.positions.size());
                raw.positions.push_back(objV[faceV[0]]);
                raw.positions.push_back(objV[faceV[i]]);
                raw.positions.push_back(objV[faceV[i + 1]]);
                if (faceT.size() == faceV.size())
                    for (int k = 0; k < 3; k++) raw.uvs.push_back(objVT[faceT[k == 0 ? 0 : i + k - 1]]);
                if (faceN.size() == faceV.size())
                    for (int k = 0; k < 3; k++) raw.normals.push_back(objVN[faceN[k == 0 ? 0 : i + k - 1]]);
                raw.indices.insert(raw.indices.end(), {base, base + 1, base + 2});
            }
        }
    }
    if (raw.positions.empty()) {
        errorOut = "OBJ contains no vertices: " + path;
        return false;
    }
    if (raw.normals.size() != raw.positions.size()) raw.computeNormals();
    if (raw.uvs.size() != raw.positions.size()) raw.uvs.resize(raw.positions.size());
    out = std::move(raw);
    out.computeBounds();
    return true;
}

std::shared_ptr<Mesh> MeshLibrary::loadOBJFile(const std::string& path) {
    auto mesh = std::make_shared<Mesh>();
    std::string err;
    if (!importOBJ(path, *mesh, err)) {
        Log::error("MeshLibrary: " + err);
        return nullptr;
    }
    return mesh;
}

std::shared_ptr<Mesh> MeshLibrary::get(const std::string& assetPath) {
    if (assetPath.empty()) return nullptr;
    if (assetPath.rfind("builtin:", 0) == 0) return primitive(assetPath.substr(8));
    auto it = cache_.find(assetPath);
    if (it != cache_.end()) return it->second;
    auto mesh = loadOBJFile(assetPath);
    cache_[assetPath] = mesh;
    return mesh;
}

std::shared_ptr<Mesh> MeshLibrary::primitive(const std::string& name) {
    auto it = primitives_.find(name);
    if (it != primitives_.end()) return it->second;
    std::shared_ptr<Mesh> m;
    if (name == "cube") m = std::make_shared<Mesh>(primitives::cube());
    else if (name == "sphere") m = std::make_shared<Mesh>(primitives::sphere());
    else if (name == "plane") m = std::make_shared<Mesh>(primitives::plane());
    else if (name == "cone") m = std::make_shared<Mesh>(primitives::cone());
    else if (name == "cylinder") m = std::make_shared<Mesh>(primitives::cylinder());
    if (m) primitives_[name] = m;
    return m;
}

void MeshLibrary::clear() {
    cache_.clear();
    primitives_.clear();
}

} // namespace aether
