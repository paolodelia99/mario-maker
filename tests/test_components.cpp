#include <gtest/gtest.h>
#include <vector>

#include "ECS.h"
#include "Components.h"

TEST(ComponentsTest, AabbGettersCentersAndSetters) {
    AABBComponent aabb(Rectangle{10, 20, 40, 60});
    EXPECT_NEAR(aabb.left(), 10, 1e-5f);
    EXPECT_NEAR(aabb.right(), 50, 1e-5f);
    EXPECT_NEAR(aabb.top(), 20, 1e-5f);
    EXPECT_NEAR(aabb.bottom(), 80, 1e-5f);
    EXPECT_NEAR(aabb.getCenterX(), 30, 1e-5f);
    EXPECT_NEAR(aabb.getCenterY(), 50, 1e-5f);

    aabb.setLeft(12);
    EXPECT_NEAR(aabb.left(), 12, 1e-5f);
    aabb.setRight(50);
    EXPECT_NEAR(aabb.left(), 10, 1e-5f);
    aabb.setTop(5);
    EXPECT_NEAR(aabb.top(), 5, 1e-5f);
    aabb.setBottom(50);
    EXPECT_NEAR(aabb.top(), -10, 1e-5f);
    aabb.setCenterX(30);
    EXPECT_NEAR(aabb.left(), 10, 1e-5f);

    AABBComponent original(Rectangle{10, 20, 40, 60});
    AABBComponent moved = original + Vector2{2, -3};
    EXPECT_NEAR(moved.left(), 12, 1e-5f);
    EXPECT_NEAR(moved.top(), 17, 1e-5f);
    EXPECT_NEAR(original.left(), 10, 1e-5f);

    AABBComponent sized(Rectangle{0, 0, 40, 60});
    sized.setWidth(-5);
    EXPECT_NEAR(sized.getWidth(), 40, 1e-5f);
    sized.setHeight(-5);
    EXPECT_NEAR(sized.getHeight(), 60, 1e-5f);
    sized.setWidth(0);
    EXPECT_NEAR(sized.getWidth(), 0, 1e-5f);
}

TEST(ComponentsTest, WalkAndFireBulletBounds) {
    WalkComponent walk;
    EXPECT_NEAR(walk.speed, -0.6f, 1e-5f);
    walk.invertSpeed();
    EXPECT_NEAR(walk.speed, 0.6f, 1e-5f);

    WalkComponent fast(0.8f);
    EXPECT_NEAR(fast.speed, 0.8f, 1e-5f);

    FireBulletComponent fire(10);
    fire.setUpperBound(-1);
    EXPECT_NEAR(fire.upperBound_, 10, 1e-5f);
    fire.setUpperBound(0);
    EXPECT_NEAR(fire.upperBound_, 0, 1e-5f);
}

TEST(ComponentsTest, TextComponentCountersAndExistingMethodNames) {
    TextComponent text(Text::Type::COIN_COUNTER, Vector2{0, 0}, 0);

    text.incrementValueBy(5);
    EXPECT_EQ(text.getValue(), 5);
    text.incrementValueBy(0);
    EXPECT_EQ(text.getValue(), 5);
    text.decreseValueBy(2);
    EXPECT_EQ(text.getValue(), 3);
    text.decreseValueBy(0);
    EXPECT_EQ(text.getValue(), 3);
}

TEST(ComponentsTest, GameTextLifetime) {
    GameTextComponent text(Vector2{0, 0}, "");
    for (int i = 0; i < 50; ++i) {
        EXPECT_FALSE(text.destroy());
    }
    EXPECT_TRUE(text.destroy());

    text.setTimeToLive(2);
    EXPECT_FALSE(text.destroy());
    EXPECT_FALSE(text.destroy());
    EXPECT_TRUE(text.destroy());
}

TEST(ComponentsTest, BounceComponentSequenceAndReset) {
    BounceComponent bounce;
    const std::vector<float> expected{-1, -4, -1, -1, 0, 0, 1, 1, 1, 2, 3, 1, -2};
    std::vector<float> collected;
    for (int i = 0; i < 13; ++i) {
        collected.push_back(static_cast<float>(bounce.getHeight()));
    }
    EXPECT_EQ(collected, expected);
    EXPECT_TRUE(bounce.finished());

    bounce.reset();
    EXPECT_FALSE(bounce.finished());
    EXPECT_EQ(bounce.getHeight(), -1);
}

TEST(ComponentsTest, BounceComponentReturnsZeroAfterSequenceExhausted) {
    BounceComponent bounce;
    for (int i = 0; i < 13; ++i) {
        (void) bounce.getHeight();
    }
    EXPECT_TRUE(bounce.finished());
    EXPECT_EQ(bounce.getHeight(), 0);
}

TEST(ComponentsTest, VerticalGrowComponentCycleAndFlip) {
    VerticalGrowComponent grow(2, true);
    EXPECT_TRUE(grow.isGoingUp());
    EXPECT_FALSE(grow.finished());
    EXPECT_TRUE(grow.finished());

    grow.wait();
    EXPECT_TRUE(grow.isGoingUp());
    grow.wait();
    EXPECT_FALSE(grow.isGoingUp());

    EXPECT_FALSE(grow.finished());
    EXPECT_TRUE(grow.finished());
}
