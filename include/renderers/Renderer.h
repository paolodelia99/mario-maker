//
// Created by paolo on 21/01/21.
//

#ifndef MARIO_MAKER_RENDERER_H
#define MARIO_MAKER_RENDERER_H
#include <algorithm>
#include <unordered_map>
#include <raylib.h>
#include "TextureId.h"
#include "Constants.h"
#include "../Log.h"

class Renderer {
public:

    Renderer(const char* filepath)
    : filepath_(filepath)
    {};

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    virtual ~Renderer() {
        if (IsTextureValid(atlas_)) {
            UnloadTexture(atlas_);
            atlas_ = {};
        }
    }

    char* getFilePath() {
        return const_cast<char *>(filepath_);
    }

protected:

    void loadAtlas() {
        atlas_ = LoadTexture(filepath_);
        const bool valid = IsTextureValid(atlas_);
        if (valid) {
            SetTextureFilter(atlas_, TEXTURE_FILTER_POINT);
            Log::info("Atlas loaded: path=%s valid=1 cells=%zu",
                      filepath_, texturePositions_.size());
        } else {
            Log::warn("Atlas loaded: path=%s valid=0 cells=%zu",
                      filepath_, texturePositions_.size());
        }
    }

    int getAtlasScale(TextureId textureId) const {
        switch (textureId) {
            case MARIO_MEGA_DEAD:  case MARIO_MEGA_DRIFT:  case MARIO_MEGA_DUCK:
            case MARIO_MEGA_JUMP:  case MARIO_MEGA_RUN_1:  case MARIO_MEGA_RUN_2:
            case MARIO_MEGA_RUN_3: case MARIO_MEGA_STAND:  case MARIO_MEGA_SIT_1:
            case MARIO_MEGA_SIT_2: case LUIGI_MEGA_STAND:  case LUIGI_MEGA_DUCK:
            case LUIGI_MEGA_JUMP:  case LUIGI_MEGA_DRIFT:  case LUIGI_MEGA_RUN_1:
            case LUIGI_MEGA_RUN_2: case LUIGI_MEGA_RUN_3:  case LUIGI_MEGA_DEAD:
            case LUIGI_MEGA_SIT_1: case LUIGI_MEGA_SIT_2:  case MARIO_MEGA_GREET:
                return 4;
            default:
                return 2;
        }
    }

    void drawAtlasCell(TextureId textureId, float x, float y, bool flipH = false, bool flipV = false) {
        if (!IsTextureValid(atlas_)) return;

        auto it = texturePositions_.find(textureId);
        if (it == texturePositions_.end()) return;

        Rectangle cell = it->second;
        int s = getAtlasScale(textureId);

        DrawTexturePro(atlas_,
                       Rectangle{cell.x, cell.y,
                                 (flipH ? -1 : 1) * cell.width, (flipV ? -1 : 1) * cell.height},
                       Rectangle{x, y, cell.width * s, cell.height * s},
                       Vector2{0, 0},
                       0.0f,
                       WHITE);
    }

    void renderEntityTexture(TextureId textureId, Rectangle dstRect, bool flipH, bool flipV) {
        if (!IsTextureValid(atlas_)) return;

        auto it = texturePositions_.find(textureId);
        if (it == texturePositions_.end()) return;

        Rectangle cell = it->second;
        int s = getAtlasScale(textureId);
        float dstW = dstRect.width == 0 ? cell.width : dstRect.width;
        float dstH = dstRect.height == 0 ? cell.height : dstRect.height;
        float srcW = std::min(dstW / s, cell.width);
        float srcH = std::min(dstH / s, cell.height);

#ifdef DEBUG
        DrawRectangleLinesEx(Rectangle{dstRect.x, dstRect.y, dstW, dstH}, 2, RED);
#endif
        DrawTexturePro(atlas_,
                       Rectangle{cell.x, cell.y,
                                 (flipH ? -1 : 1) * srcW, (flipV ? -1 : 1) * srcH},
                       Rectangle{dstRect.x, dstRect.y, dstW, dstH},
                       Vector2{0, 0},
                       0.0f,
                       WHITE);
    }

    void render2XEntityTexture(TextureId textureId, Rectangle dstRect, bool flipH, bool flipV) {
        if (!IsTextureValid(atlas_)) return;

        auto it = texturePositions_.find(textureId);
        if (it == texturePositions_.end()) return;

        Rectangle cell = it->second;
        int s = getAtlasScale(textureId);
        float dstW = dstRect.width == 0 ? cell.width : dstRect.width;
        float dstH = dstRect.height == 0 ? cell.height : dstRect.height;
        float srcW = std::min(dstW / (2 * s), cell.width);
        float srcH = std::min(dstH / (2 * s), cell.height);
        Rectangle destRect = {dstRect.x, dstRect.y, dstW, dstH};

#ifdef DEBUG
        DrawRectangleLinesEx(destRect, 2, RED);
#endif
        DrawTexturePro(atlas_,
                       Rectangle{cell.x, cell.y,
                                 (flipH ? -1.0f : 1.0f) * srcW, (flipV ? -1.0f : 1.0f) * srcH},
                       destRect,
                       Vector2{0.0f, 0.0f},
                       0.0f,
                       WHITE);
    }

    void renderRotationEntity(TextureId textureId, Rectangle dstRect, int rotation) {
        (void) rotation;
        if (!IsTextureValid(atlas_)) return;

        auto it = texturePositions_.find(textureId);
        if (it == texturePositions_.end()) return;

        Rectangle cell = it->second;
        int s = getAtlasScale(textureId);
        float srcW = std::min(dstRect.width / s, cell.width);
        float srcH = std::min(dstRect.height / s, cell.height);
        Rectangle destRect = {dstRect.x, dstRect.y, dstRect.width, dstRect.height};

#ifdef DEBUG
        DrawRectangleLinesEx(destRect, 2, RED);
#endif
        // fixme: doesn't rotate in the right way
        DrawTexturePro(atlas_,
                       Rectangle{cell.x, cell.y, srcW, srcH},
                       destRect,
                       Vector2{0.0f, 0.0f},
                       0.0f,
                       WHITE);
    }

    std::unordered_map<TextureId, Rectangle> texturePositions_{};
    Texture2D atlas_{};

private:
    const char* filepath_;
};

#endif //MARIO_MAKER_RENDERER_H
