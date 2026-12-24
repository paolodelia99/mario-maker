#include <gtest/gtest.h>

#include "ECS.h"
#include "TestWorld.h"
#include "Components.h"
#include "Events.h"
#include "Constants.h"
#include "renderers/TextureId.h"
#include "systems/PhysicSystem.h"
#include "systems/ScoreSystem.h"
#include "systems/TileSystem.h"

namespace {

void setupMaps(ECS::World* world, unsigned int widthTiles, unsigned int heightTiles) {
    ECS::Entity* staticMapEntity = world->create();
    staticMapEntity->assign<IdsMapComponent>(
            static_cast<int>(widthTiles),
            static_cast<int>(heightTiles));
    staticMapEntity->assign<StaticEntitiesMapComponent>();

    ECS::Entity* kineticMapEntity = world->create();
    kineticMapEntity->assign<SpacialHashMapComponent>(widthTiles, heightTiles);
    kineticMapEntity->assign<KineticEntitiesMapComponent>();
}

ECS::Entity* findSpawnedCoin(ECS::World* world) {
    ECS::Entity* coin = nullptr;
    world->each<ObjectComponent, TextureComponent>([&coin](
            ECS::Entity* entity,
            ECS::ComponentHandle<ObjectComponent> object,
            ECS::ComponentHandle<TextureComponent> texture) {
        (void) texture;
        if (coin == nullptr && object->type == Object::COIN) {
            coin = entity;
        }
    });
    return coin;
}

} // namespace

TEST(TileSystemTest, QuestionBlockSpawnedCoinIsSolidAndCollectible) {
    WorldScope scope;
    ECS::World* world = scope.world;
    setupMaps(world, 20, 20);

    ECS::Entity* coinCounter = world->create();
    coinCounter->assign<TextComponent>(Text::Type::COIN_COUNTER, Vector2{0.0f, 0.0f}, 0);
    ECS::Entity* scoreCounter = world->create();
    scoreCounter->assign<TextComponent>(Text::Type::SCORE_COUNTER, Vector2{10.0f, 0.0f}, 0);

    ECS::Entity* block = world->create();
    block->assign<AABBComponent>(Rectangle{64.0f, 64.0f, 32.0f, 32.0f});
    block->assign<TileComponent>();
    block->assign<SolidComponent>();
    block->assign<QuestionBlockComponent>();
    block->get<QuestionBlockComponent>()->coin = true;
    block->assign<BounceComponent>();
    block->get<BounceComponent>()->hit = true;

    world->registerSystem(new PhysicSystem());
    world->registerSystem(new TileSystem());
    world->registerSystem(new ScoreSystem());

    ECS::Entity* spawnedCoin = nullptr;
    for (int tick = 0; tick < 25 && spawnedCoin == nullptr; ++tick) {
        world->tick(0.0f);
        spawnedCoin = findSpawnedCoin(world);
    }
    ASSERT_NE(spawnedCoin, nullptr);

    EXPECT_TRUE(spawnedCoin->has<SolidComponent>());
    EXPECT_FALSE(spawnedCoin->has<TileComponent>());

    auto coinAabb = spawnedCoin->get<AABBComponent>();
    ASSERT_TRUE(coinAabb);

    // Partial overlap hits the same PhysicSystem player-vs-object path as gameplay.
    ECS::Entity* player = world->create();
    player->assign<PlayerComponent>();
    player->assign<AABBComponent>(Rectangle{
            coinAabb->left() + 8.0f,
            coinAabb->top() + 8.0f,
            32.0f,
            32.0f});
    player->assign<KineticComponent>(0.0f, 0.0f);
    player->assign<SolidComponent>();

    world->tick(0.0f);

    EXPECT_EQ(static_cast<int>(coinCounter->get<TextComponent>()->getValue()), 1);
    EXPECT_EQ(static_cast<int>(scoreCounter->get<TextComponent>()->getValue()), 100);
    EXPECT_TRUE(spawnedCoin->isPendingDestroy());
}
