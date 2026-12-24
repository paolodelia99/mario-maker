#include <gtest/gtest.h>
#include <stdexcept>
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

TEST(EcsCore, RegisterSystemRollbackOnConfigureThrow) {
    struct ThrowingSystem : ECS::EntitySystem {
        int* unconfigureCount;
        int* destructorCount;
        ThrowingSystem(int* unconfigure, int* destructor)
                : unconfigureCount(unconfigure), destructorCount(destructor) {}
        ~ThrowingSystem() override { ++*destructorCount; }
        void configure(ECS::World*) override { throw std::runtime_error("boom"); }
        void unconfigure(ECS::World*) override { ++*unconfigureCount; }
    };
    struct RecordingSystem : ECS::EntitySystem {
        int* ticks;
        explicit RecordingSystem(int* t) : ticks(t) {}
        void tick(ECS::World*, ECS::DefaultTickData) override { ++*ticks; }
    };

    int unconfigureCount = 0;
    int destructorCount = 0;
    int ticks = 0;
    WorldScope scope;

    EXPECT_THROW(
            scope.world->registerSystem(new ThrowingSystem(&unconfigureCount, &destructorCount)),
            std::runtime_error);
    EXPECT_EQ(unconfigureCount, 1);
    EXPECT_EQ(destructorCount, 1);

    scope.world->registerSystem(new RecordingSystem(&ticks));
    scope.world->tick(0.0f);
    EXPECT_EQ(ticks, 1);

    scope.destroy();
    EXPECT_EQ(unconfigureCount, 1);
    EXPECT_EQ(destructorCount, 1);
}

TEST(EcsCore, DisabledSystemsUnconfiguredAndFreedOnDestroy) {
    struct CountingSystem : ECS::EntitySystem {
        int* unconfigureCount;
        int* destructorCount;
        CountingSystem(int* unconfigure, int* destructor)
                : unconfigureCount(unconfigure), destructorCount(destructor) {}
        ~CountingSystem() override { ++*destructorCount; }
        void unconfigure(ECS::World*) override { ++*unconfigureCount; }
    };

    int disabledUnconfigure = 0;
    int disabledDestructor = 0;
    int activeUnconfigure = 0;
    int activeDestructor = 0;
    WorldScope scope;
    auto* disabled = scope.world->registerSystem(
            new CountingSystem(&disabledUnconfigure, &disabledDestructor));
    scope.world->disableSystem(disabled);
    scope.world->registerSystem(new CountingSystem(&activeUnconfigure, &activeDestructor));

    scope.destroy();
    EXPECT_EQ(disabledUnconfigure, 1);
    EXPECT_EQ(disabledDestructor, 1);
    EXPECT_EQ(activeUnconfigure, 1);
    EXPECT_EQ(activeDestructor, 1);
}

TEST(EcsCore, TickAllowsSystemMutationWithoutInvalidatingIterators) {
    struct MutatingSystem : ECS::EntitySystem {
        std::vector<int>* log;
        ECS::EntitySystem* toDisable = nullptr;
        ECS::EntitySystem* toEnable = nullptr;
        bool mutated = false;
        explicit MutatingSystem(std::vector<int>* l) : log(l) {}
        void tick(ECS::World* world, ECS::DefaultTickData) override {
            log->push_back(1);
            if (!mutated) {
                mutated = true;
                world->disableSystem(toDisable);
                world->enableSystem(toEnable);
            }
        }
    };
    struct TagSystem : ECS::EntitySystem {
        std::vector<int>* log;
        int tag;
        bool disableSelf = false;
        TagSystem(std::vector<int>* l, int t) : log(l), tag(t) {}
        void tick(ECS::World* world, ECS::DefaultTickData) override {
            log->push_back(tag);
            if (disableSelf) {
                world->disableSystem(this);
            }
        }
    };

    std::vector<int> log;
    WorldScope scope;
    auto* mutator = new MutatingSystem(&log);
    auto* disabled = new TagSystem(&log, 2);
    auto* third = new TagSystem(&log, 3);
    auto* dormant = new TagSystem(&log, 4);
    mutator->toDisable = disabled;
    mutator->toEnable = dormant;
    scope.world->registerSystem(mutator);
    scope.world->registerSystem(disabled);
    scope.world->registerSystem(third);
    scope.world->registerSystem(dormant);
    scope.world->disableSystem(dormant);

    // Disabling 2 mid-tick skips it; enabling 4 mid-tick waits for the next tick.
    scope.world->tick(0.0f);
    EXPECT_EQ(log, (std::vector<int>{1, 3}));

    log.clear();
    scope.world->tick(0.0f);
    EXPECT_EQ(log, (std::vector<int>{1, 3, 4}));

    // A system that disables itself must not break iteration for later systems.
    auto* selfDisabling = new TagSystem(&log, 5);
    selfDisabling->disableSelf = true;
    scope.world->registerSystem(selfDisabling);
    scope.world->registerSystem(new TagSystem(&log, 6));

    log.clear();
    scope.world->tick(0.0f);
    EXPECT_EQ(log, (std::vector<int>{1, 3, 4, 5, 6}));

    log.clear();
    scope.world->tick(0.0f);
    EXPECT_EQ(log, (std::vector<int>{1, 3, 4, 6}));
}
