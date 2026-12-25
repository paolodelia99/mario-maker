//
// Created by paolo on 15/01/21.
//

#include <cmath>
#include <unordered_set>
#include "PhysicSystem.h"
#include "systems/PortalSystem.h"

namespace {

bool playerIsPipeInvincible(ECS::Entity* player) {
    if (!player || !player->has<PlayerComponent>()) return false;
    if (player->has<PortalTransitComponent>()) return true;
    return PortalSystem::isTriggeringPortal(player->getWorld(), player);
}

void breakBrick(ECS::World* world, ECS::Entity* brick) {
    auto aabb = brick->get<AABBComponent>();
    int x = (int) std::round(aabb->left() / GAME_TILE_SIZE);
    int y = (int) std::round(aabb->top() / GAME_TILE_SIZE);
    float left = aabb->left();
    float top = aabb->top();
    if (ECS::Entity* mapEntity = world->findFirst<IdsMapComponent, StaticEntitiesMapComponent>()) {
        mapEntity->get<IdsMapComponent>()->set(-1, x, y);
    }
    world->destroy(brick);
    world->emit<BreakEvent>({left, top});
}

bool breakBrickWithFireball(ECS::Entity* ent1, ECS::Entity* ent2) {
    if (!ent1 || !ent2 || ent1->isPendingDestroy() || ent2->isPendingDestroy()) return false;
    if (!ent1->has<FireBulletComponent>() || !ent2->has<BreakableComponent, AABBComponent>()) {
        return false;
    }
    ECS::World* world = ent1->getWorld();
    breakBrick(world, ent2);
    world->destroy(ent1);
    return true;
}

} // namespace

PhysicSystem::PhysicSystem() {

}

void PhysicSystem::tick(World *world, float delta) {
    EntitySystem::tick(world, delta);

    checkIfOutsideWorld(world);

    applyGravity(world);

    checkKineticKineticCollisions(world);

    checkKineticStaticCollisions(world);

    moveWalkComponents(world);

    handlingBouncingComponents(world);

    applyForces(world);
}

void PhysicSystem::unconfigure(World *world) {
    EntitySystem::unconfigure(world);
}

void PhysicSystem::configure(World *world) {
    EntitySystem::configure(world);
}

PhysicSystem::~PhysicSystem() {

}

void PhysicSystem::checkYCollision(Entity *ent1, Entity *ent2) {
    auto aabb = ent1->get<AABBComponent>();
    ComponentHandle<KineticComponent> kinetic = ent1->get<KineticComponent>();
    Rectangle objCollisionBox = ent2->get<AABBComponent>()->collisionBox_;
    Rectangle kineticEntityCollBox;
    float objectBottom = objCollisionBox.y + objCollisionBox.height;
    float objectYCenter = objCollisionBox.y + objCollisionBox.height / 2;
    if (kinetic) {
        kineticEntityCollBox = Rectangle{
                aabb->collisionBox_.x + kinetic->speedX_,
                aabb->collisionBox_.y + kinetic->speedY_,
                aabb->collisionBox_.width - TILE_ROUNDNESS / 2,
                aabb->collisionBox_.height + 1 };
    } else {
        kinetic = new KineticComponent();
        kineticEntityCollBox = Rectangle{
                aabb->collisionBox_.x,
                aabb->collisionBox_.y,
                aabb->collisionBox_.width - TILE_ROUNDNESS / 2,
                aabb->collisionBox_.height + 1 };
    }

    Rectangle collisionRect = GetCollisionRec(kineticEntityCollBox, objCollisionBox);

    if (collisionRect.height > 0.0f && breakBrickWithFireball(ent1, ent2)) {
        return;
    }

    // Check y collision
    if (collisionRect.height != 0 && collisionRect.height != aabb->collisionBox_.height) {
        if (validYCollision(ent1, ent2) && !checkCollisionWithObject(ent1, ent2)) {

            if (kineticEntityCollBox.y + kineticEntityCollBox.height >= objCollisionBox.y
                && kineticEntityCollBox.y + kineticEntityCollBox.height < objectYCenter) {
                // Bottom collision
                if (aabb->bottom() + kinetic->speedY_ >= objCollisionBox.y) {
                    aabb->setBottom(objCollisionBox.y);
                    kinetic->accY_ = std::min(0.0f, kinetic->accY_);
                    kinetic->speedY_ = std::min(0.0f, kinetic->speedY_);
                    ent2->assign<TopCollisionComponent>();
                    ent1->assign<BottomCollisionComponent>();
                }
            } else if (kineticEntityCollBox.y <= objectBottom
                       && kineticEntityCollBox.y > objectYCenter) {
                // Top collision
                if (aabb->top() + kinetic->speedY_ <= objCollisionBox.y + objCollisionBox.height) {
                    aabb->setTop(objCollisionBox.y + objCollisionBox.height);
                    kinetic->accY_ = std::max(0.0f, kinetic->accY_);
                    kinetic->speedY_ = std::max(0.0f, kinetic->speedY_);
                    ent2->assign<BottomCollisionComponent>();
                    ent1->assign<TopCollisionComponent>();
                    checkIfBreakComponent(ent1, ent2);
                }
            }
            checkCollisionWithCollectible(ent1, ent2);
            checkYEnemyCollision(ent1, ent2);
        }
    }
}

