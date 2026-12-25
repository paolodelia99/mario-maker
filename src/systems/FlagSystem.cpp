//
// Created by paolo on 03/02/21.
//

#include "systems/FlagSystem.h"
#include "Log.h"

#include <algorithm>

void FlagSystem::unconfigure(World *world) {
    EntitySystem::unconfigure(world);

    world->unsubscribeAll(this);
}

void FlagSystem::tick(World *world, float delta) {
    EntitySystem::tick(world, delta);

    if (!active_ || !winner_) {
        return;
    }

    if (!winner_->has<AABBComponent>()) {
        active_ = false;
        state_ = DONE;
        return;
    }

    switch (state_) {
        case NONE:
            break;
        case TAKING_FLAG_DOWN: {
            auto winnerAABB = winner_->get<AABBComponent>();
            bool hasFlag = winningFlag_ && winningFlag_->has<AABBComponent>();
            if (hasFlag) {
                auto flagAABB = winningFlag_->get<AABBComponent>();
                if (flagAABB->bottom() < flagPoleBottom_) {
                    flagAABB->collisionBox_.y += std::min(1.0f, flagPoleBottom_ - flagAABB->bottom());
                }
            }
            if (winnerAABB->bottom() < flagPoleBottom_) {
                winnerAABB->collisionBox_.y += std::min(0.5f, flagPoleBottom_ - winnerAABB->bottom());
            }

            bool flagAtBottom = hasFlag
                    ? winningFlag_->get<AABBComponent>()->bottom() >= flagPoleBottom_ - 0.5f
                    : winnerAABB->bottom() >= flagPoleBottom_ - 0.5f;
            if (flagAtBottom) {
                if (!hasFlag) {
                    winnerAABB->setBottom(flagPoleBottom_);
                }
                state_ = GREETING;
                greetingTicks_ = 0;
                victoryAudioFinished_ = false;
                auto playerComponent = winner_->get<PlayerComponent>();
                playerComponent->sit = false;
                playerComponent->greet = true;
                if (!winner_->has<GravityComponent>()) {
                    winner_->assign<GravityComponent>();
                }
                if (winner_->has<KineticComponent>()) {
                    auto kinetic = winner_->get<KineticComponent>();
                    kinetic->speedX_ = 0.0f;
                    kinetic->speedY_ = 0.0f;
                    kinetic->accX_ = 0.0f;
                    kinetic->accY_ = 0.0f;
                }
                Log::info("End-of-level: flag lowered, victory pose");
                world->emit<SoundEvent>(SoundEvent{SoundId::STAGE_CLEAR});
            }
            break;
        }
        case GREETING: {
            auto playerComponent = winner_->get<PlayerComponent>();
            playerComponent->sit = false;
            playerComponent->greet = true;

            ++greetingTicks_;
            bool finished = victoryAudioFinished_;
            if (!finished && greetingTicks_ >= VICTORY_FALLBACK_TICKS) {
                Log::warn("End-of-level: victory song completion timed out after %d ticks",
                          greetingTicks_);
                finished = true;
            }
            if (finished) {
                playerComponent->greet = false;
                playerComponent->sit = false;
                state_ = WALKING_TO_CASTE;
                Log::info("End-of-level: victory pose complete, walking to castle");
            }
            break;
        }
        case WALKING_TO_CASTE: {
            auto winnerAABB = winner_->get<AABBComponent>();
            auto playerComponent = winner_->get<PlayerComponent>();
            playerComponent->sit = false;
            playerComponent->greet = false;
            if (!winner_->has<GravityComponent>()) {
                winner_->assign<GravityComponent>();
            }
            if (!winner_->has<KineticComponent>()) {
                winner_->assign<KineticComponent>();
            }
            auto kinetic = winner_->get<KineticComponent>();
            kinetic->accX_ = 0.0f;
            kinetic->speedX_ = 0.0f;

            winnerAABB->collisionBox_.x += 2.0f * static_cast<float>(dirToCastle_);

            bool arrived = (dirToCastle_ == 1 && winnerAABB->getCenterX() >= castleDoorX_) ||
                           (dirToCastle_ == -1 && winnerAABB->getCenterX() <= castleDoorX_);
            if (arrived) {
                winnerAABB->setCenterX(castleDoorX_);
                kinetic->accX_ = 0.0f;
                kinetic->speedX_ = 0.0f;
                playerComponent->sit = false;
                playerComponent->greet = false;
                state_ = DONE;
                active_ = false;
                Log::info("End-of-level: reached castle door");
                std::string nextMap;
                auto* mapProperties = world->findFirst<MapPropertiesComponent>();
                if (mapProperties) {
                    nextMap = mapProperties->get<MapPropertiesComponent>()->nextMap;
                }
                submitTransitionRequest(world, TransitionRequestComponent{nextMap, "", false});
                Log::info("End-of-level: flag sequence complete");
            }
            break;
        }
        case DONE:
            break;
    }
}

