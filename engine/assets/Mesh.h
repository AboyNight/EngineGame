// AETHER ENGINE - mesh resources + procedural primitives + OBJ importer.
#pragma once

#include <string>
#include <memory>
#include <unordered_map>
#include <vector>

#include "../core/Math.h"

namespace aether {

struct Mesh {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;
    std::vector<Vec3> colors;   // optional per-vertex color (terrain layers)
    std::vector<uint32_t> indices;
    Vec3 boundsMin, boundsMax;

    bool empty() const { return indices.empty(); }
    size_t triangleCount() const { return indices.size() / 3; }
    void computeNormals();
    void computeBounds();
    void append(const Mesh& other, const Mat4& transform);

    // LOD 0 by default; simplerLOD() collapses every other triangle ring.
    Mesh makeLOD(int level) const;
};

namespace primitives {
Mesh cube(float size = 1.0f);
Mesh sphere(float radius = 0.5f, int segments = 24);
Mesh plane(float size = 1.0f, int subdivisions = 1);
Mesh cone(float radius = 0.5f, float height = 1.0f, int segments = 16);
Mesh cylinder(float radius = 0.5f, float height = 1.0f, int segments = 20);
} // namespace primitives

// Minimal but correct Wavefront OBJ importer: v/vn/vt, f with negative or
// multi-part indices, polygons triangulated as fan.
bool importOBJ(const std::string& path, Mesh& out, std::string& errorOut);

// Mesh library shared by renderer/editor/runtime; paths are project-relative.
class MeshLibrary {
public:
    std::shared_ptr<Mesh> get(const std::string& assetPath);   // "" = empty
    std::shared_ptr<Mesh> primitive(const std::string& name);  // "cube", "sphere"...
    void clear();

private:
    std::unordered_map<std::string, std::shared_ptr<Mesh>> cache_;
    std::unordered_map<std::string, std::shared_ptr<Mesh>> primitives_;
    std::shared_ptr<Mesh> loadOBJFile(const std::string& path);
};

} // namespace aether
