//
// Created by paolo on 10/01/21.
//

#ifndef MARIO_MAKER_MAPRENDERER_H
#define MARIO_MAKER_MAPRENDERER_H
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

    void renderTexture(TextureId textureId, int x, int y);

    void renderOtherEntities(ECS::World *pWorld, float d);

private:
    GameMap map_;
    std::vector<Chunk> backgroundChunks_;
    std::vector<Chunk> graphicsChunks_;
};


#endif //MARIO_MAKER_MAPRENDERER_H