void PhysicSystem::checkXCollision(Entity *ent1, Entity *ent2) {
    auto aabb = ent1->get<AABBComponent>();
    ComponentHandle<KineticComponent> kinetic = ent1->get<KineticComponent>();
    Rectangle objCollisionBox = ent2->get<AABBComponent>()->collisionBox_;
    float objectRight = objCollisionBox.x + objCollisionBox.width;
    float objectXCenter = objCollisionBox.x + objCollisionBox.width / 2;
    Rectangle kineticEntityCollBox;

    if (kinetic) {
        kineticEntityCollBox = Rectangle{
                aabb->left() + kinetic->speedX_,
                aabb->top() + kinetic->speedY_ + 2,
                aabb->collisionBox_.width,
                aabb->collisionBox_.height - 4 };
    } else {
        kinetic = new KineticComponent();
        kineticEntityCollBox = Rectangle{
                aabb->left(),
                aabb->top() + 2,
                aabb->collisionBox_.width,
                aabb->collisionBox_.height - 4 };
    }

    Rectangle collisionRect = GetCollisionRec(kineticEntityCollBox, objCollisionBox);

    if (collisionRect.width > 0.0f && breakBrickWithFireball(ent1, ent2)) {
        return;
    }

    if (collisionRect.width != 0 && collisionRect.width != aabb->collisionBox_.width) {
        if (validXCollision(ent1, ent2) && !checkCollisionWithObject(ent1, ent2)) {
            if (kineticEntityCollBox.x <= objectRight && kineticEntityCollBox.x > objectXCenter) {
                // Left Collision
                if (kineticEntityCollBox.x < objectRight) {
                    aabb->collisionBox_.x += std::min(.5f, objectRight - aabb->left());
                } else {
                    aabb->setLeft(objectRight);
                }

                if (!ent2->has<PlayerComponent>()) {
                    kinetic->accX_ = std::max(0.0f, kinetic->accX_);
                    kinetic->speedX_ = std::max(0.0f, kinetic->speedX_);
                } else {
                    auto kineticEnt2 = ent2->get<KineticComponent>();
                    float acc =  kinetic->accX_ / 2;
                    float speed = kinetic->speedX_ * 0.85f;
                    kinetic->accX_ = acc;
                    kineticEnt2->accX_ = acc;
                    kinetic->speedX_ = speed;
                    kineticEnt2->speedX_ = speed;
                }
                ent2->assign<RightCollisionComponent>();
                ent1->assign<LeftCollisionComponent>();
            } else if (kineticEntityCollBox.x + kineticEntityCollBox.width >= objCollisionBox.x
                       && kineticEntityCollBox.x + kineticEntityCollBox.width < objectXCenter) {
                // Right collision
                if (kineticEntityCollBox.x + kineticEntityCollBox.width > objCollisionBox.x) {
                    aabb->collisionBox_.x -= std::min(.5f, aabb->right() - objCollisionBox.x);
                } else {
                    aabb->setRight(objCollisionBox.x);
                }

                if (!ent2->has<PlayerComponent>()) {
                    kinetic->accX_ = std::min(0.0f, kinetic->accX_);
                    kinetic->speedX_ = std::min(0.0f, kinetic->speedX_);
                } else {
                    auto kineticEnt2 = ent2->get<KineticComponent>();
                    float acc =  kinetic->accX_ / 2;
                    float speed = kinetic->speedX_ * 0.85f;
                    kinetic->accX_ = acc;
                    kineticEnt2->accX_ = acc;
                    kinetic->speedX_ = speed;
                    kineticEnt2->speedX_ = speed;
                }

                ent2->assign<LeftCollisionComponent>();
                ent1->assign<RightCollisionComponent>();
            }
            checkCollisionWithSolidObject(ent1, ent2);
            checkXEnemyCollision(ent1, ent2);
            checkCollisionWithCollectible(ent1, ent2);
        }
    }
}

