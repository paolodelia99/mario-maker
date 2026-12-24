//
// Created by paolo on 07/01/21.
//

#include "../include/Game.h"
#include "../include/Log.h"

#include <exception>
#include <string>

Game::Game(const char *mapName, const int screenWidth, const int screenHeight, bool secondPlayer)
: secondPlayer(secondPlayer)
, screenWidth_(screenWidth)
, screenHeight_(screenHeight)
{
    run = true;
    pause = false;
    world_ = nullptr;
    pMap_ = nullptr;
    cameraId_ = 0;
    animationSystem_ = nullptr;
    soundSystem_ = nullptr;
    mapRenderer = nullptr;
    textureRenderer = nullptr;
    enemiesRenderer = nullptr;
    objectRenderer = nullptr;
    textRenderer_ = nullptr;

    initialMapPath_ = (mapName && mapName[0] != '\0') ? mapName : DEFAULT_WORLD_MAP_PATH;
    currentMapPath_ = initialMapPath_;

    Log::info("Game constructed: map=%s secondPlayer=%d",
              initialMapPath_.c_str(), secondPlayer ? 1 : 0);

    textureRenderer = new TextureRenderer(SBM1_PLAYER_TILESET_PATH);
    enemiesRenderer = new EnemiesRenderer(SMB1_ENEMIES_TILESET_PATH);
    objectRenderer = new ObjectRenderer(SMB1_OBJECT_TILESET_PATH);
    textRenderer_ = new TextRenderer();
}

void Game::unloadWorld() {
    delete mapRenderer;
    mapRenderer = nullptr;

    if (world_) {
        world_->destroyWorld();
        world_ = nullptr;
    }
    soundSystem_ = nullptr;
    animationSystem_ = nullptr;

    delete pMap_;
    pMap_ = nullptr;
}

bool Game::loadLevel(const std::string& mapPath, const std::string& spawnPortalId) {
    unloadWorld();
    try {
        world_ = ECS::World::createWorld();
        pMap_ = new GameMap(mapPath);
        pMap_->loadMap(world_);
        mapRenderer = new MapRenderer(pMap_, SMB1_TILESET_PATH);
        currentMapPath_ = mapPath;
        initWorld(spawnPortalId);
        Log::info("Level loaded: map=%s portal=%s", mapPath.c_str(), spawnPortalId.c_str());
        return true;
    } catch (const std::string& e) {
        Log::error("Level load failed: %s", e.c_str());
    } catch (const char* e) {
        Log::error("Level load failed: %s", e ? e : "<null>");
    } catch (const std::exception& e) {
        Log::error("Level load failed: %s", e.what());
    } catch (...) {
        Log::error("Level load failed: unknown exception");
    }
    unloadWorld();
    run = false;
    return false;
}

