#include <gtest/gtest.h>

#include <map>
#include <string>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "Log.h"
#include "Constants.h"
#include "renderers/TextureId.h"
#include "systems/PortalSystem.h"
#include "systems/IdsMapSystem.h"
#include "systems/PhysicSystem.h"
#include "systems/PlayerSystem.h"

namespace {

ECS::Entity* addPortal(ECS::World* world,
                       const std::string& id,
                       Rectangle box,
                       const std::string& direction = "down",
                       bool trigger = true,
                       const std::string& targetPortalId = "",
                       const std::string& targetMap = "",
                       const std::string& exitMode = "place",
                       const std::string& exitDirection = "up") {
    ECS::Entity* entity = world->create();
    PortalComponent portal;
    portal.id = id;
    portal.targetPortalId = targetPortalId;
    portal.targetMap = targetMap;
    portal.direction = direction;
    portal.trigger = trigger;
    portal.exitMode = exitMode;
    portal.exitDirection = exitDirection;
    entity->assign<PortalComponent>(portal);
    entity->assign<AABBComponent>(box);
    return entity;
}

ECS::Entity* makePlayer(ECS::World* world, float x, float y, bool grounded) {
    ECS::Entity* player = world->create();
    player->assign<PlayerComponent>();
    player->assign<CommandComponent>(std::map<Command, int>{
            {JUMP, KEY_UP},
            {MOVE_RIGHT, KEY_RIGHT},
            {MOVE_LEFT, KEY_LEFT},
            {DUCK, KEY_DOWN}});
    player->assign<AABBComponent>(Rectangle{x, y, 32.0f, 32.0f});
    player->assign<KineticComponent>();
    player->assign<GravityComponent>();
    player->assign<SolidComponent>();
    player->assign<TextureComponent>(TextureId::MARIO_STAND);
    if (grounded) {
        player->assign<BottomCollisionComponent>();
    }
    player->get<CommandComponent>()->currentCommand_ = NONE_COMMAND;
    return player;
}

class PortalSystemTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { Log::init(); }
    static void TearDownTestSuite() { Log::shutdown(); }
};

} // namespace

TEST_F(PortalSystemTest, ArrivalRectMathMatchesModes) {
    PortalComponent portal;
    portal.exitMode = "emerge";
    AABBComponent emergeBox(Rectangle{100.0f, 300.0f, 64.0f, 32.0f});

    Rectangle small = computeArrivalPlayerRect(emergeBox, portal, 32, 32);
    EXPECT_FLOAT_EQ(small.x, 116.0f);
    EXPECT_FLOAT_EQ(small.y, 300.0f);
    EXPECT_FLOAT_EQ(small.width, 32.0f);
    EXPECT_FLOAT_EQ(small.height, 32.0f);
    EXPECT_FLOAT_EQ(small.y + small.height, 332.0f);

    Rectangle tall = computeArrivalPlayerRect(emergeBox, portal, 32, 64);
    EXPECT_FLOAT_EQ(tall.x, 116.0f);
    EXPECT_FLOAT_EQ(tall.y, 268.0f);
    EXPECT_FLOAT_EQ(tall.width, 32.0f);
    EXPECT_FLOAT_EQ(tall.height, 64.0f);
    EXPECT_FLOAT_EQ(tall.y + tall.height, 332.0f);

    portal.exitMode = "place";
    AABBComponent placeBox(Rectangle{200.0f, 500.0f, 32.0f, 32.0f});
    Rectangle placedSmall = computeArrivalPlayerRect(placeBox, portal, 32, 32);
    EXPECT_FLOAT_EQ(placedSmall.x, 200.0f);
    EXPECT_FLOAT_EQ(placedSmall.y, 500.0f);
    EXPECT_FLOAT_EQ(placedSmall.width, 32.0f);
    EXPECT_FLOAT_EQ(placedSmall.height, 32.0f);

    Rectangle placedTall = computeArrivalPlayerRect(placeBox, portal, 32, 64);
    EXPECT_FLOAT_EQ(placedTall.x, 200.0f);
    EXPECT_FLOAT_EQ(placedTall.y, 500.0f);
    EXPECT_FLOAT_EQ(placedTall.width, 32.0f);
    EXPECT_FLOAT_EQ(placedTall.height, 64.0f);
}

