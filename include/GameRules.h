#pragma once

#include <string>

namespace GameRules {

constexpr int STARTING_LIVES = 3;

struct Progress {
    int score = 0;
    int coins = 0;
    int lives = STARTING_LIVES;
    bool super = false;
    bool flame = false;
};

struct LifeLossPlan {
    std::string mapPath;
    bool gameOver = false;
    int livesRemaining = 0;
};

// First map for the World 1 campaign: when the session started on a
// world_1_*.tmx map, game over returns to world_1_1.tmx in the same directory;
// legacy/custom maps restart on the initially opened map.
std::string firstWorld1MapPath(const std::string& initialMapPath);

// One death = one life lost. With lives left, reload the current map's default
// spawn. On the last life, reset lives to STARTING_LIVES and return to the first
// World 1 map. Score and coins are never modified here and accumulate across
// deaths and game over.
LifeLossPlan planLifeLoss(Progress& progress,
                          const std::string& currentMapPath,
                          const std::string& initialMapPath);

} // namespace GameRules