void Game::mainLoop() {
    if (!loadLevel(initialMapPath_, "")) {
        Log::error("Initial level load failed; exiting game loop");
        return;
    }

    SetTargetFPS(FPS);
    const double startTime = GetTime();
    double previous = startTime;
    double lag = 0.0;
    double nextHeartbeat = startTime + 5.0;
    unsigned long long frames = 0;

    Log::info("Game loop start");

    while (run && !WindowShouldClose()) {
        double current = GetTime();
        double elapsed = current - previous;
        previous = current;

        if (transition_.isActive()) {
            transition_.update(static_cast<float>(elapsed));
            if (transition_.consumeLoadTrigger()) {
                captureProgressFromWorld(!transition_.currentRequest().restartCurrent);
                const auto& req = transition_.currentRequest();
                if (req.mapPath.empty() && !req.restartCurrent) {
                    Log::info("Level sequence complete: returning to menu");
                    run = false;
                } else {
                    if (!loadLevel(req.mapPath, req.portalId)) {
                        run = false;
                    } else {
                        transition_.notifyLoadComplete();
                    }
                }
                if (!run) break;
            }
        }

        // Re-fetch every frame: loadLevel replaces the world and its entities.
        ECS::ComponentHandle<CameraComponent> camera;
        auto* cameraEntity = world_ ? world_->getById(cameraId_) : nullptr;
        camera = cameraEntity ? cameraEntity->get<CameraComponent>()
                              : ECS::ComponentHandle<CameraComponent>();

        if (!transition_.isWorldFrozen()) {
            lag += elapsed;

            // Handle Inputs
            handleInput();

            // Update
            int steps = 0;
            while (lag >= MS_PER_UPDATE && steps < 20) {
                world_->tick(0.0f);
                lag -= MS_PER_UPDATE;
                ++steps;
            }
            if (lag >= MS_PER_UPDATE) lag = 0.0;
        } else {
            lag = 0.0;
        }

        if (!transition_.isActive()) pollTransitionRequest();

        updateMusicStream();

        // Drawing
        BeginDrawing();

        ClearBackground({0, 0, 0});

        if (camera) {
            BeginMode2D(camera->camera);

            render(static_cast<float>(lag / MS_PER_UPDATE));

            // just for showing the center of the camera
#ifdef DEBUG
            DrawLine(camera->camera.target.x, - screenHeight_ * 10, camera->camera.target.x, screenHeight_ * 10, GREEN);
            DrawLine(- screenWidth_ * 5, camera->camera.target.y, screenWidth_ * 5, camera->camera.target.y, GREEN);
#endif

            EndMode2D();
        }

        // Draw scores
        textRenderer_->render(world_);

        if (transition_.isActive() && transition_.fadeAlpha() > 0.0f) {
            DrawRectangle(0, 0, screenWidth_, screenHeight_,
                          Fade(BLACK, transition_.fadeAlpha()));
        }

        EndDrawing();
        ++frames;

        current = GetTime();
        if (current >= nextHeartbeat) {
            auto* heartbeatCameraEntity = world_ ? world_->getById(cameraId_) : nullptr;
            auto heartbeatCamera = heartbeatCameraEntity
                    ? heartbeatCameraEntity->get<CameraComponent>()
                    : ECS::ComponentHandle<CameraComponent>();
            auto lead = world_ ? world_->findFirst<LeadCameraComponent>() : nullptr;
            auto leadAABB = lead ? lead->get<AABBComponent>() : ECS::ComponentHandle<AABBComponent>();
            Log::info("Heartbeat: elapsed=%.1fs fps=%d frameTime=%.2fms map=%s camera=(%.1f,%.1f) player=(%.1f,%.1f)",
                      current - startTime, GetFPS(), GetFrameTime() * 1000.0f,
                      currentMapPath_.c_str(),
                      heartbeatCamera ? heartbeatCamera->camera.target.x : 0.0f,
                      heartbeatCamera ? heartbeatCamera->camera.target.y : 0.0f,
                      leadAABB ? leadAABB->left() : 0.0f,
                      leadAABB ? leadAABB->top() : 0.0f);
            nextHeartbeat = current + 5.0;
        }
    }

    const double totalElapsed = GetTime() - startTime;
    const char* reason = WindowShouldClose() ? "window close" : "run false";
    Log::info("Game loop exit: reason=%s elapsed=%.2fs frames=%llu avgFps=%.1f",
              reason, totalElapsed, frames,
              totalElapsed > 0.0 ? static_cast<double>(frames) / totalElapsed : 0.0);
}

Game::~Game() {
    unloadWorld();
    delete textureRenderer;
    textureRenderer = nullptr;
    delete enemiesRenderer;
    enemiesRenderer = nullptr;
    delete objectRenderer;
    objectRenderer = nullptr;
    delete textRenderer_;
    textRenderer_ = nullptr;
}