TEST_F(PortalSystemTest, InputMatchingAndTravelVectors) {
    EXPECT_TRUE(matchesPortalInput("down", DUCK, true));
    EXPECT_FALSE(matchesPortalInput("down", DUCK, false));
    EXPECT_FALSE(matchesPortalInput("down", MOVE_RIGHT, true));
    EXPECT_TRUE(matchesPortalInput("right", MOVE_RIGHT, false));
    EXPECT_TRUE(matchesPortalInput("left", MOVE_LEFT, false));
    EXPECT_TRUE(matchesPortalInput("touch", NONE_COMMAND, false));
    EXPECT_FALSE(matchesPortalInput("bogus", DUCK, true));

    Vector2 up = portalTravelVector("up");
    EXPECT_FLOAT_EQ(up.x, 0.0f);
    EXPECT_FLOAT_EQ(up.y, -1.0f);
    Vector2 down = portalTravelVector("down");
    EXPECT_FLOAT_EQ(down.x, 0.0f);
    EXPECT_FLOAT_EQ(down.y, 1.0f);
    Vector2 right = portalTravelVector("right");
    EXPECT_FLOAT_EQ(right.x, 1.0f);
    EXPECT_FLOAT_EQ(right.y, 0.0f);
    Vector2 left = portalTravelVector("left");
    EXPECT_FLOAT_EQ(left.x, -1.0f);
    EXPECT_FLOAT_EQ(left.y, 0.0f);
    Vector2 touch = portalTravelVector("touch");
    EXPECT_FLOAT_EQ(touch.x, 0.0f);
    EXPECT_FLOAT_EQ(touch.y, 0.0f);
}

TEST_F(PortalSystemTest, DownPortalRequiresGroundDuckAndEligiblePlayer) {
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
        player->get<CommandComponent>()->currentCommand_ = MOVE_RIGHT;
        scope.world->registerSystem(new PortalSystem());
        scope.world->tick(0.0f);
        EXPECT_FALSE(player->has<PortalTransitComponent>());
    }
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, false);
        player->get<CommandComponent>()->currentCommand_ = DUCK;
        scope.world->registerSystem(new PortalSystem());
        scope.world->tick(0.0f);
        EXPECT_FALSE(player->has<PortalTransitComponent>());
    }
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
        player->assign<FrozenComponent>();
        player->get<CommandComponent>()->currentCommand_ = DUCK;
        scope.world->registerSystem(new PortalSystem());
        scope.world->tick(0.0f);
        EXPECT_FALSE(player->has<PortalTransitComponent>());
    }
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
        player->get<CommandComponent>()->currentCommand_ = DUCK;
        scope.world->registerSystem(new PortalSystem());
        scope.world->tick(0.0f);

        ASSERT_TRUE(player->has<PortalTransitComponent>());
        EXPECT_EQ(player->get<PortalTransitComponent>()->phase, PortalTransitComponent::Phase::ENTERING);
        EXPECT_FALSE(player->has<SolidComponent>());
        EXPECT_FALSE(player->has<GravityComponent>());
        auto command = player->get<CommandComponent>();
        EXPECT_FALSE(command->enable);
        EXPECT_EQ(command->currentCommand_, NONE_COMMAND);
    }
}

