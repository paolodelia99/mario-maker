#include <gtest/gtest.h>

#include <map>
#include <string>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "Log.h"
#include "systems/FlagSystem.h"
#include "systems/IdsMapSystem.h"
#include "systems/PhysicSystem.h"

namespace {

class CountingSystem : public ECS::EntitySystem {
public:
    int ticks = 0;
    void tick(ECS::World*, float) override { ++ticks; }
};

ECS::Entity* makePlayer(ECS::World* world) {
    ECS::Entity* player = world->create();
    player->assign<PlayerComponent>();
    player->assign<CommandComponent>(std::map<Command, int>{});
    player->assign<AABBComponent>(Rectangle{100.0f, 300.0f, 32.0f, 32.0f});
    player->assign<KineticComponent>();
    player->assign<GravityComponent>();
    player->assign<SolidComponent>();
    return player;
}

ECS::Entity* makePole(ECS::World* world, float bottomY) {
    ECS::Entity* pole = world->create();
    pole->assign<AABBComponent>(Rectangle{200.0f, bottomY - 304.0f, 16.0f, 304.0f});
    pole->assign<SolidComponent>();
    pole->assign<PoleComponent>(Object::PoleDir::RIGHT);
    pole->assign<ObjectComponent>(Object::FINAL_FLAG_POLE);
    return pole;
}

ECS::Entity* makeCastle(ECS::World* world, float leftX, float bottomY) {
    ECS::Entity* castle = world->create();
    castle->assign<ObjectComponent>(Object::CASTLE);
    castle->assign<AABBComponent>(Rectangle{leftX, bottomY - 160.0f, 160.0f, 160.0f});
    return castle;
}

ECS::Entity* makeWinnerFlag(ECS::World* world) {
    ECS::Entity* flag = world->create();
    flag->assign<WinnerFlagComponent>();
    flag->assign<AABBComponent>(Rectangle{150.0f, 140.0f, 32.0f, 32.0f});
    return flag;
}

ECS::Entity* addMapProps(ECS::World* world, const std::string& nextMap) {
    ECS::Entity* props = world->create();
    props->assign<MapPropertiesComponent>(MapPropertiesComponent{nextMap});
    return props;
}

class FlagSystemTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { Log::init(); }
    static void TearDownTestSuite() { Log::shutdown(); }
};

} // namespace

TEST_F(FlagSystemTest, SequenceLowersFlagWalksToCastleDoorAndPostsNextMap) {
    WorldScope scope;
    FlagSystem* flagSys = static_cast<FlagSystem*>(scope.world->registerSystem(new FlagSystem()));
    CountingSystem* counter = static_cast<CountingSystem*>(
            scope.world->registerSystem(new CountingSystem()));

    addMapProps(scope.world, "/abs/world_1_2.tmx");
    makeWinnerFlag(scope.world);
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    ECS::Entity* player = makePlayer(scope.world);
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));

    EXPECT_TRUE(flagSys->isActive());
    EXPECT_FALSE(player->get<CommandComponent>()->enable);
    EXPECT_FALSE(player->has<GravityComponent>());

    bool victorySoundFinished = false;
    for (int i = 0; i < 600; ++i) {
        scope.world->tick(0.0f);
        if (!victorySoundFinished && flagSys->getState() == GREETING) {
            scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::STAGE_CLEAR});
            victorySoundFinished = true;
        }
    }

    EXPECT_TRUE(victorySoundFinished);
    EXPECT_EQ(counter->ticks, 600);
    EXPECT_FALSE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), DONE);
    EXPECT_FALSE(player->get<PlayerComponent>()->greet);
    EXPECT_NEAR(player->get<AABBComponent>()->getCenterX(), 544.0f, 1.0f);

    ECS::Entity* request = scope.world->findFirst<TransitionRequestComponent>();
    ASSERT_NE(request, nullptr);
    auto requestComponent = request->get<TransitionRequestComponent>();
    EXPECT_EQ(requestComponent->targetMapPath, "/abs/world_1_2.tmx");
    EXPECT_TRUE(requestComponent->targetPortalId.empty());
    EXPECT_FALSE(requestComponent->restartCurrentMap);
}

TEST_F(FlagSystemTest, MissingFlagEntityStillCompletes) {
    WorldScope scope;
    FlagSystem* flagSys = static_cast<FlagSystem*>(scope.world->registerSystem(new FlagSystem()));

    addMapProps(scope.world, "/abs/world_1_2.tmx");
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    ECS::Entity* player = makePlayer(scope.world);
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));
    EXPECT_TRUE(flagSys->isActive());

    bool victorySoundFinished = false;
    for (int i = 0; i < 600; ++i) {
        scope.world->tick(0.0f);
        if (!victorySoundFinished && flagSys->getState() == GREETING) {
            scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::STAGE_CLEAR});
            victorySoundFinished = true;
        }
    }

    EXPECT_TRUE(victorySoundFinished);
    EXPECT_FALSE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), DONE);
    ASSERT_NE(scope.world->findFirst<TransitionRequestComponent>(), nullptr);
    EXPECT_EQ(scope.world->findFirst<TransitionRequestComponent>()
                      ->get<TransitionRequestComponent>()->targetMapPath,
              "/abs/world_1_2.tmx");
}

