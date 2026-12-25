#pragma once

#include "ECS.h"
#include "Components.h"

class LiftSystem : public ECS::EntitySystem {
public:
    void tick(ECS::World* world, float delta) override;
};
