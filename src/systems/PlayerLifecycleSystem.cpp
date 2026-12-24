#include "systems/PlayerLifecycleSystem.h"
#include "Constants.h"

#include <vector>

void PlayerLifecycleSystem::tick(ECS::World* world, float delta) {
    ECS::EntitySystem::tick(world, delta);
    (void)delta;

    ECS::Entity* mapEntity = world->findFirst<IdsMapComponent, StaticEntitiesMapComponent>();
    if (!mapEntity) {
        return;
    }
    const int mapHeightTiles = static_cast<int>(mapEntity->get<IdsMapComponent>()->height_);
    const float mapPixelHeight = static_cast<float>(mapHeightTiles) * static_cast<float>(GAME_TILE_SIZE);

    bool needsRestart = false;

    for (ECS::Entity* player : world->each<PlayerComponent, AABBComponent>()) {
        if (player->get<AABBComponent>()->top() > mapPixelHeight) {
            needsRestart = true;
            break;
        }
    }

    std::vector<ECS::Entity*> deadEntities;
    for (ECS::Entity* entity : world->each<DeadComponent, AABBComponent>()) {
        deadEntities.push_back(entity);
    }
    for (ECS::Entity* entity : deadEntities) {
        auto dead = entity->get<DeadComponent>();
        auto box = entity->get<AABBComponent>();
        dead->ticks++;
        if (dead->ticks >= DEAD_RESTART_TICKS || box->top() > mapPixelHeight) {
            needsRestart = true;
        }
    }

    if (needsRestart) {
        submitTransitionRequest(world, TransitionRequestComponent{"", "", true});
    }
}