TEST_F(FlagSystemTest, EmptyNextMapEmitsMenuReturnRequest) {
    WorldScope scope;
    FlagSystem* flagSys = static_cast<FlagSystem*>(scope.world->registerSystem(new FlagSystem()));

    addMapProps(scope.world, "");
    makeWinnerFlag(scope.world);
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    ECS::Entity* player = makePlayer(scope.world);
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));

    bool victorySoundFinished = false;
    for (int i = 0; i < 600; ++i) {
        scope.world->tick(0.0f);
        if (!victorySoundFinished && flagSys->getState() == GREETING) {
            scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::STAGE_CLEAR});
            victorySoundFinished = true;
        }
    }

    EXPECT_FALSE(flagSys->isActive());
    ECS::Entity* request = scope.world->findFirst<TransitionRequestComponent>();
    ASSERT_NE(request, nullptr);
    EXPECT_TRUE(request->get<TransitionRequestComponent>()->targetMapPath.empty());
    EXPECT_FALSE(request->get<TransitionRequestComponent>()->restartCurrentMap);
}

TEST_F(FlagSystemTest, RepeatPoleCollisionWhileActiveIsIgnored) {
    WorldScope scope;
    FlagSystem* flagSys = static_cast<FlagSystem*>(scope.world->registerSystem(new FlagSystem()));

    addMapProps(scope.world, "/abs/world_1_2.tmx");
    ECS::Entity* flag = makeWinnerFlag(scope.world);
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    ECS::Entity* player = makePlayer(scope.world);
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));

    for (int i = 0; i < 30; ++i) {
        scope.world->tick(0.0f);
    }

    ASSERT_TRUE(flagSys->isActive());
    ASSERT_EQ(flagSys->getState(), TAKING_FLAG_DOWN);
    const float flagTopBefore = flag->get<AABBComponent>()->top();
    const float playerTopBefore = player->get<AABBComponent>()->top();

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));

    EXPECT_TRUE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), TAKING_FLAG_DOWN);
    EXPECT_FLOAT_EQ(flag->get<AABBComponent>()->top(), flagTopBefore);
    EXPECT_FLOAT_EQ(player->get<AABBComponent>()->top(), playerTopBefore);

    bool victorySoundFinished = false;
    for (int i = 0; i < 600; ++i) {
        scope.world->tick(0.0f);
        if (!victorySoundFinished && flagSys->getState() == GREETING) {
            scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::STAGE_CLEAR});
            victorySoundFinished = true;
        }
    }

    EXPECT_TRUE(victorySoundFinished);
    EXPECT_FALSE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), DONE);
    ASSERT_NE(scope.world->findFirst<TransitionRequestComponent>(), nullptr);
}

TEST_F(FlagSystemTest, FlagReachesBottomEvenWhenWinnerIsBlockedByPoleBaseBlock) {
    WorldScope scope;

    ECS::Entity* staticMap = scope.world->create();
    staticMap->assign<IdsMapComponent>(24, 48);
    staticMap->assign<StaticEntitiesMapComponent>();
    ECS::Entity* kineticMap = scope.world->create();
    kineticMap->assign<SpacialHashMapComponent>(24, 48);
    kineticMap->assign<KineticEntitiesMapComponent>();

    // Pole base tile at game col 6, row 12 (192,384 32x32); pole left is 200.
    ECS::Entity* baseBlock = scope.world->create();
    baseBlock->assign<AABBComponent>(Rectangle{192.0f, 384.0f, 32.0f, 32.0f});
    baseBlock->assign<SolidComponent>();
    baseBlock->assign<TileComponent>();
    staticMap->get<IdsMapComponent>()->set(
            static_cast<int>(baseBlock->getEntityId()), 6, 12);

    scope.world->registerSystem(new IdsMapSystem());
    scope.world->registerSystem(new PhysicSystem());
    FlagSystem* flagSys = static_cast<FlagSystem*>(
            scope.world->registerSystem(new FlagSystem()));

    addMapProps(scope.world, "/abs/world_1_2.tmx");
    makeWinnerFlag(scope.world);
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    ECS::Entity* player = makePlayer(scope.world);
    player->get<AABBComponent>()->collisionBox_ = Rectangle{168.0f, 352.5f, 32.0f, 32.0f};
    // Jumping into the pole while still ascending must not let the player fly up.
    player->get<KineticComponent>()->speedY_ = -2.75f;
    player->get<KineticComponent>()->accY_ = -7.0f;
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));
    ASSERT_TRUE(flagSys->isActive());

    for (int i = 0; i < 10; ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_GE(player->get<AABBComponent>()->top(), 350.0f);

    bool victorySoundFinished = false;
    for (int i = 0; i < 600 && flagSys->isActive(); ++i) {
        scope.world->tick(0.0f);
        if (!victorySoundFinished && flagSys->getState() == GREETING) {
            scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::STAGE_CLEAR});
            victorySoundFinished = true;
        }
    }

    EXPECT_TRUE(victorySoundFinished);
    EXPECT_FALSE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), DONE);
    EXPECT_FALSE(player->get<PlayerComponent>()->greet);
    ASSERT_NE(scope.world->findFirst<TransitionRequestComponent>(), nullptr);
}

