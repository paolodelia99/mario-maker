//
// Created by paolo on 28/01/21.
//

#include "renderers/EnemiesRenderer.h"

EnemiesRenderer::EnemiesRenderer(const char *filepath)
:Renderer(filepath)
{
    // Goomba
    texturePositions_.insert({GOOMBA_1, Rectangle{1, 2, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({GOOMBA_2, Rectangle{18, 2, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({GOOMBA_FALLING, Rectangle{56, 1, TILE_SIZE, 19}});
    texturePositions_.insert({GOOMBA_DEAD, Rectangle{98, 2, TILE_SIZE, TILE_SIZE}});

    // Goombrat
    texturePositions_.insert({GOOMBRAT_1, Rectangle{254, 2, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({GOOMBRAT_2, Rectangle{271, 2, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({GOOMBRAT_DEAD, Rectangle{351, 2, TILE_SIZE, TILE_SIZE}});

    // Green Turtle
    texturePositions_.insert({GREEN_TURTLE_1, Rectangle{1, 42, TILE_SIZE, 24}});
    texturePositions_.insert({GREEN_TURTLE_2, Rectangle{18, 42, TILE_SIZE, 24}});
    texturePositions_.insert({G_TURLE_SHELL_STAND_1, Rectangle{39, 50, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({G_TURLE_SHELL_STAND_2, Rectangle{56, 50, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({G_TURLE_SHELL_MOVE_1, Rectangle{77, 50, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({G_TURLE_SHELL_MOVE_2, Rectangle{94, 50, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({G_TURLE_SHELL_MOVE_3, Rectangle{111, 50, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({G_TURLE_SHELL_MOVE_4, Rectangle{128, 50, TILE_SIZE, TILE_SIZE}});

    // Piranha plant
    texturePositions_.insert({PIRANHA_PLANT_1, Rectangle{1, 88, TILE_SIZE, TILE_SIZE + TILE_SIZE / 2}});
    texturePositions_.insert({PIRANHA_PLANT_2, Rectangle{18, 88, TILE_SIZE, TILE_SIZE + TILE_SIZE / 2}});

    // Tartosso
    texturePositions_.insert({TARTOSSO_1, Rectangle{301, 42, TILE_SIZE, TILE_SIZE + TILE_SIZE / 2}});
    texturePositions_.insert({TARTOSSO_2, Rectangle{326, 42, TILE_SIZE, TILE_SIZE + TILE_SIZE / 2}});
    texturePositions_.insert({TARTOSSO_D_1, Rectangle{355, 42, TILE_SIZE, TILE_SIZE + TILE_SIZE / 2}});
    texturePositions_.insert({TARTOSSO_D_2, Rectangle{380, 42, TILE_SIZE, TILE_SIZE + TILE_SIZE / 2}});
    texturePositions_.insert({TARTOSSO_D_3, Rectangle{408, 42, TILE_SIZE + 2, TILE_SIZE + TILE_SIZE / 2}});
    texturePositions_.insert({TARTOSSO_DEAD, Rectangle{433, 42, TILE_SIZE + 4, TILE_SIZE + TILE_SIZE / 2}});

    // Thwomp
    texturePositions_.insert({THWOMP_1_V, Rectangle{460, 84, 24, TILE_SIZE * 2}});
    texturePositions_.insert({THWOMP_2_V, Rectangle{489, 84, 24, TILE_SIZE * 2}});
    texturePositions_.insert({THWOMP_ANGRY_V, Rectangle{514, 84, 24, TILE_SIZE * 2}});
    texturePositions_.insert({THWOMP_H, Rectangle{543, 84, 24, TILE_SIZE * 2}});
    texturePositions_.insert({THWOMP_ANGRY_H, Rectangle{568, 84, 24, TILE_SIZE * 2}});

    texturePositions_.insert({BULLET_BILL, Rectangle{1, 356, TILE_SIZE, TILE_SIZE}});

    loadAtlas();
}

void EnemiesRenderer::renderUnderTileEnemies(ECS::World *world, float delta) {
    for (auto ent : world->each<AABBComponent, EnemyComponent, TextureComponent, UnderTileComponent>()) {
        renderEnemy(ent, delta);
    }
}

void EnemiesRenderer::renderOverTileEnemies(ECS::World *world, float delta) {
    for (auto ent : world->each<AABBComponent, EnemyComponent, TextureComponent, OverTileComponent>()) {
        renderEnemy(ent, delta);
    }
}

void EnemiesRenderer::renderEnemy(ECS::Entity *enemy, float delta) {
    auto aabb = enemy->get<AABBComponent>();
    auto textureComponent = enemy->get<TextureComponent>();
    bool flipH = textureComponent->flipH;
    bool flipV = textureComponent->flipV;

    if (enemy->has<KineticComponent>()) {
        auto kinetic = enemy->get<KineticComponent>();

        Rectangle rect{
                aabb->left() + textureComponent->offSetX - kinetic->speedX_ * delta,
                aabb->top() + textureComponent->offSetY - kinetic->speedY_ * delta,
                textureComponent->w > 0 ? textureComponent->w : aabb->collisionBox_.width,
                textureComponent->h > 0 ? textureComponent->h : aabb->collisionBox_.height
        };

        if (enemy->get<EnemyComponent>()->isBig) {
            Renderer::render2XEntityTexture(textureComponent->textureId_, rect, flipH, flipV);
        } else {
            Renderer::renderEntityTexture(textureComponent->textureId_, rect, flipH, flipV);
        }
    } else {
        if (enemy->get<EnemyComponent>()->isBig) {
            Renderer::render2XEntityTexture(textureComponent->textureId_, aabb->collisionBox_, flipH, flipV);
        } else {
            Renderer::renderEntityTexture(textureComponent->textureId_, aabb->collisionBox_, flipH, flipV);
        }
    }
}
