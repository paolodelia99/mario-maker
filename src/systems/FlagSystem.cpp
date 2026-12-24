//
// Created by paolo on 03/02/21.
//

#include "systems/FlagSystem.h"
#include "../include/Log.h"

FlagSystem::FlagSystem()
        : winner_(nullptr), state_(NONE), winningFlag_(nullptr), flagPoleBottom_(0.0f), finalPole_(nullptr) {}

void FlagSystem::unconfigure(World *world) {
    EntitySystem::unconfigure(world);

    world->unsubscribeAll(this);
}

void FlagSystem::tick(World *world, float delta) {
    EntitySystem::tick(world, delta);

    if (winner_ && winningFlag_ && finalPole_) {
        switch (state_) {
            case NONE:
                break;
            case TAKING_FLAG_DOWN: {
                auto winnerAABB = winner_->get<AABBComponent>();
                auto flagAABB = winningFlag_->get<AABBComponent>();

                if (winnerAABB->bottom() < flagPoleBottom_) winnerAABB->collisionBox_.y += .5f;
                if (flagAABB->bottom() >= flagPoleBottom_) {
                    state_ = WALKING_TO_CASTE;
                    Log::info("End-of-level: flag lowered, walking to castle");
                    world->emit<SoundEvent>(SoundEvent{SoundId::STAGE_CLEAR});
                }
                else flagAABB->collisionBox_.y += 1.0f;
            }
                break;
            case WALKING_TO_CASTE:
                finalPole_->remove<SolidComponent>();
                winner_->get<PlayerComponent>()->sit = false;
                winner_->assign<GravityComponent>();

                if (finalPole_->get<PoleComponent>()->poleDir == Object::PoleDir::RIGHT) {
                    winner_->get<AABBComponent>()->collisionBox_.y += 3.0f;
                    winner_->get<AABBComponent>()->collisionBox_.x += 2.0f;
                    winner_->get<KineticComponent>()->accX_ = MARIO_ACCELERATION_X;
                } else {
                    winner_->get<AABBComponent>()->collisionBox_.y += 3.0f;
                    winner_->get<AABBComponent>()->collisionBox_.x -= 2.0f;
                    winner_->get<KineticComponent>()->accX_ = -MARIO_ACCELERATION_X;
                }

                winner_->assign<TimerComponent>([&]() {
                    winner_->get<KineticComponent>()->accX_ = 0.0f;
                    winner_->get<PlayerComponent>()->greet = true;
                }, 150);
                Log::info("End-of-level: flag sequence complete");
                world->disableSystem(this);
                break;
        }
    }
}

void FlagSystem::configure(World *world) {
    EntitySystem::configure(world);

    world->subscribe<CollisionWithFinalPoleEvent>(this);
}

FlagSystem::~FlagSystem() {

}

void FlagSystem::receive(World *world, const CollisionWithFinalPoleEvent &collisionWithFinalPole) {
    Log::info("End-of-level: final pole collision, flag sequence starting");
    if (!collisionWithFinalPole.pole || !collisionWithFinalPole.pole->get<AABBComponent>()) {
        Log::error("End-of-level: final pole entity or AABB missing");
        return;
    }
    world->enableSystem(this);

    collisionWithFinalPole.player->get<PlayerComponent>()->sit = true;
    winner_ = collisionWithFinalPole.player;
    winner_->get<CommandComponent>()->enable = false;
    winner_->remove<GravityComponent>();
    // froze all the entities
    world->each<WalkComponent, KineticComponent>(
            [=](Entity* entity,
                ComponentHandle<WalkComponent> walk,
                ComponentHandle<KineticComponent> kineticEnt) {
                if (entity != winner_) {
                    entity->remove<WalkComponent>();
                    entity->remove<KineticComponent>();
                    entity->remove<AnimationComponent>();
                    entity->remove<TimerComponent>();
                }
            });
    world->each<CannonComponent>(
            [=](Entity* entity,
                ComponentHandle<CannonComponent> cannonComponent) {
                entity->assign<FrozenComponent>();
                entity->remove<TimerComponent>();
            });
    world->each<HorizontalGrowComponent>(
            [=](Entity* entity,
                ComponentHandle<HorizontalGrowComponent> horizGrowComponent) {
                entity->assign<FrozenComponent>();
            });

    winningFlag_ = world->findFirst<WinnerFlagComponent>();
    if (!winningFlag_) {
        Log::warn("End-of-level: WinnerFlagComponent entity not found");
    }
    finalPole_ = collisionWithFinalPole.pole;
    flagPoleBottom_ = collisionWithFinalPole.pole->get<AABBComponent>()->bottom();
    state_ = TAKING_FLAG_DOWN;
    world->emit<SoundEvent>(SoundEvent{SoundId::DOWN_THE_FLAG_POLE});
}
