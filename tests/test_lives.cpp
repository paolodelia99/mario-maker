#include <gtest/gtest.h>

#include <string>

#include "GameRules.h"

TEST(LivesRules, StartsWithThreeLives) {
    GameRules::Progress progress;
    EXPECT_EQ(GameRules::STARTING_LIVES, 3);
    EXPECT_EQ(progress.lives, 3);
    EXPECT_EQ(progress.score, 0);
    EXPECT_EQ(progress.coins, 0);
}

TEST(LivesRules, FirstAndSecondDeathsRespawnInCurrentLevelAndPreserveScore) {
    GameRules::Progress progress;
    progress.score = 1300;
    progress.coins = 7;

    GameRules::LifeLossPlan first = GameRules::planLifeLoss(
            progress, "../assets/maps/world_1_3.tmx", "../assets/maps/world_1_1.tmx");
    EXPECT_FALSE(first.gameOver);
    EXPECT_EQ(first.livesRemaining, 2);
    EXPECT_EQ(first.mapPath, "../assets/maps/world_1_3.tmx");
    EXPECT_EQ(progress.lives, 2);
    EXPECT_EQ(progress.score, 1300);
    EXPECT_EQ(progress.coins, 7);

    GameRules::LifeLossPlan second = GameRules::planLifeLoss(
            progress, "../assets/maps/world_1_3.tmx", "../assets/maps/world_1_1.tmx");
    EXPECT_FALSE(second.gameOver);
    EXPECT_EQ(second.livesRemaining, 1);
    EXPECT_EQ(second.mapPath, "../assets/maps/world_1_3.tmx");
    EXPECT_EQ(progress.lives, 1);
    EXPECT_EQ(progress.score, 1300);
    EXPECT_EQ(progress.coins, 7);
}

TEST(LivesRules, LastDeathGameOverReturnsToWorld11WithFreshLivesAndRetainedPoints) {
    GameRules::Progress progress;
    progress.score = 2400;
    progress.coins = 12;
    progress.lives = 1;

    GameRules::LifeLossPlan plan = GameRules::planLifeLoss(
            progress, "../assets/maps/world_1_3.tmx", "../assets/maps/world_1_2.tmx");
    EXPECT_TRUE(plan.gameOver);
    EXPECT_EQ(plan.livesRemaining, 0);
    EXPECT_EQ(plan.mapPath, "../assets/maps/world_1_1.tmx");
    EXPECT_EQ(progress.lives, GameRules::STARTING_LIVES);
    EXPECT_EQ(progress.score, 2400);
    EXPECT_EQ(progress.coins, 12);

    // The fresh game continues from World 1-1: dying there with lives left stays in 1-1.
    GameRules::LifeLossPlan next = GameRules::planLifeLoss(
            progress, plan.mapPath, "../assets/maps/world_1_2.tmx");
    EXPECT_FALSE(next.gameOver);
    EXPECT_EQ(next.livesRemaining, 2);
    EXPECT_EQ(next.mapPath, "../assets/maps/world_1_1.tmx");
}

TEST(LivesRules, GameOverOnWorld11ItselfReloadsWorld11) {
    GameRules::Progress progress;
    progress.lives = 1;
    progress.score = 500;

    GameRules::LifeLossPlan plan = GameRules::planLifeLoss(
            progress, "../assets/maps/world_1_1.tmx", "../assets/maps/world_1_1.tmx");
    EXPECT_TRUE(plan.gameOver);
    EXPECT_EQ(plan.mapPath, "../assets/maps/world_1_1.tmx");
    EXPECT_EQ(progress.lives, 3);
    EXPECT_EQ(progress.score, 500);
}

TEST(LivesRules, LegacyInitialMapRestartsOnItselfAfterGameOver) {
    GameRules::Progress progress;
    progress.lives = 1;
    progress.score = 900;
    progress.coins = 3;

    GameRules::LifeLossPlan plan = GameRules::planLifeLoss(
            progress, "../assets/maps/map_1.tmx", "../assets/maps/map_1.tmx");
    EXPECT_TRUE(plan.gameOver);
    EXPECT_EQ(plan.mapPath, "../assets/maps/map_1.tmx");
    EXPECT_EQ(progress.lives, 3);
    EXPECT_EQ(progress.score, 900);
    EXPECT_EQ(progress.coins, 3);
    EXPECT_EQ(GameRules::firstWorld1MapPath("../assets/maps/playground_world.tmx"),
              "../assets/maps/playground_world.tmx");
    EXPECT_EQ(GameRules::firstWorld1MapPath("../assets/maps/world_1_3.tmx"),
              "../assets/maps/world_1_1.tmx");
    EXPECT_EQ(GameRules::firstWorld1MapPath("/abs/maps/world_1_2.tmx"),
              "/abs/maps/world_1_1.tmx");
}
