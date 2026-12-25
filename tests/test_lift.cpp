#include <gtest/gtest.h>

#include <cmath>
#include <string>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "Log.h"
#include "Constants.h"
#include "renderers/TextureId.h"
#include "systems/LiftSystem.h"
#include "systems/IdsMapSystem.h"
#include "systems/PhysicSystem.h"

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

ECS::Entity* makeLift(ECS::World* world,
                      float x,
                      float y,
                      float w,
                      float h,
                      const std::string& axis,
                      float rangePx,
                      float speed) {
    ECS::Entity* lift = world->create();
    lift->assign<AABBComponent>(Rectangle{x, y, w, h});
    lift->assign<SolidComponent>();
    lift->assign<ObjectComponent>(Object::Type::MOVING_PLATFORM);
    lift->assign<TextureComponent>(TextureId::LIFT_4);
    LiftComponent lc;
    lc.axis = axis;
    lc.rangePx = rangePx;
    lc.speedPerTick = speed;
    lift->assign<LiftComponent>(lc);
    return lift;
}

ECS::Entity* makeRider(ECS::World* world, float x, float y) {
    ECS::Entity* rider = world->create();
    rider->assign<PlayerComponent>();
    rider->assign<AABBComponent>(Rectangle{x, y, 32.0f, 32.0f});
    rider->assign<KineticComponent>();
    rider->assign<GravityComponent>();
    return rider;
}

class LiftSystemTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { Log::init(); }
    static void TearDownTestSuite() { Log::shutdown(); }
};

} // namespace

TEST_F(LiftSystemTest, LiftBouncesWithinRangeAndNeverDrifts) {
    WorldScope scope;
    ECS::Entity* lift = makeLift(scope.world, 200.0f, 100.0f, 96.0f, 32.0f, "vertical", 96.0f, 0.8f);
    auto box = lift->get<AABBComponent>();
    const float originY = box->top();
    const float originX = box->left();
    scope.world->registerSystem(new LiftSystem());

    float previousDir = lift->get<LiftComponent>()->dir;
    bool flipped = false;
    for (int i = 0; i < 1000; ++i) {
        scope.world->tick(0.0f);
        auto lc = lift->get<LiftComponent>();
        ASSERT_GE(lc->travelled, -1e-4f) << "tick " << i;
        ASSERT_LE(lc->travelled, 96.0f + 1e-4f) << "tick " << i;
        EXPECT_GE(box->top(), originY - 1e-3f) << "tick " << i;
        EXPECT_LE(box->top(), originY + 96.0f + 1e-3f) << "tick " << i;
        EXPECT_FLOAT_EQ(box->left(), originX) << "tick " << i;
        EXPECT_NEAR(box->top(), originY + lc->travelled, 1e-3f) << "tick " << i;
        if (lc->dir != previousDir) {
            flipped = true;
            previousDir = lc->dir;
        }
    }
    EXPECT_TRUE(flipped);
}

TEST_F(LiftSystemTest, VerticalLiftCarriesStandingRiderKeepingBottomGlued) {
    WorldScope scope;
    ECS::Entity* lift = makeLift(scope.world, 200.0f, 100.0f, 96.0f, 32.0f, "vertical", 96.0f, 0.8f);
    ECS::Entity* rider = makeRider(scope.world, 216.0f, 68.0f);
    auto liftAabb = lift->get<AABBComponent>();
    auto riderAabb = rider->get<AABBComponent>();
    ASSERT_FLOAT_EQ(riderAabb->bottom(), liftAabb->top());

    const float initialLiftY = liftAabb->top();
    scope.world->registerSystem(new LiftSystem());

    for (int i = 0; i < 50; ++i) {
        scope.world->tick(0.0f);
        EXPECT_NEAR(riderAabb->bottom(), liftAabb->top(), 1e-3f) << "tick " << i;
    }
    EXPECT_GT(std::fabs(liftAabb->top() - initialLiftY), 10.0f);
}