TEST_F(PortalSystemTest, IntraMapEmergeSlidesOutOntoDestinationPipeTop) {
    WorldScope scope;
    addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
    addPortal(scope.world, "dest", Rectangle{1000.0f, 320.0f, 64.0f, 32.0f},
              "down", false, "", "", "emerge", "up");
    ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
    player->get<CommandComponent>()->currentCommand_ = DUCK;
    scope.world->registerSystem(new PortalSystem());

    scope.world->tick(0.0f);
    ASSERT_TRUE(player->has<PortalTransitComponent>());
    EXPECT_EQ(player->get<PortalTransitComponent>()->phase, PortalTransitComponent::Phase::ENTERING);
    EXPECT_EQ(player->get<PortalTransitComponent>()->ticks, 0);

    for (int i = 0; i < PortalSystem::ENTER_TICKS; ++i) {
        scope.world->tick(0.0f);
    }
    ASSERT_TRUE(player->has<PortalTransitComponent>());
    EXPECT_EQ(player->get<PortalTransitComponent>()->phase, PortalTransitComponent::Phase::EXITING);
    EXPECT_EQ(player->get<PortalTransitComponent>()->ticks, 0);

    for (int i = 0; i < PortalSystem::EMERGE_TICKS; ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_FALSE(player->has<PortalTransitComponent>());
    EXPECT_TRUE(player->has<GravityComponent>());
    EXPECT_TRUE(player->has<SolidComponent>());
    EXPECT_TRUE(player->get<CommandComponent>()->enable);
    ASSERT_TRUE(player->has<PortalCooldownComponent>());
    EXPECT_EQ(player->get<PortalCooldownComponent>()->ticksRemaining, 40);

    auto aabb = player->get<AABBComponent>();
    EXPECT_FLOAT_EQ(aabb->bottom(), 352.0f);
    EXPECT_FLOAT_EQ(aabb->getCenterX(), 1032.0f);
    EXPECT_FLOAT_EQ(aabb->top(), 320.0f);
}

TEST_F(PortalSystemTest, IntraMapPlaceLandsImmediatelyAtEnterCompletion) {
    WorldScope scope;
    addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
    addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false, "", "", "place");
    ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
    player->get<CommandComponent>()->currentCommand_ = DUCK;
    scope.world->registerSystem(new PortalSystem());

    scope.world->tick(0.0f);
    for (int i = 0; i < PortalSystem::ENTER_TICKS; ++i) {
        scope.world->tick(0.0f);
    }

    EXPECT_FALSE(player->has<PortalTransitComponent>());
    auto aabb = player->get<AABBComponent>();
    EXPECT_FLOAT_EQ(aabb->left(), 600.0f);
    EXPECT_FLOAT_EQ(aabb->top(), 500.0f);
    EXPECT_TRUE(player->get<CommandComponent>()->enable);
    ASSERT_TRUE(player->has<PortalCooldownComponent>());
}

TEST_F(PortalSystemTest, CooldownAndNonTriggerDestinationNeverAutoWarp) {
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false, "", "", "place");
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
        auto command = player->get<CommandComponent>();
        command->currentCommand_ = DUCK;
        scope.world->registerSystem(new PortalSystem());

        scope.world->tick(0.0f);
        for (int i = 0; i < PortalSystem::ENTER_TICKS; ++i) {
            scope.world->tick(0.0f);
        }
        ASSERT_TRUE(player->has<PortalCooldownComponent>());
        EXPECT_EQ(player->get<PortalCooldownComponent>()->ticksRemaining, 40);

        for (int i = 0; i < 30; ++i) {
            command->currentCommand_ = DUCK;
            scope.world->tick(0.0f);
            EXPECT_FALSE(player->has<PortalTransitComponent>()) << "tick " << i;
        }
        ASSERT_TRUE(player->has<PortalCooldownComponent>());
        EXPECT_EQ(player->get<PortalCooldownComponent>()->ticksRemaining, 10);

        for (int i = 0; i < 45; ++i) {
            command->currentCommand_ = DUCK;
            scope.world->tick(0.0f);
            EXPECT_FALSE(player->has<PortalTransitComponent>()) << "tick " << i;
        }
        EXPECT_FALSE(player->has<PortalCooldownComponent>());
    }
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", true, "", "", "place");
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
        auto command = player->get<CommandComponent>();
        command->currentCommand_ = DUCK;
        scope.world->registerSystem(new PortalSystem());

        scope.world->tick(0.0f);
        for (int i = 0; i < PortalSystem::ENTER_TICKS; ++i) {
            scope.world->tick(0.0f);
        }
        for (int i = 0; i < 30; ++i) {
            command->currentCommand_ = DUCK;
            scope.world->tick(0.0f);
            EXPECT_FALSE(player->has<PortalTransitComponent>()) << "tick " << i;
        }
        ASSERT_TRUE(player->has<PortalCooldownComponent>());
        EXPECT_EQ(player->get<PortalCooldownComponent>()->ticksRemaining, 10);
    }
}