void PhysicSystem::moveWalkComponents(World *world) {
    world->each<WalkComponent, AABBComponent, KineticComponent>([&](
                    Entity* entity,
                    ComponentHandle<WalkComponent> walkComponent,
                    ComponentHandle<AABBComponent> aabb,
                    ComponentHandle<KineticComponent> kinetic) {

        if (entity->has<LeftCollisionComponent>()) {
            walkComponent->speed = std::abs(walkComponent->speed);
            if (entity->has<TextureComponent, EnemyComponent>()) {
                entity->get<TextureComponent>()->flipH = true;
            }
        } else if (entity->has<RightCollisionComponent>()) {
            walkComponent->speed = -std::abs(walkComponent->speed);
            if (entity->has<TextureComponent, EnemyComponent>()) {
                entity->get<TextureComponent>()->flipH = false;
            }
        }

        kinetic->speedX_ = walkComponent->speed;
    });
}

void PhysicSystem::checkKineticStaticCollisions(World *world) {
    auto objMapEntity = world->findFirst<IdsMapComponent, StaticEntitiesMapComponent>();
    if (objMapEntity) {
        ComponentHandle<IdsMapComponent> map = objMapEntity->get<IdsMapComponent>();

        for (auto ent : world->each<KineticComponent, AABBComponent, SolidComponent>())
        {
            ComponentHandle<AABBComponent> aabb = ent->get<AABBComponent>();
            std::unordered_set<int> neighbors = getNeighborIds(map, aabb);

            for (auto id : neighbors) {
                if (id == ent->getEntityId()) continue;
                if (id == -1) continue;

                auto object = world->getById(id);
                if (!object) continue;
                if (!object->has<AABBComponent, SolidComponent, TileComponent>()) continue;

                checkYCollision(ent, object);
                if (ent->isPendingDestroy()) break;

                checkXCollision(ent, object);
                if (ent->isPendingDestroy()) break;
            }
        }
    } else {
        throw std::invalid_argument("There isn't any kineticMapEntity!");
    }

    // Check collision with objects
    for (auto entity : world->each<AABBComponent, PlayerComponent, KineticComponent, SolidComponent>()) {
        for (auto obj : world->each<ObjectComponent, AABBComponent, SolidComponent, TextureComponent>()) {
            checkXCollision(entity, obj);

            checkYCollision(entity, obj);
        }
    }
}

void PhysicSystem::applyForces(World *world) {
    for (auto ent : world->each<AABBComponent, KineticComponent>())
    {
        if (ent->has<FrozenComponent>()) continue;
        auto aabb = ent->get<AABBComponent>();
        auto kinetic = ent->get<KineticComponent>();

        aabb->collisionBox_.x += kinetic->speedX_;
        aabb->collisionBox_.y += kinetic->speedY_;
        kinetic->speedX_ += kinetic->accX_;
        kinetic->speedY_ += kinetic->accY_;

        if (std::abs(kinetic->speedY_) < MARIO_ACCELERATION_X) kinetic->speedY_ = 0;
        if (std::abs(kinetic->speedX_) < MARIO_ACCELERATION_X) kinetic->speedX_ = 0;
        kinetic->speedY_ *= FRICTION;
        kinetic->speedX_ *= FRICTION;

        if (kinetic->speedY_ > MAX_SPEED_Y) kinetic->speedY_ = MAX_SPEED_Y;
        if (kinetic->speedX_ > MAX_SPEED_X) kinetic->speedX_ = MAX_SPEED_X;

        if (kinetic->speedY_ < -MAX_SPEED_Y) kinetic->speedY_ = -MAX_SPEED_Y;
        if (kinetic->speedX_ < -MAX_SPEED_X) kinetic->speedX_ = -MAX_SPEED_X;
    }
}

