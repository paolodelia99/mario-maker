//
// Created by paolo on 12/02/21.
//
#include "TextRenderer.h"

namespace {
Font LoadSuperMarioFont(int fontSize, const char* path) {
    int codepoints[90];
    int n = 0;
    for (int c = 32; c <= 126; ++c) {
        if (c == 38 || c == 96 || c == 123 || c == 125 || c == 126) continue;
        codepoints[n++] = c;
    }
    return LoadFontEx(path, fontSize, codepoints, n);
}
}

TextRenderer::TextRenderer() {
    textFont = LoadSuperMarioFont(16, FONT_FILE_NAME);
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
