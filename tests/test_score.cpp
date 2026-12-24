#include <gtest/gtest.h>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "systems/ScoreSystem.h"

namespace {

ECS::Entity* makeCoin(ECS::World* world, Object::Type type, float x, float y) {
    ECS::Entity* coin = world->create();
    coin->assign<AABBComponent>(Rectangle{x, y, 32.0f, 32.0f});
    coin->assign<ObjectComponent>(type);
    return coin;
}

class ScoreSystemTest : public ::testing::Test {
protected:
    WorldScope scope;
    ECS::Entity* coinText = nullptr;
    ECS::Entity* scoreText = nullptr;
    ECS::Entity* player = nullptr;

    void SetUp() override {
        coinText = scope.world->create();
        coinText->assign<TextComponent>(Text::Type::COIN_COUNTER, Vector2{0.0f, 0.0f}, 0);

        scoreText = scope.world->create();
        scoreText->assign<TextComponent>(Text::Type::SCORE_COUNTER, Vector2{10.0f, 0.0f}, 0);

        player = scope.world->create();
        player->assign<PlayerComponent>();

        scope.world->registerSystem(new ScoreSystem());
    }
};

TEST_F(ScoreSystemTest, CoinValuesIncrementCoinAndScoreCounters) {
    struct Case {
        Object::Type type;
        int expectedCoins;
        int expectedScore;
    };
    const Case cases[] = {
            {Object::COIN, 1, 100},
            {Object::COIN_10, 11, 200},
            {Object::COIN_30, 41, 300},
            {Object::COIN_50, 91, 400},
    };

    for (const auto& c : cases) {
        ECS::Entity* coin = makeCoin(scope.world, c.type, 4.0f, 8.0f);
        ASSERT_NE(coin, nullptr);
        const auto coinId = coin->getEntityId();

        scope.world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, coin));

        EXPECT_TRUE(coin->isPendingDestroy());
        EXPECT_NE(scope.world->getById(coinId), nullptr);
        EXPECT_EQ(static_cast<int>(coinText->get<TextComponent>()->getValue()), c.expectedCoins);
        EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), c.expectedScore);

        scope.world->cleanup();
        EXPECT_EQ(scope.world->getById(coinId), nullptr);
    }
}

TEST_F(ScoreSystemTest, AddScoreIncrementsScoreAndCreatesFloatingText) {
    scope.world->emit<AddScoreEvent>(AddScoreEvent(200, Vector2{10.0f, 20.0f}));
    EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), 200);

    bool foundScoreText = false;
    scope.world->each<GameTextComponent>([&foundScoreText](
            ECS::Entity* entity, ECS::ComponentHandle<GameTextComponent> text) {
        (void) entity;
        if (text->text == "200") foundScoreText = true;
    });
    EXPECT_TRUE(foundScoreText);

    scope.world->emit<AddScoreEvent>(AddScoreEvent(50, Vector2{10.0f, 20.0f}, true));
    EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), 250);

    bool foundOneUpText = false;
    scope.world->each<GameTextComponent>([&foundOneUpText](
            ECS::Entity* entity, ECS::ComponentHandle<GameTextComponent> text) {
        (void) entity;
        if (text->text == "1 UP") foundOneUpText = true;
    });
    EXPECT_TRUE(foundOneUpText);
}

TEST_F(ScoreSystemTest, FloatingScoreTextExpiresAfterDefaultTtl) {
    scope.world->emit<AddScoreEvent>(AddScoreEvent(200, Vector2{10.0f, 20.0f}));

    ECS::Entity* floating = nullptr;
    scope.world->each<GameTextComponent>([&floating](
            ECS::Entity* entity, ECS::ComponentHandle<GameTextComponent> text) {
        (void) text;
        floating = entity;
    });
    ASSERT_NE(floating, nullptr);
    const auto id = floating->getEntityId();

    for (int i = 0; i < 50; ++i) {
        scope.world->tick(0.0f);
    }
    EXPECT_FALSE(floating->isPendingDestroy());

    scope.world->tick(0.0f);
    EXPECT_TRUE(floating->isPendingDestroy());

    scope.world->cleanup();
    EXPECT_EQ(scope.world->getById(id), nullptr);
}

TEST_F(ScoreSystemTest, DuplicateCoinEventBeforeCleanupCountsOnce) {
    ECS::Entity* coin = makeCoin(scope.world, Object::COIN, 4.0f, 8.0f);
    const auto coinId = coin->getEntityId();

    scope.world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, coin));
    scope.world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, coin));

    EXPECT_TRUE(coin->isPendingDestroy());
    EXPECT_NE(scope.world->getById(coinId), nullptr);
    EXPECT_EQ(static_cast<int>(coinText->get<TextComponent>()->getValue()), 1);
    EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), 100);

    scope.world->cleanup();
    EXPECT_EQ(scope.world->getById(coinId), nullptr);
}

TEST(ScoreSystemGuardsTest, MissingCountersIgnoreAddScoreEvent) {
    WorldScope scope;
    scope.world->registerSystem(new ScoreSystem());

    scope.world->emit<AddScoreEvent>(AddScoreEvent(200, Vector2{10.0f, 20.0f}));
    scope.world->tick(0.0f);
}

TEST(ScoreSystemGuardsTest, MissingCountersIgnoreCoinEvent) {
    WorldScope scope;
    scope.world->registerSystem(new ScoreSystem());

    ECS::Entity* player = scope.world->create();
    player->assign<PlayerComponent>();
    ECS::Entity* coin = makeCoin(scope.world, Object::COIN, 4.0f, 8.0f);

    scope.world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, coin));
    scope.world->tick(0.0f);

    EXPECT_FALSE(coin->isPendingDestroy());
}

TEST_F(ScoreSystemTest, NullCoinEventIsIgnored) {
    scope.world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, nullptr));

    EXPECT_EQ(static_cast<int>(coinText->get<TextComponent>()->getValue()), 0);
    EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), 0);
}

TEST_F(ScoreSystemTest, CoinWithoutObjectComponentIsIgnored) {
    ECS::Entity* untyped = scope.world->create();
    untyped->assign<AABBComponent>(Rectangle{4.0f, 8.0f, 32.0f, 32.0f});

    scope.world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, untyped));

    EXPECT_FALSE(untyped->isPendingDestroy());
    EXPECT_EQ(static_cast<int>(coinText->get<TextComponent>()->getValue()), 0);
    EXPECT_EQ(static_cast<int>(scoreText->get<TextComponent>()->getValue()), 0);
}

} // namespace
