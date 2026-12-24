//
// Created by paolo on 07/01/21.
//

#include <cmath>
#include "../include/Game.h"
#include "../include/Log.h"

Game::Game(const char *mapName, const int screenWidth, const int screenHeight, bool secondPlayer)
:screenWidth_(screenWidth), screenHeight_(screenHeight), secondPlayer(secondPlayer)
{
    Log::info("Game constructed: map=%s secondPlayer=%d",
              mapName ? mapName : "<none>", secondPlayer ? 1 : 0);
    run = true;
    pause = false;
    world_ = ECS::World::createWorld();
    pMap_ = new GameMap(mapName);
    pMap_->loadMap(world_);
    Log::info("Game: map entities loaded");
    mapRenderer = new MapRenderer(pMap_, SMB1_TILESET_PATH);
    textureRenderer = new TextureRenderer(SBM1_PLAYER_TILESET_PATH);
    enemiesRenderer = new EnemiesRenderer(SMB1_ENEMIES_TILESET_PATH);
    objectRenderer = new ObjectRenderer(SMB1_OBJECT_TILESET_PATH);
    textRenderer_ = new TextRenderer();
}

void Game::mainLoop() {

    initWorld();

    ECS::ComponentHandle<CameraComponent> camera = world_->getById(cameraId_)->get<CameraComponent>();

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
        lag += elapsed;

        // Handle Inputs
        if (IsKeyPressed(KEY_ESCAPE)) {
            run = false;
            Log::info("Game loop requested return to menu via Escape");
        }
        handleInput();

        //Update
        while (lag >= MS_PER_UPDATE) {
            world_->tick(0.0f);
            // world_->disableSystem(animationSystem_);
            lag -= MS_PER_UPDATE;
        }

        // world_->enableSystem(animationSystem_);

        updateMusicStream();

        // Drawing
        BeginDrawing();

        ClearBackground({0, 0, 0});

        BeginMode2D(camera.get().camera);

        render(static_cast<float>(lag / MS_PER_UPDATE));

        // just for showing the center of the camera
#ifdef DEBUG
        DrawLine(camera->camera.target.x, - screenHeight_ * 10, camera->camera.target.x, screenHeight_ * 10, GREEN);
        DrawLine(- screenWidth_ * 5, camera->camera.target.y, screenWidth_ * 5, camera->camera.target.y, GREEN);
#endif

        EndMode2D();

        // Draw scores
        textRenderer_->render(world_);

        EndDrawing();
        ++frames;

        current = GetTime();
        if (current >= nextHeartbeat) {
            auto lead = world_->findFirst<LeadCameraComponent>();
            auto leadAABB = lead ? lead->get<AABBComponent>() : ECS::ComponentHandle<AABBComponent>();
            Log::info("Heartbeat: elapsed=%.1fs fps=%d frameTime=%.2fms camera=(%.1f,%.1f) player=(%.1f,%.1f)",
                      current - startTime, GetFPS(), GetFrameTime() * 1000.0f,
                      camera ? camera->camera.target.x : 0.0f,
                      camera ? camera->camera.target.y : 0.0f,
                      leadAABB ? leadAABB->left() : 0.0f,
                      leadAABB ? leadAABB->top() : 0.0f);
            nextHeartbeat = current + 5.0;
        }
    }

    const double totalElapsed = GetTime() - startTime;
    const bool windowCloseRequested = WindowShouldClose();
    const char* reason = windowCloseRequested ? "window close" : (restart ? "restart" : "escape or run=false");
    Log::info("Game loop exit: reason=%s elapsed=%.2fs frames=%llu avgFps=%.1f",
              reason, totalElapsed, frames,
              totalElapsed > 0.0 ? static_cast<double>(frames) / totalElapsed : 0.0);

    if (restart) {
        restart = !restart;
        run = true;
        world_->reset();
        world_->destroyWorld();
        world_ = ECS::World::createWorld();
        mainLoop();
    }

}

Game::~Game() {
    if (world_) {
        world_->destroyWorld();
        world_ = nullptr;
    }
    delete mapRenderer;
    mapRenderer = nullptr;
    delete textureRenderer;
    textureRenderer = nullptr;
    delete enemiesRenderer;
    enemiesRenderer = nullptr;
    delete objectRenderer;
    objectRenderer = nullptr;
    delete textRenderer_;
    textRenderer_ = nullptr;
    delete pMap_;
    pMap_ = nullptr;
}

void Game::initWorld() {

    Log::info("World init: players");
    initPlayers();

    // Init camera
    ECS::Entity* camera = world_->create();
    camera->assign<CameraComponent>(
            Vector2{screenWidth_ / 2.f,  screenHeight_ / 2.f},
            Vector2{screenWidth_ / 2.f,  screenHeight_ / 2.f},
            0.0f,
            1.0f
            );
    cameraId_ = camera->getEntityId();
    Log::info("World init: camera id=%zu", cameraId_);

    Log::info("World init: ids map");
    initIdsMap();

    Log::info("World init: static caches");
    mapRenderer->buildStaticCaches(world_);

    Log::info("World init: systems");
    registerSystems();

    Log::info("World init: text entities");
    initTextEntities();

    Log::info("World init: music");
    startMusic();
    Log::info("World init complete");
}

void Game::initPlayers() {
    Vector2 spawnPositionP1 = pMap_->getSpawnPositionP1();
    Vector2 spawnPositionP2 = pMap_->getSpawnPositionP2();

    // First Player
    ECS::Entity* mario = world_->create();
    mario->getEntityId();
    mario->assign<PlayerComponent>();
    mario->assign<AABBComponent>(
            Rectangle {
                    spawnPositionP1.x * 32,
                    spawnPositionP1.y * 32,
                    32,
                    32});
    mario->assign<TextureComponent>(MARIO_STAND);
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
    world_->registerSystem(new EnemySystem());
    animationSystem_ = world_->registerSystem(new AnimationSystem());
    world_->registerSystem(new IdsMapSystem());
    world_->registerSystem(new PhysicSystem());
    world_->registerSystem(new TileSystem());
    world_->registerSystem(new TimerSystem());
    world_->disableSystem(world_->registerSystem(new FlagSystem()));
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

    // fixme: doesn't work properly
    // if (IsKeyReleased(KEY_ENTER)) restartGame();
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
            const int startX = static_cast<int>(std::floor(aabb->left() / GAME_TILE_SIZE));
            const int startY = static_cast<int>(std::floor(aabb->top() / GAME_TILE_SIZE));
            for (int j = startY; j * GAME_TILE_SIZE < aabb->bottom(); j++) {
                for (int i = startX; i * GAME_TILE_SIZE < aabb->right(); i++) {
                    if (i < 0 || j < 0) continue;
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

void Game::initTextEntities() {
    auto coinCounterText = world_->create();
    coinCounterText->assign<TextComponent>(
            Text::Type::COIN_COUNTER,
            Vector2{20.0f, 20.0f},
            0);

    auto scoreCounterText = world_->create();
    scoreCounterText->assign<TextComponent>(
            Text::Type::SCORE_COUNTER,
            Vector2{screenWidth_ - 175.f, 20.0f},
            0);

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
    UpdateMusicStream(soundSystem_->getCurrentMusic());
}

void Game::restartGame() {
    Log::info("Restart requested");
    auto player = world_->findFirst<PlayerComponent>();
    if (!player) {
        run = false;
        restart = true;
    }
}