TEST_F(LiftSystemTest, HorizontalLiftCarriesRiderByExactDeltaAndLeavesNonRider) {
    WorldScope scope;
    ECS::Entity* lift = makeLift(scope.world, 100.0f, 200.0f, 96.0f, 32.0f, "horizontal", 64.0f, 1.0f);
    ECS::Entity* rider = makeRider(scope.world, 130.0f, 168.0f);
    ECS::Entity* bystander = makeRider(scope.world, 500.0f, 500.0f);
    auto liftAabb = lift->get<AABBComponent>();
    auto riderAabb = rider->get<AABBComponent>();
    auto bystanderAabb = bystander->get<AABBComponent>();
    ASSERT_FLOAT_EQ(riderAabb->bottom(), liftAabb->top());

    scope.world->registerSystem(new LiftSystem());
    for (int i = 0; i < 20; ++i) {
        scope.world->tick(0.0f);
    }

    EXPECT_FLOAT_EQ(riderAabb->bottom(), liftAabb->top());
    EXPECT_NEAR(riderAabb->left() - 130.0f, liftAabb->left() - 100.0f, 1e-3f);
    EXPECT_FLOAT_EQ(bystanderAabb->left(), 500.0f);
    EXPECT_FLOAT_EQ(bystanderAabb->top(), 500.0f);
}

TEST_F(LiftSystemTest, RiderInPortalTransitOrFrozenNotCarried) {
    WorldScope scope;
    ECS::Entity* lift = makeLift(scope.world, 200.0f, 100.0f, 96.0f, 32.0f, "vertical", 96.0f, 0.8f);
    ECS::Entity* frozenRider = makeRider(scope.world, 216.0f, 68.0f);
    ECS::Entity* transitRider = makeRider(scope.world, 250.0f, 68.0f);
    frozenRider->assign<FrozenComponent>();
    transitRider->assign<PortalTransitComponent>();

    auto frozenAabb = frozenRider->get<AABBComponent>();
    auto transitAabb = transitRider->get<AABBComponent>();
    const float initialFrozenX = frozenAabb->left();
    const float initialFrozenY = frozenAabb->top();
    const float initialTransitX = transitAabb->left();
    const float initialTransitY = transitAabb->top();
    const float initialLiftY = lift->get<AABBComponent>()->top();

    scope.world->registerSystem(new LiftSystem());
    for (int i = 0; i < 20; ++i) {
        scope.world->tick(0.0f);
    }

    EXPECT_GT(lift->get<AABBComponent>()->top(), initialLiftY);
    EXPECT_FLOAT_EQ(frozenAabb->left(), initialFrozenX);
    EXPECT_FLOAT_EQ(frozenAabb->top(), initialFrozenY);
    EXPECT_FLOAT_EQ(transitAabb->left(), initialTransitX);
    EXPECT_FLOAT_EQ(transitAabb->top(), initialTransitY);
}

TEST_F(LiftSystemTest, PlayerLandsOnMovingPlatformAsSolidViaPhysic) {
    WorldScope scope;
    setupMaps(scope.world, 40, 20);
    ECS::Entity* lift = makeLift(scope.world, 320.0f, 256.0f, 128.0f, 32.0f, "vertical", 32.0f, 0.8f);
    ECS::Entity* player = scope.world->create();
    player->assign<PlayerComponent>();
    player->assign<AABBComponent>(Rectangle{352.0f, 200.0f, 32.0f, 32.0f});
    player->assign<KineticComponent>();
    player->assign<GravityComponent>();
    player->assign<SolidComponent>();

    scope.world->registerSystem(new LiftSystem());
    scope.world->registerSystem(new IdsMapSystem());
    scope.world->registerSystem(new PhysicSystem());

    for (int i = 0; i < 40; ++i) {
        scope.world->tick(0.0f);
    }

    auto playerAabb = player->get<AABBComponent>();
    auto liftAabb = lift->get<AABBComponent>();
    EXPECT_LE(playerAabb->bottom(), liftAabb->top() + 1.0f);
    EXPECT_GE(playerAabb->bottom(), liftAabb->top() - 2.0f);
    EXPECT_TRUE(player->has<BottomCollisionComponent>());
    EXPECT_LT(playerAabb->top(), 300.0f);
}