void PhysicSystem::checkKineticKineticCollisions(World* world) {
    auto kineticMapEntities = world->findFirst<SpacialHashMapComponent, KineticEntitiesMapComponent>();
    if (kineticMapEntities) {
        ComponentHandle<SpacialHashMapComponent> map = kineticMapEntities->get<SpacialHashMapComponent>();

        for (auto ent : world->each<KineticComponent, AABBComponent, SolidComponent>())
        {
            if (ent->has<FrozenComponent>()) continue;
            ComponentHandle<AABBComponent> aabb = ent->get<AABBComponent>();
            std::vector<std::unordered_set<int>> neighbors = getNeighborIds(map, aabb);

            for (const auto& cell : neighbors) {
                if(cell.find(-1) != cell.end()) {
                    continue;
                } else {
                    for (auto id : cell) {
                        if (id == ent->getEntityId()) continue;
                        if (id == -1) break;

                        auto object = world->getById(id);
                        if (!object) continue;
                        if (!object->has<AABBComponent, SolidComponent, KineticComponent>()) continue;

                        checkYCollision(ent, object);

                        checkXCollision(ent, object);
                    }
                }
            }
        }
    } else {
        throw std::invalid_argument("There isn't any KineticMapEntity!");
    }
}

void PhysicSystem::applyGravity(World* world) {
    for (auto ent : world->each<GravityComponent, KineticComponent>())
    {
        ent->get<KineticComponent>()->accY_ += GRAVITY;
    }

    for (auto parachute : world->each<ParachuteComponent>()) {
        auto ent = parachute->get<ParachuteComponent>()->associatedEntity;

        ent->get<KineticComponent>()->accY_ /= 2.75f;
    }
}

std::unordered_set<int> PhysicSystem::getNeighborIds(ComponentHandle<IdsMapComponent> map, ComponentHandle<AABBComponent> aabb) {
    int height = (int) std::round(aabb->collisionBox_.height / GAME_TILE_SIZE);
    int width = (int) std::round(aabb->collisionBox_.width / GAME_TILE_SIZE);
    std::unordered_set<int> neighbors;
    int x = (int) std::round(aabb->left() / GAME_TILE_SIZE);
    int y = (int) std::round(aabb->top() / GAME_TILE_SIZE);

    //todo change this hardcoded stuff
    if (height == 1 && width == 1) {
        // Center-based cell (16px bodies such as fireballs are not tile aligned) and
        // include the body's own cell so overlap with a solid tile in the center cell
        // is never skipped.
        x = (int) std::floor((aabb->left() + aabb->collisionBox_.width / 2.0f) / GAME_TILE_SIZE);
        y = (int) std::floor((aabb->top() + aabb->collisionBox_.height / 2.0f) / GAME_TILE_SIZE);
        neighbors = {
                map->get(x, y),
                map->get(x + 1, y),
                map->get(x - 1, y),
                map->get(x, y + 1),
                map->get(x, y - 1),
                map->get(x + 1, y + 1),
                map->get(x + 1, y - 1),
                map->get(x - 1, y + 1),
                map->get(x - 1, y - 1)
        };
    } else if (height == 2 && width == 1) {
        neighbors = {
                map->get(x - 1, y - 1),
                map->get(x, y - 1),
                map->get(x + 1, y - 1),
                map->get(x - 1, y),
                map->get(x + 1, y),
                map->get(x - 1, y + 1),
                map->get(x + 1, y + 1),
                map->get(x - 1, y + 2),
                map->get(x, y + 2),
                map->get(x + 1, y +2)
        };
    } else if (height == 2 && width == 2) {
        neighbors = {
                map->get(x - 1, y - 1),
                map->get(x, y - 1),
                map->get(x + 1, y - 1),
                map->get(x + 2, y - 1),
                map->get(x - 1, y),
                map->get(x + 2, y),
                map->get(x - 1, y + 1),
                map->get(x + 2, y + 1),
                map->get(x - 1, y + 2),
                map->get(x, y + 2),
                map->get(x + 1, y + 2),
                map->get(x + 2, y + 2),
        };
    }

    return neighbors;
}

