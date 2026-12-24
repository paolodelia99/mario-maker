#pragma once

#include "ECS.h"

struct WorldScope {
    ECS::World* world = ECS::World::createWorld();

    WorldScope() = default;
    WorldScope(const WorldScope&) = delete;
    WorldScope& operator=(const WorldScope&) = delete;
    ~WorldScope() { world->destroyWorld(); }
};
