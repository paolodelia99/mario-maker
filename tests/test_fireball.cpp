#include <gtest/gtest.h>

#include <cmath>
#include <map>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "Constants.h"
#include "systems/PhysicSystem.h"
#include "systems/PlayerSystem.h"

namespace {

struct BreakRecorder : ECS::EventSubscriber<BreakEvent> {
    int count = 0;
    float x = 0.0f;
    float y = 0.0f;

    void receive(ECS::World*, const BreakEvent& event) override {
        ++count;
        x = event.x;
        y = event.y;
    }
};

struct MapsSetup {
    ECS::Entity* staticMapEntity;
    ECS::Entity* kineticMapEntity;
    ECS::ComponentHandle<IdsMapComponent> staticIds;

    void setStatic(int entId, int x, int y) { staticIds->set(static_cast<size_t>(entId), x, y); }
};

MapsSetup setupMaps(ECS::World* world, int widthTiles = 20, int heightTiles = 20) {
    ECS::Entity* staticMapEntity = world->create();
    staticMapEntity->assign<IdsMapComponent>(widthTiles, heightTiles);
    staticMapEntity->assign<StaticEntitiesMapComponent>();

    ECS::Entity* kineticMapEntity = world->create();
    kineticMapEntity->assign<SpacialHashMapComponent>(widthTiles, heightTiles);
    kineticMapEntity->assign<KineticEntitiesMapComponent>();
    return MapsSetup{staticMapEntity, kineticMapEntity, staticMapEntity->get<IdsMapComponent>()};
}

ECS::Entity* addBrick(ECS::World* world, MapsSetup& maps, int col, int row, bool breakable) {
    ECS::Entity* brick = world->create();
    brick->assign<AABBComponent>(Rectangle{col * 32.0f, row * 32.0f, 32.0f, 32.0f});
    brick->assign<SolidComponent>();
    brick->assign<TileComponent>();
    if (breakable) {
        brick->assign<BreakableComponent>();
    }
    maps.setStatic(static_cast<int>(brick->getEntityId()), col, row);
    return brick;
}

ECS::Entity* addFireball(ECS::World* world, Rectangle box, float speedX, float speedY) {
    ECS::Entity* fireball = world->create();
    fireball->assign<AABBComponent>(box);
    fireball->assign<FireBulletComponent>(box.y + box.height / 2.0f);
    fireball->assign<BouncingComponent>();
    fireball->assign<SolidComponent>();
    fireball->assign<WalkComponent>(speedX);
    fireball->assign<KineticComponent>(speedX, speedY);
    return fireball;
}

ECS::Entity* addShooter(ECS::World* world, bool flame) {
    ECS::Entity* player = world->create();
    player->assign<PlayerComponent>();
    player->assign<AABBComponent>(Rectangle{200.0f, 300.0f, 32.0f, 32.0f});
    player->assign<TextureComponent>(TextureId::MARIO_FLAME_STAND);
    player->assign<CommandComponent>(std::map<Command, int>{{SHOOT, KEY_Z}});
    player->assign<KineticComponent>(0.0f, 0.0f);
    if (flame) {
        player->assign<SuperFlameComponent>();
    } else {
        player->assign<SuperComponent>();
    }
    player->get<CommandComponent>()->setCurrentCommand(KEY_Z);
    return player;
}

} // namespace

TEST(FireballTest, FireMarioShootsBulletOnlyWithFlamePower) {
    {
        WorldScope scope;
        scope.world->registerSystem(new PlayerSystem());
        addShooter(scope.world, true);
        scope.world->tick(0.0f);

        int bullets = 0;
        ECS::Entity* bullet = nullptr;
        for (ECS::Entity* ent : scope.world->each<FireBulletComponent>()) {
            ++bullets;
            bullet = ent;
        }
        EXPECT_EQ(bullets, 1);
        ASSERT_NE(bullet, nullptr);
        EXPECT_TRUE(bullet->has<AABBComponent>());
        EXPECT_TRUE(bullet->has<BouncingComponent>());
        EXPECT_TRUE(bullet->has<SolidComponent>());
        EXPECT_TRUE(bullet->has<WalkComponent>());
        EXPECT_TRUE(bullet->has<KineticComponent>());
        EXPECT_FLOAT_EQ(bullet->get<AABBComponent>()->left(), 232.0f);
        EXPECT_FLOAT_EQ(bullet->get<WalkComponent>()->speed, 1.8f);
        EXPECT_EQ(bullet->get<TextureComponent>()->textureId_, TextureId::FIRE_BULLET);
    }
    {
        WorldScope scope;
        scope.world->registerSystem(new PlayerSystem());
        addShooter(scope.world, false);
        scope.world->tick(0.0f);
        EXPECT_EQ(scope.world->findFirst<FireBulletComponent>(), nullptr);
    }
}

