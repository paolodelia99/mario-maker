#include <gtest/gtest.h>

#include <stdexcept>

#include "ECS.h"
#include "TestWorld.h"
#include "Components.h"
#include "Events.h"
#include "Constants.h"
#include "renderers/TextureId.h"
#include "systems/PhysicSystem.h"
#include "systems/ScoreSystem.h"

namespace {

struct CoinSoundRecorder : ECS::EventSubscriber<SoundEvent> {
    int coinCount = 0;

    void receive(ECS::World* world, const SoundEvent& event) override {
        (void) world;
        if (event.soundId == SoundId::COIN) ++coinCount;
    }
};

struct MapsSetup {
    ECS::Entity* staticMapEntity;
    ECS::Entity* kineticMapEntity;
    ECS::ComponentHandle<IdsMapComponent> staticIds;
};

MapsSetup setupMaps(ECS::World* world, unsigned int widthTiles, unsigned int heightTiles) {
    ECS::Entity* staticMapEntity = world->create();
    staticMapEntity->assign<IdsMapComponent>(
            static_cast<int>(widthTiles),
            static_cast<int>(heightTiles));
    staticMapEntity->assign<StaticEntitiesMapComponent>();

    ECS::Entity* kineticMapEntity = world->create();
    kineticMapEntity->assign<SpacialHashMapComponent>(widthTiles, heightTiles);
    kineticMapEntity->assign<KineticEntitiesMapComponent>();

    return MapsSetup{staticMapEntity, kineticMapEntity, staticMapEntity->get<IdsMapComponent>()};
}

void registerPhysic(ECS::World* world) {
    world->registerSystem(new PhysicSystem());
}

ECS::Entity* addBody(ECS::World* world, Rectangle box, float speedX, float speedY) {
    ECS::Entity* body = world->create();
    body->assign<AABBComponent>(box);
    body->assign<KineticComponent>(speedX, speedY);
    return body;
}

ECS::Entity* addWall(ECS::World* world, MapsSetup& maps, Rectangle box, int cellX, int cellY) {
    ECS::Entity* wall = world->create();
    wall->assign<AABBComponent>(box);
    wall->assign<SolidComponent>();
    wall->assign<TileComponent>();
    maps.staticIds->set(wall->getEntityId(), cellX, cellY);
    return wall;
}

} // namespace

TEST(PhysicSystemTest, MissingStaticMapThrowsInvalidArgumentInsteadOfSegfault) {
    WorldScope scope;
    ECS::Entity* kineticMap = scope.world->create();
    kineticMap->assign<SpacialHashMapComponent>(20, 20);
    kineticMap->assign<KineticEntitiesMapComponent>();
    registerPhysic(scope.world);

    EXPECT_THROW(scope.world->tick(0.0f), std::invalid_argument);
}

TEST(PhysicSystemTest, MissingKineticMapThrowsInvalidArgument) {
    WorldScope scope;
    ECS::Entity* staticMap = scope.world->create();
    staticMap->assign<IdsMapComponent>(20, 20);
    staticMap->assign<StaticEntitiesMapComponent>();
    registerPhysic(scope.world);

    EXPECT_THROW(scope.world->tick(0.0f), std::invalid_argument);
}

TEST(PhysicSystemTest, GravityAppliesFrictionAfterSpeedAccumulation) {
    WorldScope scope;
    setupMaps(scope.world, 20, 20);
    ECS::Entity* body = addBody(scope.world, Rectangle{32.0f, 32.0f, 32.0f, 32.0f}, 0.0f, 0.0f);
    body->assign<GravityComponent>();
    registerPhysic(scope.world);

    scope.world->tick(0.0f);
    auto aabb = body->get<AABBComponent>();
    auto kinetic = body->get<KineticComponent>();
    EXPECT_NEAR(kinetic->accY_, GRAVITY, 1e-4f);
    EXPECT_NEAR(kinetic->speedY_, GRAVITY * FRICTION, 1e-4f);
    EXPECT_NEAR(aabb->top(), 32.0f, 1e-4f);

    scope.world->tick(0.0f);
    EXPECT_NEAR(kinetic->accY_, 2.0f * GRAVITY, 1e-4f);
    EXPECT_NEAR(kinetic->speedY_, (GRAVITY * FRICTION + 2.0f * GRAVITY) * FRICTION, 1e-4f);
    EXPECT_NEAR(aabb->top(), 32.0f + GRAVITY * FRICTION, 1e-4f);
}