TEST_F(PortalSystemTest, HorizontalRightMouthTriggersOnMoveRightOverlap) {
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{300.0f, 260.0f, 40.0f, 56.0f}, "right", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 264.0f, false);
        player->get<CommandComponent>()->currentCommand_ = MOVE_LEFT;
        scope.world->registerSystem(new PortalSystem());
        scope.world->tick(0.0f);
        EXPECT_FALSE(player->has<PortalTransitComponent>());
    }
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{300.0f, 260.0f, 40.0f, 56.0f}, "right", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 264.0f, false);
        player->get<CommandComponent>()->currentCommand_ = MOVE_RIGHT;
        scope.world->registerSystem(new PortalSystem());
        scope.world->tick(0.0f);
        EXPECT_TRUE(player->has<PortalTransitComponent>());
    }
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{300.0f, 260.0f, 40.0f, 56.0f}, "touch", true, "dest");
        addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 264.0f, false);
        player->get<CommandComponent>()->currentCommand_ = NONE_COMMAND;
        scope.world->registerSystem(new PortalSystem());
        scope.world->tick(0.0f);
        EXPECT_TRUE(player->has<PortalTransitComponent>());
    }
}

TEST_F(PortalSystemTest, MissingTargetRollsBackToOriginAndRestoresInput) {
    WorldScope scope;
    addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "does_not_exist");
    ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
    const float originX = player->get<AABBComponent>()->left();
    const float originY = player->get<AABBComponent>()->top();
    player->get<CommandComponent>()->currentCommand_ = DUCK;
    scope.world->registerSystem(new PortalSystem());

    scope.world->tick(0.0f);
    for (int i = 0; i < PortalSystem::ENTER_TICKS; ++i) {
        scope.world->tick(0.0f);
    }

    EXPECT_FALSE(player->has<PortalTransitComponent>());
    auto aabb = player->get<AABBComponent>();
    EXPECT_FLOAT_EQ(aabb->left(), originX);
    EXPECT_FLOAT_EQ(aabb->top(), originY);
    EXPECT_TRUE(player->get<CommandComponent>()->enable);
    EXPECT_TRUE(player->has<SolidComponent>());
    EXPECT_TRUE(player->has<GravityComponent>());
    ASSERT_TRUE(player->has<PortalCooldownComponent>());
    EXPECT_EQ(player->get<PortalCooldownComponent>()->ticksRemaining, 40);
}

