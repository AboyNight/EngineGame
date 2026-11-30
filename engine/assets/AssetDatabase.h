// AETHER ENGINE - asset database: scans the project folder on disk, imports
// external files, writes metadata and tracks missing assets.
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace aether {

struct AssetEntry {
    std::string relPath;      // "Models/rock.obj"
    std::string absPath;
    std::string type;         // Scene, Script, Model, Material, Texture, Audio, Blueprint, Other
    size_t size = 0;
    bool missing = false;     // referenced by the scene but absent on disk
};

class AssetDatabase {
public:
    explicit AssetDatabase(std::string projectRoot) : root_(std::move(projectRoot)) {}

    const std::string& root() const { return root_; }

    // Resolve a project-relative path to an absolute path.
    std::string absolute(const std::string& relPath) const;
    // True if the file exists on disk.
    bool exists(const std::string& relPath) const;

    void rescan();                                // rebuild entries from disk
    const std::vector<AssetEntry>& entries() const { return entries_; }
    std::vector<AssetEntry> entriesOfType(const std::string& type) const;

    static std::string typeForExtension(const std::string& ext);

    // Import an external file into projectDir/subdir; returns project-relative
    // path or "" on failure (reason in errorOut).
    std::string importFile(const std::string& externalPath, const std::string& subdir,
                           std::string& errorOut);

    // Create a new empty asset of the given kind ("material", "script",
    // "blueprint", "scene"). Returns project-relative path.
    std::string createAsset(const std::string& kind, const std::string& name,
                            std::string& errorOut);

    bool rename(const std::string& relPath, const std::string& newName, std::string& errorOut);
    bool remove(const std::string& relPath, std::string& errorOut);
    bool createFolder(const std::string& relPath, std::string& errorOut);

    // Thumbnails: a small PNG is generated next to the asset as ".thumbs/<name>.png"
    // by the renderer; this reports whether one exists.
    std::string thumbnailPath(const std::string& relPath) const;

private:
    std::string root_;
    std::vector<AssetEntry> entries_;
};

} // namespace aether
