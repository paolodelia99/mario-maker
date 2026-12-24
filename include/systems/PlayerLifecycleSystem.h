#pragma once

#include "ECS.h"
#include "Components.h"
#include "Constants.h"

class PlayerLifecycleSystem : public ECS::EntitySystem {
public:
    static constexpr int DEAD_RESTART_TICKS = 200;

    void tick(ECS::World* world, float delta) override;
};
