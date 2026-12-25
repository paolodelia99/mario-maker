//
// Created by paolo on 12/02/21.
//
#include "TextRenderer.h"

#include <cstdio>

TextRenderer::TextRenderer() {
    textFont = LoadFontEx(FONT_FILE_NAME, 16, 0, 250);
}

TextRenderer::~TextRenderer() {
    UnloadFont(textFont);
}

void TextRenderer::render(ECS::World *world) {
    for (auto ent : world->each<TextComponent>()) {
        auto textComponent = ent->get<TextComponent>();

        std::string s = std::to_string(textComponent->getValue());
        std::string additionalString = "";

        switch (textComponent->type) {
            case Text::Type::SCORE_COUNTER:
                for (int i = 0; i < 10 - s.length(); i++)
                    additionalString += "0";
                s = additionalString + s;
                break;
            case Text::Type::COIN_COUNTER:
                s = "x " + s;
                break;
            case Text::Type::LIFE_COUNTER:
                s = "LIVES " + s;
                break;
            case Text::Type::TIMER:
                break;
            default:
                break;
        }

        const char *pchar = s.c_str();

        DrawTextEx(textFont, pchar, textComponent->position, textFont.baseSize, 1, WHITE);
    }
}

void TextRenderer::renderScoreTextComponents(ECS::World *world) {
    world->each<GameTextComponent>([&](
            ECS::Entity* entity,
            ECS::ComponentHandle<GameTextComponent> gameTextComponent) {
        if (!gameTextComponent->destroy()) {;
            const char* pchar = gameTextComponent->text.c_str();

            DrawTextEx(textFont, pchar, gameTextComponent->position, 12, 1, WHITE);
        }
    });
}

void TextRenderer::renderFps(int fps) {
    char text[32];
    std::snprintf(text, sizeof(text), "FPS %d", fps);
    const float fontSize = 12.0f;
    const Vector2 size = MeasureTextEx(textFont, text, fontSize, 1.0f);
    const float x = static_cast<float>(GetScreenWidth()) - size.x - 8.0f;
    DrawRectangle(static_cast<int>(x) - 3, 2, static_cast<int>(size.x) + 6,
                  static_cast<int>(size.y) + 4, Fade(BLACK, 0.45f));
    DrawTextEx(textFont, text, Vector2{x, 4.0f}, fontSize, 1.0f, WHITE);
}
