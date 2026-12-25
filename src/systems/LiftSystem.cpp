#include "systems/LiftSystem.h"

#include <vector>

void LiftSystem::tick(ECS::World* world, float delta) {
    EntitySystem::tick(world, delta);
    (void)delta;

    if (world->findFirst<TransitionRequestComponent>()) {
        return;
    }

    world->each<LiftComponent, AABBComponent>([&](ECS::Entity* liftEntity,
                                                 ECS::ComponentHandle<LiftComponent> lift,
                                                 ECS::ComponentHandle<AABBComponent> box) {
        if (liftEntity->has<FrozenComponent>()) {
            return;
        }

        if (!lift->initialized) {
            lift->origin = Vector2{box->left(), box->top()};
            lift->travelled = 0.0f;
            lift->initialized = true;
        }

        float next = lift->travelled + lift->dir * lift->speedPerTick;
        if (next > lift->rangePx) {
            next = lift->rangePx;
            lift->dir = -1.0f;
        } else if (next < 0.0f) {
            next = 0.0f;
            lift->dir = 1.0f;
        }

        const float deltaTravel = next - lift->travelled;
        // Only the exact "horizontal" axis moves along X; every other value moves along Y.
        const float dx = (lift->axis == "horizontal") ? deltaTravel : 0.0f;
        const float dy = (lift->axis == "horizontal") ? 0.0f : deltaTravel;
        if (dx == 0.0f && dy == 0.0f) {
            lift->travelled = next;
            return;
        }

        std::vector<ECS::Entity*> riders;
        const float top = box->top();
        const float left = box->left();
        const float right = box->right();
        for (ECS::Entity* rider : world->each<PlayerComponent, AABBComponent>()) {
            if (rider->has<PortalTransitComponent>() || rider->has<FrozenComponent>()) {
                continue;
            }
            auto riderBox = rider->get<AABBComponent>();
            const float bottom = riderBox->bottom();
            if (bottom >= top - 6.0f && bottom <= top + 6.0f &&
                riderBox->right() > left + 2.0f && riderBox->left() < right - 2.0f) {
                riders.push_back(rider);
            }
        }

        box->collisionBox_.x += dx;
        box->collisionBox_.y += dy;
        lift->travelled = next;

        for (ECS::Entity* rider : riders) {
            auto riderBox = rider->get<AABBComponent>();
            riderBox->collisionBox_.x += dx;
            riderBox->collisionBox_.y += dy;
        }
    });
}
