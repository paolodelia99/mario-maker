//
// Created by paolo on 14/01/21.
//

#ifndef MARIO_MAKER_CAMERASYSTEM_H
#define MARIO_MAKER_CAMERASYSTEM_H

#include <raylib.h>
#include <math.h>
#include <vector>
#include "ECS.h"

using namespace ECS;

inline float clampCameraAxis(float target, float regionStart, float regionExtent,
                             float halfView, float mapSize) {
    if (regionExtent >= 2.0f * halfView) {
        const float lo = regionStart + halfView;
        const float hi = regionStart + regionExtent - halfView;
        if (target < lo) return lo;
        if (target > hi) return hi;
        return target;
    }
    if (regionStart <= 0.0f) {
        return halfView;
    }
    if (regionStart + regionExtent >= mapSize) {
        return mapSize - halfView;
    }
    return regionStart + regionExtent / 2.0f;
}

inline Vector2 clampCameraTarget(Vector2 target,
                                 const Rectangle& playerRect,
                                 const std::vector<Rectangle>& regions,
                                 float screenW,
                                 float screenH,
                                 float mapW,
                                 float mapH) {
    const float centerX = playerRect.x + playerRect.width / 2.0f;
    const float centerY = playerRect.y + playerRect.height / 2.0f;
    const float halfW = screenW / 2.0f;
    const float halfH = screenH / 2.0f;

    for (const Rectangle& region : regions) {
        if (centerX >= region.x && centerX < region.x + region.width &&
            centerY >= region.y && centerY < region.y + region.height) {
            target.x = clampCameraAxis(target.x, region.x, region.width, halfW, mapW);
            target.y = clampCameraAxis(target.y, region.y, region.height, halfH, mapH);
            return target;
        }
    }

    // Legacy fallback for maps without camera_regions (or a player outside them).
    if (target.x < halfW) target.x = halfW;
    else if (target.x > mapW - halfW) target.x = mapW - halfW;
    if (target.y < halfH) target.y = halfH;
    else if (target.y > mapH - halfH) target.y = mapH - halfH;
    return target;
}

class CameraSystem : public EntitySystem {
public:
    CameraSystem(int screenW, int screenH, int mapW, int mapH);

    void configure(World* world);

    void unconfigure(World* world);

    virtual ~CameraSystem();

    void tick(World* world, float delta);

private:

    void followLeadPlayer(World* world);

    bool checkIfDefreezeEntity(Vector2 playerPos, Vector2 entityPos);

private:
    CameraComponent* pCamera_;
    const int screenWidth_;
    const int screenHeight_;
    const int mapWidth_;
    const int mapHeight_;

    void defreezeCloseEnemies(World *world);
};

#endif //MARIO_MAKER_CAMERASYSTEM_H