TEST(PhysicSystemTest, ParachuteReducesGravityAcceleration) {
    WorldScope scope;
    setupMaps(scope.world, 20, 20);
    ECS::Entity* body = addBody(scope.world, Rectangle{32.0f, 32.0f, 32.0f, 32.0f}, 0.0f, 0.3f);
    body->assign<GravityComponent>();
    ECS::Entity* parachuteEntity = scope.world->create();
    parachuteEntity->assign<ParachuteComponent>(body);
    registerPhysic(scope.world);

    scope.world->tick(0.0f);
    auto aabb = body->get<AABBComponent>();
    auto kinetic = body->get<KineticComponent>();
    EXPECT_NEAR(aabb->top(), 32.0f + 0.3f, 1e-4f);
    EXPECT_NEAR(kinetic->accY_, GRAVITY / 2.75f, 1e-4f);
    EXPECT_NEAR(kinetic->speedY_, (0.3f + GRAVITY / 2.75f) * FRICTION, 1e-4f);
}

TEST(PhysicSystemTest, ApplyForcesMovesBeforeUpdatingSpeedAndClamps) {
    {
        WorldScope scope;
        setupMaps(scope.world, 20, 20);
        ECS::Entity* body = addBody(scope.world, Rectangle{0.0f, 0.0f, 32.0f, 32.0f}, 2.5f, -3.0f);
        registerPhysic(scope.world);

        scope.world->tick(0.0f);
        auto aabb = body->get<AABBComponent>();
        auto kinetic = body->get<KineticComponent>();
        EXPECT_NEAR(aabb->left(), 2.5f, 1e-4f);
        EXPECT_NEAR(aabb->top(), -3.0f, 1e-4f);
        EXPECT_FLOAT_EQ(kinetic->speedX_, MAX_SPEED_X);
        EXPECT_FLOAT_EQ(kinetic->speedY_, -MAX_SPEED_Y);
    }
    {
        WorldScope scope;
        setupMaps(scope.world, 20, 20);
        ECS::Entity* body = addBody(scope.world, Rectangle{0.0f, 0.0f, 32.0f, 32.0f}, 0.07f, 0.08f);
        registerPhysic(scope.world);

        scope.world->tick(0.0f);
        auto aabb = body->get<AABBComponent>();
        auto kinetic = body->get<KineticComponent>();
        EXPECT_NEAR(aabb->left(), 0.07f, 1e-4f);
        EXPECT_NEAR(aabb->top(), 0.08f, 1e-4f);
        EXPECT_FLOAT_EQ(kinetic->speedX_, 0.0f);
        EXPECT_NEAR(kinetic->speedY_, 0.08f * FRICTION, 1e-4f);
    }
    {
        WorldScope scope;
        setupMaps(scope.world, 20, 20);
        ECS::Entity* body = addBody(scope.world, Rectangle{32.0f, 32.0f, 32.0f, 32.0f}, 1.0f, 1.0f);
        body->assign<FrozenComponent>();
        registerPhysic(scope.world);

        scope.world->tick(0.0f);
        auto aabb = body->get<AABBComponent>();
        EXPECT_FLOAT_EQ(aabb->left(), 32.0f);
        EXPECT_FLOAT_EQ(aabb->top(), 32.0f);
    }
}

