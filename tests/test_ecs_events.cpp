#include <gtest/gtest.h>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "systems/ScoreSystem.h"

struct EventA {
    int value;
};

struct EventB {
    int value;
};

struct SubA : ECS::EventSubscriber<EventA> {
    int count = 0;
    int lastValue = 0;

    void receive(ECS::World*, const EventA& e) override {
        count++;
        lastValue = e.value;
    }
};

struct SubA2 : ECS::EventSubscriber<EventA> {
    int count = 0;
    int lastValue = 0;

    void receive(ECS::World*, const EventA& e) override {
        count++;
        lastValue = e.value;
    }
};

struct SubB : ECS::EventSubscriber<EventB> {
    int count = 0;
    int lastValue = 0;

    void receive(ECS::World*, const EventB& e) override {
        count++;
        lastValue = e.value;
    }
};

struct MultiSub : ECS::EntitySystem,
                  ECS::EventSubscriber<EventA>,
                  ECS::EventSubscriber<EventB> {
    int aCount = 0;
    int bCount = 0;

    void receive(ECS::World*, const EventA&) override {
        aCount++;
    }

    void receive(ECS::World*, const EventB&) override {
        bCount++;
    }
};

TEST(EcsEvents, EmitIsSynchronousAndInSubscriptionOrder) {
    SubA s1;
    SubA2 s2;
    WorldScope scope;

    scope.world->subscribe<EventA>(&s1);
    scope.world->subscribe<EventA>(&s2);

    scope.world->emit<EventA>(EventA{7});

    EXPECT_EQ(s1.count, 1);
    EXPECT_EQ(s1.lastValue, 7);
    EXPECT_EQ(s2.count, 1);
    EXPECT_EQ(s2.lastValue, 7);
}

TEST(EcsEvents, UnsubscribeRemovesOnlyTarget) {
    SubA s1;
    SubA2 s2;
    WorldScope scope;

    scope.world->subscribe<EventA>(&s1);
    scope.world->subscribe<EventA>(&s2);
    scope.world->unsubscribe<EventA>(&s1);

    scope.world->emit<EventA>(EventA{3});

    EXPECT_EQ(s1.count, 0);
    EXPECT_EQ(s2.count, 1);
    EXPECT_EQ(s2.lastValue, 3);
}

TEST(EcsEvents, UnsubscribeAllRemovesEmptyBucket) {
    SubA s1;
    SubB sB;
    WorldScope scope;

    scope.world->subscribe<EventA>(&s1);
    scope.world->subscribe<EventB>(&sB);
    scope.world->unsubscribeAll(&s1);

    scope.world->emit<EventA>(EventA{5});
    EXPECT_EQ(s1.count, 0);

    scope.world->emit<EventB>(EventB{9});
    EXPECT_EQ(sB.count, 1);
    EXPECT_EQ(sB.lastValue, 9);
}

TEST(EcsEvents, UnsubscribeAllKeepsOtherSubscribersOnSameEvent) {
    SubA s1;
    SubA2 sA2;
    WorldScope scope;

    scope.world->subscribe<EventA>(&s1);
    scope.world->subscribe<EventA>(&sA2);
    scope.world->unsubscribeAll(&s1);

    scope.world->emit<EventA>(EventA{11});

    EXPECT_EQ(s1.count, 0);
    EXPECT_EQ(sA2.count, 1);
    EXPECT_EQ(sA2.lastValue, 11);
}

TEST(EcsEvents, WorldTeardownWithLiveSubscribersDoesNotCallDeadObjects) {
    SubA s;
    {
        WorldScope w;
        w.world->subscribe<EventA>(&s);
    }
    EXPECT_EQ(s.count, 0);
}

TEST(EcsEvents, UnsubscribeAllMatchesMultipleInheritanceSubscriber) {
    MultiSub ms;
    SubA2 otherA;
    SubB otherB;
    WorldScope scope;

    ASSERT_NE(static_cast<const void*>(static_cast<const ECS::EventSubscriber<EventA>*>(&ms)),
              static_cast<const void*>(&ms));

    scope.world->subscribe<EventA>(&ms);
    scope.world->subscribe<EventB>(&ms);
    scope.world->subscribe<EventA>(&otherA);
    scope.world->subscribe<EventB>(&otherB);

    scope.world->unsubscribeAll(&ms);

    scope.world->emit<EventA>(EventA{4});
    scope.world->emit<EventB>(EventB{8});

    EXPECT_EQ(ms.aCount, 0);
    EXPECT_EQ(ms.bCount, 0);
    EXPECT_EQ(otherA.count, 1);
    EXPECT_EQ(otherA.lastValue, 4);
    EXPECT_EQ(otherB.count, 1);
    EXPECT_EQ(otherB.lastValue, 8);
}

TEST(EcsEvents, UnsubscribeAllUnregistersRealSystemBeforeDelete) {
    WorldScope scope;

    ECS::Entity* coinText = scope.world->create();
    coinText->assign<TextComponent>(Text::Type::COIN_COUNTER, Vector2{0.0f, 0.0f}, 0);
    ECS::Entity* scoreText = scope.world->create();
    scoreText->assign<TextComponent>(Text::Type::SCORE_COUNTER, Vector2{10.0f, 0.0f}, 0);

    ECS::Entity* player = scope.world->create();
    player->assign<PlayerComponent>();

    ECS::Entity* coin = scope.world->create();
    coin->assign<AABBComponent>(Rectangle{4.0f, 8.0f, 32.0f, 32.0f});
    coin->assign<ObjectComponent>(Object::COIN);

    ScoreSystem* sys = new ScoreSystem();
    scope.world->registerSystem(sys);
    scope.world->unregisterSystem(sys);
    delete sys;

    scope.world->emit<AddScoreEvent>(AddScoreEvent(10, Vector2{0.0f, 0.0f}));
    scope.world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, coin));

    EXPECT_EQ(static_cast<int>(coinText->get<TextComponent>()->getValue()), 0);
    EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), 0);
    EXPECT_FALSE(coin->isPendingDestroy());
}