std::vector<std::unordered_set<int>> PhysicSystem::getNeighborIds(ComponentHandle<SpacialHashMapComponent> map, ComponentHandle<AABBComponent> aabb) {
    int height = (int) std::round(aabb->collisionBox_.height / 32);
    int width = (int) std::round(aabb->collisionBox_.width / 32);
    std::vector<std::unordered_set<int>> neighbors;
    int x = (int) std::round(aabb->left() / 32);
    int y = (int) std::round(aabb->top() / 32);

    //todo change this hardcoded stuff
    if (height == 1 && width == 1) {
        x = (int) std::floor((aabb->left() + aabb->collisionBox_.width / 2.0f) / 32.0f);
        y = (int) std::floor((aabb->top() + aabb->collisionBox_.height / 2.0f) / 32.0f);
        neighbors = {
                map->get(x, y),
                map->get(x + 1, y),
                map->get(x - 1, y),
                map->get(x, y + 1),
                map->get(x, y - 1),
                map->get(x + 1, y + 1),
                map->get(x + 1, y - 1),
                map->get(x - 1, y + 1),
                map->get(x - 1, y - 1)
        };
    } else if (height == 2 && width == 1) {
        neighbors = {
                map->get(x - 1, y - 1),
                map->get(x, y - 1),
                map->get(x + 1, y - 1),
                map->get(x - 1, y),
                map->get(x + 1, y),
                map->get(x - 1, y + 1),
                map->get(x + 1, y + 1),
                map->get(x - 1, y + 2),
                map->get(x, y + 2),
                map->get(x + 1, y +2)
        };
    } else if (height == 2 && width == 2) {
        neighbors = {
                map->get(x - 1, y - 1),
                map->get(x, y - 1),
                map->get(x + 1, y - 1),
                map->get(x + 2, y - 1),
                map->get(x - 1, y),
                map->get(x + 2, y),
                map->get(x - 1, y + 1),
                map->get(x + 2, y + 1),
                map->get(x - 1, y + 2),
                map->get(x, y + 2),
                map->get(x + 1, y + 2),
                map->get(x + 2, y + 2),
        };
    }

    return neighbors;
}

void PhysicSystem::checkIfOutsideWorld(World *world) {
    ECS::Entity* staticMapEntity = world->findFirst<IdsMapComponent, StaticEntitiesMapComponent>();
    if (!staticMapEntity) {
        throw std::invalid_argument("There isn't any staticMapEntity!");
    }
    ComponentHandle<IdsMapComponent> objMap = staticMapEntity->get<IdsMapComponent>();

    world->each<AABBComponent>([&](
            Entity* entity,
            ComponentHandle<AABBComponent> aabb) {
       if (entity->has<PlayerComponent>()) return;
       if ((aabb->right() < 0 || aabb->left() > static_cast<float> (objMap->width_ * GAME_TILE_SIZE))
            || (aabb->top() > objMap->height_ * GAME_TILE_SIZE)) {
           world->destroy(entity);
       }
    });
}

void PhysicSystem::checkIfBreakComponent(Entity *ent1, Entity *ent2) {
    if (ent1->has<PlayerComponent>() && ent2->has<BreakableComponent, AABBComponent>()) {
        if (ent1->has<SuperComponent>() || ent1->has<SuperFlameComponent>() || ent1->has<MegaComponent>()) {
            breakBrick(ent1->getWorld(), ent2);
        }
    }
}

