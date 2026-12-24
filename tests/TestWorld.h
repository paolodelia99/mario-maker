#pragma once

#include "ECS.h"

struct WorldScope {
    ECS::World* world = ECS::World::createWorld();

    WorldScope() = default;
    WorldScope(const WorldScope&) = delete;
    WorldScope& operator=(const WorldScope&) = delete;

    void destroy() {
        if (world) {
            world->destroyWorld();
            world = nullptr;
        }
    }

    ~WorldScope() { destroy(); }
};
