#include "systems/PortalSystem.h"
#include "Events.h"
#include "Log.h"

#include <algorithm>
#include <vector>

namespace {

void zeroKinetic(ECS::Entity* entity) {
    if (entity && entity->has<KineticComponent>()) {
        auto kinetic = entity->get<KineticComponent>();
        kinetic->speedX_ = 0.0f;
        kinetic->speedY_ = 0.0f;
        kinetic->accX_ = 0.0f;
        kinetic->accY_ = 0.0f;
    }
}

bool isEligiblePortalPlayer(ECS::Entity* player) {
    if (!player || !player->has<PlayerComponent, AABBComponent, CommandComponent>()) {
        return false;
    }
    auto command = player->get<CommandComponent>();
    auto playerComponent = player->get<PlayerComponent>();
    return command->enable &&
           !player->has<PortalTransitComponent>() &&
           !player->has<PortalCooldownComponent>() &&
           !player->has<FrozenComponent>() &&
           !player->has<DeadComponent>() &&
           !playerComponent->sit &&
           !playerComponent->greet;
}

} // namespace

bool PortalSystem::isTriggeringPortal(ECS::World* world, ECS::Entity* player) {
    if (!world || !isEligiblePortalPlayer(player)) {
        return false;
    }
    const Command currentCommand = player->get<CommandComponent>()->currentCommand_;
    const bool grounded = player->has<BottomCollisionComponent>();
    auto playerAabb = player->get<AABBComponent>();

    for (auto* portalEntity : world->each<PortalComponent, AABBComponent>()) {
        auto portal = portalEntity->get<PortalComponent>();
        if (!portal->trigger) {
            continue;
        }
        if (CheckCollisionRecs(playerAabb->collisionBox_, portalEntity->get<AABBComponent>()->collisionBox_) &&
            matchesPortalInput(portal->direction, currentCommand, grounded)) {
            return true;
        }
    }
    return false;
}

Rectangle computeArrivalPlayerRect(const AABBComponent& portalBox,
                                   const PortalComponent& portal,
                                   int playerWidth,
                                   int playerHeight) {
    if (portal.exitMode == "emerge") {
        float bottom = portalBox.bottom();
        float left = portalBox.getCenterX() - static_cast<float>(playerWidth) / 2.0f;
        return Rectangle{left, bottom - static_cast<float>(playerHeight),
                         static_cast<float>(playerWidth), static_cast<float>(playerHeight)};
    }
    return Rectangle{portalBox.left(), portalBox.top(),
                     static_cast<float>(playerWidth), static_cast<float>(playerHeight)};
}

bool matchesPortalInput(const std::string& direction, Command command, bool grounded) {
    if (direction == "down") {
        return command == Command::DUCK && grounded;
    }
    if (direction == "right") {
        return command == Command::MOVE_RIGHT;
    }
    if (direction == "left") {
        return command == Command::MOVE_LEFT;
    }
    if (direction == "touch") {
        return true;
    }
    return false;
}

Vector2 portalTravelVector(const std::string& direction) {
    if (direction == "down") {
        return Vector2{0.0f, 1.0f};
    }
    if (direction == "up") {
        return Vector2{0.0f, -1.0f};
    }
    if (direction == "right") {
        return Vector2{1.0f, 0.0f};
    }
    if (direction == "left") {
        return Vector2{-1.0f, 0.0f};
    }
    return Vector2{0.0f, 0.0f};
}

ECS::Entity* PortalSystem::findPortalById(ECS::World* world, const std::string& id) {
    if (!world) {
        return nullptr;
    }
    for (auto* entity : world->each<PortalComponent>()) {
        if (entity->get<PortalComponent>()->id == id) {
            return entity;
        }
    }
    return nullptr;
}

void PortalSystem::restorePlayerAfterExit(ECS::Entity* player) {
    if (!player) {
        return;
    }
    zeroKinetic(player);
    if (!player->has<SolidComponent>()) {
        player->assign<SolidComponent>();
    }
    if (!player->has<GravityComponent>()) {
        player->assign<GravityComponent>();
    }
    if (auto command = player->get<CommandComponent>()) {
        command->enable = true;
        command->setNullCommand();
    }
    if (player->has<PortalTransitComponent>()) {
        player->remove<PortalTransitComponent>();
    }
    player->assign<PortalCooldownComponent>(PortalCooldownComponent{COOLDOWN_TICKS});
}

