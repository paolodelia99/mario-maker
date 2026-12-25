//
// Created by paolo on 07/01/21.
//

#ifndef MARIO_MAKER_GAME_H
#define MARIO_MAKER_GAME_H
#include <raylib.h>
#include <iostream>
#include <string>
#include "ECS.h"
#include "Constants.h"
#include "GameMap.h"
#include "GameRules.h"
#include "AudioManager.h"
#include "FrameProfiler.h"
#include "LevelTransition.h"
#include "renderers/MapRenderer.h"
#include "renderers/TextureRenderer.h"
#include "renderers/EnemiesRenderer.h"
#include "renderers/ObjectRenderer.h"
#include "renderers/TextRenderer.h"
#include "systems/CameraSystem.h"
#include "systems/PlayerSystem.h"
#include "systems/PhysicSystem.h"
#include "systems/AnimationSystem.h"
#include "systems/TileSystem.h"
#include "systems/TimerSystem.h"
#include "systems/EnemySystem.h"
#include "systems/FlagSystem.h"
#include "systems/IdsMapSystem.h"
#include "systems/LiftSystem.h"
#include "systems/PlayerLifecycleSystem.h"
#include "systems/PortalSystem.h"
#include "systems/ScoreSystem.h"
#include "systems/SoundSystem.h"

class Game {
public:
    Game(const char* mapName, const int screenWidth, const int screenHeight, bool secondPlayer);

    void mainLoop();

    virtual ~Game();

private:
    void unloadWorld();

    bool loadLevel(const std::string& mapPath, const std::string& spawnPortalId = "");

    void initWorld(const std::string& spawnPortalId = "");

    void initPlayers(const std::string& spawnPortalId = "");

    void registerSystems();

    void handleInput();

    void initIdsMap();

    void render(float d);

    void initTextEntities(int scoreInit = 0, int coinInit = 0,
                          int livesInit = GameRules::STARTING_LIVES);

    void startMusic();

    void updateMusicStream();

    void pollTransitionRequest();

    void captureProgressFromWorld(bool includePower);

private:
    bool run;
    bool pause;
    bool secondPlayer;
    ECS::World* world_;
    GameMap* pMap_;
    size_t cameraId_;
    const int screenWidth_;
    const int screenHeight_;
    ECS::EntitySystem* animationSystem_;
    SoundSystem* soundSystem_;
    MapRenderer* mapRenderer;
    TextureRenderer* textureRenderer;
    EnemiesRenderer *enemiesRenderer;
    ObjectRenderer* objectRenderer;
    TextRenderer* textRenderer_;
    std::string initialMapPath_;
    std::string currentMapPath_;
    LevelTransitionController transition_;
    GameRules::Progress progress_;
    Perf::FrameProfiler profiler_;
};


#endif //MARIO_MAKER_GAME_H
