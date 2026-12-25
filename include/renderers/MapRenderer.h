//
// Created by paolo on 10/01/21.
//

#ifndef MARIO_MAKER_MAPRENDERER_H
#define MARIO_MAKER_MAPRENDERER_H
#include <algorithm>
#include <vector>
#include <raylib.h>
#include "GameMap.h"
#include "ECS.h"
#include "Renderer.h"

class MapRenderer : public Renderer {
public:

    MapRenderer(GameMap *map, const char* filepath);

    void render(ECS::World* world, float delta);

    virtual ~MapRenderer();

    void renderBackground(ECS::World *world);

    // Bakes background + static graphics into point-filtered 32x32-tile render
    // texture chunks. Call after Game::initIdsMap(); dynamic tiles keep drawing
    // via renderOtherEntities(). Non-zero graphics cells without a solid tile
    // entity are baked into the background cache as decoration (clouds, hills).
    // Safe to call again (unloads old chunks first); throws std::runtime_error
    // on missing ids map or invalid render textures.
    void buildStaticCaches(ECS::World* world);

    size_t backgroundChunkCount() const { return backgroundChunks_.size(); }

    size_t graphicsChunkCount() const { return graphicsChunks_.size(); }

    size_t lastDrawnBackgroundChunks() const { return lastDrawnBackgroundChunks_; }

    size_t lastDrawnGraphicsChunks() const { return lastDrawnGraphicsChunks_; }

private:
    // One render target covering a CHUNK_TILES x CHUNK_TILES block of tiles.
    struct Chunk {
        RenderTexture2D target{};
        int tileX = 0;
        int tileY = 0;
    };

    // Chunk size in tiles (32 * 32 px = 1024 px); edge chunks may be smaller.
    static constexpr int CHUNK_TILES = 32;

    // Unloads valid render textures and empties the chunk list.
    void unloadChunks(std::vector<Chunk>& chunks);

    // Blits chunks at their world positions (negative source height = flip),
    // skipping chunks outside the active camera view.
    void drawChunks(const std::vector<Chunk>& chunks, ECS::World* world, size_t& drawnCount);

    // Runs drawTile(i, j, dstX, dstY) for each tile inside each chunk target.
    template <typename DrawTile>
    void bakeChunks(const std::vector<Chunk>& chunks, DrawTile drawTile) {
        for (const Chunk& chunk : chunks) {
            BeginTextureMode(chunk.target);
            ClearBackground(BLANK);
            const int endX = std::min(chunk.tileX + CHUNK_TILES, map_->getWidth());
            const int endY = std::min(chunk.tileY + CHUNK_TILES, map_->getHeight());
            for (int i = chunk.tileX; i < endX; ++i) {
                for (int j = chunk.tileY; j < endY; ++j) {
                    drawTile(i, j,
                             (i - chunk.tileX) * GAME_TILE_SIZE,
                             (j - chunk.tileY) * GAME_TILE_SIZE);
                }
            }
            EndTextureMode();
        }
    }

    void renderTexture(TextureId textureId, int x, int y);

    void renderOtherEntities(ECS::World *pWorld, float d);

private:
    GameMap* map_;
    std::vector<Chunk> backgroundChunks_;
    std::vector<Chunk> graphicsChunks_;
    size_t lastDrawnBackgroundChunks_ = 0;
    size_t lastDrawnGraphicsChunks_ = 0;
};


#endif //MARIO_MAKER_MAPRENDERER_H
