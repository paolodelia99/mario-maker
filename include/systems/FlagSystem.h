//
// Created by paolo on 03/02/21.
//

#ifndef MARIO_MAKER_FLAGSYSTEM_H
#define MARIO_MAKER_FLAGSYSTEM_H
#include "ECS.h"
#include "Events.h"
#include "Components.h"

using namespace ECS;

enum FlagState {
    NONE,
    TAKING_FLAG_DOWN,
    GREETING,
    WALKING_TO_CASTE,
    DONE
};

class FlagSystem : public EntitySystem,
                   public EventSubscriber<CollisionWithFinalPoleEvent>,
                   public EventSubscriber<SoundFinishedEvent> {
public:
    static constexpr int VICTORY_FALLBACK_TICKS = 900;

    FlagSystem() = default;

    ~FlagSystem() override = default;

    void tick(World* world, float delta) override;

    void configure(World* world) override;

    void unconfigure(World* world) override;

    void receive(World* world, const CollisionWithFinalPoleEvent& collisionWithFinalPole) override;

    void receive(World* world, const SoundFinishedEvent& soundFinished) override;

    bool isActive() const { return active_; }

    FlagState getState() const { return state_; }

private:
    Entity* winner_ = nullptr;
    FlagState state_ = NONE;
    Entity* winningFlag_ = nullptr;
    float flagPoleBottom_ = 0.0f;
    Entity* finalPole_ = nullptr;
    bool active_ = false;
    float castleDoorX_ = 0.0f;
    int dirToCastle_ = 1;
    int greetingTicks_ = 0;
    bool victoryAudioFinished_ = false;
};

#endif //MARIO_MAKER_FLAGSYSTEM_H
