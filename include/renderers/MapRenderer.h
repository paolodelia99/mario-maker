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

    void buildStaticCaches(ECS::World* world);

private:
    struct Chunk {
        RenderTexture2D target{};
        int tileX = 0;
        int tileY = 0;
    };

    static constexpr int CHUNK_TILES = 32;

    void unloadChunks(std::vector<Chunk>& chunks);

    void drawChunks(const std::vector<Chunk>& chunks);

    template <typename DrawTile>
    void bakeChunks(const std::vector<Chunk>& chunks, DrawTile drawTile) {
        for (const Chunk& chunk : chunks) {
            BeginTextureMode(chunk.target);
            ClearBackground(BLANK);
            const int endX = std::min(chunk.tileX + CHUNK_TILES, map_.getWidth());
            const int endY = std::min(chunk.tileY + CHUNK_TILES, map_.getHeight());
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
    GameMap map_;
    std::vector<Chunk> backgroundChunks_;
    std::vector<Chunk> graphicsChunks_;
};


#endif //MARIO_MAKER_MAPRENDERER_H
