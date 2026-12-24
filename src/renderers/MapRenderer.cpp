//
// Created by paolo on 10/01/21.
//

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <Constants.h>
#include "renderers/MapRenderer.h"
#include "../include/Log.h"

MapRenderer::~MapRenderer() {
    unloadChunks(backgroundChunks_);
    unloadChunks(graphicsChunks_);
    map_.unloadTextures();
}

MapRenderer::MapRenderer(GameMap *map, const char* filepath)
:map_(*map), Renderer(filepath)
{
    texturePositions_.insert({QUESTION_BLOCK_1, Rectangle{368, 0, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({QUESTION_BLOCK_2, Rectangle{384, 0, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({QUESTION_BLOCK_3, Rectangle{400, 0, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({QUESTION_BLOCK_OFF, Rectangle{416, 0, TILE_SIZE, TILE_SIZE}});

    texturePositions_.insert({BRICK, Rectangle{32, 0, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({SQUARE_BRICK, Rectangle{0, 16, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({BRICK_DEBRIS_1, Rectangle{32, 0,
                                                                (int) (TILE_SIZE / 2),
                                                                (int) (TILE_SIZE / 2)}});
    texturePositions_.insert({BRICK_DEBRIS_2, Rectangle{40, 0,
                                                            (int) (TILE_SIZE / 2),
                                                            (int) (TILE_SIZE / 2)}});
    texturePositions_.insert({BRICK_DEBRIS_3, Rectangle{32, 8,
                                                            (int) (TILE_SIZE / 2),
                                                            (int) (TILE_SIZE / 2)}});
    texturePositions_.insert({BRICK_DEBRIS_4, Rectangle{40, 8,
                                                            (int) (TILE_SIZE / 2),
                                                            (int) (TILE_SIZE / 2)}});

    texturePositions_.insert({COIN_1, Rectangle{368, 16, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_2, Rectangle{384, 16, TILE_SIZE, TILE_SIZE}});
    texturePositions_.insert({COIN_3, Rectangle{400, 16, TILE_SIZE, TILE_SIZE}});

    texturePositions_.insert({BLACK_CANNON, Rectangle{144, 0, TILE_SIZE, TILE_SIZE * 2}});

    loadAtlas();
}

void MapRenderer::render(ECS::World* world, float delta) {
    (void) world;
    drawChunks(graphicsChunks_);
    renderOtherEntities(world, delta);
}

void MapRenderer::renderBackground(ECS::World* world) {
    (void) world;
    drawChunks(backgroundChunks_);
}

void MapRenderer::unloadChunks(std::vector<Chunk>& chunks) {
    for (const Chunk& chunk : chunks) {
        if (IsRenderTextureValid(chunk.target)) {
            UnloadRenderTexture(chunk.target);
        }
    }
    chunks.clear();
}

void MapRenderer::drawChunks(const std::vector<Chunk>& chunks) {
    for (const Chunk& chunk : chunks) {
        DrawTextureRec(chunk.target.texture,
                       Rectangle{0, 0, (float) chunk.target.texture.width, -(float) chunk.target.texture.height},
                       Vector2{(float) (chunk.tileX * GAME_TILE_SIZE), (float) (chunk.tileY * GAME_TILE_SIZE)},
                       WHITE);
    }
}

void MapRenderer::buildStaticCaches(ECS::World* world) {
    unloadChunks(backgroundChunks_);
    unloadChunks(graphicsChunks_);

    auto idsMapComponent = world->findFirst<IdsMapComponent>();
    if (!idsMapComponent) {
        Log::error("Static cache build failed: IdsMapComponent not found");
        throw std::runtime_error("MapRenderer: IdsMapComponent not found");
    }

    const int chunkCountX = (int) std::ceil((float) map_.getWidth() / CHUNK_TILES);
    const int chunkCountY = (int) std::ceil((float) map_.getHeight() / CHUNK_TILES);
    const int mapPxWidth = map_.getPixelWidth();
    const int mapPxHeight = map_.getPixelHeight();

    for (int cy = 0; cy < chunkCountY; ++cy) {
        for (int cx = 0; cx < chunkCountX; ++cx) {
            const int tileX = cx * CHUNK_TILES;
            const int tileY = cy * CHUNK_TILES;
            const int pixelWidth = std::min(CHUNK_TILES * GAME_TILE_SIZE, mapPxWidth - tileX * GAME_TILE_SIZE);
            const int pixelHeight = std::min(CHUNK_TILES * GAME_TILE_SIZE, mapPxHeight - tileY * GAME_TILE_SIZE);

            Chunk bg{};
            bg.tileX = tileX;
            bg.tileY = tileY;
            bg.target = LoadRenderTexture(pixelWidth, pixelHeight);
            if (!IsRenderTextureValid(bg.target)) {
                Log::error("Static cache build failed: background render texture %dx%d at (%d,%d) invalid",
                           pixelWidth, pixelHeight, tileX, tileY);
                unloadChunks(backgroundChunks_);
                unloadChunks(graphicsChunks_);
                throw std::runtime_error("MapRenderer: failed to create static map cache");
            }
            SetTextureFilter(bg.target.texture, TEXTURE_FILTER_POINT);
            backgroundChunks_.push_back(bg);

            Chunk gfx{};
            gfx.tileX = tileX;
            gfx.tileY = tileY;
            gfx.target = LoadRenderTexture(pixelWidth, pixelHeight);
            if (!IsRenderTextureValid(gfx.target)) {
                Log::error("Static cache build failed: graphics render texture %dx%d at (%d,%d) invalid",
                           pixelWidth, pixelHeight, tileX, tileY);
                unloadChunks(backgroundChunks_);
                unloadChunks(graphicsChunks_);
                throw std::runtime_error("MapRenderer: failed to create static map cache");
            }
            SetTextureFilter(gfx.target.texture, TEXTURE_FILTER_POINT);
            graphicsChunks_.push_back(gfx);
        }
    }

    auto idsMap = idsMapComponent->get<IdsMapComponent>();
    auto backgroundLayer = map_.getBackgroundLayer();
    auto graphicsLayer = map_.getGraphicsLayer();

    int bakedBackground = 0;
    int bakedGraphics = 0;
    int skippedDynamic = 0;
    int skippedInvalid = 0;

    for (const Chunk& chunk : backgroundChunks_) {
        BeginTextureMode(chunk.target);
        ClearBackground(BLANK);
        for (int i = chunk.tileX; i < std::min(chunk.tileX + CHUNK_TILES, map_.getWidth()); ++i) {
            for (int j = chunk.tileY; j < std::min(chunk.tileY + CHUNK_TILES, map_.getHeight()); ++j) {
                unsigned int id = backgroundLayer[i][j];
                if (id != 0) {
                    DrawTexture(map_.getTexture(id),
                                (i - chunk.tileX) * GAME_TILE_SIZE,
                                (j - chunk.tileY) * GAME_TILE_SIZE,
                                WHITE);
                    ++bakedBackground;
                }
            }
        }
        EndTextureMode();
    }

    for (const Chunk& chunk : graphicsChunks_) {
        BeginTextureMode(chunk.target);
        ClearBackground(BLANK);
        for (int i = chunk.tileX; i < std::min(chunk.tileX + CHUNK_TILES, map_.getWidth()); ++i) {
            for (int j = chunk.tileY; j < std::min(chunk.tileY + CHUNK_TILES, map_.getHeight()); ++j) {
                unsigned int id = graphicsLayer[i][j];
                if (id == 0) continue;

                int entId = idsMap->get(i, j);
                if (entId < 0) {
                    ++skippedInvalid;
                    continue;
                }

                auto ent = world->getById(entId);
                if (!ent) {
                    ++skippedInvalid;
                    continue;
                }
                if (!ent->has<AABBComponent, SolidComponent, TileComponent>()) {
                    ++skippedInvalid;
                    continue;
                }
                if (ent->has<TextureComponent>()) {
                    ++skippedDynamic;
                    continue;
                }

                DrawTexture(map_.getTexture(id),
                            (i - chunk.tileX) * GAME_TILE_SIZE,
                            (j - chunk.tileY) * GAME_TILE_SIZE,
                            WHITE);
                ++bakedGraphics;
            }
        }
        EndTextureMode();
    }

    Log::info("Static caches built: chunks=%d (%dx%d) backgroundTiles=%d staticGraphicsTiles=%d skippedDynamicTiles=%d skippedInvalidTiles=%d",
              chunkCountX * chunkCountY, chunkCountX, chunkCountY,
              bakedBackground, bakedGraphics, skippedDynamic, skippedInvalid);
}

void MapRenderer::renderTexture(TextureId textureId, int x, int y) {
    drawAtlasCell(textureId, (float) x, (float) y);
}

void MapRenderer::renderOtherEntities(ECS::World *pWorld, float d) {
    for (auto ent : pWorld->each<TextureComponent, TileComponent, AABBComponent>()) {
        auto aabb = ent->get<AABBComponent>();
        auto textureComponent = ent->get<TextureComponent>();
        auto kinetic = ent->get<KineticComponent>();

        if (kinetic) {
            Rectangle rect{
                    aabb->left() + textureComponent->offSetX - kinetic->speedX_ * d,
                    aabb->top() + textureComponent->offSetY - kinetic->speedY_ * d,
                    textureComponent->w > 0 ? textureComponent->w : aabb->collisionBox_.width,
                    textureComponent->h > 0 ? textureComponent->h : aabb->collisionBox_.height
            };

            Renderer::renderEntityTexture(
                    textureComponent->textureId_,
                    rect,
                    textureComponent->flipH,
                    textureComponent->flipV);
        } else {
            renderTexture(textureComponent->textureId_, (int) aabb->left(), (int) aabb->top());
        }
    }
}

