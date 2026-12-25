#include <gtest/gtest.h>

#include <string>

#include "LevelTransition.h"

namespace {

void completeFadeOut(LevelTransitionController& controller, float fadeSeconds) {
    controller.request({"world_2.tmx", "pipe_out", true});
    controller.update(fadeSeconds);
    EXPECT_TRUE(controller.consumeLoadTrigger());
    controller.notifyLoadComplete();
}

TEST(LevelTransitionControllerTest, InitialStateIsIdleTransparentAndUnfrozen) {
    LevelTransitionController c(0.2f);

    EXPECT_EQ(c.phase(), LevelTransitionPhase::IDLE);
    EXPECT_FALSE(c.isActive());
    EXPECT_FALSE(c.isWorldFrozen());
    EXPECT_FLOAT_EQ(c.fadeAlpha(), 0.0f);
    EXPECT_FALSE(c.consumeLoadTrigger());
}

TEST(LevelTransitionControllerTest, FadeOutReachesBlackAndTriggersLoadOnce) {
    LevelTransitionController c(0.2f);

    c.request({"world_2.tmx", "pipe_out", true});
    EXPECT_EQ(c.phase(), LevelTransitionPhase::FADE_OUT);
    EXPECT_TRUE(c.isActive());
    EXPECT_TRUE(c.isWorldFrozen());
    EXPECT_EQ(c.currentRequest().mapPath, "world_2.tmx");
    EXPECT_EQ(c.currentRequest().portalId, "pipe_out");
    EXPECT_TRUE(c.currentRequest().restartCurrent);
    EXPECT_FLOAT_EQ(c.fadeAlpha(), 0.0f);

    c.update(0.05f);
    EXPECT_NEAR(0.25f, c.fadeAlpha(), 1e-4f);
    EXPECT_FALSE(c.consumeLoadTrigger());
    EXPECT_TRUE(c.isWorldFrozen());

    c.update(0.15f);
    EXPECT_NEAR(1.0f, c.fadeAlpha(), 1e-4f);
    EXPECT_TRUE(c.consumeLoadTrigger());
    EXPECT_FALSE(c.consumeLoadTrigger());
    EXPECT_EQ(c.phase(), LevelTransitionPhase::FADE_OUT);

    c.notifyLoadComplete();
    EXPECT_EQ(c.phase(), LevelTransitionPhase::FADE_IN);
    EXPECT_NEAR(1.0f, c.fadeAlpha(), 1e-4f);
    EXPECT_TRUE(c.isWorldFrozen());
}

TEST(LevelTransitionControllerTest, FadeInReturnsToIdleAndBlocksOverlappingRequests) {
    LevelTransitionController c(0.2f);
    completeFadeOut(c, 0.2f);

    c.request({"ignored.tmx", "", false});
    EXPECT_EQ(c.currentRequest().mapPath, "world_2.tmx");

    c.update(0.1f);
    EXPECT_EQ(c.phase(), LevelTransitionPhase::FADE_IN);
    EXPECT_NEAR(0.5f, c.fadeAlpha(), 1e-4f);
    EXPECT_TRUE(c.isWorldFrozen());

    c.update(0.1f);
    EXPECT_EQ(c.phase(), LevelTransitionPhase::IDLE);
    EXPECT_FLOAT_EQ(c.fadeAlpha(), 0.0f);
    EXPECT_FALSE(c.isActive());
    EXPECT_FALSE(c.isWorldFrozen());

    c.request({"next.tmx", "p", false});
    EXPECT_EQ(c.phase(), LevelTransitionPhase::FADE_OUT);
    EXPECT_EQ(c.currentRequest().mapPath, "next.tmx");
}

TEST(LevelTransitionControllerTest, DefaultFadeDurationIs035) {
    LevelTransitionController def;

    def.request({"world_1_2.tmx", "", false});
    def.update(0.175f);
    EXPECT_NEAR(0.5f, def.fadeAlpha(), 1e-4f);
}

}  // namespace