TEST_F(FlagSystemTest, CastleWithoutPoleComponentDefaultsToRight) {
    WorldScope scope;
    FlagSystem* flagSys = static_cast<FlagSystem*>(scope.world->registerSystem(new FlagSystem()));

    addMapProps(scope.world, "/abs/world_1_2.tmx");
    makeWinnerFlag(scope.world);
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    pole->remove<PoleComponent>();
    ECS::Entity* player = makePlayer(scope.world);
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));
    EXPECT_TRUE(flagSys->isActive());

    bool victorySoundFinished = false;
    for (int i = 0; i < 600; ++i) {
        scope.world->tick(0.0f);
        if (!victorySoundFinished && flagSys->getState() == GREETING) {
            scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::STAGE_CLEAR});
            victorySoundFinished = true;
        }
    }

    EXPECT_TRUE(victorySoundFinished);
    EXPECT_FALSE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), DONE);
    EXPECT_FALSE(player->get<PlayerComponent>()->greet);
    EXPECT_NEAR(player->get<AABBComponent>()->getCenterX(), 544.0f, 1.0f);
}

TEST_F(FlagSystemTest, VictoryPoseWaitsForVictorySongBeforeWalkingToCastle) {
    WorldScope scope;
    FlagSystem* flagSys = static_cast<FlagSystem*>(scope.world->registerSystem(new FlagSystem()));

    addMapProps(scope.world, "/abs/world_1_2.tmx");
    makeWinnerFlag(scope.world);
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    ECS::Entity* player = makePlayer(scope.world);
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));

    int ticksToPose = 0;
    while (flagSys->isActive() && flagSys->getState() != GREETING && ticksToPose < 600) {
        scope.world->tick(0.0f);
        ++ticksToPose;
    }
    ASSERT_EQ(flagSys->getState(), GREETING);
    EXPECT_TRUE(player->get<PlayerComponent>()->greet);
    EXPECT_FALSE(player->get<PlayerComponent>()->sit);
    EXPECT_TRUE(player->has<GravityComponent>());

    const float poseCenterX = player->get<AABBComponent>()->getCenterX();
    // A wrong sound id must not end the pose.
    scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::COIN});
    for (int i = 0; i < 100; ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_EQ(flagSys->getState(), GREETING);
    EXPECT_TRUE(player->get<PlayerComponent>()->greet);
    EXPECT_NEAR(player->get<AABBComponent>()->getCenterX(), poseCenterX, 0.01f);
    EXPECT_EQ(scope.world->findFirst<TransitionRequestComponent>(), nullptr);

    scope.world->emit<SoundFinishedEvent>(SoundFinishedEvent{SoundId::STAGE_CLEAR});
    scope.world->tick(0.0f);
    EXPECT_EQ(flagSys->getState(), WALKING_TO_CASTE);
    EXPECT_FALSE(player->get<PlayerComponent>()->greet);

    for (int i = 0; i < 400 && flagSys->isActive(); ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_FALSE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), DONE);
    EXPECT_NEAR(player->get<AABBComponent>()->getCenterX(), 544.0f, 1.0f);
    ASSERT_NE(scope.world->findFirst<TransitionRequestComponent>(), nullptr);
}

TEST_F(FlagSystemTest, VictoryPoseFallsBackWhenNoAudioCompletionArrives) {
    WorldScope scope;
    FlagSystem* flagSys = static_cast<FlagSystem*>(scope.world->registerSystem(new FlagSystem()));

    addMapProps(scope.world, "/abs/world_1_2.tmx");
    makeWinnerFlag(scope.world);
    ECS::Entity* pole = makePole(scope.world, 416.0f);
    ECS::Entity* player = makePlayer(scope.world);
    makeCastle(scope.world, 464.0f, 416.0f);

    scope.world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(player, pole));

    for (int i = 0; i < 600 && flagSys->getState() != GREETING; ++i) {
        scope.world->tick(0.0f);
    }
    ASSERT_EQ(flagSys->getState(), GREETING);

    for (int i = 0; i < FlagSystem::VICTORY_FALLBACK_TICKS; ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_EQ(flagSys->getState(), WALKING_TO_CASTE);

    for (int i = 0; i < 400 && flagSys->isActive(); ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_FALSE(flagSys->isActive());
    EXPECT_EQ(flagSys->getState(), DONE);
    EXPECT_NEAR(player->get<AABBComponent>()->getCenterX(), 544.0f, 1.0f);
    ASSERT_NE(scope.world->findFirst<TransitionRequestComponent>(), nullptr);
}
