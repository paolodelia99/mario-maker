#include <gtest/gtest.h>
#include <vector>

#include "ECS.h"
#include "Components.h"
#include "TestWorld.h"
#include "systems/TimerSystem.h"
#include "systems/AnimationSystem.h"

TEST(TimerSystemTest, CountsDownThenFiresOnceThenRemovesComponent) {
    WorldScope scope;
    scope.world->registerSystem(new TimerSystem());

    int calls = 0;
    auto* entity = scope.world->create();
    entity->assign<TimerComponent>([&calls]() { calls++; }, 2);

    scope.world->tick(0.0f);
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE(entity->has<TimerComponent>());
    EXPECT_EQ(entity->get<TimerComponent>()->time, 1);

    scope.world->tick(0.0f);
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(entity->get<TimerComponent>()->time, 0);
    EXPECT_TRUE(entity->has<TimerComponent>());

    scope.world->tick(0.0f);
    EXPECT_FALSE(entity->has<TimerComponent>());
    EXPECT_EQ(calls, 1);
}

TEST(TimerSystemTest, ZeroOrNegativeTimeRemovesWithoutCallback) {
    WorldScope scope;
    scope.world->registerSystem(new TimerSystem());

    int zeroCalls = 0;
    int negativeCalls = 0;
    auto* zeroEntity = scope.world->create();
    zeroEntity->assign<TimerComponent>([&zeroCalls]() { zeroCalls++; }, 0);
    auto* negativeEntity = scope.world->create();
    negativeEntity->assign<TimerComponent>([&negativeCalls]() { negativeCalls++; }, -1);

    scope.world->tick(0.0f);

    EXPECT_EQ(zeroCalls, 0);
    EXPECT_EQ(negativeCalls, 0);
    EXPECT_FALSE(zeroEntity->has<TimerComponent>());
    EXPECT_FALSE(negativeEntity->has<TimerComponent>());
}

TEST(AnimationSystemTest, AdvancesAfterDurationAndWrapsLoop) {
    WorldScope scope;
    scope.world->registerSystem(new AnimationSystem());

    auto* entity = scope.world->create();
    entity->assign<AnimationComponent>(
            std::vector<TextureId>{GOOMBA_1, GOOMBA_2, GOOMBA_DEAD}, 2, false, false, true);
    entity->assign<TextureComponent>(GOOMBA_1);
    auto anim = entity->get<AnimationComponent>();
    auto texture = entity->get<TextureComponent>();
    anim->counter = 0;
    anim->currentTexture = 0;

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_1);
    EXPECT_EQ(anim->counter, 1);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_1);
    EXPECT_EQ(anim->counter, 2);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_2);
    EXPECT_EQ(anim->counter, 0);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_2);
    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_2);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_DEAD);

    scope.world->tick(0.0f);
    scope.world->tick(0.0f);
    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_1);
}

TEST(AnimationSystemTest, FlipsHorizontalAndVerticalOnAdvanceOnly) {
    WorldScope scope;
    scope.world->registerSystem(new AnimationSystem());

    auto* entity = scope.world->create();
    entity->assign<AnimationComponent>(
            std::vector<TextureId>{GOOMBA_1, GOOMBA_2, GOOMBA_DEAD}, 2, true, true, true);
    entity->assign<TextureComponent>(GOOMBA_1);
    auto anim = entity->get<AnimationComponent>();
    auto texture = entity->get<TextureComponent>();
    anim->counter = 0;
    anim->currentTexture = 0;

    scope.world->tick(0.0f);
    EXPECT_FALSE(texture->flipH);
    EXPECT_FALSE(texture->flipV);

    scope.world->tick(0.0f);
    EXPECT_FALSE(texture->flipH);
    EXPECT_FALSE(texture->flipV);

    scope.world->tick(0.0f);
    EXPECT_TRUE(texture->flipH);
    EXPECT_TRUE(texture->flipV);

    scope.world->tick(0.0f);
    scope.world->tick(0.0f);
    scope.world->tick(0.0f);
    EXPECT_FALSE(texture->flipH);
    EXPECT_FALSE(texture->flipV);
}

TEST(AnimationSystemTest, NonLoopingStopsOnLastFrameAndRemovesAnimationComponent) {
    WorldScope scope;
    scope.world->registerSystem(new AnimationSystem());

    auto* entity = scope.world->create();
    entity->assign<AnimationComponent>(
            std::vector<TextureId>{GOOMBA_1, GOOMBA_2, GOOMBA_DEAD}, 1, false, false, false);
    entity->assign<TextureComponent>(GOOMBA_1);
    auto anim = entity->get<AnimationComponent>();
    auto texture = entity->get<TextureComponent>();
    anim->counter = 0;
    anim->currentTexture = 0;

    scope.world->tick(0.0f);
    EXPECT_EQ(anim->counter, 1);
    EXPECT_EQ(texture->textureId_, GOOMBA_1);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_2);
    EXPECT_TRUE(entity->has<AnimationComponent>());

    scope.world->tick(0.0f);
    EXPECT_EQ(anim->counter, 1);
    EXPECT_EQ(texture->textureId_, GOOMBA_2);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_DEAD);
    EXPECT_FALSE(entity->has<AnimationComponent>());

    scope.world->tick(0.0f);
    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_DEAD);
}

TEST(AnimationSystemTest, IgnoresEntitiesWithoutTextureComponent) {
    WorldScope scope;
    scope.world->registerSystem(new AnimationSystem());

    auto* entity = scope.world->create();
    entity->assign<AnimationComponent>(
            std::vector<TextureId>{GOOMBA_1, GOOMBA_2, GOOMBA_DEAD}, 2, false, false, true);

    scope.world->tick(0.0f);

    EXPECT_FALSE(entity->has<TextureComponent>());
}

TEST(AnimationSystemTest, DefaultConstructedAnimationHoldsFrameZero) {
    WorldScope scope;
    scope.world->registerSystem(new AnimationSystem());

    auto* entity = scope.world->create();
    entity->assign<AnimationComponent>(
            std::vector<TextureId>{GOOMBA_1, GOOMBA_2, GOOMBA_DEAD}, 2, false, false, true);
    entity->assign<TextureComponent>(GOOMBA_1);
    auto anim = entity->get<AnimationComponent>();
    auto texture = entity->get<TextureComponent>();

    EXPECT_EQ(anim->counter, 0);
    EXPECT_EQ(anim->currentTexture, 0);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_1);
    EXPECT_EQ(anim->counter, 1);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_1);
    EXPECT_EQ(anim->counter, 2);

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, GOOMBA_2);
    EXPECT_EQ(anim->counter, 0);
}
