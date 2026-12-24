//
// Created by paolo on 03/02/21.
//

#ifndef MARIO_MAKER_OBJECTRENDERER_H
#define MARIO_MAKER_OBJECTRENDERER_H
#include <unordered_map>
#include "renderers/Renderer.h"
#include "renderers/TextureId.h"
#include "Components.h"
#include "ECS.h"

class ObjectRenderer : public Renderer {
public:

    explicit ObjectRenderer(const char* filepath);
    ~ObjectRenderer() override;

    void render(ECS::World* world);

private:
    Texture2D extrasAtlas_{};
    std::unordered_map<TextureId, Rectangle> extrasPositions_;
};


#endif //MARIO_MAKER_OBJECTRENDERER_H
