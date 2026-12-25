#include <gtest/gtest.h>

#include <stdexcept>

#include "ECS.h"
#include "Components.h"
#include "TestWorld.h"
#include "systems/CameraSystem.h"

namespace {

constexpr int kScreenW = 704;
constexpr int kScreenH = 416;
constexpr int kMapW = 2000;
constexpr int kMapH = 1000;

ECS::Entity* addCameraAndSystem(ECS::World* world) {
    ECS::Entity* camera = world->create();
    camera->assign<CameraComponent>(
            Vector2{352.0f, 208.0f},
            Vector2{352.0f, 208.0f},
            0.0f,
            1.0f);
    world->registerSystem(new CameraSystem(kScreenW, kScreenH, kMapW, kMapH));
    return camera;
}

ECS::Entity* addLeadPlayer(ECS::World* world, float x, float y) {
    ECS::Entity* player = world->create();
    player->assign<PlayerComponent>();
    player->assign<AABBComponent>(Rectangle{x, y, 32.0f, 32.0f});
    player->assign<LeadCameraComponent>();
    return player;
}

ECS::Entity* addCamera(ECS::World* world, float mapW, float mapH,
                       Vector2 initialTarget = Vector2{352.0f, 208.0f}) {
    ECS::Entity* camera = world->create();
    camera->assign<CameraComponent>(
            initialTarget,
            Vector2{352.0f, 208.0f},
            0.0f,
            1.0f);
    world->registerSystem(new CameraSystem(kScreenW, kScreenH,
                                           static_cast<int>(mapW), static_cast<int>(mapH)));
    return camera;
}

void addCameraRegions(ECS::World* world, std::vector<Rectangle> regions) {
    ECS::Entity* props = world->create();
    props->assign<MapPropertiesComponent>(MapPropertiesComponent{"", std::move(regions)});
}

TEST(CameraSystemTest, MissingCameraThrowsInvalidArgumentInsteadOfSegfault) {
    WorldScope scope;

    EXPECT_THROW(
            scope.world->registerSystem(new CameraSystem(kScreenW, kScreenH, kMapW, kMapH)),
            std::invalid_argument);
}

TEST(CameraSystemTest, FollowsLeadPlayerAndClampsToMapBounds) {
    WorldScope scope;
    ECS::Entity* cameraEntity = addCameraAndSystem(scope.world);
    ECS::Entity* player = addLeadPlayer(scope.world, 500.0f, 100.0f);
    auto aabb = player->get<AABBComponent>();
    auto camera = cameraEntity->get<CameraComponent>();

    // Right edge of the player is 532; y is clamped up to screenHeight/2.
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 532.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 208.0f);

    // Top 300 lies inside the vertical clamp range, so y follows directly.
    aabb->setTop(300.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 532.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 300.0f);
    EXPECT_GE(camera->camera.target.y, 208.0f);

    // Far left: target.x moves 4 px per tick until it reaches screenWidth/2.
    aabb->setLeft(-500.0f);
    aabb->setTop(300.0f);
    for (int i = 0; i < 100; ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_GE(camera->camera.target.x, 352.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 352.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 300.0f);
    EXPECT_GE(camera->camera.target.y, 208.0f);

    // Beyond right and bottom bounds: clamp to map minus half-screen.
    aabb->setLeft(2500.0f);
    aabb->setTop(2000.0f);
    scope.world->tick(0.0f);
    EXPECT_LE(camera->camera.target.x, 1648.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1648.0f);
    EXPECT_LE(camera->camera.target.y, 792.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 792.0f);
    EXPECT_GE(camera->camera.target.y, 208.0f);
}

TEST(CameraSystemTest, DefreezesCloseFrozenEnemiesAndFreezesDistantCannons) {
    WorldScope scope;
    addCameraAndSystem(scope.world);
    addLeadPlayer(scope.world, 400.0f, 200.0f);

    auto addFrozenEnemy = [&](float x, float y) {
        ECS::Entity* enemy = scope.world->create();
        enemy->assign<EnemyComponent>(Enemy::GOOMBA);
        enemy->assign<AABBComponent>(Rectangle{x, y, 32.0f, 32.0f});
        enemy->assign<FrozenComponent>();
        return enemy;
    };

    // Inclusive dx threshold is 3 * 704 / 4 = 528.
    ECS::Entity* closeEnemy = addFrozenEnemy(400.0f + 528.0f, 200.0f);
    ECS::Entity* distantEnemy = addFrozenEnemy(400.0f + 529.0f, 200.0f);

    ECS::Entity* farCannon = scope.world->create();
    farCannon->assign<CannonComponent>();
    farCannon->assign<AABBComponent>(Rectangle{400.0f + 600.0f, 200.0f, 32.0f, 32.0f});

    ECS::Entity* closeCannon = scope.world->create();
    closeCannon->assign<CannonComponent>();
    closeCannon->assign<AABBComponent>(Rectangle{405.0f, 200.0f, 32.0f, 32.0f});
    closeCannon->assign<FrozenComponent>();

    scope.world->tick(0.0f);

    EXPECT_FALSE(closeEnemy->has<FrozenComponent>());
    EXPECT_TRUE(distantEnemy->has<FrozenComponent>());
    EXPECT_TRUE(farCannon->has<FrozenComponent>());
    EXPECT_FALSE(closeCannon->has<FrozenComponent>());
}

TEST(CameraSystemTest, SnapJumpsBackwardsAndVerticallyWithoutPan) {
    WorldScope scope;
    ECS::Entity* cameraEntity = scope.world->create();
    cameraEntity->assign<CameraComponent>(
            Vector2{3000.0f, 400.0f},
            Vector2{352.0f, 208.0f},
            0.0f,
            1.0f);
    scope.world->registerSystem(new CameraSystem(kScreenW, kScreenH, 4000, 960));

    ECS::Entity* player = addLeadPlayer(scope.world, 1536.0f, 544.0f);
    auto camera = cameraEntity->get<CameraComponent>();
    camera->snap = true;

    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1552.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 544.0f);
    EXPECT_FALSE(camera->snap);