void PortalSystem::startEntrance(ECS::Entity* player,
                                 const PortalComponent& entrance,
                                 const std::string& resolvedTargetMap) {
    if (!player) {
        return;
    }
    auto aabb = player->get<AABBComponent>();
    auto command = player->get<CommandComponent>();
    if (!aabb || !command) {
        return;
    }

    PortalTransitComponent transit;
    transit.phase = PortalTransitComponent::Phase::ENTERING;
    transit.ticks = 0;
    transit.durationTicks = ENTER_TICKS;
    transit.originPosition = Vector2{aabb->left(), aabb->top()};
    transit.startPosition = transit.originPosition;
    Vector2 travel = portalTravelVector(entrance.direction);
    transit.endPosition = Vector2{
            transit.startPosition.x + travel.x * SLIDE_DISTANCE,
            transit.startPosition.y + travel.y * SLIDE_DISTANCE
    };
    transit.targetPortalId = entrance.targetPortalId;
    transit.targetMapPath = resolvedTargetMap;
    player->assign<PortalTransitComponent>(transit);

    command->enable = false;
    command->setNullCommand();
    if (player->has<SolidComponent>()) {
        player->remove<SolidComponent>();
    }
    if (player->has<GravityComponent>()) {
        player->remove<GravityComponent>();
    }
    zeroKinetic(player);

    if (ECS::World* world = player->getWorld()) {
        world->emit<SoundEvent>(SoundEvent{SoundId::PIPE_TRAVERSAL});
    }
    Log::info("Portal: entering portal id=%s target=%s interMap=%d",
              entrance.id.c_str(),
              entrance.targetPortalId.c_str(),
              resolvedTargetMap.empty() ? 0 : 1);
}

void PortalSystem::beginTransitExit(ECS::Entity* player,
                                    const AABBComponent& destBox,
                                    const PortalComponent& dest) {
    auto aabb = player->get<AABBComponent>();
    if (!aabb) {
        return;
    }
    Rectangle arrival = computeArrivalPlayerRect(
            destBox,
            dest,
            static_cast<int>(aabb->collisionBox_.width),
            static_cast<int>(aabb->collisionBox_.height));
    Vector2 travel = portalTravelVector(dest.exitDirection);
    Vector2 start{
            arrival.x - travel.x * SLIDE_DISTANCE,
            arrival.y - travel.y * SLIDE_DISTANCE
    };
    aabb->collisionBox_.x = start.x;
    aabb->collisionBox_.y = start.y;

    Vector2 origin{arrival.x, arrival.y};
    if (auto existing = player->get<PortalTransitComponent>()) {
        origin = existing->originPosition;
    }

    PortalTransitComponent transit;
    transit.phase = PortalTransitComponent::Phase::EXITING;
    transit.ticks = 0;
    transit.durationTicks = EMERGE_TICKS;
    transit.startPosition = start;
    transit.endPosition = Vector2{arrival.x, arrival.y};
    transit.originPosition = origin;
    transit.targetPortalId = dest.id;
    player->assign<PortalTransitComponent>(transit);
}

void PortalSystem::startExit(ECS::Entity* player,
                             const AABBComponent& destBox,
                             const PortalComponent& dest) {
    if (!player || !player->has<AABBComponent>()) {
        return;
    }
    if (dest.exitMode == "emerge") {
        beginTransitExit(player, destBox, dest);
        return;
    }

    auto aabb = player->get<AABBComponent>();
    Rectangle arrival = computeArrivalPlayerRect(
            destBox,
            dest,
            static_cast<int>(aabb->collisionBox_.width),
            static_cast<int>(aabb->collisionBox_.height));
    aabb->collisionBox_.x = arrival.x;
    aabb->collisionBox_.y = arrival.y;
    restorePlayerAfterExit(player);
    Log::info("Portal: arrived at portal id=%s", dest.id.c_str());
}