TEST(PhysicSystemTest, WalkSpeedAndCollisionTagsDriveVelocityAndFlip) {
    {
        WorldScope scope;
        MapsSetup maps = setupMaps(scope.world, 20, 20);
        ECS::Entity* body = addBody(scope.world, Rectangle{64.0f, 64.0f, 32.0f, 32.0f}, 0.0f, 0.0f);
        body->assign<WalkComponent>(0.6f);
        body->assign<SolidComponent>();
        addWall(scope.world, maps, Rectangle{33.0f, 64.0f, 32.0f, 32.0f}, 1, 2);
        registerPhysic(scope.world);

        scope.world->tick(0.0f);
        EXPECT_TRUE(body->has<LeftCollisionComponent>());
        EXPECT_FLOAT_EQ(body->get<WalkComponent>()->speed, 0.6f);
        EXPECT_NEAR(body->get<AABBComponent>()->left(), 65.1f, 1e-4f);
    }
    {
        WorldScope scope;
        MapsSetup maps = setupMaps(scope.world, 20, 20);
        ECS::Entity* body = addBody(scope.world, Rectangle{64.0f, 64.0f, 32.0f, 32.0f}, 0.0f, 0.0f);
        body->assign<WalkComponent>(-0.6f);
        body->assign<SolidComponent>();
        addWall(scope.world, maps, Rectangle{33.0f, 64.0f, 32.0f, 32.0f}, 1, 2);
        registerPhysic(scope.world);

        scope.world->tick(0.0f);
        EXPECT_TRUE(body->has<LeftCollisionComponent>());
        EXPECT_FLOAT_EQ(body->get<WalkComponent>()->speed, 0.6f);
        EXPECT_NEAR(body->get<AABBComponent>()->left(), 65.1f, 1e-4f);
    }
    {
        WorldScope scope;
        MapsSetup maps = setupMaps(scope.world, 20, 20);
        ECS::Entity* enemy = addBody(scope.world, Rectangle{64.0f, 64.0f, 32.0f, 32.0f}, 0.0f, 0.0f);
        enemy->assign<WalkComponent>(0.6f);
        enemy->assign<SolidComponent>();
        enemy->assign<EnemyComponent>(Enemy::GOOMBA);
        enemy->assign<TextureComponent>(GOOMBA_1);
        addWall(scope.world, maps, Rectangle{33.0f, 64.0f, 32.0f, 32.0f}, 1, 2);
        registerPhysic(scope.world);

        scope.world->tick(0.0f);
        EXPECT_TRUE(enemy->has<LeftCollisionComponent>());
        EXPECT_FLOAT_EQ(enemy->get<WalkComponent>()->speed, 0.6f);
        EXPECT_TRUE(enemy->get<TextureComponent>()->flipH);
    }
    {
        WorldScope scope;
        MapsSetup maps = setupMaps(scope.world, 20, 20);
        ECS::Entity* enemy = addBody(scope.world, Rectangle{64.0f, 64.0f, 32.0f, 32.0f}, 0.0f, 0.0f);
        enemy->assign<WalkComponent>(0.6f);
        enemy->assign<SolidComponent>();
        enemy->assign<EnemyComponent>(Enemy::GOOMBA);
        enemy->assign<TextureComponent>(GOOMBA_1);
        addWall(scope.world, maps, Rectangle{95.0f, 64.0f, 32.0f, 32.0f}, 3, 2);
        registerPhysic(scope.world);

        scope.world->tick(0.0f);
        EXPECT_TRUE(enemy->has<RightCollisionComponent>());
        EXPECT_FLOAT_EQ(enemy->get<WalkComponent>()->speed, -0.6f);
        EXPECT_FALSE(enemy->get<TextureComponent>()->flipH);
    }
}

TEST(PhysicSystemTest, TwoByOneFlatBodyLandsOnFloor) {
    WorldScope scope;
    MapsSetup maps = setupMaps(scope.world, 20, 20);

    ECS::Entity* leftTile = addWall(scope.world, maps, Rectangle{64.0f, 96.0f, 32.0f, 32.0f}, 2, 3);
    ECS::Entity* rightTile = addWall(scope.world, maps, Rectangle{96.0f, 96.0f, 32.0f, 32.0f}, 3, 3);

    ECS::Entity* body = addBody(scope.world, Rectangle{64.0f, 64.0f, 64.0f, 32.0f}, 0.0f, 1.5f);
    body->assign<SolidComponent>();
    registerPhysic(scope.world);

    scope.world->tick(0.0f);
    EXPECT_NEAR(body->get<AABBComponent>()->bottom(), 96.0f, 1e-4f);
    EXPECT_TRUE(body->has<BottomCollisionComponent>());
    EXPECT_TRUE(leftTile->has<TopCollisionComponent>());
    EXPECT_TRUE(rightTile->has<TopCollisionComponent>());
}