TEST(FireballTest, FireballBreaksBreakableBrickFromSide) {
    BreakRecorder recorder;
    WorldScope scope;
    MapsSetup maps = setupMaps(scope.world);
    scope.world->subscribe<BreakEvent>(&recorder);
    scope.world->registerSystem(new PhysicSystem());

    ECS::Entity* brick = addBrick(scope.world, maps, 4, 3, true);
    ECS::Entity* fireball = addFireball(scope.world, Rectangle{112.0f, 104.0f, 16.0f, 16.0f}, 1.8f, 0.0f);
    const unsigned long long brickId = brick->getEntityId();
    const unsigned long long fireballId = fireball->getEntityId();

    scope.world->tick(0.0f);

    EXPECT_EQ(recorder.count, 1);
    EXPECT_FLOAT_EQ(recorder.x, 128.0f);
    EXPECT_FLOAT_EQ(recorder.y, 96.0f);
    EXPECT_TRUE(brick->isPendingDestroy());
    EXPECT_TRUE(fireball->isPendingDestroy());
    EXPECT_EQ(maps.staticIds->get(4, 3), -1);

    scope.world->tick(0.0f);
    EXPECT_EQ(scope.world->getById(brickId), nullptr);
    EXPECT_EQ(scope.world->getById(fireballId), nullptr);
}

TEST(FireballTest, FireballBreaksBreakableBrickFromTop) {
    BreakRecorder recorder;
    WorldScope scope;
    MapsSetup maps = setupMaps(scope.world);
    scope.world->subscribe<BreakEvent>(&recorder);
    scope.world->registerSystem(new PhysicSystem());

    ECS::Entity* brick = addBrick(scope.world, maps, 4, 4, true);
    ECS::Entity* fireball = addFireball(scope.world, Rectangle{136.0f, 110.0f, 16.0f, 16.0f}, 0.0f, 3.0f);

    scope.world->tick(0.0f);

    EXPECT_EQ(recorder.count, 1);
    EXPECT_TRUE(brick->isPendingDestroy());
    EXPECT_TRUE(fireball->isPendingDestroy());
    EXPECT_EQ(maps.staticIds->get(4, 4), -1);
}

TEST(FireballTest, FireMarioBumpFromBelowBreaksBrick) {
    BreakRecorder recorder;
    WorldScope scope;
    MapsSetup maps = setupMaps(scope.world);
    scope.world->subscribe<BreakEvent>(&recorder);
    scope.world->registerSystem(new PhysicSystem());

    ECS::Entity* brick = addBrick(scope.world, maps, 4, 3, true);
    ECS::Entity* player = scope.world->create();
    player->assign<PlayerComponent>();
    player->assign<SuperFlameComponent>();
    player->assign<AABBComponent>(Rectangle{128.0f, 128.0f, 32.0f, 64.0f});
    player->assign<SolidComponent>();
    player->assign<KineticComponent>(0.0f, -3.0f);

    scope.world->tick(0.0f);

    EXPECT_EQ(recorder.count, 1);
    EXPECT_FLOAT_EQ(recorder.x, 128.0f);
    EXPECT_FLOAT_EQ(recorder.y, 96.0f);
    EXPECT_TRUE(brick->isPendingDestroy());
    EXPECT_EQ(maps.staticIds->get(4, 3), -1);
    EXPECT_FALSE(player->isPendingDestroy());
}

TEST(FireballTest, FireballDoesNotBreakNonBreakableBlock) {
    BreakRecorder recorder;
    WorldScope scope;
    MapsSetup maps = setupMaps(scope.world);
    scope.world->subscribe<BreakEvent>(&recorder);
    scope.world->registerSystem(new PhysicSystem());

    ECS::Entity* block = addBrick(scope.world, maps, 4, 3, false);
    ECS::Entity* fireball = addFireball(scope.world, Rectangle{112.0f, 104.0f, 16.0f, 16.0f}, 1.8f, 0.0f);
    const unsigned long long blockId = block->getEntityId();

    scope.world->tick(0.0f);

    EXPECT_EQ(recorder.count, 0);
    EXPECT_FALSE(block->isPendingDestroy());
    EXPECT_NE(scope.world->getById(blockId), nullptr);
    EXPECT_EQ(maps.staticIds->get(4, 3), static_cast<int>(blockId));
    EXPECT_TRUE(fireball->isPendingDestroy());
}