void Game::initWorld(const std::string& spawnPortalId) {

    Log::info("World init: players");
    initPlayers(spawnPortalId);

    // Init camera
    ECS::Entity* camera = world_->create();
    camera->assign<CameraComponent>(
            Vector2{screenWidth_ / 2.f,  screenHeight_ / 2.f},
            Vector2{screenWidth_ / 2.f,  screenHeight_ / 2.f},
            0.0f,
            1.0f
            );
    auto camComponent = camera->get<CameraComponent>();
    camComponent->snap = !spawnPortalId.empty();

    // Pre-center on the spawn so even a frame rendered before the first fixed
    // tick shows the player immediately.
    if (auto* leadPlayer = world_->findFirst<PlayerComponent, AABBComponent, LeadCameraComponent>()) {
        auto playerAABB = leadPlayer->get<AABBComponent>();
        std::vector<Rectangle> regions;
        if (auto* mapProperties = world_->findFirst<MapPropertiesComponent>()) {
            regions = mapProperties->get<MapPropertiesComponent>()->cameraRegions;
        }
        const Vector2 initialTarget{playerAABB->getCenterX(), playerAABB->top()};
        camComponent->camera.target = clampCameraTarget(
                initialTarget,
                playerAABB->collisionBox_,
                regions,
                static_cast<float>(screenWidth_),
                static_cast<float>(screenHeight_),
                static_cast<float>(pMap_->getPixelWidth()),
                static_cast<float>(pMap_->getPixelHeight()));
    }

    cameraId_ = camera->getEntityId();
    Log::info("World init: camera id=%zu", cameraId_);

    Log::info("World init: ids map");
    initIdsMap();

    Log::info("World init: static caches");
    mapRenderer->buildStaticCaches(world_);

    Log::info("World init: systems");
    registerSystems();

    Log::info("World init: text entities");
    initTextEntities(progress_.score, progress_.coins);

    Log::info("World init: music");
    startMusic();
    Log::info("World init complete");
}

void Game::initPlayers(const std::string& spawnPortalId) {
    Vector2 spawnPositionP1 = pMap_->getSpawnPositionP1();
    Vector2 spawnPositionP2 = pMap_->getSpawnPositionP2();
    const int playerH = (progress_.flame || progress_.super) ? GAME_TILE_SIZE * 2 : GAME_TILE_SIZE;

    float px = spawnPositionP1.x * GAME_TILE_SIZE;
    float py = spawnPositionP1.y * GAME_TILE_SIZE;
    float boxHeight = static_cast<float>(GAME_TILE_SIZE);
    bool arrivedAtPortal = false;

    if (!spawnPortalId.empty()) {
        bool foundPortal = false;
        for (ECS::Entity* ent : world_->each<PortalComponent, AABBComponent>()) {
            auto portal = ent->get<PortalComponent>();
            if (portal->id != spawnPortalId) continue;
            Rectangle arrival = computeArrivalPlayerRect(
                    ent->get<AABBComponent>().get(),
                    portal.get(),
                    GAME_TILE_SIZE,
                    playerH);
            px = arrival.x;
            py = arrival.y;
            boxHeight = arrival.height;
            arrivedAtPortal = true;
            foundPortal = true;
            break;
        }
        if (!foundPortal) {
            Log::warn("Spawn portal '%s' not found in map; using default spawn",
                      spawnPortalId.c_str());
        }
    }

    if (progress_.flame || progress_.super) {
        // Growing to super height keeps the default spawn's bottom edge fixed.
        const float bottom = py + boxHeight;
        boxHeight = static_cast<float>(GAME_TILE_SIZE * 2);
        py = bottom - boxHeight;
    }

    // First Player
    ECS::Entity* mario = world_->create();
    mario->assign<PlayerComponent>();
    mario->assign<AABBComponent>(
            Rectangle {
                    px,
                    py,
                    32,
                    boxHeight});
    TextureId standTexture = TextureId::MARIO_STAND;
    if (progress_.flame) {
        standTexture = TextureId::MARIO_FLAME_STAND;
    } else if (progress_.super) {
        standTexture = TextureId::SUPER_MARIO_STAND;
    }
    mario->assign<TextureComponent>(standTexture);
    mario->assign<LeadCameraComponent>();
    mario->assign<CommandComponent>(std::map<Command, int> {
                                            {JUMP, KEY_UP},
                                            {MOVE_LEFT, KEY_LEFT},
                                            {MOVE_RIGHT, KEY_RIGHT},
                                            {DUCK, KEY_DOWN},
                                            {SPRINT, KEY_LEFT_SHIFT},
                                            {SHOOT, KEY_Z}
                                    });
    mario->assign<GravityComponent>();
    mario->assign<SolidComponent>();
    mario->assign<KineticComponent>(0.0f, 0.0f);
    mario->assign<MarioComponent>();

    if (progress_.flame) {
        mario->assign<SuperFlameComponent>();
    } else if (progress_.super) {
        mario->assign<SuperComponent>();
    }
    if (arrivedAtPortal) {
        mario->assign<PortalCooldownComponent>(PortalCooldownComponent{PortalSystem::COOLDOWN_TICKS});
    }

    // Second Player
    if (secondPlayer) {
        ECS::Entity* luigi = world_->create();
        luigi->assign<PlayerComponent>();
        luigi->assign<AABBComponent>(
                Rectangle {
                        spawnPositionP2.x * 32,
                        spawnPositionP2.y * 32,
                        32,
                        32});
        luigi->assign<TextureComponent>(LUIGI_STAND);
        luigi->assign<CommandComponent>(std::map<Command, int> {
                {JUMP, KEY_W},
                {MOVE_LEFT, KEY_A},
                {MOVE_RIGHT, KEY_D},
                {DUCK, KEY_S},
                {SHOOT, KEY_F}
        });
        luigi->assign<GravityComponent>();
        luigi->assign<SolidComponent>();
        luigi->assign<KineticComponent>(0.0f, 0.0f);
        luigi->assign<LuigiComponent>();
    }
}

