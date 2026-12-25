#pragma once

#include "ECS.h"
#include "Components.h"
#include "Constants.h"
#include <raylib.h>
#include <string>

Rectangle computeArrivalPlayerRect(const AABBComponent& portalBox,
                                   const PortalComponent& portal,
                                   int playerWidth = GAME_TILE_SIZE,
                                   int playerHeight = GAME_TILE_SIZE);

bool matchesPortalInput(const std::string& direction, Command command, bool grounded);

Vector2 portalTravelVector(const std::string& direction);

class PortalSystem : public ECS::EntitySystem {
public:
    static constexpr int ENTER_TICKS = 40;
    static constexpr int EMERGE_TICKS = 48;
    static constexpr float SLIDE_DISTANCE = 48.0f;
    static constexpr int COOLDOWN_TICKS = 40;

    void tick(ECS::World* world, float delta) override;

    static bool isTriggeringPortal(ECS::World* world, ECS::Entity* player);

    static void startEntrance(ECS::Entity* player,
                              const PortalComponent& entrance,
                              const std::string& resolvedTargetMap);

    static void startExit(ECS::Entity* player,
                          const AABBComponent& destBox,
                          const PortalComponent& dest);

private:
    static ECS::Entity* findPortalById(ECS::World* world, const std::string& id);
    static void restorePlayerAfterExit(ECS::Entity* player);
    static void beginTransitExit(ECS::Entity* player,
                                 const AABBComponent& destBox,
                                 const PortalComponent& dest);
};
