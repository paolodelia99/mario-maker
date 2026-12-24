//
// Created by paolo on 14/01/21.
//

#include <Components.h>
#include <iostream>
#include <stdexcept>
#include "systems/CameraSystem.h"

void CameraSystem::tick(World *world, float delta) {
    EntitySystem::tick(world, delta);

    followLeadPlayer(world);

    defreezeCloseEnemies(world);
}

CameraSystem::CameraSystem(const int screenW, const int screenH, const int mapW, const int mapH)
:screenWidth_(screenW), screenHeight_(screenH), mapWidth_(mapW), mapHeight_(mapH)
{

}

void CameraSystem::configure(World *world) {
    EntitySystem::configure(world);

    ECS::Entity* cameraEntity = world->findFirst<CameraComponent>();
    if (!cameraEntity) {
        throw std::invalid_argument("Camera Component not found in Camera System");
    }
    pCamera_ = &cameraEntity->get<CameraComponent>().get();
}

void CameraSystem::unconfigure(World *world) {
    EntitySystem::unconfigure(world);
}

CameraSystem::~CameraSystem() {

}

void CameraSystem::followLeadPlayer(World *world) {
    Entity* leadPlayer = world->findFirst<PlayerComponent, AABBComponent, LeadCameraComponent>();

    if (leadPlayer) {
        AABBComponent playerAABB = leadPlayer->get<AABBComponent>().get();
        std::vector<Rectangle> regions;
        if (Entity* mapProperties = world->findFirst<MapPropertiesComponent>()) {
            regions = mapProperties->get<MapPropertiesComponent>()->cameraRegions;
        }
        const float screenW = static_cast<float>(screenWidth_);
        const float screenH = static_cast<float>(screenHeight_);
        const float mapW = static_cast<float>(mapWidth_);
        const float mapH = static_cast<float>(mapHeight_);

        auto clampTarget = [this, &playerAABB, &regions, screenW, screenH, mapW, mapH]() {
            pCamera_->camera.target = clampCameraTarget(
                    pCamera_->camera.target,
                    playerAABB.collisionBox_,
                    regions,
                    screenW,
                    screenH,
                    mapW,
                    mapH);
        };

        if (pCamera_->snap) {
            pCamera_->camera.target.x = playerAABB.getCenterX();
            pCamera_->camera.target.y = playerAABB.top();
            clampTarget();
            pCamera_->snap = false;
            return;
        }

        if (playerAABB.right() >= pCamera_->camera.target.x) {
            pCamera_->camera.target.x = playerAABB.right();
        }

        if (pCamera_->camera.target.x - playerAABB.getCenterX() > screenWidth_ / 4) {
            pCamera_->camera.target.x -= 4;
        }

        pCamera_->camera.target.y = playerAABB.top();

        // Check if the camera doesn't exist the map
        clampTarget();
    }
}

bool CameraSystem::checkIfDefreezeEntity(Vector2 playerPos, Vector2 entityPos) {
    return std::abs(playerPos.x - entityPos.x) <= 3 * screenWidth_ / 4
            && std::abs(playerPos.y - entityPos.y) <= screenHeight_;
}

void CameraSystem::defreezeCloseEnemies(World *world) {
    Entity* leadPlayer = world->findFirst<PlayerComponent, AABBComponent, LeadCameraComponent>();
    if (leadPlayer) {
        auto aabb = leadPlayer->get<AABBComponent>();
        Vector2 playerPos = { aabb->left(), aabb->top() };

        for (auto enemy : world->each<EnemyComponent, FrozenComponent, AABBComponent>()) {
            auto enemyAABB = enemy->get<AABBComponent>();
            Vector2 enemyPos = { enemyAABB->left(), enemyAABB->top() };

            if (checkIfDefreezeEntity(playerPos, enemyPos)) enemy->remove<FrozenComponent>();
            else enemy->assign<FrozenComponent>();
        }

        for (auto cannon : world->each<CannonComponent, AABBComponent>()) {
            auto cannonAABB = cannon->get<AABBComponent>();
            Vector2 cannonPos = { cannonAABB->left(), cannonAABB->top() };

            if (checkIfDefreezeEntity(playerPos, cannonPos)) cannon->remove<FrozenComponent>();
            else cannon->assign<FrozenComponent>();
        }
    }
}