TEST_F(PortalSystemTest, InterMapPortalPostsRequestAndFreezesPlayer) {
    WorldScope scope;
    addPortal(scope.world, "warp_pipe", Rectangle{320.0f, 264.0f, 64.0f, 24.0f},
              "down", true, "warp_land", "/abs/maps/world_1_3.tmx", "place");
    addPortal(scope.world, "warp_land", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);
    ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
    auto command = player->get<CommandComponent>();
    command->currentCommand_ = DUCK;
    scope.world->registerSystem(new PortalSystem());

    scope.world->tick(0.0f);
    for (int i = 0; i < PortalSystem::ENTER_TICKS; ++i) {
        scope.world->tick(0.0f);
    }

    ECS::Entity* request = scope.world->findFirst<TransitionRequestComponent>();
    ASSERT_NE(request, nullptr);
    auto requestComponent = request->get<TransitionRequestComponent>();
    EXPECT_EQ(requestComponent->targetMapPath, "/abs/maps/world_1_3.tmx");
    EXPECT_EQ(requestComponent->targetPortalId, "warp_land");
    EXPECT_FALSE(requestComponent->restartCurrentMap);

    EXPECT_FALSE(command->enable);
    EXPECT_FALSE(player->has<PortalTransitComponent>());
    EXPECT_FALSE(player->has<SolidComponent>());
    EXPECT_FALSE(player->has<GravityComponent>());
    auto aabb = player->get<AABBComponent>();
    EXPECT_FLOAT_EQ(aabb->left(), 336.0f);
    EXPECT_FLOAT_EQ(aabb->top(), 288.0f);
    EXPECT_NE(aabb->left(), 600.0f);

    for (int i = 0; i < 30; ++i) {
        scope.world->tick(0.0f);
    }
    int requestCount = 0;
    for (auto* entity : scope.world->each<TransitionRequestComponent>()) {
        (void)entity;
        ++requestCount;
    }
    EXPECT_EQ(requestCount, 1);
}

TEST_F(PortalSystemTest, LandsOnRealStaticPipeWithPhysicThenDucksIntoPortal) {
    WorldScope scope;

    ECS::Entity* staticMap = scope.world->create();
    staticMap->assign<IdsMapComponent>(100, 100);
    staticMap->assign<StaticEntitiesMapComponent>();

    ECS::Entity* kineticMap = scope.world->create();
    kineticMap->assign<SpacialHashMapComponent>(100, 100);
    kineticMap->assign<KineticEntitiesMapComponent>();

    ECS::Entity* pipe = scope.world->create();
    pipe->assign<AABBComponent>(Rectangle{320.0f, 160.0f, 64.0f, 64.0f});
    pipe->assign<SolidComponent>();
    pipe->assign<TileComponent>();
    pipe->assign<PipeComponent>();

    auto idsMap = staticMap->get<IdsMapComponent>();
    const int pipeId = static_cast<int>(pipe->getEntityId());
    idsMap->set(pipeId, 10, 5);
    idsMap->set(pipeId, 11, 5);
    idsMap->set(pipeId, 10, 6);
    idsMap->set(pipeId, 11, 6);

    addPortal(scope.world, "pipe_enter", Rectangle{320.0f, 136.0f, 64.0f, 24.0f}, "down", true, "dest");
    addPortal(scope.world, "dest", Rectangle{600.0f, 500.0f, 32.0f, 32.0f}, "down", false);

    ECS::Entity* player = makePlayer(scope.world, 336.0f, 128.0f, false);
    player->get<CommandComponent>()->currentCommand_ = NONE_COMMAND;

    scope.world->registerSystem(new IdsMapSystem());
    scope.world->registerSystem(new PhysicSystem());
    scope.world->registerSystem(new PortalSystem());

    scope.world->tick(0.0f);
    scope.world->tick(0.0f);
    ASSERT_TRUE(player->has<BottomCollisionComponent>());
    ASSERT_FALSE(player->has<PortalTransitComponent>());

    player->get<CommandComponent>()->currentCommand_ = DUCK;
    scope.world->tick(0.0f);
    EXPECT_TRUE(player->has<PortalTransitComponent>());
}

