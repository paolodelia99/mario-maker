//
// Created by paolo on 10/01/21.
//

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <Constants.h>
#include <Components.h>
#include "renderers/MapRenderer.h"
#include "../include/Log.h"

namespace {

Rectangle cameraViewRect(ECS::World* world) {
    if (!world) return Rectangle{0.0f, 0.0f, 0.0f, 0.0f};
    auto* cameraEntity = world->findFirst<CameraComponent>();
    if (!cameraEntity) return Rectangle{0.0f, 0.0f, 0.0f, 0.0f};
    auto camera = cameraEntity->get<CameraComponent>();
    const float zoom = camera->camera.zoom > 0.0f ? camera->camera.zoom : 1.0f;
    const float halfWidth = camera->camera.offset.x / zoom;
    const float halfHeight = camera->camera.offset.y / zoom;
    return Rectangle{camera->camera.target.x - halfWidth,
                     camera->camera.target.y - halfHeight,
                     halfWidth * 2.0f,
                     halfHeight * 2.0f};
}

} // namespace

MapRenderer::~MapRenderer() {
    unloadChunks(backgroundChunks_);
    unloadChunks(graphicsChunks_);
}

MapRenderer::MapRenderer(GameMap *map, const char* filepath)
:map_(map), Renderer(filepath)
{
    if (map_ == nullptr) {
        Log::error("MapRenderer: null GameMap");
        throw std::invalid_argument("MapRenderer: null GameMap");
    }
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
    drawChunks(graphicsChunks_, world, lastDrawnGraphicsChunks_);
    renderOtherEntities(world, delta);
}

void MapRenderer::renderBackground(ECS::World* world) {
    drawChunks(backgroundChunks_, world, lastDrawnBackgroundChunks_);
}

void MapRenderer::unloadChunks(std::vector<Chunk>& chunks) {
    for (const Chunk& chunk : chunks) {
        if (IsRenderTextureValid(chunk.target)) {
            UnloadRenderTexture(chunk.target);
        }
    }
    chunks.clear();
}

void MapRenderer::drawChunks(const std::vector<Chunk>& chunks, ECS::World* world, size_t& drawnCount) {
    drawnCount = 0;
    const Rectangle view = cameraViewRect(world);
    const bool hasView = view.width > 0.0f && view.height > 0.0f;
    for (const Chunk& chunk : chunks) {
        if (hasView) {
            const Rectangle bounds{
                    static_cast<float>(chunk.tileX * GAME_TILE_SIZE),
                    static_cast<float>(chunk.tileY * GAME_TILE_SIZE),
                    static_cast<float>(chunk.target.texture.width),
                    static_cast<float>(chunk.target.texture.height)};
            if (!CheckCollisionRecs(bounds, view)) continue;
        }
        DrawTextureRec(chunk.target.texture,
                       Rectangle{0, 0, (float) chunk.target.texture.width, -(float) chunk.target.texture.height},
                       Vector2{(float) (chunk.tileX * GAME_TILE_SIZE), (float) (chunk.tileY * GAME_TILE_SIZE)},
                       WHITE);
        ++drawnCount;
    }
}

void MapRenderer::buildStaticCaches(ECS::World* world) {
    // 1. Drop any previous cache so rebuilds never leak GPU targets.
    unloadChunks(backgroundChunks_);
    unloadChunks(graphicsChunks_);

    // 2. The static-graphics pass needs the ids map from Game::initIdsMap().
    auto idsMapComponent = world->findFirst<IdsMapComponent>();
    if (!idsMapComponent) {
        Log::error("Static cache build failed: IdsMapComponent not found");
        throw std::runtime_error("MapRenderer: IdsMapComponent not found");
    }

    // 3. Chunk grid: 32x32 tiles per chunk, rounded up; edge chunks clip to
    //    the map's pixel size so they carry no unused padding.
    const int chunkCountX = (int) std::ceil((float) map_->getWidth() / CHUNK_TILES);
    const int chunkCountY = (int) std::ceil((float) map_->getHeight() / CHUNK_TILES);
    const int mapPxWidth = map_->getPixelWidth();
    const int mapPxHeight = map_->getPixelHeight();

    // Allocate both layer targets together; on any invalid target, unload the
    // partial set before throwing so no render texture is leaked.
    for (int cy = 0; cy < chunkCountY; ++cy) {
        for (int cx = 0; cx < chunkCountX; ++cx) {
            const int tileX = cx * CHUNK_TILES;
            const int tileY = cy * CHUNK_TILES;
            const int pixelWidth = std::min(CHUNK_TILES * GAME_TILE_SIZE, mapPxWidth - tileX * GAME_TILE_SIZE);
            const int pixelHeight = std::min(CHUNK_TILES * GAME_TILE_SIZE, mapPxHeight - tileY * GAME_TILE_SIZE);

            // Background chunk target.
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

            // Static graphics chunk target.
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
    auto backgroundLayer = map_->getBackgroundLayer();
    auto graphicsLayer = map_->getGraphicsLayer();

    // Valid static/dynamic graphics tile entity, or nullptr for none/invalid.
    auto solidTileEntityAt = [&](int i, int j) -> ECS::Entity* {
        int entId = idsMap->get(i, j);
        if (entId < 0) return nullptr;

        auto ent = world->getById(entId);
        if (!ent || !ent->has<AABBComponent, SolidComponent, TileComponent>()) return nullptr;
        return ent;
    };

    int bakedBackground = 0;
    int bakedDecorations = 0;
    int bakedGraphics = 0;
    int skippedDynamic = 0;

    // 4. Background: every non-zero tile. Graphics cells with no solid entity
    //    are decoration (clouds, hills, bushes) drawn over the background tile.
    bakeChunks(backgroundChunks_, [&](int i, int j, int dstX, int dstY) {
        unsigned int bgId = backgroundLayer[i][j];
        if (bgId != 0) {
            DrawTexture(map_->getTexture(bgId), dstX, dstY, WHITE);
            ++bakedBackground;
        }

        unsigned int decorId = graphicsLayer[i][j];
        if (decorId != 0 && solidTileEntityAt(i, j) == nullptr) {
            DrawTexture(map_->getTexture(decorId), dstX, dstY, WHITE);
            ++bakedDecorations;
        }
    });

    // 5. Static graphics: solid tile entities without TextureComponent. Dynamic
    //    tiles (TextureComponent) still draw every frame via renderOtherEntities().
    bakeChunks(graphicsChunks_, [&](int i, int j, int dstX, int dstY) {
        unsigned int id = graphicsLayer[i][j];
        if (id == 0) return;

        auto ent = solidTileEntityAt(i, j);
        if (!ent) return;  // already baked into the background as decoration

        if (ent->has<TextureComponent>()) {
            ++skippedDynamic;
            return;
        }

        DrawTexture(map_->getTexture(id), dstX, dstY, WHITE);
        ++bakedGraphics;
    });

    // 6. Log chunk/tile counts for the session log.
    Log::info("Static caches built: chunks=%d (%dx%d) backgroundTiles=%d backgroundDecorations=%d staticGraphicsTiles=%d skippedDynamicTiles=%d",
              chunkCountX * chunkCountY, chunkCountX, chunkCountY,
              bakedBackground, bakedDecorations, bakedGraphics, skippedDynamic);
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