void Game::registerSystems() {
    world_->registerSystem(new CameraSystem(
            screenWidth_,
            screenHeight_,
            pMap_->getPixelWidth(),
            pMap_->getPixelHeight()));
    world_->registerSystem(new PlayerSystem());
    world_->registerSystem(new LiftSystem());
    world_->registerSystem(new EnemySystem());
    animationSystem_ = world_->registerSystem(new AnimationSystem());
    world_->registerSystem(new IdsMapSystem());
    world_->registerSystem(new PhysicSystem());
    world_->registerSystem(new TileSystem());
    world_->registerSystem(new PlayerLifecycleSystem());
    world_->registerSystem(new PortalSystem());
    world_->registerSystem(new TimerSystem());
    world_->registerSystem(new FlagSystem());
    soundSystem_ = dynamic_cast<SoundSystem *>(world_->registerSystem(new SoundSystem()));
}

void Game::handleInput() {
    for (auto ent : world_->each<CommandComponent>())
    {
        auto commandComponent = ent->get<CommandComponent>();
        auto playerComponent = ent->get<PlayerComponent>();

        if (IsKeyDown(KEY_RIGHT)) commandComponent->setCurrentCommand(KEY_RIGHT);
        else if (IsKeyDown(KEY_LEFT)) commandComponent->setCurrentCommand(KEY_LEFT);
        else if (IsKeyDown(KEY_DOWN)) commandComponent->setCurrentCommand(KEY_DOWN);
        else if (IsKeyDown(KEY_UP)) commandComponent->setCurrentCommand(KEY_UP);
        else if (IsKeyDown(KEY_W)) commandComponent->setCurrentCommand(KEY_W);
        else if (IsKeyDown(KEY_D)) commandComponent->setCurrentCommand(KEY_D);
        else if (IsKeyDown(KEY_A)) commandComponent->setCurrentCommand(KEY_A);
        else if (IsKeyDown(KEY_S)) commandComponent->setCurrentCommand(KEY_S);
        else if (IsKeyDown(KEY_Z)) commandComponent->setCurrentCommand(KEY_Z);
        else if (IsKeyDown(KEY_F)) commandComponent->setCurrentCommand(KEY_F);
        else commandComponent->setNullCommand();

        // make player sprint
        if (playerComponent) {
            if (ent->has<MarioComponent>()) {
                if (IsKeyDown(KEY_LEFT_SHIFT)) playerComponent->sprint = true;
                if (IsKeyUp(KEY_LEFT_SHIFT)) playerComponent->sprint = false;
            } else if (ent->has<LuigiComponent>()) {

            }
        }
    }
}

