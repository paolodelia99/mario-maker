#include <gtest/gtest.h>

#include <vector>

#include "ECS.h"
#include "Components.h"
#include "Events.h"
#include "TestWorld.h"
#include "Constants.h"
#include "renderers/TextureId.h"
#include "systems/EnemySystem.h"
#include "systems/AnimationSystem.h"

namespace {

struct ScoreRecorder : ECS::EventSubscriber<AddScoreEvent> {
    int count = 0;
    std::vector<AddScoreEvent> events;

    void receive(ECS::World* world, const AddScoreEvent& event) override {
        (void) world;
        events.push_back(event);
        ++count;
    }
};

ECS::Entity* makeEnemy(ECS::World* world, Enemy::Type type) {
    ECS::Entity* enemy = world->create();
    enemy->assign<EnemyComponent>(type);
    enemy->assign<AABBComponent>(Rectangle{100.0f, 100.0f, 32.0f, 32.0f});
    enemy->assign<KineticComponent>(-1.2f, -0.4f);
    enemy->assign<WalkComponent>();
    enemy->assign<TextureComponent>(TextureId::GOOMBA_1);
    if (type == Enemy::GREEN_TURTLE_SHELL || type == Enemy::RED_TURTLE_SHELL) {
        enemy->assign<TurtleShellComponent>(false);
    }
    return enemy;
}

void setUpEnemySystem(ECS::World* world, ScoreRecorder* recorder) {
    world->subscribe<AddScoreEvent>(recorder);
    world->registerSystem(new EnemySystem());
}

void emitKill(ECS::World* world, ECS::Entity* enemy, bool killedByFireball) {
    world->emit<KillEnemyEvent>(KillEnemyEvent(enemy, killedByFireball));
}

} // namespace

TEST(EnemyKillTest, GoombaFireballKillPreservesTypeAndEmitsScore) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::GOOMBA);

    emitKill(scope.world, enemy, true);

    ASSERT_TRUE(enemy->has<EnemyComponent>());
    EXPECT_EQ(enemy->get<EnemyComponent>()->type_, Enemy::GOOMBA);
    EXPECT_FALSE(enemy->get<EnemyComponent>()->isBig);

    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);
    EXPECT_EQ(texture->textureId_, TextureId::GOOMBA_1);
    EXPECT_TRUE(texture->flipV);
    EXPECT_EQ(texture->w, GAME_TILE_SIZE);
    EXPECT_EQ(texture->h, GAME_TILE_SIZE);

    EXPECT_TRUE(enemy->has<TileComponent>());
    EXPECT_TRUE(enemy->has<GravityComponent>());
    EXPECT_TRUE(enemy->has<OverTileComponent>());

    auto aabb = enemy->get<AABBComponent>();
    ASSERT_TRUE(aabb);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.x, 100.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.y, 100.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.width, 32.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.height, 32.0f);

    auto kinetic = enemy->get<KineticComponent>();
    ASSERT_TRUE(kinetic);
    EXPECT_FLOAT_EQ(kinetic->speedX_, -2.0f);
    EXPECT_FLOAT_EQ(kinetic->speedY_, -1.5f);
    EXPECT_FLOAT_EQ(kinetic->accX_, 0.0f);
    EXPECT_FLOAT_EQ(kinetic->accY_, -0.50f);

    ASSERT_EQ(recorder.count, 1);
    EXPECT_EQ(recorder.events[0].scoreToAdd, 200);
    EXPECT_FLOAT_EQ(recorder.events[0].position.x, 116.0f);
    EXPECT_FLOAT_EQ(recorder.events[0].position.y, 68.0f);
}

TEST(EnemyKillTest, GoombaJumpKillPreservesTypeAndBox) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::GOOMBA);

    emitKill(scope.world, enemy, false);

    ASSERT_TRUE(enemy->has<EnemyComponent>());
    EXPECT_EQ(enemy->get<EnemyComponent>()->type_, Enemy::GOOMBA);
    EXPECT_FALSE(enemy->get<EnemyComponent>()->isBig);

    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);
    EXPECT_EQ(texture->textureId_, TextureId::GOOMBA_DEAD);
    EXPECT_EQ(texture->w, GAME_TILE_SIZE);
    EXPECT_EQ(texture->h, GAME_TILE_SIZE);

    EXPECT_TRUE(enemy->has<TileComponent>());
    EXPECT_TRUE(enemy->has<DestroyDelayedComponent>());
    EXPECT_TRUE(enemy->has<UnderTileComponent>());
    EXPECT_FALSE(enemy->has<KineticComponent>());
    EXPECT_FALSE(enemy->has<GravityComponent>());

    auto aabb = enemy->get<AABBComponent>();
    ASSERT_TRUE(aabb);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.x, 100.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.y, 100.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.width, 32.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.height, 32.0f);

    ASSERT_EQ(recorder.count, 1);
    EXPECT_EQ(recorder.events[0].scoreToAdd, 200);
    EXPECT_FLOAT_EQ(recorder.events[0].position.x, 116.0f);
    EXPECT_FLOAT_EQ(recorder.events[0].position.y, 68.0f);
}

