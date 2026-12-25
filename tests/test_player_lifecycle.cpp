#include <gtest/gtest.h>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "Log.h"
#include "Constants.h"
#include "renderers/TextureId.h"
#include "systems/PhysicSystem.h"
#include "systems/PlayerLifecycleSystem.h"
#include "systems/TileSystem.h"

namespace {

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

ECS::Entity* makeFlameBlock(ECS::World* world) {
    ECS::Entity* block = world->create();
    block->assign<AABBComponent>(Rectangle{100.0f, 200.0f, 32.0f, 32.0f});
    block->assign<TileComponent>();
    QuestionBlockComponent question;
    question.flameMushroom = true;
    block->assign<QuestionBlockComponent>(question);
    auto bounce = block->assign<BounceComponent>();
    bounce->hit = true;
    return block;
}

class PlayerLifecycleTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { Log::init(); }
    static void TearDownTestSuite() { Log::shutdown(); }
};

} // namespace

TEST_F(PlayerLifecycleTest, PhysicOutsideWorldSkipsPlayersButDestroysOthers) {
    WorldScope scope;
    setupMaps(scope.world, 20, 10);

    ECS::Entity* player = scope.world->create();
    player->assign<PlayerComponent>();
    player->assign<AABBComponent>(Rectangle{64.0f, 500.0f, 32.0f, 32.0f});
    player->assign<KineticComponent>();
    player->assign<SolidComponent>();

    ECS::Entity* body = scope.world->create();
    body->assign<AABBComponent>(Rectangle{128.0f, 500.0f, 32.0f, 32.0f});
    body->assign<KineticComponent>();
    body->assign<SolidComponent>();

    scope.world->registerSystem(new PhysicSystem());
    scope.world->tick(0.0f);

    EXPECT_FALSE(player->isPendingDestroy());
    EXPECT_TRUE(body->isPendingDestroy());
}

TEST_F(PlayerLifecycleTest, PitFallSubmitsCurrentMapRestart) {
    WorldScope scope;
    setupMaps(scope.world, 20, 10);

    ECS::Entity* player = scope.world->create();
    player->assign<PlayerComponent>();
    player->assign<AABBComponent>(Rectangle{64.0f, 325.0f, 32.0f, 32.0f});

    scope.world->registerSystem(new PlayerLifecycleSystem());
    scope.world->tick(0.0f);

    ECS::Entity* request = scope.world->findFirst<TransitionRequestComponent>();
    ASSERT_NE(request, nullptr);
    auto transition = request->get<TransitionRequestComponent>();
    EXPECT_TRUE(transition->restartCurrentMap);
    EXPECT_TRUE(transition->targetMapPath.empty());
    EXPECT_TRUE(transition->targetPortalId.empty());
    EXPECT_FALSE(player->isPendingDestroy());
}

TEST_F(PlayerLifecycleTest, AboveMapPlayerDoesNotRequestRestartAndDeadTimeoutDoes) {
    {
        WorldScope scope;
        setupMaps(scope.world, 20, 10);

        ECS::Entity* player = scope.world->create();
        player->assign<PlayerComponent>();
        player->assign<AABBComponent>(Rectangle{64.0f, 100.0f, 32.0f, 32.0f});

        scope.world->registerSystem(new PlayerLifecycleSystem());
        scope.world->tick(0.0f);

        EXPECT_EQ(scope.world->findFirst<TransitionRequestComponent>(), nullptr);
    }
    {
        WorldScope scope;
        setupMaps(scope.world, 20, 10);

        ECS::Entity* player = scope.world->create();
        player->assign<PlayerComponent>();
        player->assign<AABBComponent>(Rectangle{64.0f, 100.0f, 32.0f, 32.0f});
        DeadComponent dead;
        dead.ticks = PlayerLifecycleSystem::DEAD_RESTART_TICKS - 1;
        player->assign<DeadComponent>(dead);

        scope.world->registerSystem(new PlayerLifecycleSystem());
        scope.world->tick(0.0f);

        ECS::Entity* request = scope.world->findFirst<TransitionRequestComponent>();
        ASSERT_NE(request, nullptr);
        EXPECT_TRUE(request->get<TransitionRequestComponent>()->restartCurrentMap);
    }
}

TEST_F(PlayerLifecycleTest, FlameBlockSpawnsMushroomForSmallAndFlowerForSuper) {
    {
        WorldScope scope;
        ECS::Entity* player = scope.world->create();
        player->assign<PlayerComponent>();
        player->assign<AABBComponent>(Rectangle{64.0f, 100.0f, 32.0f, 32.0f});
        ECS::Entity* block = makeFlameBlock(scope.world);

        scope.world->registerSystem(new TileSystem());
        for (int i = 0; i < 15; ++i) {
            scope.world->tick(0.0f);
        }

        EXPECT_FALSE(block->has<QuestionBlockComponent>());
        ECS::Entity* collectible = scope.world->findFirst<CollectibleComponent>();
        ASSERT_NE(collectible, nullptr);
        EXPECT_EQ(collectible->get<CollectibleComponent>()->type,
                  Collectible::SUPER_MARIO_MUSHROOM);
    }
    {
        WorldScope scope;
        ECS::Entity* player = scope.world->create();
        player->assign<PlayerComponent>();
        player->assign<SuperComponent>();
        player->assign<AABBComponent>(Rectangle{64.0f, 100.0f, 32.0f, 32.0f});
        ECS::Entity* block = makeFlameBlock(scope.world);

        scope.world->registerSystem(new TileSystem());
        for (int i = 0; i < 15; ++i) {
            scope.world->tick(0.0f);
        }

        EXPECT_FALSE(block->has<QuestionBlockComponent>());
        ECS::Entity* collectible = scope.world->findFirst<CollectibleComponent>();
        ASSERT_NE(collectible, nullptr);
        EXPECT_EQ(collectible->get<CollectibleComponent>()->type,
                  Collectible::FLAME_MUSHROOM);
    }
}