TEST(PhysicSystemTest, StaleWalkTagsClearedWhenWallRemoved) {
    WorldScope scope;
    MapsSetup maps = setupMaps(scope.world, 20, 20);

    ECS::Entity* wall = addWall(scope.world, maps, Rectangle{33.0f, 64.0f, 32.0f, 32.0f}, 1, 2);
    ECS::Entity* body = addBody(scope.world, Rectangle{64.0f, 64.0f, 32.0f, 32.0f}, 0.0f, 0.0f);
    body->assign<WalkComponent>(-0.6f);
    body->assign<SolidComponent>();
    registerPhysic(scope.world);

    scope.world->tick(0.0f);
    EXPECT_TRUE(body->has<LeftCollisionComponent>());
    EXPECT_FLOAT_EQ(body->get<WalkComponent>()->speed, 0.6f);
    EXPECT_NEAR(body->get<AABBComponent>()->left(), 65.1f, 1e-4f);

    scope.world->destroy(wall);
    scope.world->cleanup();
    maps.staticIds->set(-1, 1, 2);
    body->get<WalkComponent>()->speed = -0.6f;

    scope.world->tick(0.0f);
    EXPECT_FALSE(body->has<LeftCollisionComponent>());
    EXPECT_FLOAT_EQ(body->get<WalkComponent>()->speed, -0.6f);
    EXPECT_NEAR(body->get<AABBComponent>()->left(), 64.5f, 1e-4f);
}

TEST(PhysicSystemTest, FloorLandingSetsBottomCollisionAndKeepsBodyStable) {
    WorldScope scope;
    MapsSetup maps = setupMaps(scope.world, 20, 20);

    ECS::Entity* floor = scope.world->create();
    floor->assign<AABBComponent>(Rectangle{64.0f, 96.0f, 32.0f, 32.0f});
    floor->assign<SolidComponent>();
    floor->assign<TileComponent>();
    maps.staticIds->set(floor->getEntityId(), 2, 3);

    ECS::Entity* body = addBody(scope.world, Rectangle{64.0f, 64.0f, 32.0f, 32.0f}, 0.0f, 0.5f);
    body->assign<SolidComponent>();
    registerPhysic(scope.world);

    scope.world->tick(0.0f);
    auto aabb = body->get<AABBComponent>();
    EXPECT_NEAR(aabb->bottom(), 96.0f, 1e-4f);
    EXPECT_NEAR(aabb->left(), 64.0f, 1e-4f);
    EXPECT_TRUE(body->has<BottomCollisionComponent>());
    EXPECT_TRUE(floor->has<TopCollisionComponent>());

    scope.world->tick(0.0f);
    scope.world->tick(0.0f);
    EXPECT_NEAR(aabb->bottom(), 96.0f, 1e-4f);
}

TEST(PhysicSystemTest, OutsideMapBodiesAreDestroyed) {
    WorldScope scope;
    setupMaps(scope.world, 20, 20);

    ECS::Entity* body = scope.world->create();
    body->assign<AABBComponent>(Rectangle{1000.0f, 100.0f, 32.0f, 32.0f});
    const size_t bodyId = body->getEntityId();
    registerPhysic(scope.world);

    scope.world->tick(0.0f);
    EXPECT_TRUE(body->isPendingDestroy());
    scope.world->cleanup();
    EXPECT_EQ(scope.world->getById(bodyId), nullptr);
}

TEST(PhysicSystemTest, PartialOverlapCoinPickupCountsOnce) {
    CoinSoundRecorder sounds;
    WorldScope scope;
    setupMaps(scope.world, 20, 20);

    ECS::Entity* coinText = scope.world->create();
    coinText->assign<TextComponent>(Text::Type::COIN_COUNTER, Vector2{0.0f, 0.0f}, 0);
    ECS::Entity* scoreText = scope.world->create();
    scoreText->assign<TextComponent>(Text::Type::SCORE_COUNTER, Vector2{10.0f, 0.0f}, 0);

    scope.world->subscribe<SoundEvent>(&sounds);
    scope.world->registerSystem(new ScoreSystem());

    ECS::Entity* player = scope.world->create();
    player->assign<PlayerComponent>();
    player->assign<AABBComponent>(Rectangle{64.0f, 64.0f, 32.0f, 32.0f});
    player->assign<KineticComponent>(0.0f, 0.0f);
    player->assign<SolidComponent>();

    ECS::Entity* coin = scope.world->create();
    coin->assign<ObjectComponent>(Object::COIN);
    coin->assign<AABBComponent>(Rectangle{76.0f, 76.0f, 32.0f, 32.0f});
    coin->assign<SolidComponent>();
    coin->assign<TextureComponent>(COIN_1);

    registerPhysic(scope.world);

    scope.world->tick(0.0f);

    EXPECT_EQ(static_cast<int>(coinText->get<TextComponent>()->getValue()), 1);
    EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), 100);
    EXPECT_TRUE(coin->isPendingDestroy());
    EXPECT_EQ(sounds.coinCount, 1);
}