void PhysicSystem::checkXEnemyCollision(Entity *ent1, Entity *ent2) {
    World* world = ent1->getWorld();

    if (ent1->has<PlayerComponent>() && ent2->has<EnemyComponent>()) {
        if (!playerIsPipeInvincible(ent1) && !ent1->has<FrozenComponent>()) {
            world->emit<EnemyCollisionEvent>(EnemyCollisionEvent{ent1, ent2});
        }
    } else if (ent1->has<EnemyComponent>() && ent2->has<PlayerComponent>()) {
        if (!playerIsPipeInvincible(ent2) && !ent2->has<FrozenComponent>()) {
            world->emit<EnemyCollisionEvent>(EnemyCollisionEvent{ent2, ent1});
        }
    } else if (ent1->has<FireBulletComponent>() && ent2->has<EnemyComponent>()) {
        world->emit<KillEnemyEvent>(KillEnemyEvent(ent2, true));
    } else if (ent2->has<FireBulletComponent>() && ent1->has<EnemyComponent>()) {
        world->emit<KillEnemyEvent>(KillEnemyEvent(ent1, true));
    } else if (ent1->has<EnemyComponent>() && ent2->has<EnemyComponent>()) {
        Enemy::Type enemy1 = ent1->get<EnemyComponent>()->type_;
        Enemy::Type enemy2 = ent2->get<EnemyComponent>()->type_;

        if ((enemy1 == Enemy::RED_TURTLE_SHELL || enemy1 == Enemy::GREEN_TURTLE_SHELL) &&
                (enemy2 != Enemy::RED_TURTLE_SHELL && enemy2 != Enemy::GREEN_TURTLE_SHELL)) {
            ent1->remove<LeftCollisionComponent>();
            ent1->remove<RightCollisionComponent>();
            world->emit<KillEnemyEvent>(KillEnemyEvent(ent2, true));
        } else if ((enemy1 != Enemy::RED_TURTLE_SHELL && enemy1 != Enemy::GREEN_TURTLE_SHELL) &&
                   (enemy2 == Enemy::RED_TURTLE_SHELL || enemy2 == Enemy::GREEN_TURTLE_SHELL)) {
            ent2->remove<LeftCollisionComponent>();
            ent2->remove<RightCollisionComponent>();
            world->emit<KillEnemyEvent>(KillEnemyEvent(ent1, true));
        }
    }
}

void PhysicSystem::handlingBouncingComponents(World *world) {

    world->each<BouncingComponent, AABBComponent, KineticComponent>([&](
            Entity* entity,
            ComponentHandle<BouncingComponent> bouncingComponent,
            ComponentHandle<AABBComponent> aabb,
            ComponentHandle<KineticComponent> kinetic
            ) {
        if (entity->has<BottomCollisionComponent>()) {
            kinetic->accY_ = -0.85f;
            entity->remove<BottomCollisionComponent>();
        }

        if(entity->has<LeftCollisionComponent>() ||
                entity->has<RightCollisionComponent>()) {
            world->destroy(entity);
        }
    });
}

bool PhysicSystem::validXCollision(Entity *ent1, Entity *ent2) {
    if ((ent1->has<PlayerComponent>() && ent2->has<FireBulletComponent>())
        || (ent1->has<FireBulletComponent>() && ent2->has<PlayerComponent>())) {
        return false;
    } else if ((ent1->has<EnemyComponent>()
                && ent1->get<EnemyComponent>()->type_ == Enemy::PIRANHA_PLANT
                && ent2->has<PipeComponent>()) ||
               (ent2->has<EnemyComponent>()
                && ent2->get<EnemyComponent>()->type_ == Enemy::PIRANHA_PLANT
                && ent1->has<PipeComponent>())) {
        return false;
    } else if (ent2->has<EnemyComponent>() && ent2->get<EnemyComponent>()->type_ == Enemy::Type::BULLET_BILL) {
        if (ent1->has<EnemyComponent>() || ent1->has<TileComponent>() || ent1->has<ObjectComponent>()) return false;
    } else if (ent1->has<EnemyComponent>() && ent1->get<EnemyComponent>()->type_ == Enemy::Type::BULLET_BILL) {
        if (ent2->has<EnemyComponent>() || ent2->has<TileComponent>() || ent2->has<ObjectComponent>()) return false;
    }

    return true;
}