void FlagSystem::configure(World *world) {
    EntitySystem::configure(world);

    world->subscribe<CollisionWithFinalPoleEvent>(this);
    world->subscribe<SoundFinishedEvent>(this);
}

void FlagSystem::receive(World *world, const SoundFinishedEvent &soundFinished) {
    if (!active_ || state_ != GREETING || victoryAudioFinished_) {
        return;
    }
    if (soundFinished.soundId != SoundId::STAGE_CLEAR) {
        return;
    }
    victoryAudioFinished_ = true;
    Log::info("End-of-level: victory song finished");
}

void FlagSystem::receive(World *world, const CollisionWithFinalPoleEvent &collisionWithFinalPole) {
    if (active_) {
        return;
    }
    if (!collisionWithFinalPole.player || !collisionWithFinalPole.pole) {
        Log::error("End-of-level: final pole collision missing player or pole");
        return;
    }
    if (!collisionWithFinalPole.player->has<AABBComponent>() ||
        !collisionWithFinalPole.player->has<PlayerComponent>() ||
        !collisionWithFinalPole.player->has<CommandComponent>() ||
        !collisionWithFinalPole.pole->has<AABBComponent>()) {
        Log::error("End-of-level: final pole collision missing required components");
        return;
    }

    Log::info("End-of-level: final pole collision, flag sequence starting");

    auto poleAABB = collisionWithFinalPole.pole->get<AABBComponent>();
    winner_ = collisionWithFinalPole.player;
    finalPole_ = collisionWithFinalPole.pole;
    winningFlag_ = world->findFirst<WinnerFlagComponent>();
    if (!winningFlag_) {
        Log::warn("End-of-level: WinnerFlagComponent entity not found");
    }
    flagPoleBottom_ = poleAABB->bottom();
    state_ = TAKING_FLAG_DOWN;
    greetingTicks_ = 0;
    victoryAudioFinished_ = false;
    active_ = true;

    if (finalPole_->has<PoleComponent>() &&
        finalPole_->get<PoleComponent>()->poleDir == Object::PoleDir::LEFT) {
        dirToCastle_ = -1;
    } else {
        dirToCastle_ = 1;
    }

    bool castleFound = false;
    float bestEdge = 0.0f;
    float castleDoorX = 0.0f;
    for (Entity* entity : world->each<ObjectComponent, AABBComponent>()) {
        auto object = entity->get<ObjectComponent>();
        if (object->type != Object::CASTLE) {
            continue;
        }
        auto box = entity->get<AABBComponent>();
        if (dirToCastle_ == 1) {
            if (box->left() > poleAABB->left() && (!castleFound || box->left() < bestEdge)) {
                castleFound = true;
                bestEdge = box->left();
                castleDoorX = box->getCenterX();
            }
        } else {
            if (box->right() < poleAABB->left() && (!castleFound || box->right() > bestEdge)) {
                castleFound = true;
                bestEdge = box->right();
                castleDoorX = box->getCenterX();
            }
        }
    }
    if (castleFound) {
        castleDoorX_ = castleDoorX;
    } else {
        castleDoorX_ = dirToCastle_ == 1
                ? poleAABB->right() + 96.0f
                : poleAABB->left() - 96.0f;
    }

    finalPole_->remove<SolidComponent>();

    winner_->get<PlayerComponent>()->sit = true;
    winner_->get<PlayerComponent>()->greet = false;
    winner_->get<CommandComponent>()->enable = false;
    winner_->remove<GravityComponent>();
    if (winner_->has<KineticComponent>()) {
        auto kinetic = winner_->get<KineticComponent>();
        kinetic->speedX_ = 0.0f;
        kinetic->speedY_ = 0.0f;
        kinetic->accX_ = 0.0f;
        kinetic->accY_ = 0.0f;
    }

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

    world->emit<SoundEvent>(SoundEvent{SoundId::DOWN_THE_FLAG_POLE});
}