void PortalSystem::tick(ECS::World* world, float delta) {
    ECS::EntitySystem::tick(world, delta);

    // (a) Cooldowns
    std::vector<ECS::Entity*> expiredCooldowns;
    for (auto* entity : world->each<PortalCooldownComponent>()) {
        auto cooldown = entity->get<PortalCooldownComponent>();
        cooldown->ticksRemaining -= 1;
        if (cooldown->ticksRemaining <= 0) {
            expiredCooldowns.push_back(entity);
        }
    }
    for (auto* entity : expiredCooldowns) {
        entity->remove<PortalCooldownComponent>();
    }

    // (b) Existing transits
    struct TransitCompletion {
        ECS::Entity* entity;
        PortalTransitComponent transit;
    };
    std::vector<TransitCompletion> completions;
    for (auto* entity : world->each<PortalTransitComponent, AABBComponent>()) {
        auto transit = entity->get<PortalTransitComponent>();
        auto aabb = entity->get<AABBComponent>();
        zeroKinetic(entity);
        transit->ticks += 1;
        float alpha = std::min(
                1.0f,
                static_cast<float>(transit->ticks) / static_cast<float>(transit->durationTicks));
        aabb->collisionBox_.x = transit->startPosition.x +
                (transit->endPosition.x - transit->startPosition.x) * alpha;
        aabb->collisionBox_.y = transit->startPosition.y +
                (transit->endPosition.y - transit->startPosition.y) * alpha;
        if (transit->ticks >= transit->durationTicks) {
            completions.push_back(TransitCompletion{entity, transit.get()});
        }
    }

    for (auto& completion : completions) {
        ECS::Entity* entity = completion.entity;
        const PortalTransitComponent& transit = completion.transit;
        if (!entity || entity->isPendingDestroy() ||
            !entity->has<PortalTransitComponent>() || !entity->has<AABBComponent>()) {
            continue;
        }

        if (transit.phase == PortalTransitComponent::Phase::ENTERING) {
            if (!transit.targetMapPath.empty()) {
                auto aabb = entity->get<AABBComponent>();
                aabb->collisionBox_.x = transit.endPosition.x;
                aabb->collisionBox_.y = transit.endPosition.y;
                TransitionRequestComponent request;
                request.targetMapPath = transit.targetMapPath;
                request.targetPortalId = transit.targetPortalId;
                request.restartCurrentMap = false;
                submitTransitionRequest(world, request);
                zeroKinetic(entity);
                if (entity->has<PortalTransitComponent>()) {
                    entity->remove<PortalTransitComponent>();
                }
            } else {
                ECS::Entity* target = findPortalById(world, transit.targetPortalId);
                if (target && target->has<AABBComponent>() && target->has<PortalComponent>()) {
                    startExit(entity,
                              target->get<AABBComponent>().get(),
                              target->get<PortalComponent>().get());
                } else {
                    Log::warn("Portal target '%s' not found; rolling back",
                              transit.targetPortalId.c_str());
                    auto aabb = entity->get<AABBComponent>();
                    aabb->collisionBox_.x = transit.originPosition.x;
                    aabb->collisionBox_.y = transit.originPosition.y;
                    restorePlayerAfterExit(entity);
                }
            }
        } else {
            auto aabb = entity->get<AABBComponent>();
            aabb->collisionBox_.x = transit.endPosition.x;
            aabb->collisionBox_.y = transit.endPosition.y;
            restorePlayerAfterExit(entity);
            Log::info("Portal: arrived at portal id=%s", transit.targetPortalId.c_str());
        }
    }

    // (c) Trigger scan for new transits
    if (world->findFirst<TransitionRequestComponent>()) {
        return;
    }

    struct TriggerCandidate {
        ECS::Entity* player;
        PortalComponent portal;
    };
    std::vector<TriggerCandidate> candidates;

    for (auto* player : world->each<PlayerComponent, AABBComponent, CommandComponent>()) {
        if (!isEligiblePortalPlayer(player)) {
            continue;
        }
        auto command = player->get<CommandComponent>();

        const Command currentCommand = command->currentCommand_;
        const bool grounded = player->has<BottomCollisionComponent>();
        auto playerAabb = player->get<AABBComponent>();

        for (auto* portalEntity : world->each<PortalComponent, AABBComponent>()) {
            auto portal = portalEntity->get<PortalComponent>();
            if (!portal->trigger) {
                continue;
            }
            auto portalAabb = portalEntity->get<AABBComponent>();
            if (CheckCollisionRecs(playerAabb->collisionBox_, portalAabb->collisionBox_) &&
                matchesPortalInput(portal->direction, currentCommand, grounded)) {
                candidates.push_back(TriggerCandidate{player, portal.get()});
                break;
            }
        }
    }

    for (auto& candidate : candidates) {
        if (!candidate.player ||
            !candidate.player->has<AABBComponent>() ||
            !candidate.player->has<CommandComponent>()) {
            continue;
        }
        startEntrance(candidate.player, candidate.portal, candidate.portal.targetMap);
    }
}