bool PhysicSystem::validYCollision(Entity *ent1, Entity *ent2) {
    if ((ent1->has<PlayerComponent>() && ent2->has<FireBulletComponent>())
        || (ent1->has<FireBulletComponent>() && ent2->has<PlayerComponent>())) {
        return false;
    } else if ((ent1->has<EnemyComponent>()
                    && ent1->get<EnemyComponent>()->type_ == Enemy::PIRANHA_PLANT
                    && ent2->has<PipeComponent>()) ||
                    (ent2->has<EnemyComponent>()
                    && ent2->get<EnemyComponent>()->type_ == Enemy::PIRANHA_PLANT
                    && ent1->has<PipeComponent>())) {
        return false;
    } else if (ent2->has<EnemyComponent>() && ent2->get<EnemyComponent>()->type_ == Enemy::Type::BULLET_BILL) {
        if (ent1->has<EnemyComponent>() || ent1->has<TileComponent>() || ent1->has<ObjectComponent>()) return false;
    } else if (ent1->has<EnemyComponent>() && ent1->get<EnemyComponent>()->type_ == Enemy::Type::BULLET_BILL) {
        if (ent2->has<EnemyComponent>() || ent2->has<TileComponent>() || ent2->has<ObjectComponent>()) return false;
    }

    return true;
}

void PhysicSystem::checkCollisionWithSolidObject(Entity *ent1, Entity *ent2) {
    World* world = ent1->getWorld();

    if (ent1->has<PlayerComponent>()
        && ent2->has<ObjectComponent, SolidComponent>()
        && ent2->get<ObjectComponent>()->type == Object::Type::FINAL_FLAG_POLE) {
        auto poleAABB = ent2->get<AABBComponent>()->bottom();
        world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(ent1, ent2));
    } else if (ent2->has<PlayerComponent>()
               && ent1->has<ObjectComponent, SolidComponent>()
               && ent1->get<ObjectComponent>()->type == Object::Type::FINAL_FLAG_POLE) {
        auto poleAABB = ent1->get<AABBComponent>()->bottom();
        world->emit<CollisionWithFinalPoleEvent>(CollisionWithFinalPoleEvent(ent2, ent1));
    }
}

bool PhysicSystem::checkCollisionWithObject(Entity *ent1, Entity *ent2) {
    World* world = ent1->getWorld();
    Entity* player;
    Entity* object;

    if (ent1->has<PlayerComponent>() && ent2->has<ObjectComponent>()) {
        player = ent1;
        object = ent2;
    } else if (ent2->has<PlayerComponent>() && ent1->has<ObjectComponent>()) {
        player = ent2;
        object = ent1;
    } else {
        player = NULL;
        object = NULL;
    }

    if (player && object) {
        auto objType = object->get<ObjectComponent>()->type;

        switch (objType) {
            case Object::FINAL_FLAG_POLE:
            case Object::MOVING_PLATFORM:
                return false;
            case Object::COIN:
            case Object::COIN_10:
            case Object::COIN_30:
            case Object::COIN_50:
                world->emit<CollisionWithCoinEvent>(CollisionWithCoinEvent(player, object));
                world->emit<SoundEvent>(SoundId::COIN);
                break;
            default:
                break;
        }
        return true;
    }
    return false;
}

void PhysicSystem::checkCollisionWithCollectible(Entity *ent1, Entity *ent2) {
    World* world = ent1->getWorld();

    if (ent2->has<CollectibleComponent>() && ent1->has<PlayerComponent>()) {
        world->emit<PLayerCollectableCollisionEvent>(PLayerCollectableCollisionEvent(ent2, ent1));
    } else if (ent1->has<CollectibleComponent>() && ent2->has<PlayerComponent>()) {
        world->emit<PLayerCollectableCollisionEvent>(PLayerCollectableCollisionEvent(ent1, ent2));
    } else if (ent2->has<CollectibleComponent>() && ent1->has<EnemyComponent>()) {
        world->emit<EnemyCollectableCollisionEvent>(EnemyCollectableCollisionEvent(ent2, ent1));
    } else if (ent1->has<CollectibleComponent>() && ent2->has<EnemyComponent>()) {
        world->emit<EnemyCollectableCollisionEvent>(EnemyCollectableCollisionEvent(ent1, ent2
        ));
    }
}

