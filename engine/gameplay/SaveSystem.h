// AETHER ENGINE - save/load system: writes real JSON files on disk.
#pragma once

#include <string>
#include <vector>

#include "../scene/Scene.h"

namespace aether {

struct SaveInfo {
    std::string name;
    std::string filePath;
    std::string timestamp;
    size_t sizeBytes = 0;
};

class SaveSystem {
public:
    explicit SaveSystem(std::string savesDir) : savesDir_(std::move(savesDir)) {}

    // Snapshot every entity (name, transform, visibility, rigid-body state)
    // plus a metadata blob. Returns false + reason on failure.
    bool saveGame(const std::string& slotName, const Scene& scene, const std::string& metadataJson,
                  std::string& errorOut) const;
    bool loadGame(const std::string& slotName, Scene& scene, std::string& metadataOut,
                  std::string& errorOut) const;

    std::vector<SaveInfo> listSaves() const;
    std::string slotPath(const std::string& slotName) const {
        return savesDir_ + "/" + slotName + ".asave";
    }

private:
    std::string savesDir_;
};

} // namespace aether