TEST(EnemyKillTest, BigGoombaJumpKillPreservesBigFlagAndSpawnsChildren) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::GOOMBA);
    enemy->get<EnemyComponent>()->isBig = true;

    emitKill(scope.world, enemy, false);

    ASSERT_TRUE(enemy->has<EnemyComponent>());
    EXPECT_EQ(enemy->get<EnemyComponent>()->type_, Enemy::GOOMBA);
    EXPECT_TRUE(enemy->get<EnemyComponent>()->isBig);
    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);
    EXPECT_EQ(texture->textureId_, TextureId::GOOMBA_DEAD);

    int enemyCount = 0;
    bool sawGoombaChild = false;
    scope.world->each<EnemyComponent>([&](ECS::Entity* entity, ECS::ComponentHandle<EnemyComponent> component) {
        (void) component;
        ++enemyCount;
        if (entity != enemy && entity->get<TextureComponent>()->textureId_ == TextureId::GOOMBA_1) {
            sawGoombaChild = true;
        }
    });
    EXPECT_EQ(enemyCount, 3);
    EXPECT_TRUE(sawGoombaChild);

    ASSERT_EQ(recorder.count, 1);
    EXPECT_EQ(recorder.events[0].scoreToAdd, 200);
}

TEST(EnemyKillTest, KoopaTroopaFireballKillTransformsToShellAndResizesBox) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::KOOPA_TROOPA);
    enemy->get<AABBComponent>()->collisionBox_ = Rectangle{100.0f, 100.0f, 40.0f, 40.0f};

    emitKill(scope.world, enemy, true);

    ASSERT_TRUE(enemy->has<EnemyComponent>());
    EXPECT_EQ(enemy->get<EnemyComponent>()->type_, Enemy::KOOPA_TROOPA);
    EXPECT_FALSE(enemy->get<EnemyComponent>()->isBig);

    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);
    EXPECT_EQ(texture->textureId_, TextureId::G_TURLE_SHELL_STAND_1);
    EXPECT_TRUE(texture->flipV);
    EXPECT_EQ(texture->w, GAME_TILE_SIZE);
    EXPECT_EQ(texture->h, GAME_TILE_SIZE);

    EXPECT_TRUE(enemy->has<TileComponent>());
    EXPECT_TRUE(enemy->has<GravityComponent>());
    EXPECT_TRUE(enemy->has<OverTileComponent>());

    auto aabb = enemy->get<AABBComponent>();
    ASSERT_TRUE(aabb);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.x, 100.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.y, 100.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.width, 32.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.height, 32.0f);

    auto kinetic = enemy->get<KineticComponent>();
    ASSERT_TRUE(kinetic);
    EXPECT_FLOAT_EQ(kinetic->speedX_, -2.0f);
    EXPECT_FLOAT_EQ(kinetic->speedY_, -1.5f);

    ASSERT_EQ(recorder.count, 1);
    EXPECT_EQ(recorder.events[0].scoreToAdd, 200);
}

TEST(EnemyKillTest, KoopaTroopaJumpKillTransformsToShellAndKeepsKineticSpeed) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::KOOPA_TROOPA);

    emitKill(scope.world, enemy, false);

    ASSERT_TRUE(enemy->has<EnemyComponent>());
    EXPECT_EQ(enemy->get<EnemyComponent>()->type_, Enemy::GREEN_TURTLE_SHELL);

    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);
    EXPECT_EQ(texture->textureId_, TextureId::G_TURLE_SHELL_STAND_1);

    auto shell = enemy->get<TurtleShellComponent>();
    ASSERT_TRUE(shell);
    EXPECT_FALSE(shell->isMoving_);
    EXPECT_TRUE(enemy->has<SolidComponent>());
    EXPECT_TRUE(enemy->has<GravityComponent>());
    EXPECT_TRUE(enemy->has<TileComponent>());
    EXPECT_TRUE(enemy->has<UnderTileComponent>());

    auto kinetic = enemy->get<KineticComponent>();
    ASSERT_TRUE(kinetic);
    EXPECT_FLOAT_EQ(kinetic->speedX_, -1.2f);
    EXPECT_FLOAT_EQ(kinetic->speedY_, -0.4f);

    auto aabb = enemy->get<AABBComponent>();
    ASSERT_TRUE(aabb);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.x, 100.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.y, 100.0f + GAME_TILE_SIZE / 2.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.width, 32.0f);
    EXPECT_FLOAT_EQ(aabb->collisionBox_.height, 32.0f);

    ASSERT_EQ(recorder.count, 1);
    EXPECT_EQ(recorder.events[0].scoreToAdd, 200);
}