void jumpOverEnemy(Entity* player, Entity* enemy) {
    World* world = player->getWorld();
    Enemy::Type type = enemy->get<EnemyComponent>()->type_;

    if (type != Enemy::Type::PIRANHA_PLANT
        && type != Enemy::Type::THWOMP_V) {
        world->emit<KillEnemyEvent>(KillEnemyEvent(enemy));
        // Make the player bounce
        if (player->has<PlayerComponent>()) {
            auto playerKinetic = player->get<KineticComponent>();
            playerKinetic->accY_ = -0.8f;
            playerKinetic->speedY_ = -MARIO_BOUNCE;
            world->emit<SoundEvent>(SoundEvent{SoundId::STOMP});
        }
    } else {
        EnemyCollisionEvent event{player, enemy};
        if (!player->has<FrozenComponent>()) world->emit<EnemyCollisionEvent>(event);
    }
}

void enemyOverPlayer(Entity* player, Entity* enemy) {
    World* world = player->getWorld();

    EnemyCollisionEvent event{player, enemy};
    if (!player->has<FrozenComponent>()) world->emit<EnemyCollisionEvent>(event);
}

void PhysicSystem::checkYEnemyCollision(Entity *ent1, Entity *ent2) {
    World* world = ent1->getWorld();

    if (ent1->has<PlayerComponent>() && ent2->has<EnemyComponent>() && playerIsPipeInvincible(ent1)) {
        return;
    }
    if (ent2->has<PlayerComponent>() && ent1->has<EnemyComponent>() && playerIsPipeInvincible(ent2)) {
        return;
    }

    if (ent1->has<PlayerComponent>() && ent2->has<EnemyComponent>()) {
        if (ent1->has<TopCollisionComponent>() && ent2->has<BottomCollisionComponent>()) {
            enemyOverPlayer(ent1, ent2);
        } else if (ent1->has<BottomCollisionComponent>() && ent2->has<TopCollisionComponent>()) {
            jumpOverEnemy(ent1, ent2);
        }
    } else if (ent2->has<PlayerComponent>() && ent1->has<EnemyComponent>()) {
        if (ent1->has<TopCollisionComponent>() && ent2->has<BottomCollisionComponent>()) {
            jumpOverEnemy(ent2, ent1);
        } else if (ent1->has<BottomCollisionComponent>() && ent2->has<TopCollisionComponent>()) {
            enemyOverPlayer(ent2, ent1);
        }
    } else if (ent1->has<EnemyComponent>() && ent1->get<EnemyComponent>()->type_ == Enemy::THWOMP_V
                && ent2->has<EnemyComponent>()) {
        jumpOverEnemy(ent1, ent2);
    } else if (ent2->has<EnemyComponent>() && ent2->get<EnemyComponent>()->type_ == Enemy::THWOMP_V
               && ent1->has<EnemyComponent>()) {
        jumpOverEnemy(ent1, ent2);
    } else if (ent1->has<FireBulletComponent>() && ent2->has<EnemyComponent>()) {
        if (ent1->has<TopCollisionComponent>() && ent2->has<BottomCollisionComponent>()) {

        } else if (ent1->has<BottomCollisionComponent>() && ent2->has<TopCollisionComponent>()) {
            world->emit<KillEnemyEvent>(KillEnemyEvent(ent2, true));
        }
    } else if (ent1->has<EnemyComponent>() && ent2->has<FireBulletComponent>()) {
        if (ent1->has<TopCollisionComponent>() && ent2->has<BottomCollisionComponent>()) {
            world->emit<KillEnemyEvent>(KillEnemyEvent(ent1, true));
        } else if (ent1->has<BottomCollisionComponent>() && ent2->has<TopCollisionComponent>()) {

        }
    }
}
