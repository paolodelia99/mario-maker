#include <gtest/gtest.h>

#include "ECS.h"
#include "Events.h"
#include "TestWorld.h"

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
