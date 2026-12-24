#include <gtest/gtest.h>
#include <vector>

#include "ECS.h"
#include "Components.h"
#include "TestWorld.h"

TEST(EcsCore, StartsEntityIdsAtOneAndFindsById) {
    WorldScope scope;
    auto* first = scope.world->create();
    auto* second = scope.world->create();

    EXPECT_EQ(first->getEntityId(), 1u);
    EXPECT_EQ(second->getEntityId(), 2u);
    EXPECT_EQ(scope.world->getById(0), nullptr);
    EXPECT_EQ(scope.world->getById(1), first);
}

TEST(EcsCore, AssignReplacesAndRemoveDeletesComponent) {
    WorldScope scope;
    auto* e = scope.world->create();

    e->assign<WalkComponent>(0.5f);
    EXPECT_TRUE(e->has<WalkComponent>());
    EXPECT_FLOAT_EQ(e->get<WalkComponent>()->speed, 0.5f);

    e->assign<WalkComponent>(1.2f);
    EXPECT_FLOAT_EQ(e->get<WalkComponent>()->speed, 1.2f);

    EXPECT_TRUE(e->remove<WalkComponent>());
    EXPECT_FALSE(e->has<WalkComponent>());
    EXPECT_FALSE(e->remove<WalkComponent>());
}

TEST(EcsCore, DestroyIsDeferredUntilCleanup) {
    struct DestroyRecorder : ECS::EventSubscriber<ECS::Events::OnEntityDestroyed> {
        int count = 0;
        void receive(ECS::World*, const ECS::Events::OnEntityDestroyed&) override { ++count; }
    };
    DestroyRecorder recorder;
    WorldScope scope;
    scope.world->subscribe<ECS::Events::OnEntityDestroyed>(&recorder);
    auto* e = scope.world->create();
    e->assign<AABBComponent>(Rectangle{0, 0, 32, 32});
    const size_t id = e->getEntityId();

    scope.world->destroy(e);
    EXPECT_EQ(recorder.count, 1);
    EXPECT_TRUE(e->isPendingDestroy());
    EXPECT_NE(scope.world->getById(id), nullptr);

    int visited = 0;
    scope.world->each<AABBComponent>([&](ECS::Entity*, ECS::ComponentHandle<AABBComponent>) {
        ++visited;
    });
    EXPECT_EQ(visited, 0);

    scope.world->destroy(e);
    EXPECT_EQ(recorder.count, 1);

    scope.world->cleanup();
    EXPECT_EQ(scope.world->getById(id), nullptr);
}

TEST(EcsCore, ResetClearsEntitiesAndRestartsIdsAtOne) {
    int ticks = 0;
    struct CountingSystem : ECS::EntitySystem {
        int* ticks;
        explicit CountingSystem(int* t) : ticks(t) {}
        void tick(ECS::World*, ECS::DefaultTickData) override { ++*ticks; }
    };
    WorldScope scope;
    scope.world->registerSystem(new CountingSystem(&ticks));
    scope.world->create();
    scope.world->create();
    EXPECT_EQ(scope.world->getCount(), 2u);

    scope.world->reset();
    EXPECT_EQ(scope.world->getCount(), 0u);
    scope.world->tick(0.0f);
    EXPECT_EQ(ticks, 1);
    EXPECT_EQ(scope.world->create()->getEntityId(), 1u);
}

TEST(EcsCore, TicksEnabledSystemsInRegistrationOrder) {
    std::vector<int> log;
    struct TraceSystem : ECS::EntitySystem {
        std::vector<int>* log;
        int tag;
        TraceSystem(std::vector<int>* l, int t) : log(l), tag(t) {}
        void tick(ECS::World*, ECS::DefaultTickData) override { log->push_back(tag); }
    };

    WorldScope scope;
    auto* first = scope.world->registerSystem(new TraceSystem(&log, 1));
    scope.world->registerSystem(new TraceSystem(&log, 2));

    log.clear();
    scope.world->tick(0.0f);
    EXPECT_EQ(log, (std::vector<int>{1, 2}));

    scope.world->disableSystem(first);
    log.clear();
    scope.world->tick(0.0f);
    EXPECT_EQ(log, (std::vector<int>{2}));

    scope.world->enableSystem(first);
    log.clear();
    scope.world->tick(0.0f);
    EXPECT_EQ(log, (std::vector<int>{2, 1}));
}