    auto aabb = player->get<AABBComponent>();
    aabb->setLeft(1500.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1552.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 544.0f);
    EXPECT_FALSE(camera->snap);
}

TEST(CameraSystemTest, SnapClampsToMapBounds) {
    WorldScope scope;
    ECS::Entity* cameraEntity = scope.world->create();
    cameraEntity->assign<CameraComponent>(
            Vector2{3000.0f, 400.0f},
            Vector2{352.0f, 208.0f},
            0.0f,
            1.0f);
    scope.world->registerSystem(new CameraSystem(kScreenW, kScreenH, 4000, 960));

    addLeadPlayer(scope.world, 10.0f, 0.0f);
    auto camera = cameraEntity->get<CameraComponent>();
    camera->snap = true;

    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 352.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 208.0f);
    EXPECT_FALSE(camera->snap);
}

TEST(CameraSystemTest, RegionBandClampsFollowVertically) {
    WorldScope scope;
    ECS::Entity* cameraEntity = addCamera(scope.world, 6752.0f, 960.0f);
    addCameraRegions(scope.world, {Rectangle{0.0f, 0.0f, 6752.0f, 480.0f}});
    ECS::Entity* player = addLeadPlayer(scope.world, 500.0f, 100.0f);
    auto aabb = player->get<AABBComponent>();
    auto camera = cameraEntity->get<CameraComponent>();

    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 532.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 208.0f);

    aabb->setTop(250.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 532.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 250.0f);

    aabb->setTop(400.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 272.0f);

    aabb->setLeft(6600.0f);
    aabb->setTop(250.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 6400.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 250.0f);
}

TEST(CameraSystemTest, RegionBandClampsSnap) {
    WorldScope scope;
    ECS::Entity* cameraEntity =
            addCamera(scope.world, 6752.0f, 960.0f, Vector2{3000.0f, 400.0f});
    addCameraRegions(scope.world, {Rectangle{0.0f, 0.0f, 6752.0f, 480.0f}});
    ECS::Entity* player = addLeadPlayer(scope.world, 500.0f, 100.0f);
    auto aabb = player->get<AABBComponent>();
    auto camera = cameraEntity->get<CameraComponent>();
    camera->snap = true;

    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 516.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 208.0f);
    EXPECT_FALSE(camera->snap);

    aabb->setLeft(6700.0f);
    aabb->setTop(400.0f);
    camera->snap = true;
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 6400.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 272.0f);
    EXPECT_FALSE(camera->snap);
}

TEST(CameraSystemTest, NarrowInteriorRegionCentersHorizontally) {
    WorldScope scope;
    ECS::Entity* cameraEntity = addCamera(scope.world, 6752.0f, 960.0f,
                                          Vector2{0.0f, 0.0f});
    addCameraRegions(scope.world, {Rectangle{1536.0f, 480.0f, 512.0f, 480.0f}});
    ECS::Entity* player = addLeadPlayer(scope.world, 1568.0f, 700.0f);
    auto aabb = player->get<AABBComponent>();
    auto camera = cameraEntity->get<CameraComponent>();

    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1792.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 700.0f);

    aabb->setLeft(1900.0f);
    aabb->setTop(500.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1792.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 688.0f);

    aabb->setTop(900.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1792.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 752.0f);
}

TEST(CameraSystemTest, NarrowLeftEdgeRegionAlignsViewportToMapStart) {
    WorldScope scope;
    ECS::Entity* cameraEntity = addCamera(scope.world, 6752.0f, 960.0f,
                                          Vector2{500.0f, 500.0f});
    addCameraRegions(scope.world, {Rectangle{0.0f, 0.0f, 512.0f, 480.0f}});
    ECS::Entity* player = addLeadPlayer(scope.world, 192.0f, 384.0f);
    auto aabb = player->get<AABBComponent>();
    auto camera = cameraEntity->get<CameraComponent>();

    camera->snap = true;
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 352.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 272.0f);
    EXPECT_FALSE(camera->snap);

    aabb->setLeft(450.0f);
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 352.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 272.0f);
}

TEST(CameraSystemTest, NarrowRightEdgeRegionAlignsViewportToMapEnd) {
    WorldScope scope;
    ECS::Entity* cameraEntity = addCamera(scope.world, 2000.0f, 1000.0f,
                                          Vector2{0.0f, 0.0f});
    addCameraRegions(scope.world, {Rectangle{1488.0f, 0.0f, 512.0f, 480.0f}});
    ECS::Entity* player = addLeadPlayer(scope.world, 1500.0f, 300.0f);
    auto camera = cameraEntity->get<CameraComponent>();
    camera->snap = true;

    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1648.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 272.0f);
}

TEST(CameraSystemTest, NoRegionsFallbackPreservesLegacyClamp) {
    WorldScope scope;
    ECS::Entity* cameraEntity = addCameraAndSystem(scope.world);
    addCameraRegions(scope.world, {});
    ECS::Entity* player = addLeadPlayer(scope.world, 10.0f, 0.0f);
    auto aabb = player->get<AABBComponent>();
    auto camera = cameraEntity->get<CameraComponent>();

    camera->snap = true;
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 352.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 208.0f);

    aabb->setLeft(2500.0f);
    aabb->setTop(2000.0f);
    camera->snap = true;
    scope.world->tick(0.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.x, 1648.0f);
    EXPECT_FLOAT_EQ(camera->camera.target.y, 792.0f);
}

} // namespace