TEST(EnemyKillTest, FireballKillForTypeWithoutReplacementReturnsWithoutCrash) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::CANNON);

    emitKill(scope.world, enemy, true);

    ASSERT_TRUE(enemy->has<EnemyComponent>());
    EXPECT_EQ(enemy->get<EnemyComponent>()->type_, Enemy::CANNON);
    EXPECT_TRUE(enemy->has<AABBComponent>());
    EXPECT_TRUE(enemy->has<KineticComponent>());
    EXPECT_FALSE(enemy->has<TileComponent>());
    EXPECT_EQ(recorder.count, 0);
}

TEST(EnemyKillTest, ShellKickSeedsAnimationFrameZeroImmediately) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::GREEN_TURTLE_SHELL);
    enemy->get<TextureComponent>()->textureId_ = TextureId::G_TURLE_SHELL_STAND_1;

    emitKill(scope.world, enemy, false);

    auto anim = enemy->get<AnimationComponent>();
    ASSERT_TRUE(anim);
    ASSERT_FALSE(anim->textures.empty());
    EXPECT_EQ(anim->textures.front(), TextureId::G_TURLE_SHELL_MOVE_1);
    EXPECT_EQ(anim->counter, 0);
    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);
    EXPECT_EQ(texture->textureId_, TextureId::G_TURLE_SHELL_MOVE_1);
    EXPECT_TRUE(enemy->get<TurtleShellComponent>()->isMoving_);
}

TEST(EnemyKillTest, ShellKickHoldsFrameZeroForDurationPlusOneTicks) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    scope.world->registerSystem(new AnimationSystem());
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::GREEN_TURTLE_SHELL);
    enemy->get<TextureComponent>()->textureId_ = TextureId::G_TURLE_SHELL_STAND_1;

    emitKill(scope.world, enemy, false);

    auto anim = enemy->get<AnimationComponent>();
    ASSERT_TRUE(anim);
    ASSERT_EQ(anim->duration, 8);
    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);

    for (int i = 0; i < 8; ++i) {
        scope.world->tick(0.0f);
        EXPECT_EQ(texture->textureId_, TextureId::G_TURLE_SHELL_MOVE_1);
        EXPECT_EQ(anim->counter, i + 1);
    }

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, TextureId::G_TURLE_SHELL_MOVE_2);
    EXPECT_EQ(anim->counter, 0);
}

TEST(EnemyKillTest, TartossoJumpKillSeedsAnimationFrameZeroImmediately) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::TARTOSSO);
    enemy->assign<TartossoComponent>(Enemy::TartossoState::LIVE);
    enemy->get<TextureComponent>()->textureId_ = TextureId::TARTOSSO_1;

    emitKill(scope.world, enemy, false);

    auto tartosso = enemy->get<TartossoComponent>();
    ASSERT_TRUE(tartosso);
    EXPECT_EQ(tartosso->tartossoState, Enemy::TartossoState::DEAD);
    EXPECT_FALSE(enemy->has<WalkComponent>());
    auto anim = enemy->get<AnimationComponent>();
    ASSERT_TRUE(anim);
    ASSERT_FALSE(anim->textures.empty());
    EXPECT_EQ(anim->textures.front(), TextureId::TARTOSSO_D_1);
    EXPECT_EQ(anim->counter, 0);
    EXPECT_FALSE(anim->loop);
    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);
    EXPECT_EQ(texture->textureId_, TextureId::TARTOSSO_D_1);
}

TEST(EnemyKillTest, TartossoJumpKillHoldsFrameZeroForDurationPlusOneTicks) {
    ScoreRecorder recorder;
    WorldScope scope;
    setUpEnemySystem(scope.world, &recorder);
    scope.world->registerSystem(new AnimationSystem());
    ECS::Entity* enemy = makeEnemy(scope.world, Enemy::TARTOSSO);
    enemy->assign<TartossoComponent>(Enemy::TartossoState::LIVE);
    enemy->get<TextureComponent>()->textureId_ = TextureId::TARTOSSO_1;

    emitKill(scope.world, enemy, false);

    auto anim = enemy->get<AnimationComponent>();
    ASSERT_TRUE(anim);
    ASSERT_EQ(anim->duration, 16);
    auto texture = enemy->get<TextureComponent>();
    ASSERT_TRUE(texture);

    for (int i = 0; i < 16; ++i) {
        scope.world->tick(0.0f);
        EXPECT_EQ(texture->textureId_, TextureId::TARTOSSO_D_1);
        EXPECT_EQ(anim->counter, i + 1);
    }

    scope.world->tick(0.0f);
    EXPECT_EQ(texture->textureId_, TextureId::TARTOSSO_D_2);
    EXPECT_EQ(anim->counter, 0);
}