TEST_F(PortalSystemTest, SlowPipeSlideDurationsAndTriggerInvincibilityHelpers) {
    EXPECT_EQ(PortalSystem::ENTER_TICKS, 40);
    EXPECT_EQ(PortalSystem::EMERGE_TICKS, 48);

    WorldScope scope;
    addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
    addPortal(scope.world, "dest", Rectangle{1000.0f, 320.0f, 64.0f, 32.0f},
              "down", false, "", "", "emerge", "up");
    ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
    auto command = player->get<CommandComponent>();
    command->currentCommand_ = DUCK;
    scope.world->registerSystem(new PortalSystem());

    EXPECT_TRUE(PortalSystem::isTriggeringPortal(scope.world, player));

    scope.world->tick(0.0f);
    ASSERT_TRUE(player->has<PortalTransitComponent>());
    for (int i = 0; i < 20; ++i) {
        scope.world->tick(0.0f);
    }
    ASSERT_TRUE(player->has<PortalTransitComponent>());
    EXPECT_EQ(player->get<PortalTransitComponent>()->phase, PortalTransitComponent::Phase::ENTERING);

    for (int i = 0; i < 20; ++i) {
        scope.world->tick(0.0f);
    }
    ASSERT_TRUE(player->has<PortalTransitComponent>());
    EXPECT_EQ(player->get<PortalTransitComponent>()->phase, PortalTransitComponent::Phase::EXITING);
    EXPECT_EQ(player->get<PortalTransitComponent>()->ticks, 0);

    for (int i = 0; i < 24; ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_TRUE(player->has<PortalTransitComponent>());
    EXPECT_EQ(player->get<PortalTransitComponent>()->phase, PortalTransitComponent::Phase::EXITING);
}

TEST_F(PortalSystemTest, TriggeringPredicateRequiresInputGroundOverlapAndEligibility) {
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
        auto command = player->get<CommandComponent>();
        command->currentCommand_ = DUCK;
        EXPECT_TRUE(PortalSystem::isTriggeringPortal(scope.world, player));

        command->currentCommand_ = NONE_COMMAND;
        EXPECT_FALSE(PortalSystem::isTriggeringPortal(scope.world, player));

        command->currentCommand_ = DUCK;
        player->remove<BottomCollisionComponent>();
        EXPECT_FALSE(PortalSystem::isTriggeringPortal(scope.world, player));

        player->assign<BottomCollisionComponent>();
        player->get<AABBComponent>()->collisionBox_.x = 0.0f;
        EXPECT_FALSE(PortalSystem::isTriggeringPortal(scope.world, player));

        player->get<AABBComponent>()->collisionBox_.x = 336.0f;
        player->assign<PortalCooldownComponent>(PortalCooldownComponent{10});
        EXPECT_FALSE(PortalSystem::isTriggeringPortal(scope.world, player));
    }
    {
        WorldScope scope;
        addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", false, "dest");
        ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
        player->get<CommandComponent>()->currentCommand_ = DUCK;
        EXPECT_FALSE(PortalSystem::isTriggeringPortal(scope.world, player));
    }
}

TEST_F(PortalSystemTest, EnemyCollisionIsIgnoredWhileTriggeringOrInTransit) {
    WorldScope scope;
    scope.world->registerSystem(new PlayerSystem());
    addPortal(scope.world, "entrance", Rectangle{320.0f, 264.0f, 64.0f, 24.0f}, "down", true, "dest");

    ECS::Entity* player = makePlayer(scope.world, 336.0f, 240.0f, true);
    player->get<CommandComponent>()->currentCommand_ = DUCK;
    ECS::Entity* enemy = scope.world->create();
    enemy->assign<EnemyComponent>(Enemy::GOOMBA);

    scope.world->emit<EnemyCollisionEvent>(EnemyCollisionEvent(player, enemy));
    EXPECT_FALSE(player->has<DeadComponent>());
    EXPECT_TRUE(player->has<CommandComponent>());
    EXPECT_TRUE(player->has<GravityComponent>());

    player->assign<PortalTransitComponent>();
    player->get<CommandComponent>()->currentCommand_ = NONE_COMMAND;
    scope.world->emit<EnemyCollisionEvent>(EnemyCollisionEvent(player, enemy));
    EXPECT_FALSE(player->has<DeadComponent>());
    EXPECT_TRUE(player->has<CommandComponent>());

    player->remove<PortalTransitComponent>();
    scope.world->emit<EnemyCollisionEvent>(EnemyCollisionEvent(player, enemy));
    EXPECT_TRUE(player->has<DeadComponent>());
    EXPECT_FALSE(player->has<CommandComponent>());
}
