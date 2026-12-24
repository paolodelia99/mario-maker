#include <gtest/gtest.h>
#include <stdexcept>
#include <unordered_set>

#include "TestWorld.h"
#include "Components.h"
#include "systems/IdsMapSystem.h"

TEST(IdsMap, IdsMapStoresAndClearsIdsAndBounds) {
    IdsMapComponent idsMap(4, 3);

    EXPECT_EQ(idsMap.get(0, 0), -1);

    idsMap.set(7, 1, 2);
    EXPECT_EQ(idsMap.get(1, 2), 7);

    EXPECT_EQ(idsMap.get(-1, 0), -1);
    EXPECT_EQ(idsMap.get(4, 0), -1);
    EXPECT_EQ(idsMap.get(0, 3), -1);

    idsMap.set(9, -1, 0);
    idsMap.set(9, 4, 0);
    idsMap.set(9, 0, -1);
    idsMap.set(9, 0, 3);
    EXPECT_EQ(idsMap.get(0, 0), -1);
    EXPECT_EQ(idsMap.get(1, 2), 7);

    idsMap.clear();
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 4; ++x) {
            EXPECT_EQ(idsMap.get(x, y), -1);
        }
    }
}

TEST(SpatialHash, SpatialHashStoresMultipleIdsAndBounds) {
    SpacialHashMapComponent map(4, 3);

    map.set(1, 1, 10);
    map.set(1, 1, 20);
    map.set(1, 1, 10);

    auto bucket = map.get(1, 1);
    EXPECT_EQ(bucket.size(), 2u);
    EXPECT_EQ(bucket.count(10), 1u);
    EXPECT_EQ(bucket.count(20), 1u);
    EXPECT_EQ(bucket.count(-1), 0u);

    EXPECT_EQ(map.get(-1, 0), std::unordered_set<int>{-1});
    EXPECT_EQ(map.get(4, 0), std::unordered_set<int>{-1});
    EXPECT_EQ(map.get(0, 3), std::unordered_set<int>{-1});
}

TEST(SpatialHash, SpatialHashSetMinusOneOverwritesPopulatedCell) {
    SpacialHashMapComponent map(4, 3);

    map.set(1, 1, 10);
    map.set(1, 1, -1);

    EXPECT_EQ(map.get(1, 1), std::unordered_set<int>{-1});
}

TEST(SpatialHash, SpatialHashClearResetsPopulatedCells) {
    SpacialHashMapComponent map(4, 3);

    map.set(1, 1, 10);
    map.set(2, 2, 20);
    map.clear();

    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 4; ++x) {
            EXPECT_EQ(map.get(x, y), std::unordered_set<int>{-1})
                << "at cell (" << x << "," << y << ")";
        }
    }
}

TEST(IdsMap, IdsMapSystemRequiresKineticMapEntity) {
    WorldScope scope;
    scope.world->registerSystem(new IdsMapSystem());

    EXPECT_THROW(scope.world->tick(0.0f), std::invalid_argument);
}

TEST(IdsMap, IdsMapSystemIndexesSolidKineticEntitiesAndSkipsFrozen) {
    WorldScope scope;

    auto* idsMapEntity = scope.world->create();
    idsMapEntity->assign<SpacialHashMapComponent>(10, 10);
    idsMapEntity->assign<KineticEntitiesMapComponent>();

    auto* bodyA = scope.world->create();
    bodyA->assign<AABBComponent>(Rectangle{32, 0, 32, 32});
    bodyA->assign<KineticComponent>();
    bodyA->assign<SolidComponent>();

    auto* bodyB = scope.world->create();
    bodyB->assign<AABBComponent>(Rectangle{64, 0, 32, 32});
    bodyB->assign<KineticComponent>();
    bodyB->assign<SolidComponent>();
    bodyB->assign<FrozenComponent>();

    auto* bodyC = scope.world->create();
    bodyC->assign<AABBComponent>(Rectangle{96, 0, 32, 32});
    bodyC->assign<KineticComponent>();

    scope.world->registerSystem(new IdsMapSystem());
    scope.world->tick(0.0f);

    auto map = idsMapEntity->get<SpacialHashMapComponent>();

    auto cellA = map->get(1, 0);
    EXPECT_EQ(cellA.count(static_cast<int>(bodyA->getEntityId())), 1u);
    EXPECT_EQ(cellA.count(-1), 0u);
    EXPECT_EQ(map->get(2, 0), std::unordered_set<int>{-1});
    EXPECT_EQ(map->get(3, 0), std::unordered_set<int>{-1});
}

TEST(IdsMap, IdsMapSystemIndexesPartiallyOccupiedEdgeCellsForLargeBodies) {
    WorldScope scope;

    auto* idsMapEntity = scope.world->create();
    idsMapEntity->assign<SpacialHashMapComponent>(10, 10);
    idsMapEntity->assign<KineticEntitiesMapComponent>();

    auto* body = scope.world->create();
    body->assign<AABBComponent>(Rectangle{0.4f, 0.4f, 48.0f, 48.0f});
    body->assign<KineticComponent>();
    body->assign<SolidComponent>();

    scope.world->registerSystem(new IdsMapSystem());
    scope.world->tick(0.0f);

    auto map = idsMapEntity->get<SpacialHashMapComponent>();
    int id = static_cast<int>(body->getEntityId());
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 2; ++x) {
            EXPECT_EQ(map->get(x, y).count(id), 1u)
                << "at cell (" << x << "," << y << ")";
        }
    }
    EXPECT_EQ(map->get(2, 0).count(id), 0u);
    EXPECT_EQ(map->get(0, 2).count(id), 0u);
}

TEST(IdsMap, IdsMapSystemDoesNotKeepIdsInOldCellsAfterMove) {
    WorldScope scope;

    auto* idsMapEntity = scope.world->create();
    idsMapEntity->assign<SpacialHashMapComponent>(10, 10);
    idsMapEntity->assign<KineticEntitiesMapComponent>();

    auto* bodyA = scope.world->create();
    bodyA->assign<AABBComponent>(Rectangle{32, 0, 32, 32});
    bodyA->assign<KineticComponent>();
    bodyA->assign<SolidComponent>();

    scope.world->registerSystem(new IdsMapSystem());
    scope.world->tick(0.0f);

    auto map = idsMapEntity->get<SpacialHashMapComponent>();
    int idA = static_cast<int>(bodyA->getEntityId());
    EXPECT_EQ(map->get(1, 0).count(idA), 1u);

    bodyA->get<AABBComponent>()->setLeft(96);
    scope.world->tick(0.0f);

    EXPECT_EQ(map->get(1, 0).count(idA), 0u);
    EXPECT_EQ(map->get(3, 0).count(idA), 1u);
}
