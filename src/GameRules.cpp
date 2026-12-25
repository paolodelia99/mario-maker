#include "GameRules.h"

#include <filesystem>

namespace GameRules {

namespace {

bool isWorld1Map(const std::filesystem::path& path) {
    const std::string name = path.filename().string();
    return name.rfind("world_1_", 0) == 0;
}

} // namespace

std::string firstWorld1MapPath(const std::string& initialMapPath) {
    const std::filesystem::path initial(initialMapPath);
    if (!isWorld1Map(initial)) {
        return initialMapPath;
    }
    return (initial.parent_path() / "world_1_1.tmx").string();
}

LifeLossPlan planLifeLoss(Progress& progress,
                          const std::string& currentMapPath,
                          const std::string& initialMapPath) {
    progress.lives -= 1;
    if (progress.lives <= 0) {
        progress.lives = STARTING_LIVES;
        return LifeLossPlan{firstWorld1MapPath(initialMapPath), true, 0};
    }
    return LifeLossPlan{currentMapPath, false, progress.lives};
}

} // namespace GameRules
