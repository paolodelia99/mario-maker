//
// Created by paolo on 03/02/21.
//
#include "renderers/ObjectRenderer.h"
#include "Log.h"

ObjectRenderer::ObjectRenderer(const char *filepath) : Renderer(filepath) {
    texturePositions_.insert({FINAL_FLAG_POLE, Rectangle{770, 510, TILE_SIZE / 2, 152}});
    texturePositions_.insert({FINAL_FLAG, Rectangle{766, 485, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({BUBBLE, Rectangle{670, 517, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({PARACHUTE, Rectangle{580, 467, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({WINGS_DOWN, Rectangle{563, 467, TILE_SIZE /2, TILE_SIZE}});
    texturePositions_.insert({WINGS_UP, Rectangle{546, 467, TILE_SIZE /2, TILE_SIZE}});

    // Coin
    texturePositions_.insert({COIN_1, Rectangle{154, 1, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_2, Rectangle{171, 1, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_3, Rectangle{188, 1, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_4, Rectangle{205, 1, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_5, Rectangle{222, 1, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_6, Rectangle{239, 1, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_7, Rectangle{256, 1, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_8, Rectangle{273, 1, TILE_SIZE, TILE_SIZE}});

    // Coin 10
    texturePositions_.insert({COIN_10_1, Rectangle{1, 170, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_10_2, Rectangle{34, 170, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_10_3, Rectangle{67, 170, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_10_4, Rectangle{100, 170, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_10_5, Rectangle{133, 170, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_10_6, Rectangle{166, 170, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_10_7, Rectangle{199, 170, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_10_8, Rectangle{232, 170, TILE_SIZE * 2, TILE_SIZE * 2}});

    // Coin 30
    texturePositions_.insert({COIN_30_1, Rectangle{1, 203, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_30_2, Rectangle{34, 203, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_30_3, Rectangle{67, 203, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_30_4, Rectangle{100, 203, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_30_5, Rectangle{133, 203, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_30_6, Rectangle{166, 203, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_30_7, Rectangle{199, 203, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_30_8, Rectangle{232, 203, TILE_SIZE * 2, TILE_SIZE * 2}});

    // Coin 50
    texturePositions_.insert({COIN_50_1, Rectangle{1, 236, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_50_2, Rectangle{34, 236, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_50_3, Rectangle{67, 236, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_50_4, Rectangle{100, 236, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_50_5, Rectangle{133, 236, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_50_6, Rectangle{166, 236, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_50_7, Rectangle{199, 236, TILE_SIZE * 2, TILE_SIZE * 2}});
    texturePositions_.insert({COIN_50_8, Rectangle{232, 236, TILE_SIZE * 2, TILE_SIZE * 2}});

    extrasPositions_.insert({CASTLE_SMALL, Rectangle{0, 0, 80, 80}});
    extrasPositions_.insert({LIFT_3, Rectangle{0, 80, 48, 8}});
    extrasPositions_.insert({LIFT_4, Rectangle{0, 96, 64, 8}});

    loadAtlas();

    extrasAtlas_ = LoadTexture("../assets/tilesets/world1-objects.png");
    if (IsTextureValid(extrasAtlas_)) {
        SetTextureFilter(extrasAtlas_, TEXTURE_FILTER_POINT);
    } else {
        Log::warn("ObjectRenderer: extras atlas not loaded: ../assets/tilesets/world1-objects.png");
    }
}

ObjectRenderer::~ObjectRenderer() {
    if (IsTextureValid(extrasAtlas_)) {
        UnloadTexture(extrasAtlas_);
        extrasAtlas_ = {};
    }
}

void ObjectRenderer::render(ECS::World *world) {
    for (auto obj : world->each<ObjectComponent, AABBComponent, TextureComponent>()) {
        auto aabb = obj->get<AABBComponent>();
        auto textureComponent = obj->get<TextureComponent>();
        bool flipH = textureComponent->flipH;
        bool flipV = textureComponent->flipV;

        auto extrasIt = extrasPositions_.find(textureComponent->textureId_);
        if (extrasIt != extrasPositions_.end()) {
            if (IsTextureValid(extrasAtlas_)) {
                DrawTexturePro(extrasAtlas_, extrasIt->second, aabb->collisionBox_,
                               Vector2{0.0f, 0.0f}, 0.0f, WHITE);
            }
            continue;
        }

        Renderer::renderEntityTexture(textureComponent->textureId_, aabb->collisionBox_, flipH, flipV);
    }
}