void Game::initIdsMap() {
    int mapWidth, mapHeight;
    mapWidth = pMap_->getWidth();
    mapHeight = pMap_->getHeight();
    auto staticEntitiesMap = world_->create();
    auto idsMapComponent = staticEntitiesMap->assign<IdsMapComponent>(mapWidth, mapHeight);
    staticEntitiesMap->assign<StaticEntitiesMapComponent>();

    // init static ids map
    for (ECS::Entity* object : world_->each<TileComponent, AABBComponent, SolidComponent>()) {
        auto aabb = object->get<AABBComponent>();

        if (round(aabb->collisionBox_.width) <= GAME_TILE_SIZE && round(aabb->collisionBox_.height) <= GAME_TILE_SIZE) {
            unsigned int x = (int)round(aabb->left() / 32);
            unsigned int y = (int)round(aabb->top() / 32);
            idsMapComponent->set(object->getEntityId(), x, y);
        } else {
            for (int j = (int)(round(aabb->top() / 32)); j < (int)(aabb->bottom() / 32); j++) {
                for (int i = (int)(round(aabb->left() / 32)); i < (int)(aabb->right() / 32); i++) {
                    idsMapComponent->set(object->getEntityId(), i, j);
                }
            }
        }
    }

    auto kineticEntitiesMap = world_->create();
    kineticEntitiesMap->assign<SpacialHashMapComponent>(mapWidth, mapHeight);
    kineticEntitiesMap->assign<KineticEntitiesMapComponent>();
}

void Game::render(float d) {
    mapRenderer->renderBackground(world_);
    textureRenderer->renderTextureEntities(world_, d);
    textureRenderer->renderTileCollisionRect(world_);
    enemiesRenderer->renderUnderTileEnemies(world_, d);
    objectRenderer->render(world_);
    mapRenderer->render(world_, d);
    enemiesRenderer->renderOverTileEnemies(world_, d);
    textRenderer_->renderScoreTextComponents(world_);
}

void Game::initTextEntities(int scoreInit, int coinInit) {
    auto toHud = [](int v) -> u_int16_t {
        if (v <= 0) return 0;
        if (v > 65535) return 65535;
        return static_cast<u_int16_t>(v);
    };

    auto coinCounterText = world_->create();
    coinCounterText->assign<TextComponent>(
            Text::Type::COIN_COUNTER,
            Vector2{20.0f, 20.0f},
            toHud(coinInit));

    auto scoreCounterText = world_->create();
    scoreCounterText->assign<TextComponent>(
            Text::Type::SCORE_COUNTER,
            Vector2{screenWidth_ - 175.f, 20.0f},
            toHud(scoreInit));

    auto timerText = world_->create();
    timerText->assign<TextComponent>(
            Text::Type::TIMER,
            Vector2{screenWidth_ - 45.f, 20.0f},
            360);

    world_->registerSystem(new ScoreSystem());
}

void Game::startMusic() {
    world_->emit<SetMusicEvent>(SetMusicEvent(MusicId::SMB1_MAIN_THEME));
}

void Game::updateMusicStream() {
    if (soundSystem_ && IsMusicValid(soundSystem_->getCurrentMusic())) {
        UpdateMusicStream(soundSystem_->getCurrentMusic());
    }
}

void Game::pollTransitionRequest() {
    if (!world_ || transition_.isActive()) return;
    ECS::Entity* ent = world_->findFirst<TransitionRequestComponent>();
    if (!ent) return;

    TransitionRequestComponent req = ent->get<TransitionRequestComponent>().get();
    world_->destroy(ent);

    LevelTransitionRequest lr;
    if (req.restartCurrentMap) {
        lr.mapPath = currentMapPath_;
        lr.portalId = "";
        lr.restartCurrent = true;
    } else {
        lr.mapPath = req.targetMapPath;
        lr.portalId = req.targetPortalId;
        lr.restartCurrent = false;
    }
    transition_.request(lr);
    Log::info("Transition requested: targetMap=%s portal=%s restart=%d",
              lr.mapPath.c_str(), lr.portalId.c_str(), lr.restartCurrent ? 1 : 0);
}

void Game::captureProgressFromWorld(bool includePower) {
    if (!world_) return;

    for (ECS::Entity* ent : world_->each<TextComponent>()) {
        auto tc = ent->get<TextComponent>();
        if (tc->type == Text::Type::COIN_COUNTER) {
            progress_.coins = tc->getValue();
        } else if (tc->type == Text::Type::SCORE_COUNTER) {
            progress_.score = tc->getValue();
        }
    }

    ECS::Entity* player = world_->findFirst<PlayerComponent>();
    progress_.flame = includePower && player && player->has<SuperFlameComponent>();
    progress_.super = includePower && player && !progress_.flame && player->has<SuperComponent>();
}
